#include "framedoubler/pipeline/ColorMetadata.h"
#include "framedoubler/pipeline/DolbyVisionP5.h"
#include "framedoubler/pipeline/HdrToneMap.h"
// EnhanceGraph implementation - the real GPU chain migrated from
// tools/player_probe main.cpp (R3.2). Ordering constraints preserved from the
// injected-layer era evidence: committed resources and NGX/NVOF objects are
// created BEFORE descriptor views; FG warm-up evaluate precedes views; static
// views are created last. Per-frame execution uses the shared command slot
// ring (NR evaluates on a fresh list - snippet constraint).
#include "framedoubler/pipeline/EnhanceGraph.h"
#include "framedoubler/pipeline/Lanczos2Reduce.h"
#include "framedoubler/engine/ProtectionCodec.h"
#include "HudProtect.h"
#include "FgAntiFlicker.h"
#include "framedoubler/pipeline/VfgBackend.h"
#include "framedoubler/engine/GraphDescription.h"
#include "framedoubler/engine/ColorLut.h"
#include "framedoubler/engine/EffectChain.h"
#include "framedoubler/diagnostics/CpuStallTrace.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <thread>

#include "framedoubler/Log.h"
#include "framedoubler/pipeline/CaptureUploadFrame.h"
#include "framedoubler/Result.h"
#include "framedoubler/gfx/CommandSlotRing.h"
#include "framedoubler/gfx/D3D12DeviceContext.h"
#include "framedoubler/ngx/DlssFgBackend.h"
#include "framedoubler/ngx/AnrProvider.h"
#include "framedoubler/ngx/FgCompatibilitySession.h"
#include "framedoubler/ngx/AdaMfgUnlock.h"
#include "framedoubler/ngx/AmpereMfgUnlock.h"
#include "framedoubler/ngx/NvapiArchSpoof.h"
#include "NisScaler.h"
#include "framedoubler/pipeline/FdEnhanceShape.h"
#include "framedoubler/ngx/DlssNrParameters.h"
#include "framedoubler/ngx/DlssNrRuntimeAdapter.h"
#include "framedoubler/ngx/DlssSrBackend.h"
#include "framedoubler/ngx/VideoSrBackend.h"
#include "framedoubler/pipeline/VfxSrBackend.h"
#include "framedoubler/ngx/TrueHdrBackend.h"
#include "framedoubler/ngx/NgxCoreHost.h"
#include "framedoubler/ngx/DlssgLite.h"
#include "framedoubler/ngx/NgxCoreCache.h"
#include "framedoubler/ngx/NgxParameters.h"
#include "framedoubler/ngx/NvOfSession.h"
#include "framedoubler/guidance/GpuDisOpticalFlow.h"

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/pixdesc.h>
#include <libavutil/hwcontext_d3d12va.h>
#include <libswscale/swscale.h>
}

namespace framedoubler::pipeline {
using diagnostics::GpuStage;
static_assert(diagnostics::kTimedNrLayers==engine::kMaxNrInstances&&diagnostics::kTimedColorNodes==engine::kMaxColorInstances&&
              diagnostics::kTimedAaNodes==engine::kMaxAntiAliasInstances&&diagnostics::kTimedBeautyNodes==engine::kMaxBeautyInstances,
              "every NR layer / Color / anti-aliasing / beauty instance needs its own node timing slot");

namespace {

constexpr int64_t usPerSecond = 1000000;
float uintBits(uint32_t v) { return std::bit_cast<float>(v); }
// RTX Video SR passes. The final pass (SR input -> SR output) takes the second
// quality under double SR; the first pass (source -> first result) exists only
// there. Older runtimes need Video Effects for the high bitrate and streaming families.
// Under double SR each pass picks its own backend, so DLSS SR may sit beside an
// RTX Video SR pass.
uint32_t finalVideoSrQuality(const EnhanceGraphDesc& d){return d.finalSrQuality();}
bool ngxVideoSrQuality(uint32_t quality,bool native){
    return engine::ngxVideoSr(quality)||(native&&(engine::vfxVideoSr(quality)||engine::deblurVideoSr(quality)));
}
bool ngxFirstVideoSrPass(const EnhanceGraphDesc& d,bool native){
    return d.dualSr&&(engine::ngxVideoSr(d.videoSrQuality)||
        (native&&engine::vfxVideoSr(d.videoSrQuality)&&d.firstSrEnlarges()));
}
bool ngxVideoSrPass(const EnhanceGraphDesc& d,bool native){
    return ngxVideoSrQuality(finalVideoSrQuality(d),native)||ngxFirstVideoSrPass(d,native);
}
// The Video Effects families only enlarge: a first double SR result at the
// source size (source already at the base target) is the source itself.
bool vfxFirstSrPass(const EnhanceGraphDesc& d){
    return d.dualSr&&engine::vfxVideoSr(d.videoSrQuality)&&d.firstSrEnlarges();
}
unsigned vfxVideoSrPasses(const EnhanceGraphDesc& d){
    return unsigned(engine::vfxVideoSr(finalVideoSrQuality(d)))+unsigned(vfxFirstSrPass(d));
}
// DLSS SR is temporal: it reads guidance motion, RTX Video SR does not.
bool temporalSrQuality(uint32_t quality){return quality==0;}
bool temporalSrPass(const EnhanceGraphDesc& d){
    return temporalSrQuality(finalVideoSrQuality(d))||(d.dualSr&&temporalSrQuality(d.videoSrQuality));
}
// Double SR with at least one DLSS SR / NIS pass. Two RTX Video SR passes keep
// their original path (runVideoSr) command for command.
bool mixedDualSr(const EnhanceGraphDesc& d){
    return d.dualSr&&(!engine::rtxVideoSr(d.videoSrQuality)||!engine::rtxVideoSr(d.dualSrQuality));
}
const char* srRuntimeName(uint32_t quality,bool nativeVideoSr){
    switch(quality){
    case 0:return "dlss";
    case engine::kVideoSrNis:return "nis";
    default:return nativeVideoSr?"ngx-d3d12":engine::vfxVideoSr(quality)?"video-effects":"ngx";
    }
}

// N1 packed capture ingress helpers. Codes match pipeline::packedInputCode:
// 1 BGR24, 2 RGB555, 3 RGB565, 4 UYVY, 5 YVYU, 6 v210, 7 RGBXLE10, 8 Y210.
unsigned packedIngressRowBytes(uint32_t code,unsigned width){
    if(code==6)return ((width+5)/6)*16;
    if(code==7||code==8)return width*4;
    return code==1?width*3:width*2;
}
unsigned packedIngressTexels(uint32_t code,unsigned width){
    return (packedIngressRowBytes(code,width)+3)/4;
}
AVPixelFormat packedIngressFormat(uint32_t code){
    switch(code){
    case 1:return AV_PIX_FMT_BGR24;
    case 2:return AV_PIX_FMT_RGB555LE;
    case 3:return AV_PIX_FMT_RGB565LE;
    case 4:return AV_PIX_FMT_UYVY422;
    case 5:return AV_PIX_FMT_YVYU422;
    case 6:case 7:return AV_PIX_FMT_BGRA; // raw storage carrier, explicitly unpacked
    case 8:return AV_PIX_FMT_Y210LE;
    default:break;
    }
    return AV_PIX_FMT_NONE;
}
// Coarse luma sample for scene analysis; mirrors the CPU luma weights.
uint8_t packedIngressLuma(const uint8_t* data,ptrdiff_t linesize,uint32_t code,unsigned x,unsigned y){
    const auto* p=data+ptrdiff_t(y)*linesize;
    switch(code){
    case 1:{const auto* q=p+x*3;return uint8_t((54*unsigned(q[2])+183*unsigned(q[1])+19*unsigned(q[0])+128)>>8);}
    case 2:{const unsigned w=unsigned(p[x*2])|(unsigned(p[x*2+1])<<8);
        const unsigned r=(w>>10)&31,g=(w>>5)&31,b=w&31;return uint8_t((54*(r<<3|r>>2)+183*(g<<3|g>>2)+19*(b<<3|b>>2)+128)>>8);}
    case 3:{const unsigned w=unsigned(p[x*2])|(unsigned(p[x*2+1])<<8);
        const unsigned r=(w>>11)&31,g=(w>>5)&63,b=w&31;return uint8_t((54*(r<<3|r>>2)+183*(g<<2|g>>4)+19*(b<<3|b>>2)+128)>>8);}
    case 4:return p[x*2+1]; // UYVY: Y0 follows U
    case 5:return p[x*2];   // YVYU: Y0 leads
    case 6:{const auto* q=p+(x/6)*16;uint32_t words[4];std::memcpy(words,q,16);
        constexpr unsigned word[]={0,1,1,2,3,3},shift[]={10,0,20,10,0,20};return uint8_t(((words[word[x%6]]>>shift[x%6])&1023)>>2);}
    case 8:return p[x*4+1]; // high byte of the luma word
    case 7:{uint32_t word;std::memcpy(&word,p+x*4,4);const auto r=(word>>22)&1023,g=(word>>12)&1023,b=(word>>2)&1023;return uint8_t(std::min(255u,(54*r+183*g+19*b+512)>>10));}
    default:break;
    }
    return 0;
}

} // namespace

EnhanceGraph::EnhanceGraph(gfx::D3D12DeviceContext& context, gfx::CommandSlotRing& ring,
                           ngx::NgxCoreCache* coreCache)
    : context_(context)
    , ring_(&ring)
    , coreCache_(coreCache)
{
}

EnhanceGraph::~EnhanceGraph()
{
    shutdown();
}

bool EnhanceGraph::useRenderRing(gfx::CommandSlotRing& ring)
{
    if(!initialized_||realFrameIndex_||ring_->queue()!=ring.queue()||ring_->slotCount()!=ring.slotCount())
        return false;
    ring_=&ring;
    return true;
}

bool EnhanceGraph::warmCapture()
{
    if(!initialized_||realFrameIndex_||ring_->fence()==context_.fence())return false;
    if(!srEnabled_&&!nrEnabled_&&!desc_.enableFg&&!desc_.convertVideoHdr()&&!dlaaRequested())return true;
    const D3D12_DESCRIPTOR_HEAP_DESC desc{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,1};
    ComPtr<ID3D12DescriptorHeap> heap;
    const auto hr=context_.device()->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&heap));
    if(FAILED(hr)){
        log::error("capture-startup",std::format("warmup descriptor heap hr=0x{:X}",unsigned(hr)));
        return false;
    }
    struct WarmupScope {
        ID3D12DescriptorHeap*& target;
        ~WarmupScope(){target=nullptr;}
    } scope{captureWarmupHeap_};
    captureWarmupHeap_=heap.Get();
    FrameOutputs scratch;
    const auto initialEpoch=epoch_;
    const bool evaluated=process(nullptr,0,true,scratch);
    if(!ring_->waitIdle()){
        ring_->drainForRelease();
        return false;
    }
    if(!evaluated)return false;
    // The reset pass does not expose a generated lease to resolveFrame.
    if(vfgBackend_&&scratch.fgEvaluated&&
       vfgBackend_->submissionState(scratch.genSlot)==VfgBackend::SubmissionState::Failed){
        failedBackend_=engine::FailedBackend::Fg;
        return false;
    }
    // The synthetic input activates lazy SDK work. Reset every temporal stage
    // again on the real input, and start its timeline from the first frame.
    realFrameIndex_=0;epoch_=initialEpoch;prevValid_=false;prevPtsMs_=0;
    uploadFences_[0]=uploadFences_[1]=0;
    lastSourceColor_={};metrics_={};
    return true;
}

void EnhanceGraph::shutdownCapturePreview(gfx::CommandSlotRing& retirementRing)
{
    // The renderer has stopped submitting this graph and drained its
    // presentation ring. shutdown fences the same producer queue before
    // releasing the resources.
    ring_=&retirementRing;
    shutdown();
}

// ---------------------------------------------------------------------------
// initialize: exact ordering of the proven probe sequence.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Colour grade (plan v4): the tables are baked on the CPU, uploaded into small
// FP32 textures and read by the ingest shaders. Nothing here allocates, copies
// or dispatches when desc.color.enabled is false, so the "off" path costs zero.
// ---------------------------------------------------------------------------
namespace {
// Settings carry the LUT name as UTF-16; log it as UTF-8 (never narrow
// character by character, and never build a range from two temporaries).
std::string utf8Of(const std::wstring& text){
    if(text.empty())return {};
    const int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    if(size<=0)return "<invalid>";
    std::string out(std::size_t(size),'\0');
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),out.data(),size,nullptr,nullptr);
    return out;
}
ComPtr<ID3D12Resource> makeColorTable(ID3D12Device* device,uint32_t width){
    return makeTexture(device,width,1,DXGI_FORMAT_R32G32B32A32_FLOAT,false);
}
ComPtr<ID3D12Resource> makeColorLut3D(ID3D12Device* device,uint32_t size){
    D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC td{};
    td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    td.Width=size;td.Height=size;td.DepthOrArraySize=UINT16(size);td.MipLevels=1;
    td.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;td.SampleDesc.Count=1;
    ComPtr<ID3D12Resource> r;
    if(FAILED(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&td,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&r))))return {};
    return r;
}
}
bool EnhanceGraph::createColorResources(){
    if(colorCurveTex_&&colorHueTex_&&colorLumTex_&&colorLutTex_)return true;
    colorCurveTex_=makeColorTable(context_.device(),ColorGradeTables::kCurveEntries);
    colorHueTex_=makeColorTable(context_.device(),ColorGradeTables::kHueEntries);
    colorLumTex_=makeColorTable(context_.device(),ColorGradeTables::kLumEntries);
    // 1x1x1 placeholder keeps the descriptor valid while no LUT is loaded;
    // lutStrength stays 0 in that case, so it is never sampled.
    colorLutTex_=makeColorLut3D(context_.device(),1);
    colorLutSize_=0;
    if(!colorCurveTex_||!colorHueTex_||!colorLumTex_||!colorLutTex_){
        framedoubler::log::error("color-grade",std::format("colour resources unavailable tables={} lut={}",colorCurveTex_?1:0,colorLutTex_?1:0));
        return false;
    }
    colorTableUploads_.resize(ring_->slotCount());
    constexpr UINT widths[]={ColorGradeTables::kCurveEntries,ColorGradeTables::kHueEntries,ColorGradeTables::kLumEntries};
    for(auto& slot:colorTableUploads_)for(unsigned t=0;t<3;++t){
        slot[t]=makeUploadBuffer(context_.device(),uint64_t(widths[t])*16);
        if(!slot[t])return false;
    }
    return true;
}
// Product default: dither exactly one LSB of whatever the graph is writing while
// the colour grade is active, and nothing at all when it is not - every ungraded
// output path therefore stays byte-identical to the pre-colour build.
float EnhanceGraph::outputDitherStep() const{
    if(desc_.outputDitherStep>=0.0f)return desc_.outputDitherStep;
    // A master switch that is on but neutral renders exactly like no grading at
    // all (contract), so it must not add noise either - only a real grade does.
    bool graded=colorActive_&&!colorTables_.identity;
    if(!graded&&additionalColorActiveCount_){
        for(const auto& instance:additionalColorInstances_)if(instance&&!instance->identity()){graded=true;break;}
    }
    if(!graded)for(const auto& instance:nodeColorInstances_)if(instance&&!instance->identity()){graded=true;break;}
    if(!graded)return 0.0f;
    if(hdr10Output())return 1.0f/1023.0f;
    if(desc_.hdrOutput)return 0.0f;   // FP16 target: nothing to quantise
    return 1.0f/255.0f;
}
void EnhanceGraph::refreshColorTables(){
    auto effective=desc_.color;
    if(!colorLutSize_&&effective.hasLut()){
        effective.lutName={};effective.lutStrength=100;effective.lutInputSpace=engine::ColorSettings::kLutInputCineon;
    }
    colorTables_=ColorGradeTables::bake(effective);
    // Preserve the original fused-ingress table lookup, including its FP16
    // rounding. The exact exposure shortcut belongs to independent instances;
    // enabling it here changes existing single-grade output/intermediate bits.
    colorDirty_=true;
}
bool EnhanceGraph::uploadColorTables(ID3D12GraphicsCommandList* list,uint32_t slot){
    if(!colorDirty_)return true;
    if(slot>=colorTableUploads_.size())return false;
    auto& uploads=colorTableUploads_[slot];
    constexpr UINT widths[]={ColorGradeTables::kCurveEntries,ColorGradeTables::kHueEntries,ColorGradeTables::kLumEntries};
    const float* data[]={colorTables_.curve.data(),colorTables_.hue.data(),colorTables_.lum.data()};
    for(unsigned t=0;t<3;++t){
        void* mapped=nullptr;const HRESULT hr=uploads[t]->Map(0,nullptr,&mapped);
        if(FAILED(hr)){framedoubler::log::error("color-grade",std::format("table map slot={} table={} hr=0x{:08X}",slot,t,unsigned(hr)));return false;}
        std::memcpy(mapped,data[t],size_t(widths[t])*16);uploads[t]->Unmap(0,nullptr);
    }
    auto copyTable=[&](ID3D12Resource* dst,ID3D12Resource* src,UINT width){
        tracker_.transition(list,dst,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION d{},s{};
        d.pResource=dst;d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;d.SubresourceIndex=0;
        s.pResource=src;s.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        s.PlacedFootprint.Footprint={DXGI_FORMAT_R32G32B32A32_FLOAT,width,1,1,width*16};
        list->CopyTextureRegion(&d,0,0,0,&s,nullptr);
        tracker_.transition(list,dst,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    };
    copyTable(colorCurveTex_.Get(),uploads[0].Get(),ColorGradeTables::kCurveEntries);
    copyTable(colorHueTex_.Get(),uploads[1].Get(),ColorGradeTables::kHueEntries);
    copyTable(colorLumTex_.Get(),uploads[2].Get(),ColorGradeTables::kLumEntries);
    if(colorLutPending_&&!colorLutUpload_.empty()){
        const unsigned size=colorLutPending_;
        // D3D12 requires the copy source row pitch to be 256-byte aligned. A
        // tight size*16 pitch is invalid for every LUT size that is not a
        // multiple of 16 (2, 3, ... 17, 33, ... - most creative LUTs included),
        // and an invalid footprint lets the driver read/write past the staging
        // buffer. Measured symptom: a 2-cube upload crashed the next D3D12 call
        // with a fail-fast in the host process. Pad rows instead.
        constexpr unsigned kRowPitchAlignment=256;
        const unsigned rowPitch=(size*16u+kRowPitchAlignment-1)/kRowPitchAlignment*kRowPitchAlignment;
        const uint64_t bytes=uint64_t(rowPitch)*size*size;
        auto& staging=colorLutStaging_[colorLutStagingSlot_];
        colorLutStagingSlot_=(colorLutStagingSlot_+1)%colorLutStaging_.size();
        staging=makeUploadBuffer(context_.device(),bytes);
        void* mapped=nullptr;
        if(staging&&SUCCEEDED(staging->Map(0,nullptr,&mapped))&&mapped){
            for(unsigned z=0;z<size;++z)for(unsigned y=0;y<size;++y){
                auto* dst=reinterpret_cast<float*>(static_cast<uint8_t*>(mapped)+std::size_t(z)*rowPitch*size+std::size_t(y)*rowPitch);
                for(unsigned x=0;x<size;++x){
                    const std::size_t i=(std::size_t(z)*size+y)*size+x;
                    dst[x*4+0]=colorLutUpload_[i*3+0];
                    dst[x*4+1]=colorLutUpload_[i*3+1];
                    dst[x*4+2]=colorLutUpload_[i*3+2];
                    dst[x*4+3]=1.0f;
                }
            }
            staging->Unmap(0,nullptr);
            tracker_.transition(list,colorLutTex_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION d{},s{};
            d.pResource=colorLutTex_.Get();d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;d.SubresourceIndex=0;
            s.pResource=staging.Get();s.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            s.PlacedFootprint.Footprint={DXGI_FORMAT_R32G32B32A32_FLOAT,size,size,size,rowPitch};
            list->CopyTextureRegion(&d,0,0,0,&s,nullptr);
            tracker_.transition(list,colorLutTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }else{
            framedoubler::log::error("color-grade","LUT upload unavailable; refusing to sample uninitialized texture");
            return false;
        }
        colorLutUpload_.clear();
        colorLutPending_=0;
    }
    colorDirty_=false;
    return true;
}
bool EnhanceGraph::setColorLut(const float* rgb,unsigned size,unsigned instance){
    if(instance<nodeColorInstances_.size()&&nodeColorInstances_[instance]){
        auto& grade=*nodeColorInstances_[instance];
        if(!grade.setLut(context_.device(),rgb,size))return false;
        grade.stageLut(stager_);
        return true;
    }
    if(instance){
        if(instance>desc_.additionalColorCount||instance>=engine::kMaxColorInstances||!additionalColorInstances_[instance-1])return false;
        auto& grade=*additionalColorInstances_[instance-1];
        if(!grade.setLut(context_.device(),rgb,size))return false;
        grade.stageLut(stager_); // caller drained, same contract as ingress LUT
        return true;
    }
    if(!colorActive_||!rgb||size<2||size>64)return false;
    for(size_t i=0;i<size_t(size)*size*size*3;++i)if(!std::isfinite(rgb[i]))return false;
    if(!createColorResources())return false;
    auto texture=makeColorLut3D(context_.device(),size);
    if(!texture)return false;
    colorLutTex_=std::move(texture);
    colorLutSize_=size;
    colorLutUpload_.assign(rgb,rgb+std::size_t(size)*size*size*3);
    colorLutPending_=size;
    refreshColorTables();
    // Callers must have drained the queue: the descriptor is re-staged in place.
    D3D12_SHADER_RESOURCE_VIEW_DESC lutSrv{};
    lutSrv.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
    lutSrv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;
    lutSrv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    lutSrv.Texture3D.MipLevels=1;
    for(auto* pass:{&yuvPass_,&rgbPass_})if(pass->heap)stager_.stageSrv(colorLutTex_.Get(),&lutSrv,pass->heap.Get(),11);
    return true;
}

bool EnhanceGraph::createAdditionalColorResources(){
    additionalColorActiveCount_=0;
    for(unsigned i=0;i<desc_.additionalColorCount;++i){
        const auto& settings=desc_.additionalColors[i];
        if(!settings.enabled||desc_.nodeColor(i+1))continue;
        auto& instance=additionalColorInstances_[i];
        instance=std::make_unique<ColorGradeInstance>();
        if(!instance->initialize(context_.device(),ring_->slotCount()))return false;
        instance->refresh(settings);
        if(settings.hasLut()){
            // Ingress has already tone-mapped HDR -> SDR here. Validate against
            // the texture being graded, not the source's original transfer.
            // SDR -> RTX Video HDR also grades SDR before that later conversion.
            const bool mismatch=desc_.hdrWorking()?settings.lutInputSpace==engine::ColorSettings::kLutInputSrgb:settings.lutInputSpace==engine::ColorSettings::kLutInputPq;
            engine::ColorLutData lut;
            const engine::ColorLutStore store(runtime::userDataDirectory());
            if(mismatch||!store.resolve(settings.lutNameString(),lut)||!lut.valid()||!instance->setLut(context_.device(),lut.rgb.data(),unsigned(lut.size))){
                colorLutNotice_+=std::format(L" 调色实例 {} LUT 未加载：{}；其他调色继续。",i+2,mismatch?L"输入空间不匹配":L"资源不可用");
                framedoubler::log::warn("color-grade",std::format("instance={} lut rejected mismatch={} name={}",i+1,mismatch,utf8Of(settings.lutNameString())));
            }else{
                framedoubler::log::info("color-grade",std::format("instance={} independent LUT size={} name={}",i+1,lut.size,utf8Of(settings.lutNameString())));
            }
        }
        ++additionalColorActiveCount_;
    }
    if(additionalColorActiveCount_){
        for(auto& texture:colorScratch_){texture=makeTexture(context_.device(),srcW_,srcH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);if(!texture)return false;}
        if(!colorActive_){
            preGradeRgba_=makeTexture(context_.device(),srcW_,srcH_,DXGI_FORMAT_R32G32B32A32_FLOAT,true);
            if(!preGradeRgba_)return false;
        }
    }
    return true;
}

bool EnhanceGraph::createNodeColorResources(){
    using PassSlot=EnhanceGraphDesc::PassSlot;
    tailColorActiveCount_=preNrColorActiveCount_=preSrColorActiveCount_=interNrColorActiveCount_=sourcePostColorActiveCount_=0;
    preSrColorOutput_=preNrColorOutput_=sourcePostOutput_=nullptr;
    interNrColorOutputs_={};
    sourcePostPasses_.clear();preSrPasses_.clear();preNrPasses_.clear();tailPasses_.clear();
    for(auto& passes:interNrPasses_)passes.clear();
    using engine::EffectType;
    const auto appendPass=[&](SlotPass pass,PassSlot where,uint32_t target) {
        const auto parameter=pass.parameter;
        if(pass.type==EffectType::Color){
            const auto& settings=parameter?desc_.additionalColors[parameter-1]:desc_.color;
            auto& instance=nodeColorInstances_[parameter];
            instance=std::make_unique<ColorGradeInstance>();
            if(!instance->initialize(context_.device(),ring_->slotCount()))return false;
            instance->refresh(settings);
            if(settings.hasLut()){
                const bool mismatch=desc_.hdrWorking()?settings.lutInputSpace==engine::ColorSettings::kLutInputSrgb:settings.lutInputSpace==engine::ColorSettings::kLutInputPq;
                engine::ColorLutData lut;
                const engine::ColorLutStore store(runtime::userDataDirectory());
                if(mismatch||!store.resolve(settings.lutNameString(),lut)||!lut.valid()||!instance->setLut(context_.device(),lut.rgb.data(),unsigned(lut.size))){
                    colorLutNotice_+=std::format(L" 调色实例 {} LUT 未加载：{}；其他调色继续。",parameter+1,mismatch?L"输入空间不匹配":L"资源不可用");
                    framedoubler::log::warn("color-grade",std::format("node instance={} lut rejected mismatch={} name={}",parameter,mismatch,utf8Of(settings.lutNameString())));
                }
            }
            nodeColorOutputs_[parameter]=makeTexture(context_.device(),pass.width,pass.height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
            if(!nodeColorOutputs_[parameter])return false;
            pass.output=nodeColorOutputs_[parameter].Get();
            if(where==PassSlot::PreNr)++preNrColorActiveCount_;
            else if(where==PassSlot::PreSr)++preSrColorActiveCount_;
            else if(where==PassSlot::InterNr)++interNrColorActiveCount_;
            else if(where==PassSlot::SourcePost)++sourcePostColorActiveCount_;
            else ++tailColorActiveCount_;
        }else if(pass.type==EffectType::AntiAliasing&&parameter<antiAliasPasses_.size()){
            if(!createAntiAlias(parameter,pass.width,pass.height))return false;
            pass.output=antiAliasOutputs_[parameter].Get();
        }else if(pass.type==EffectType::Beauty&&parameter<beautyPasses_.size()){
            if(!createBeauty(parameter,pass.width,pass.height))return false;
            pass.output=beautyOutputs_[parameter].Get();
        }else if(pass.type==EffectType::VideoDenoise){
            if(!createVideoDenoise(pass.width,pass.height))return false;
            pass.output=videoDenoiseOutput_.Get();
        }else{
            framedoubler::log::error("graph",std::format("no executor for same-size {} step={}",engine::effectTypeName(pass.type),pass.step));
            return false;
        }
        if(where==PassSlot::SourcePost)sourcePostPasses_.push_back(pass);
        else if(where==PassSlot::PreNr)preNrPasses_.push_back(pass);
        else if(where==PassSlot::PreSr)preSrPasses_.push_back(pass);
        else if(where==PassSlot::InterNr&&target<interNrPasses_.size())interNrPasses_[target].push_back(pass);
        else tailPasses_.push_back(pass);
        return true;
    };
    if(desc_.fixedExecutionPlan){
        const auto& plan=*desc_.fixedExecutionPlan;
        for(uint32_t i=0;i<plan.stepCount;++i){
            uint32_t target=engine::kMaxNrInstances;
            const auto where=desc_.slotOfStep(i,&target);
            // Ingress uses the fused grade of the input converter.
            if(where==PassSlot::None||where==PassSlot::Ingress)continue;
            const auto& step=plan.steps[i];
            if(!appendPass({i,step.type,step.parameterIndex,nullptr,step.output.width,step.output.height,step.resourceIndex},
                           where,target))return false;
        }
    }else{
        // Padded still-image tiles have their own extent and use the source-size
        // list order without a compiled whole-image plan.
        const auto appendAtSource=[&](EffectType type,uint32_t parameter,PassSlot where) {
            return appendPass({engine::kMaxChainNodes,type,parameter,nullptr,srcW_,srcH_,parameter},where,engine::kMaxNrInstances);
        };
        if(desc_.videoDenoiseEnabled){
            if(!appendAtSource(EffectType::VideoDenoise,0,PassSlot::SourcePost))return false;
            if(desc_.color.enabled&&!appendAtSource(EffectType::Color,0,PassSlot::SourcePost))return false;
            for(uint32_t i=0;i<desc_.additionalColorCount;++i)
                if(desc_.additionalColors[i].enabled&&!appendAtSource(EffectType::Color,i+1,PassSlot::SourcePost))return false;
        }
        for(uint32_t i=0;i<desc_.antiAlias.size();++i)
            if(desc_.antiAlias[i].enabled&&!appendAtSource(EffectType::AntiAliasing,i,
                desc_.enableNr?PassSlot::Tail:PassSlot::SourcePost))return false;
    }
    if(!sourcePostPasses_.empty())sourcePostOutput_=sourcePostPasses_.back().output;
    if(!preNrPasses_.empty())preNrColorOutput_=preNrPasses_.back().output;
    if(!preSrPasses_.empty())preSrColorOutput_=preSrPasses_.back().output;
    for(size_t target=0;target<interNrPasses_.size();++target)
        if(!interNrPasses_[target].empty())interNrColorOutputs_[target]=interNrPasses_[target].back().output;
    return true;
}

bool EnhanceGraph::createVideoDenoise(uint32_t width,uint32_t height){
    auto* device=context_.device();
    videoDenoiseOutput_=makeTexture(device,width,height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    std::vector<uint8_t> shader;
    const bool ready=videoDenoiseOutput_&&videoDenoisePass_.loadShader("VideoDenoise.dxil",shader)&&
        videoDenoisePass_.create(device,shader,2,1,1);
    if(ready)framedoubler::log::info("video-denoise",std::format("bilateral mean {}x{} hdr={}",width,height,desc_.hdrWorking()));
    else framedoubler::log::error("video-denoise",std::format("could not create GPU pass {}x{}",width,height));
    return ready;
}

bool EnhanceGraph::createAntiAlias(uint32_t parameter,uint32_t width,uint32_t height){
    if(desc_.antiAlias[parameter].usesDlaa()){
        // DLAA: the output and constant zero motion / depth at this size; the DLSS
        // feature is created with the NGX features (initNgxFeatures).
        auto& d=dlaa_[parameter];d={};d.width=width;d.height=height;
        antiAliasOutputs_[parameter]=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
        // DLSS is temporal and NVIDIA RTX only: a still image or another adapter
        // passes the picture through, and the status says why.
        const wchar_t* why=desc_.stillImage?L"图片不支持 DLAA":!context_.adapter().isNvidia?L"需要 NVIDIA RTX 显卡":
            (desc_.noFeatures||desc_.noNgx)?L"增强功能已关闭":nullptr;
        if(why){d.copy=true;antiAliasNotice_+=std::format(L"抗锯齿实例 {} DLAA 未运行（{}），画面原样通过。",parameter+1,why);}
        bool created=antiAliasOutputs_[parameter]!=nullptr;
        if(created&&!d.copy){
            d.zeroMotion=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16_FLOAT,false);
            d.depth=makeTexture(context_.device(),width,height,DXGI_FORMAT_R32_FLOAT,false);
            // NR reuse may replace nrFlow_ with motion spanning two source frames.
            // DLAA always consumes motion from this frame to its immediate predecessor.
            const bool sharedMotion=(width==nvofW_&&height==nvofH_)||
                (baseFlow_&&width==workW_&&height==workH_);
            if(!sharedMotion)d.adaptedMotion=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16_FLOAT,true);
            created=d.zeroMotion&&d.depth&&(sharedMotion||d.adaptedMotion)&&
                (!desc_.hdrWorking()||createSignedHdrRestore(d.hdr,width,height));
        }
        framedoubler::log::info("anti-alias",std::format("instance={} DLAA extent={}x{} hdr={} mode={}{}",parameter,width,height,desc_.hdrWorking(),
            d.copy?"copy":"dlss",created?"":" (texture creation failed)"));
        return created;
    }
    auto& pass=antiAliasPasses_[parameter];
    pass=std::make_unique<AntiAliasPass>();
    antiAliasOutputs_[parameter]=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    const bool created=antiAliasOutputs_[parameter]&&pass->initialize(context_.device(),desc_.antiAlias[parameter],width,height);
    if(created)framedoubler::log::info("anti-alias",std::format("instance={} {} extent={}x{} hdr={}",parameter,pass->describe(),width,height,desc_.hdrWorking()));
    else framedoubler::log::error("anti-alias",std::format("instance={} {} extent={}x{}: creation failed",parameter,pass->describe(),width,height));
    return created;
}

bool EnhanceGraph::dlaaRequested() const {
    return std::any_of(dlaa_.begin(),dlaa_.end(),[](const DlaaInstance& d){return d.width&&!d.copy;});
}
bool EnhanceGraph::sourcePostAfterFlow() const {
    return std::any_of(sourcePostPasses_.begin(),sourcePostPasses_.end(),[this](const SlotPass& p){
        return p.type==engine::EffectType::AntiAliasing&&dlaa_[p.parameter].width&&!dlaa_[p.parameter].copy;});
}
uint64_t EnhanceGraph::dlaaEvaluateCount() const {
    uint64_t n=0;for(const auto& d:dlaa_)n+=d.evaluations;return n;
}
uint64_t EnhanceGraph::dlaaMotionEvaluateCount() const {
    uint64_t n=0;
    for(const auto& d:dlaa_)n+=d.evaluations-std::min(d.evaluations,d.motionless);
    return n;
}
bool EnhanceGraph::createSignedHdrRestore(SignedHdrRestore& restore,uint32_t width,uint32_t height){
    std::vector<uint8_t> shader;
    restore.raw=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    return restore.raw&&restore.pass.loadShader("DlaaHdrRestore.dxil",shader)&&
        restore.pass.create(context_.device(),shader,3,2,1);
}
void EnhanceGraph::bindSignedHdrRestore(SignedHdrRestore& restore,ID3D12Resource* input,ID3D12Resource* output){
    if(!restore.raw)return;
    stager_.stageSrv(input,nullptr,restore.pass.heap.Get(),0);
    stager_.stageSrv(restore.raw.Get(),nullptr,restore.pass.heap.Get(),1);
    makeUav(context_.device(),output,DXGI_FORMAT_R16G16B16A16_FLOAT,cpuHandleOf(restore.pass,2));
}
void EnhanceGraph::finishTemporalOutput(ID3D12GraphicsCommandList* list,SignedHdrRestore& restore,ID3D12Resource* output){
    if(restore.raw){
        tracker_.uavBarrier(list,restore.raw.Get());
        tracker_.transition(list,restore.raw.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list,output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float constants[8]{};
        restore.pass.bind(list,constants,gpuHandleOf(restore.pass,0).ptr,gpuHandleOf(restore.pass,2).ptr);
        const auto extent=output->GetDesc();
        list->Dispatch((UINT(extent.Width)+15)/16,(extent.Height+15)/16,1);
    }
    tracker_.uavBarrier(list,output);
    tracker_.transition(list,output,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
}
// One DLAA instance: DLSS at the instance's size, or a copy where it cannot run.
// Motion is this frame's flow field of the same size (the optical flow itself, or
// its adaptation to the work / NR size); without one the frame is evaluated with
// zero motion and a reset, so no earlier frame is blended in at a wrong place.
bool EnhanceGraph::dispatchDlaa(ID3D12GraphicsCommandList* list,const SlotPass& pass,bool reset){
    auto& d=dlaa_[pass.parameter];
    if(!d.input||!pass.output)return false;
    if(d.copy||!d.backend||!d.backend->created()){
        tracker_.transition(list,d.input,D3D12_RESOURCE_STATE_COPY_SOURCE);
        tracker_.transition(list,pass.output,D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(pass.output,d.input);
        tracker_.transition(list,d.input,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list,pass.output,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        return true;
    }
    ID3D12Resource* motion=nullptr;const char* field="none";
    if(frameFlowValid_){
        if(flowTex_&&d.width==nvofW_&&d.height==nvofH_){motion=flowTex_.Get();field="optical flow";}
        else if(baseFlow_&&d.width==workW_&&d.height==workH_){motion=baseFlow_.Get();field="work-size flow";}
        else if(d.adaptedMotion){motion=d.adaptedMotion.Get();field="DLAA-size flow";}
    }
    const bool motionValid=motion!=nullptr;
    if(!motionValid){motion=d.zeroMotion.Get();++d.motionless;}
    if(!d.motionLogged&&frameFlowValid_){
        d.motionLogged=true;
        framedoubler::log::info("anti-alias",std::format("instance={} DLAA motion={} extent={}x{} flow={}x{}",pass.parameter,field,d.width,d.height,nvofW_,nvofH_));
    }
    tracker_.transition(list,d.input,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    tracker_.transition(list,motion,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    tracker_.transition(list,d.depth.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    auto* target=d.hdr.raw?d.hdr.raw.Get():pass.output;
    tracker_.transition(list,target,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    ngx::DlssSrBackend::EvalDesc ed{};
    ed.color=d.input;ed.output=target;ed.depth=d.depth.Get();ed.motionVectors=motion;
    ed.reset=reset||!motionValid;
    Status st=Status::Ok;
    if(!d.backend->evaluate(list,ngxParams_,ed,st)){
        failedBackend_=engine::FailedBackend::Dlaa;
        framedoubler::log::error("anti-alias",std::format("instance={} DLAA evaluate failed",pass.parameter));
        return false;
    }
    ++d.evaluations;
    finishTemporalOutput(list,d.hdr,pass.output);
    return true;
}

bool EnhanceGraph::createBeauty(uint32_t parameter,uint32_t width,uint32_t height){
    auto& pass=beautyPasses_[parameter];
    pass=std::make_unique<BeautyPass>();
    beautyOutputs_[parameter]=makeTexture(context_.device(),width,height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    const bool created=beautyOutputs_[parameter]&&pass->initialize(context_.device(),desc_.beauty[parameter],width,height,srcW_,srcH_);
    if(created){
        beautyNodesActive_=true;
        framedoubler::log::info("beauty",std::format("instance={} {} extent={}x{} hdr={}",parameter,pass->describe(),width,height,desc_.hdrWorking()));
    }else framedoubler::log::error("beauty",std::format("instance={} extent={}x{}: creation failed",parameter,width,height));
    return created;
}

// Shared by every beauty node: the tracker (the detector loads once per graph and
// costs a few milliseconds), the faces buffer and the original's texture.
bool EnhanceGraph::createBeautyShared(){
    beautyNotice_.clear();beautyOriginalSource_=nullptr;
    if(!beautyNodesActive_)return true;
    if(colorActive_){
        beautyOriginal_=makeTexture(context_.device(),srcW_,srcH_,DXGI_FORMAT_R16G16B16A16_FLOAT,false);
        if(!beautyOriginal_)return false;
        beautyOriginalSource_=beautyOriginal_.Get();
    }else beautyOriginalSource_=preGradeRgba_?preGradeRgba_.Get():srcRgba_.Get();
    const auto model=desc_.beautyModelPath.empty()?beauty::locateFaceModel():std::filesystem::path(desc_.beautyModelPath);
    faceTracker_=std::make_unique<beauty::FaceTracker>();
    std::string error;
    if(!faceTracker_->initialize(context_.device(),model,ring_->slotCount(),error)){
        framedoubler::log::error("beauty-detect",std::format("face detector unavailable ({}); beauty nodes see no faces",error));
        faceTracker_.reset();
        if(desc_.beautyRequireDetector)return false;
        beautyNotice_=model.empty()?L"美颜：人脸模型文件缺失，人脸原画保护与人脸区域美颜暂不生效"
                                   :L"美颜：人脸识别初始化失败，人脸原画保护与人脸区域美颜暂不生效";
    }else{
        faceTracker_->configure(desc_.beautyDetection,beautyMinConfidence());
        if(!faceTracker_->meshReady())beautyNotice_=L"美颜：人脸网格模型缺失，人脸区域按椭圆近似，五官不单独排除";
    }
    if(!faceTracker_){
        // Zeroed stand-ins: no faces, no outlines.
        D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=beauty::FaceTracker::kFaceEntries*64;
        bd.Height=1;bd.DepthOrArraySize=1;bd.MipLevels=1;bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(FAILED(context_.device()->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&beautyFacesFallback_))))return false;
        bd.Width=beauty::FaceMeshGpu::kShapeBytes;
        if(FAILED(context_.device()->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&beautyShapesFallback_))))return false;
    }
    framedoubler::log::info("beauty",std::format("shared: original={} detector={} mesh={} quality={} faces<={} stability={:.2f}",
        colorActive_?"ungraded copy":preGradeRgba_?"pre-grade input":"converted input",faceTracker_?"ready":"unavailable",
        faceTracker_&&faceTracker_->meshReady()?"ready":"unavailable",
        int(desc_.beautyDetection.quality),int(desc_.beautyDetection.maxFaces),desc_.beautyDetection.stability));
    return true;
}

void EnhanceGraph::bindSlotPassInput(const SlotPass& pass,ID3D12Resource* input){
    if(pass.type==engine::EffectType::Color)nodeColorInstances_[pass.parameter]->createViews(context_.device(),stager_,input,pass.output);
    else if(pass.type==engine::EffectType::AntiAliasing){
        auto& d=dlaa_[pass.parameter];
        if(d.width){
            d.input=input; // NGX takes resources; only the HDR restore needs views
            bindSignedHdrRestore(d.hdr,input,pass.output);
        }
        else antiAliasPasses_[pass.parameter]->createViews(context_.device(),stager_,input,pass.output);
    }
    else if(pass.type==engine::EffectType::Beauty)
        beautyPasses_[pass.parameter]->createViews(context_.device(),stager_,input,pass.output,beautyOriginalSource_,beautyFaces(),beautyShapes());
    else if(pass.type==engine::EffectType::VideoDenoise){
        videoDenoiseInput_=input;
        stager_.stageSrv(input,nullptr,videoDenoisePass_.heap.Get(),0);
        makeUav(context_.device(),pass.output,DXGI_FORMAT_R16G16B16A16_FLOAT,cpuHandleOf(videoDenoisePass_,1));
    }
}

// Binds one slot's passes in plan order: each reads the previous output.
ID3D12Resource* EnhanceGraph::chainSlotViews(const std::vector<SlotPass>& passes,ID3D12Resource* input,const char* where){
    for(const auto& pass:passes){
        bindSlotPassInput(pass,input);
        input=pass.output;
        framedoubler::log::info("node-dispatch",std::format("{} {} step={} parameter={} resource={} input={}x{} output={}x{}",
            where,engine::effectTypeName(pass.type),pass.step,pass.parameter,pass.resource,pass.width,pass.height,pass.width,pass.height));
    }
    return input;
}

bool EnhanceGraph::dispatchSlotPasses(ID3D12GraphicsCommandList* list,const std::vector<SlotPass>& passes,unsigned slot,const char* where,bool log,bool reset){
    for(const auto& pass:passes){
        if(pass.type==engine::EffectType::Color){
            gpuTimer_.mark(list,diagnostics::colorNodeStage(pass.parameter));
            if(!nodeColorInstances_[pass.parameter]->dispatch(list,tracker_,slot,pass.width,pass.height,desc_.hdrWorking()))return false;
            gpuTimer_.mark(list,diagnostics::colorNodeStage(pass.parameter),true);
        }else if(pass.type==engine::EffectType::AntiAliasing){
            gpuTimer_.mark(list,diagnostics::aaNodeStage(pass.parameter));
            if(dlaa_[pass.parameter].width){if(!dispatchDlaa(list,pass,reset))return false;}
            else if(!antiAliasPasses_[pass.parameter]->dispatch(list,tracker_,desc_.hdrWorking(),reset))return false;
            gpuTimer_.mark(list,diagnostics::aaNodeStage(pass.parameter),true);
        }else if(pass.type==engine::EffectType::Beauty){
            gpuTimer_.mark(list,diagnostics::beautyNodeStage(pass.parameter));
            if(!beautyPasses_[pass.parameter]->dispatch(list,tracker_,desc_.hdrWorking(),beautyOriginalValid_))return false;
            gpuTimer_.mark(list,diagnostics::beautyNodeStage(pass.parameter),true);
        }else if(pass.type==engine::EffectType::VideoDenoise){
            gpuTimer_.mark(list,GpuStage::VideoDenoise);
            tracker_.transition(list,videoDenoiseInput_,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            tracker_.transition(list,pass.output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            const float constants[8]={uintBits(pass.width),uintBits(pass.height),desc_.videoDenoise.luma,
                desc_.videoDenoise.chroma,desc_.hdrWorking()?1.0f:0.0f};
            videoDenoisePass_.bind(list,constants,gpuHandleOf(videoDenoisePass_,0).ptr,gpuHandleOf(videoDenoisePass_,1).ptr);
            list->Dispatch((pass.width+7)/8,(pass.height+7)/8,1);
            tracker_.uavBarrier(list,pass.output);
            gpuTimer_.mark(list,GpuStage::VideoDenoise,true);
        }
        if(log)framedoubler::log::info("node-dispatch",std::format("recorded {} {} step={} parameter={} resource={}",where,engine::effectTypeName(pass.type),pass.step,pass.parameter,pass.resource));
    }
    return true;
}

bool EnhanceGraph::initialize(const EnhanceGraphDesc& desc)
{
    fgInitResult_=0;
    driverRequirementNotice_.clear();
    failedBackend_=engine::FailedBackend::Infrastructure;
    if(const auto error=desc.validateFixedExecutionPlan();!error.empty()){
        framedoubler::log::error("graph",std::format("execution plan rejected before GPU allocation: {}",error));return false;
    }
    if(desc.fixedExecutionPlan){
        const auto& plan=*desc.fixedExecutionPlan;
        framedoubler::log::info("graph",std::format("fixed execution plan accepted: steps={} nr={} output={}x{}; fixed base with node pre-NR/tail Color; mode={}",
            plan.stepCount,plan.resourceCounts[size_t(engine::EffectType::NrEnhance)],plan.output.width,plan.output.height,
            desc.runtimeNodeOrder?"node":"list"));
        for(uint32_t i=0;i<plan.stepCount;++i){
            const auto& step=plan.steps[i];
            if(step.type==engine::EffectType::NrEnhance)
                framedoubler::log::info("graph",std::format("fixed plan NR parameter={} resource={} input={}x{} processing={}x{} output={}x{}",
                    step.parameterIndex,step.resourceIndex,step.input.width,step.input.height,
                    step.processing.width,step.processing.height,step.output.width,step.output.height));
        }
    }
    if(desc.additionalColorCount>desc.additionalColors.size()||!desc.color.validate().empty())return false;
    for(unsigned i=0;i<desc.additionalColorCount;++i)if(!desc.additionalColors[i].validate().empty())return false;
    if(!desc.protection.validate().empty())return false;
    if(desc.hudProtect>engine::HudProtectMode::Manual||!desc.manualHud.validate().empty())return false;
    if(const auto error=desc.exclusion.validate();!error.empty()){
        log::error("exclusion",error);return false;
    }
    if(desc.compatibilityPreflight&&!desc.compatibilityPreflight(desc,context_)){
        failedBackend_=engine::FailedBackend::Fg;
        framedoubler::log::error("graph","FG compatibility preflight failed; see fg-probe log");return false;
    }
    if(desc.fgMotionProbe){
        const auto d=desc.fgMotionProbe->GetDesc();ComPtr<ID3D12Device> device;
        if(!desc.enableFg||desc.noFeatures||desc.noNgx||d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||d.Width!=desc.workWidth||d.Height!=desc.workHeight||d.Format!=DXGI_FORMAT_R16G16_FLOAT||d.DepthOrArraySize!=1||d.MipLevels!=1||d.SampleDesc.Count!=1||(d.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)||FAILED(desc.fgMotionProbe->GetDevice(IID_PPV_ARGS(&device)))||device.Get()!=context_.device())return false;
    }
    if(desc.srMotionProbe){
        const auto d=desc.srMotionProbe->GetDesc();ComPtr<ID3D12Device> device;
        if(!desc.enableSr||desc.noFeatures||desc.noNgx||d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||d.Width!=desc.workWidth||d.Height!=desc.workHeight||d.Format!=DXGI_FORMAT_R16G16_FLOAT||d.DepthOrArraySize!=1||d.MipLevels!=1||d.SampleDesc.Count!=1||(d.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)||FAILED(desc.srMotionProbe->GetDevice(IID_PPV_ARGS(&device)))||device.Get()!=context_.device()){
            framedoubler::log::error("graph","invalid diagnostic SR motion resource/feature/device contract");return false;
        }
        framedoubler::log::info("graph","diagnostic SR motion override active; no product entry point enables this");
    }
    desc_ = desc;
    desc_.videoSrQuality=engine::currentVideoSrQuality(desc.videoSrQuality);
    desc_.dualSrQuality=engine::currentVideoSrQuality(desc.dualSrQuality);
    lastSourceColor_={};tracker_={};prevValid_=false;fgHistorySkipped_=false;cadence_.reset();scene_.reset();sceneLastSourceId_=0;previousLuma_.clear();
    if(!engine::validVideoSrQuality(desc.videoSrQuality)){framedoubler::log::error("graph",std::format("invalid video SR quality value={}",desc.videoSrQuality));return false;}
    srcW_ = desc.sourceWidth;
    srcH_ = desc.sourceHeight;
    workW_ = desc.workWidth;
    workH_ = desc.workHeight;
    nrW_=desc.nrWidth?desc.nrWidth:workW_; nrH_=desc.nrHeight?desc.nrHeight:workH_;
    // Layer count comes from the description: one entry (the default) keeps the
    // single-layer product path unchanged, more entries stack further NR passes.
    nrLayerCount_=desc.nrLayersModel.empty()?1u:uint32_t(desc.nrLayersModel.size());
    if(nrLayerCount_>engine::kMaxNrInstances)nrLayerCount_=engine::kMaxNrInstances;
    if(!desc_.nrLayersExtent.empty()&&desc_.nrLayersExtent.size()!=nrLayerCount_){
        framedoubler::log::error("resolution","NR layer extent count mismatch");return false;
    }
    if(desc_.nrLayersExtent.empty())desc_.nrLayersExtent.assign(nrLayerCount_,Extent{nrW_,nrH_});
    for(size_t i=0;i<desc_.nrLayersExtent.size();++i){
        const auto extent=desc_.nrLayersExtent[i],full=desc_.nrFullExtent(i);
        if(!extent.valid()||extent.width>full.width||extent.height>full.height){
            framedoubler::log::error("resolution","invalid NR layer extent");return false;
        }
    }
    if((desc.flowWidth==0)!=(desc.flowHeight==0)){framedoubler::log::error("resolution","partial flow extent is invalid");return false;}
    nvofW_ = desc.flowWidth?desc.flowWidth:srcW_;
    nvofH_ = desc.flowHeight?desc.flowHeight:srcH_;
    if(!Extent{srcW_,srcH_}.valid()||!Extent{workW_,workH_}.valid()){
        framedoubler::log::error("resolution","source/output exceeds D3D12 texture dimensions or is empty");return false;
    }
    // NR before SR still reads the source. Double SR or a supersample shrink can
    // produce a smaller work texture, so its output is not the bound for that NR input.
    const auto nrFull=desc_.nrFullExtent(0);
    if(!Extent{nrW_,nrH_}.valid()||nrW_>nrFull.width||nrH_>nrFull.height){
        framedoubler::log::error("resolution",std::format("invalid NR extent {}x{} for stage input {}x{}",nrW_,nrH_,nrFull.width,nrFull.height));return false;
    }
    if(!Extent{nvofW_,nvofH_}.valid()||nvofW_>srcW_||nvofH_>srcH_){framedoubler::log::error("resolution","invalid source-space flow extent");return false;}
    if((desc.srInputWidth==0)!=(desc.srInputHeight==0)||(desc.srOutputWidth==0)!=(desc.srOutputHeight==0)){framedoubler::log::error("resolution","partial SR extent is invalid");return false;}
    srInW_=desc.srInputWidth?desc.srInputWidth:srcW_;srInH_=desc.srInputHeight?desc.srInputHeight:srcH_;
    srOutW_=desc.srOutputWidth?desc.srOutputWidth:workW_;srOutH_=desc.srOutputHeight?desc.srOutputHeight:workH_;
    if(desc.dualSr&&(!engine::validVideoSrQuality(desc.videoSrQuality)||!engine::validVideoSrQuality(desc.dualSrQuality)||
       !Extent{desc.firstSrWidth,desc.firstSrHeight}.valid()||!srPrescaleActive())){
        framedoubler::log::error("dual-sr","invalid independent SR stages or missing reduction");return false;
    }
    const bool deblur=engine::deblurVideoSr(desc_.videoSrQuality);
    if(deblur&&(desc_.dualSr||srInW_!=srcW_||srInH_!=srcH_||srOutW_!=srcW_||srOutH_!=srcH_)){
        log::error("resolution","deblur requires native dimensions");
        return false;
    }
    if(!deblur&&(srPrescaleActive()||srResolveActive())){
        // Staged SR: double SR reduces before its second pass; supersampling
        // enlarges with RTX Video SR and then shrinks into the work extent.
        if(!Extent{srInW_,srInH_}.valid()||!Extent{srOutW_,srOutH_}.valid()||srInW_>(desc.dualSr?desc.firstSrWidth:srcW_)||srInH_>(desc.dualSr?desc.firstSrHeight:srcH_)||
           srOutW_<workW_||srOutH_<workH_||srOutW_<=srInW_||srOutH_<=srInH_){framedoubler::log::error("resolution","invalid staged SR extent");return false;}
        // Double SR runs any SR backend; the supersample shrink only RTX Video SR.
        if(!desc.enableSr||(!desc.dualSr&&!engine::rtxVideoSr(desc.videoSrQuality))){framedoubler::log::error("resolution","supersampled SR runs on RTX Video SR only");return false;}
    }
    diagnostics::DiagnosticEvent initDiagnostic;initDiagnostic.stage="initialize";initDiagnostic.identity={epoch_+1,desc.settingsRevision,0};initDiagnostic.resolution.source={srcW_,srcH_};initDiagnostic.resolution.base=initDiagnostic.resolution.fg=initDiagnostic.resolution.output={workW_,workH_};initDiagnostic.resolution.nr={nrW_,nrH_};initDiagnostic.resolution.flow={nvofW_,nvofH_};initDiagnostic.flowApplied=std::to_string(unsigned(desc.flowQuality));initDiagnostic.runtimeHash="unverified-user-replaceable";Logger::diagnosticContext(initDiagnostic);
    framedoubler::log::info("resolution",std::format("source={}x{} base={}x{} nr={}x{} flow={}x{} fg={}x{} output={}x{}",srcW_,srcH_,workW_,workH_,nrW_,nrH_,nvofW_,nvofH_,workW_,workH_,workW_,workH_));
    framedoubler::log::info("pipeline-order",desc.splitNrAcrossSr()?"NR(source) -> SR -> NR(work) -> FG (node preview)":desc.nrBeforeSr?"NR -> residual(source) -> SR -> FG (experimental preview)":"SR -> NR -> residual -> FG");
    if(!desc.videoHdr.valid()||(desc.hdrOutput&&!desc.hdrInput&&!desc.convertVideoHdr())){framedoubler::log::error("hdr","HDR output requires native HDR input or explicit Video HDR conversion");return false;}
    const bool videoRestore=deblur||(!desc.stillImage&&engine::ngxVideoSr(desc_.videoSrQuality));
    srEnabled_ = desc.enableSr && (srcW_ != workW_ || srcH_ != workH_ || videoRestore || srPrescaleActive() || srResolveActive());
    nrEnabled_ = desc.enableNr && !desc.noFeatures && !desc.noNgx;
    fgEnabled_ = desc.enableFg && !desc.noFeatures && !desc.stillImage &&
        (!desc.noNgx || desc.frameGenerationBackend==engine::FrameGenerationBackend::Vfg||desc.frameGenerationBackend==engine::FrameGenerationBackend::Anr);
    if(context_.adapter().isNvidia&&!desc_.noFeatures&&!desc_.noNgx)
        nativeVideoSrDirectory_=ngx::nativeVideoSrDirectory(desc_.runtimeAbsPath);
    const bool nativeVideoSr=!nativeVideoSrDirectory_.empty();
    if(srEnabled_&&deblur&&!nativeVideoSr){failedBackend_=engine::FailedBackend::Sr;return false;}
    effectiveVideoSrQuality_=desc_.videoSrQuality;
    hdrVideoSrPq_=nativeVideoSr&&srEnabled_&&desc_.hdrWorking()&&ngxVideoSrPass(desc_,true);
    nvofStandalone_ = desc.enableNvofStandalone && !desc.noFeatures;
    wchar_t refine[4]{};
    const bool refineDisabled=GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FLOW_REFINE",refine,4)&&refine[0]==L'0';
    const bool nvidiaFlow=desc_.opticalFlowBackend==engine::OpticalFlowBackend::Nvidia;
    // FG motion refinement (FlowRefine/FlowFill with the occlusion check) for every FG that
    // takes optical-flow motion: DLSS and ANR.
    flowRefine_=fgEnabled_&&desc_.fgUsesFlow()&&desc_.fgMotionRefine&&nvidiaFlow&&!refineDisabled;
    wchar_t consistency[4]{};
    const bool occlusionCheck=flowRefine_&&!(GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FLOW_CONSISTENCY",consistency,4)&&consistency[0]==L'0');
    flowConsistency_=occlusionCheck;
    uint64_t budget=0,usage=0;
    // Every NR layer allocates its own full set of textures, and a stabilised
    // layer adds two history/guide pairs on top. The stack is bounded (16 nodes),
    // so a deep chain can genuinely exhaust a small adapter; the estimate has to
    // count the layers or the check would pass and allocation would fail later.
    uint64_t nrTextureBytes=0;
    for(const auto extent:desc_.nrLayersExtent)
        nrTextureBytes+=uint64_t(extent.width)*extent.height*(extent.width==nrW_&&extent.height==nrH_?32u:36u);
    uint64_t fullLayerBytes=0,temporalBytes=0;
    for(size_t i=0;i<desc_.nrLayersExtent.size();++i){
        const auto full=desc_.nrFullExtent(i);const uint64_t pixels=uint64_t(full.width)*full.height;
        fullLayerBytes+=pixels*8;
        if(i<desc_.nrLayersTemporal.size()?desc_.nrLayersTemporal[i]:desc_.nrTemporal)temporalBytes+=pixels*40;
    }
    uint64_t tailColorBytes=0;
    for(uint32_t i=0;i<engine::kMaxColorInstances;++i)if(desc_.nodeColor(i))tailColorBytes+=uint64_t(workW_)*workH_*8;
    uint64_t interProtectionBytes=0;
    if(const auto target=desc_.interNrProtectionTarget();target<engine::kMaxNrInstances){
        const auto extent=desc_.nrFullExtent(target);interProtectionBytes=uint64_t(extent.width)*extent.height*8;
    }
    const bool vfg=fgEnabled_&&desc_.frameGenerationBackend==engine::FrameGenerationBackend::Vfg;
    const uint64_t vfgSharedBytes=vfg?uint64_t((workW_*4u+255u)&~255u)*workH_*(2u+2u*(desc_.fgMultiplier-1u)):0;
    const unsigned generatedTextures=fgEnabled_?(vfg?2u*(desc_.fgMultiplier-1u):10u):0;
    // Constant depth / zero motion for the DLSS SR passes of a double SR: the
    // largest input or motion extent (a first pass takes motion at its result, a
    // second pass at the work extent).
    const bool temporalDual=srEnabled_&&desc_.dualSr&&(temporalSrQuality(desc_.videoSrQuality)||temporalSrQuality(desc_.dualSrQuality));
    srAuxW_=srAuxH_=0;
    if(temporalDual){
        srAuxW_=srcW_;srAuxH_=srcH_;
        const auto grow=[this](uint32_t w,uint32_t h){srAuxW_=std::max(srAuxW_,w);srAuxH_=std::max(srAuxH_,h);};
        if(desc_.firstSrRuns(0))grow(desc_.firstSrWidth,desc_.firstSrHeight);
        if(desc_.dualSr&&temporalSrQuality(desc_.dualSrQuality))grow(srInW_,srInH_);
        if(desc_.dualSr&&desc_.dualSrQuality==0)grow(workW_,workH_);
    }
    const bool firstVideoSr=desc_.dualSr&&engine::rtxVideoSr(desc_.videoSrQuality);
    const auto firstSrMotion=firstSrMotionExtent();
    const uint64_t firstSrMotionBytes=uint64_t(firstSrMotion.width)*firstSrMotion.height*4u;
    const uint64_t firstSrPixels=uint64_t(desc_.firstSrWidth)*desc_.firstSrHeight;
    const uint64_t firstResultBytes=(desc_.firstSrEnlarges()||firstVideoSr)?firstSrPixels*8u:0;
    const uint64_t dualBytes=desc_.dualSr?firstResultBytes+(firstVideoSr?(firstSrPixels+uint64_t(srcW_)*srcH_)*4u:0)+
        (temporalDual?uint64_t(srAuxW_)*srAuxH_*8u:0):0;
    // Supersampling keeps the larger RGBA8 SR result beside the work textures.
    const uint64_t supersampleBytes=!desc_.dualSr&&srResolveActive()?uint64_t(srOutW_)*srOutH_*4u:0;
    const bool stagedSr=desc_.dualSr||supersampleBytes>0;
    // Each Video Effects SR pass keeps a shared CUDA input and output buffer.
    const bool vfxFinal=srEnabled_&&!nativeVideoSr&&engine::vfxVideoSr(finalVideoSrQuality(desc_));
    const bool vfxFirst=srEnabled_&&!nativeVideoSr&&vfxFirstSrPass(desc_);
    const uint64_t vfxSrBytes=(vfxFinal?uint64_t(srInW_)*srInH_*4u+uint64_t(srOutW_)*srOutH_*4u:0)+
        (vfxFirst?uint64_t(srcW_)*srcH_*4u+uint64_t(desc_.firstSrWidth)*desc_.firstSrHeight*4u:0);
    // A bypass still needs its output, but owns neither guidance nor a model.
    unsigned dlaaInstances=0, dlaaCopies=0;
    const bool canRunDlaa=context_.adapter().isNvidia&&!desc_.stillImage&&!desc_.noFeatures&&!desc_.noNgx;
    for(const auto& aa:desc_.antiAlias){
        if(!aa.enabled||!aa.usesDlaa())continue;
        if(canRunDlaa)++dlaaInstances;else ++dlaaCopies;
    }
    const uint64_t dlaaPixels=uint64_t(std::max(workW_,srcW_))*std::max(workH_,srcH_);
    // Output, depth, zero/optional adapted motion, and raw HDR output.
    const uint64_t dlaaBytes=dlaaPixels*(dlaaCopies*8u+dlaaInstances*(desc_.hdrWorking()?28u:20u));
    const uint64_t temporalHdrBytes=desc_.hdrWorking()&&srEnabled_?
        (temporalSrQuality(desc_.finalSrQuality())?uint64_t(workW_)*workH_*8u:0)+
        (desc_.firstSrRuns(0)?uint64_t(desc_.firstSrWidth)*desc_.firstSrHeight*8u:0):0;
    // NR inference reuse keeps one inferred chain output and input plus motion
    // at the flow extent (createNrReusePass); only a preview graph asks for it.
    const bool reuseRequested=desc_.nrReusePreview&&desc_.enableNr&&desc_.nrReuse!=engine::NrReuseMode::Off;
    const uint64_t reuseBytes=reuseRequested?uint64_t(desc_.finalNrAfterSr()?workW_:srcW_)*(desc_.finalNrAfterSr()?workH_:srcH_)*16u+
        uint64_t(nvofW_)*nvofH_*20u:0;
    const unsigned outputBytes=desc_.hdrOutput&&!hdr10Output()?8u:4u;
    const auto protectRegions=engine::hudProtectRegions(desc_.hudProtect,desc_.exclusion);
    const auto hudBounds=HudProtect::regionBounds(workW_,workH_,protectRegions);
    const bool hasHud=fgEnabled_&&hudBounds.right>hudBounds.left;
    uint64_t manualBytes=0;
    if(fgEnabled_&&desc_.manualHud.enabled)
        for(const auto& box:HudProtect::manualBounds(workW_,workH_,engine::manualHudRegions(desc_.manualHud)))
            manualBytes+=uint64_t(box.right-box.left)*(box.bottom-box.top)*outputBytes;
    const uint64_t hudBytes=manualBytes+(hasHud?
        uint64_t(workW_)*workH_*(2*outputBytes+(desc_.fgUsesFlow()?4u:0u))+
        uint64_t(hudBounds.right-hudBounds.left)*(hudBounds.bottom-hudBounds.top)*
            (18u+outputBytes):0);
    const auto spatialBytes = [&](uint32_t quality, Extent input, Extent output) -> uint64_t {
        if (!srEnabled_) return 0;
        if (quality == engine::kVideoSrNis) {
            const auto prepared = NisScaler::inputExtent(input, output);
            return !desc_.hdrWorking() || prepared != input ? uint64_t(prepared.width) * prepared.height * 8 : 0;
        }
        return 0;
    };
    const uint64_t spatialSrBytes =
        spatialBytes(desc_.finalSrQuality(), {srInW_, srInH_}, {srOutW_, srOutH_}) +
        (desc_.dualSr && desc_.firstSrEnlarges() ?
            spatialBytes(desc_.videoSrQuality, {srcW_, srcH_}, {desc_.firstSrWidth, desc_.firstSrHeight}) : 0);
    const auto crosshairZone=overlay::zoneFor(workW_,workH_);
    const uint64_t crosshairBytes=desc_.crosshairHold&&crosshairZone.w?
        uint64_t(workW_)*workH_*2*outputBytes+uint64_t(crosshairZone.w)*crosshairZone.h*(34u+outputBytes):0;
    const uint64_t antiFlickerBytes=fgEnabled_&&desc_.fgAntiFlicker?FgAntiFlicker::estimatedVramBytes(workW_,workH_,outputFormat()):0;
    const uint64_t estimate=hudBytes+crosshairBytes+antiFlickerBytes+spatialSrBytes+reuseBytes+temporalHdrBytes+dlaaBytes+vfxSrBytes+firstSrMotionBytes+dualBytes+supersampleBytes+uint64_t(workW_)*workH_*(76u+4u*generatedTextures)+vfgSharedBytes
        +nrTextureBytes+fullLayerBytes
        +uint64_t(srcW_)*srcH_*(32u+(desc_.protectionBeforeSr()?8u:0u))+temporalBytes+tailColorBytes+interProtectionBytes
        +(flowRefine_?uint64_t(nvofW_)*nvofH_*(flowConsistency_?13u:12u)+uint64_t(workW_)*workH_*4u:0)
        // Two real outputs + generated scratch.
        +(desc_.exclusion.enabled?uint64_t(workW_)*workH_*outputBytes*3u:0);
    if(context_.videoMemoryInfo(budget,usage)){
        framedoubler::log::info("memory",std::format("graph lower-bound={}MiB budget={}MiB usage={}MiB; SDK allocations additional",estimate>>20,budget>>20,usage>>20));
        // Keep measured WDDM headroom for SDK-owned allocations. There is no
        // resolution cap or silent resize: reject the transaction when its
        // conservative reservation cannot fit, preserving the previous graph.
        // The new reservation belongs to the staged graphs (double SR and the
        // supersample shrink). Keep the existing single-pass admission policy,
        // including ordinary 8K.
        // 256 MiB per loaded SR model: the NGX feature (shared by its passes),
        // each Video Effects instance, and each DLSS SR feature of a double SR. An estimate, not a measured SDK peak.
        const unsigned temporalModels=srEnabled_?unsigned(temporalSrQuality(finalVideoSrQuality(desc_)))+
            unsigned(desc_.firstSrRuns(0)):0u;
        const uint64_t srModels=std::max(1u,unsigned(vfxFinal)+unsigned(vfxFirst)+unsigned(srEnabled_&&ngxVideoSrPass(desc_,nativeVideoSr))+temporalModels);
        const uint64_t stagedReserve=stagedSr?((nrEnabled_?(1024ull<<20):0)+
            (vfg?uint64_t(workW_)*workH_*128u:0)+srModels*(256ull<<20)):0;
        const uint64_t sdkReserve=stagedReserve+dlaaInstances*(256ull<<20);
        const uint64_t required=estimate+sdkReserve;
        const uint64_t available=budget>usage?budget-usage:0;
        framedoubler::log::info("memory",std::format("admission textures={}MiB sdkReserve={}MiB available={}MiB headroom={}%",estimate>>20,sdkReserve>>20,available>>20,stagedSr?20:0));
        if(usage>=budget||required>(stagedSr?available*4/5:available)){framedoubler::log::error("memory","insufficient adapter budget for requested graph and SDK reservation; dimensions unchanged");return false;}
    }
    Status st = Status::Ok;

    lumaPitch_ = (static_cast<size_t>(srcW_)*(desc_.wideYuvInput()?2:1) + 255) & ~size_t(255);
    chromaPitch_ = lumaPitch_;
    lumaSize_ = lumaPitch_ * srcH_;
    chromaSize_ = chromaPitch_ * desc_.chromaHeight(srcH_);
    dPitch_ = (static_cast<size_t>(workW_) * 4 + 255) & ~size_t(255);
    const size_t dSize = dPitch_ * workH_;
    nv12Buf_.resize(lumaSize_ + chromaSize_);

    startEarlyNgxCore();
    if(!gpuTimer_.initialize(context_.device(),ring_->queue()))framedoubler::log::warn("gpu-timestamp","GPU timing unavailable");
    if (!initHudProtect()) return false;
    if (!createResources()) return false;
    if (!initZeroAndDepthTextures()) return false;
    if (!initNvof()) { failedBackend_=engine::FailedBackend::OpticalFlow; return false; }
    if (!initSpatialSr()) return false;
    if (!initVfg()) return false;
    if (!initHudLock()) return false;
    initCrosshairHold();
    if(nrEnabled_&&GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NR_INIT_FAILURE",nullptr,0)){
        failedBackend_=engine::FailedBackend::Nr;
        framedoubler::log::error("backend-recovery-test","test-only NR initialization rejection before SDK call; not a hardware failure");return false;
    }
    if (!initNgxFeatures()) return false;
    initFgAntiFlicker();
    failedBackend_=engine::FailedBackend::Infrastructure;
    if(desc_.hdrWorking()){
        const bool finalTemporal=srBackend_&&srBackend_->created();
        const bool firstTemporal=firstDlssSrBackend_&&firstDlssSrBackend_->created();
        if(finalTemporal&&!createSignedHdrRestore(srHdrRestore_,workW_,workH_))return false;
        if(firstTemporal&&!createSignedHdrRestore(firstSrHdrRestore_,desc_.firstSrWidth,desc_.firstSrHeight))return false;
    }
    if (!createComputePasses()) return false;

    initialized_ = true;
    failedBackend_=engine::FailedBackend::None;
    if(coreCache_)coreCache_->publish(coreHost_);
    framedoubler::log::info("graph", std::format("initialized src={}x{} work={}x{} sr={} nr={} fg={} nvof={}",
        srcW_, srcH_, workW_, workH_, srEnabled_ ? 1 : 0, nrEnabled_ ? 1 : 0,
        fgEnabled_ ? 1 : 0, (nvof_ && nvof_->initialized()) ? 1 : 0));
    framedoubler::log::info("motion-policy",std::format("sr={} nr={} fg={} standalone={} hdrOutput={}",
        desc_.srUsesFlow()?"flow":"zero",desc_.nrUsesFlow()?"flow":"zero",desc_.fgUsesFlow()?"flow":"zero",
        desc_.enableNvofStandalone,hdr10Output()?"HDR10":desc_.hdrOutput?"scRGB":"SDR"));
    return true;
}

bool EnhanceGraph::createResources()
{
    fgDisableInit_=makeUploadBuffer(context_.device(),4);
    if(!fgDisableInit_)return false;
    void* initial=nullptr;if(FAILED(fgDisableInit_->Map(0,nullptr,&initial)))return false;
    *static_cast<uint32_t*>(initial)=1;fgDisableInit_->Unmap(0,nullptr);
    for(unsigned i=0;i<kGeneratedPoolSlots;++i){
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=4;bd.Height=1;bd.DepthOrArraySize=1;bd.MipLevels=1;bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;bd.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
        HRESULT hr=context_.device()->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&fgDisable_[i]));
        if(FAILED(hr)){framedoubler::log::error("fg-status",std::format("allocate UAV hr=0x{:X}",unsigned(hr)));return false;}
        hp.Type=D3D12_HEAP_TYPE_READBACK;bd.Flags=D3D12_RESOURCE_FLAG_NONE;
        hr=context_.device()->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&fgDisableReadback_[i]));
        if(FAILED(hr)){framedoubler::log::error("fg-status",std::format("allocate readback hr=0x{:X}",unsigned(hr)));return false;}
    }
    // NV12 CPU upload keeps UPLOAD-heap BUFFERS (upload-heap textures are
    // size-limited) with persistent mapping, but the GPU ingestion is now a
    // PLACED_FOOTPRINT CopyTextureRegion instead of the retired RAW-buffer
    // SRV dispatch - the RAW SRV was the one descriptor kind that tripped the
    // injected layer (device removal / blocked NVOF; r33b evidence 2026-09-06).
    upLuma_[0] = makeUploadBuffer(context_.device(), lumaSize_);
    upLuma_[1] = makeUploadBuffer(context_.device(), lumaSize_);
    upChroma_[0] = makeUploadBuffer(context_.device(), chromaSize_);
    upChroma_[1] = makeUploadBuffer(context_.device(), chromaSize_);
    upDepth_ = makeUploadBuffer(context_.device(), dPitch_ * workH_);
    upZeroDepth_ = makeUploadBuffer(context_.device(), dPitch_ * workH_);
    upZeroMotion_ = makeUploadBuffer(context_.device(), dPitch_ * workH_);
    lumaTex_ = makeTexture(context_.device(), srcW_, srcH_, desc_.wideYuvInput()?DXGI_FORMAT_R16_UNORM:DXGI_FORMAT_R8_UNORM, true);
    chromaTex_ = makeTexture(context_.device(), (srcW_+1) / 2, desc_.chromaHeight(srcH_), desc_.wideYuvInput()?DXGI_FORMAT_R16G16_UNORM:DXGI_FORMAT_R8G8_UNORM, true);
    if(desc_.rgbInput||desc_.yuy2Input||desc_.packedInput){
        if((desc_.yuy2Input||desc_.packedInput==4||desc_.packedInput==5||desc_.packedInput==8)&&srcW_%2)return false;
        if(desc_.rgbInput&&(desc_.yuy2Input||desc_.packedInput))return false;
        const unsigned packedWidth=desc_.packedInput?packedIngressTexels(desc_.packedInput,srcW_):desc_.yuy2Input?srcW_/2:srcW_;
        rgbPitch_=(size_t(packedWidth)*4+255)&~size_t(255);
        rgbTex_=makeTexture(context_.device(),packedWidth,srcH_,DXGI_FORMAT_R8G8B8A8_UNORM,false);
        if(!rgbTex_)return false;
        for(unsigned i=0;i<2;++i){upRgb_[i]=makeUploadBuffer(context_.device(),rgbPitch_*srcH_);
            if(!upRgb_[i]||FAILED(upRgb_[i]->Map(0,nullptr,reinterpret_cast<void**>(&mappedRgb_[i]))))return false;
        }
    }
    srcRgba_ = makeTexture(context_.device(), srcW_, srcH_, DXGI_FORMAT_R16G16B16A16_FLOAT, true);
    if(desc_.convertVideoHdr()){
        videoHdrInput_=makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R8G8B8A8_UNORM,true);
        videoHdrOutput_=makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
        if(!videoHdrInput_||!videoHdrOutput_)return false;
    }
    if(srEnabled_&&engine::rtxVideoSr(finalVideoSrQuality(desc_))){videoSrInput_=makeTexture(context_.device(),srInW_,srInH_,videoSrFormat(),true);videoSrOutput_=makeTexture(context_.device(),srOutW_,srOutH_,videoSrFormat(),true);if(!videoSrInput_||!videoSrOutput_)return false;}
    // Three-step SR: the linear SR input after Lanczos-2 AA.
    if(srEnabled_&&srPrescaleActive()&&!(srPrescaled_=makeTexture(context_.device(),srInW_,srInH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true)))return false;
    if(srEnabled_&&desc_.dualSr){
        const bool firstVideoSr=engine::rtxVideoSr(desc_.videoSrQuality);
        // A bypassed first pass can feed its input directly into the reduction.
        if(desc_.firstSrEnlarges()||firstVideoSr){
            firstSrLinear_=makeTexture(context_.device(),desc_.firstSrWidth,desc_.firstSrHeight,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
            if(!firstSrLinear_)return false;
        }
        if(firstVideoSr){
            firstSrInput_=makeTexture(context_.device(),srcW_,srcH_,videoSrFormat(),true);
            firstSrOutput_=makeTexture(context_.device(),desc_.firstSrWidth,desc_.firstSrHeight,videoSrFormat(),true);
            if(!firstSrInput_||!firstSrOutput_)return false;
        }
    }
    if(const auto extent=firstSrMotionExtent();extent.valid()){
        firstSrFlow_=makeTexture(context_.device(),extent.width,extent.height,DXGI_FORMAT_R16G16_FLOAT,true);
        if(!firstSrFlow_)return false;
    }
    // Double SR DLSS SR passes: the same constant far depth the frame-generation
    // path uses (srAuxW_ x srAuxH_, sized in initialize()).
    if(srAuxW_&&srAuxH_){
        srDepth_=makeTexture(context_.device(),srAuxW_,srAuxH_,DXGI_FORMAT_R32_FLOAT,false);
        srZeroMotion_=makeTexture(context_.device(),srAuxW_,srAuxH_,DXGI_FORMAT_R16G16_FLOAT,false);
        if(!srDepth_||!srZeroMotion_)return false;
        srDepthPitch_=(size_t(srAuxW_)*sizeof(float)+255)&~size_t(255);
        upSrDepth_=makeUploadBuffer(context_.device(),srDepthPitch_*srAuxH_);
        upSrZeroMotion_=makeUploadBuffer(context_.device(),srDepthPitch_*srAuxH_);
        if(!upSrDepth_||!upSrZeroMotion_)return false;
    }
    const bool directBase=!srEnabled_&&srcW_==workW_&&srcH_==workH_&&!desc_.splitNrAcrossSr()&&!desc_.sourcePostActive();
    workRgba_=directBase?srcRgba_:makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    if(!workRgba_||(desc_.exclusion.enabled&&!ensureComparisonReferences()))return false;
    // The residual composite runs once, after the last NR layer, at the working
    // extent (or the source extent in the NR-first preview order).
    residualRgba_=makeTexture(context_.device(),desc_.finalNrAfterSr()?workW_:srcW_,desc_.finalNrAfterSr()?workH_:srcH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
    if(desc_.protectionBeforeSr()){
        preSrProtectionRgba_=makeTexture(context_.device(),srcW_,srcH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
        if(!preSrProtectionRgba_)return false;
    }
    if(const auto target=desc_.interNrProtectionTarget();target<engine::kMaxNrInstances){
        const auto extent=desc_.nrFullExtent(target);
        interNrProtectionRgba_=makeTexture(context_.device(),extent.width,extent.height,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
        if(!interNrProtectionRgba_)return false;
    }
    nrFlow_=makeTexture(context_.device(),nrW_,nrH_,DXGI_FORMAT_R16G16_FLOAT,true);
    baseFlow_=makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R16G16_FLOAT,true);
    if(!residualRgba_||!nrFlow_||!baseFlow_)return false;
    // FG with optical-flow motion (DLSS, ANR): refined NVOF vectors
    // (FlowRefine/FlowFill) - the refinement reads their grid vectors.
    if(flowRefine_){
        fgFlowRefined_=makeTexture(context_.device(),nvofW_,nvofH_,DXGI_FORMAT_R16G16B16A16_FLOAT,true);
        fgFlowFilled_=makeTexture(context_.device(),nvofW_,nvofH_,DXGI_FORMAT_R16G16_FLOAT,true);
        fgBaseFlow_=makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R16G16_FLOAT,true);
        if(!fgFlowRefined_||!fgFlowFilled_||!fgBaseFlow_)return false;
    }
    if(fgEnabled_&&desc_.frameGenerationBackend!=engine::FrameGenerationBackend::Vfg)
        framedoubler::log::info("graph",std::format("graph FG motion: {}",!desc_.fgUsesFlow()?"zero":flowConsistency_?"refined NVOF (FlowRefine+FlowFill, forward-backward)":
        !flowRefine_?"validated flow":"refined NVOF (FlowRefine+FlowFill)"));
    // Colour grade tables (v4): only allocated when the stage is enabled.
    colorActive_=desc_.color.enabled&&!desc_.nodeColor(0);
    if(colorActive_){
        if(!createColorResources())return false;
        refreshColorTables();
        // Load the optional .cube the settings reference; a LUT that cannot be
        // resolved disables the lookup instead of sampling a placeholder.
        if(desc_.color.hasLut()){
            // Plan v5.2: the declared input space must match the content domain.
            // A display-referred (sRGB) LUT on HDR content, or a PQ LUT on SDR
            // content, is refused here instead of being applied silently with
            // values that mean something else than the LUT author assumed.
            const bool hdrContent=desc_.hdrInput;
            const int space=desc_.color.lutInputSpace;
            const bool mismatch=hdrContent?(space==engine::ColorSettings::kLutInputSrgb):(space==engine::ColorSettings::kLutInputPq);
            if(mismatch){
                colorLutNotice_=hdrContent?L"LUT 已禁用：HDR 内容不能使用 sRGB 显示参考输入空间（改选 Cineon Log 或 PQ）"
                                        :L"LUT 已禁用：SDR 内容不能使用 PQ 输入空间（改选 Cineon Log 或 sRGB 显示参考）";
                desc_.color.lutStrength=0.0f;
                refreshColorTables();
                framedoubler::log::warn("color-grade",std::format("lut input space rejected space={} hdrContent={} name bytes={} (grade continues without the lookup)",space,hdrContent?1:0,desc_.color.lutNameString().size()));
            }else{
                colorLutNotice_.clear();
                engine::ColorLutData lut;
                const engine::ColorLutStore store(runtime::userDataDirectory());
                if(store.resolve(desc_.color.lutNameString(),lut)&&lut.valid()&&setColorLut(lut.rgb.data(),unsigned(lut.size))){
                    // The name must be converted once: building the log argument
                    // from lutNameString().begin() and .end() created two
                    // different temporaries, so the range constructor computed a
                    // bogus distance and read past both buffers (crash in the LUT
                    // load path, reproduced by the GPU contract test).
                    framedoubler::log::info("color-grade",std::format("lut loaded name={} size={}",utf8Of(desc_.color.lutNameString()),lut.size));
                }else{
                    desc_.color.lutStrength=0.0f;
                    refreshColorTables();
                    framedoubler::log::warn("color-grade","referenced lut unavailable; colour grade continues without it");
                }
            }
        }
        framedoubler::log::info("color-grade",std::format("stage enabled tables={}/{}/{} lutInputSpace={} lut={}",
            ColorGradeTables::kCurveEntries,ColorGradeTables::kHueEntries,ColorGradeTables::kLumEntries,
            desc_.color.lutInputSpace,desc_.color.hasLut()?1:0));
    }
    if(!createAdditionalColorResources())return false;
    if(!createNodeColorResources())return false;
    if(!createBeautyShared())return false;
    videoFrame_[0] = makeTexture(context_.device(), workW_, workH_, outputFormat(), true);
    videoFrame_[1] = makeTexture(context_.device(), workW_, workH_, outputFormat(), true);
    if(desc_.exclusion.enabled){
        for(auto& texture:exclusionVideo_){
            texture=makeTexture(context_.device(),workW_,workH_,outputFormat(),true);
            if(!texture)return false;
        }
        exclusionScratch_=makeTexture(context_.device(),workW_,workH_,outputFormat(),true);
        if(!exclusionScratch_)return false;
    }
    confTex_ = makeTexture(context_.device(), nvofW_, nvofH_, DXGI_FORMAT_R8_UNORM, true);
    flowTex_ = makeTexture(context_.device(), nvofW_, nvofH_, DXGI_FORMAT_R16G16_FLOAT, true);
    depthTex_ = makeTexture(context_.device(), workW_, workH_, DXGI_FORMAT_R32_FLOAT, false);
    // Valid placeholder descriptors keep disabled FG inexpensive. Enabling it
    // is a graph rebuild, so no in-flight descriptor is resized in place.
    for(size_t i=0;i<kGeneratedPoolSlots;++i){
        // DLSS compatibility binds ten full-sized resources even at 2X.
        // VFG owns only the selected multiplier's outputs.
        const unsigned usedCount=desc_.frameGenerationBackend==engine::FrameGenerationBackend::Vfg?2u*(desc_.fgMultiplier-1u):10u;
        const bool used=fgEnabled_&&i<usedCount;
        genFrame_[i]=makeTexture(context_.device(),used?workW_:1,used?workH_:1,outputFormat(),true);
        if(!genFrame_[i])return false;
    }
    nrZeroMotion_ = makeTexture(context_.device(), workW_, workH_, DXGI_FORMAT_R16G16_FLOAT, false);
    nrZeroDepth_ = makeTexture(context_.device(), workW_, workH_, DXGI_FORMAT_R32_FLOAT, false);
    // Test-only grid override for flow-quality experiments (1/2/4 per the caps list).
    nvofGrid_=4;if(wchar_t grid[4]{};GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NVOF_GRID",grid,4)){const unsigned g=unsigned(_wtoi(grid));if(g==1||g==2||g==4)nvofGrid_=g;}
    rawW_ = (nvofW_ + nvofGrid_ - 1) / nvofGrid_;
    rawH_ = (nvofH_ + nvofGrid_ - 1) / nvofGrid_;
    nvofRawTex_ = makeTexture(context_.device(), rawW_, rawH_, DXGI_FORMAT_R16G16_SINT, false);
    nvofCostTex_ = makeTexture(context_.device(), rawW_, rawH_, DXGI_FORMAT_R8_UINT, false);
    if(flowConsistency_){
        nvofReverseTex_=makeTexture(context_.device(),rawW_,rawH_,DXGI_FORMAT_R16G16_SINT,false);
        nvofReverseCostTex_=makeTexture(context_.device(),rawW_,rawH_,DXGI_FORMAT_R8_UINT,false);
        if(!nvofReverseTex_||!nvofReverseCostTex_)return false;
    }
    nvofInA_ = makeTexture(context_.device(), nvofW_, nvofH_, DXGI_FORMAT_B8G8R8A8_UNORM, true);
    nvofInB_ = makeTexture(context_.device(), nvofW_, nvofH_, DXGI_FORMAT_B8G8R8A8_UNORM, true);

    if (!upLuma_[0] || !upLuma_[1] || !upChroma_[0] || !upChroma_[1] ||
        !upDepth_ || !upZeroDepth_ || !upZeroMotion_ ||
        !lumaTex_ || !chromaTex_ || !srcRgba_ || !workRgba_ ||
        !videoFrame_[0] || !videoFrame_[1] ||
        !flowTex_ || !depthTex_ || !genFrame_[0] || !genFrame_[1] ||
        !nrZeroMotion_ || !nrZeroDepth_ || !nvofRawTex_ || !nvofCostTex_ ||
        !nvofInA_ || !nvofInB_ || !confTex_) {
        framedoubler::log::error("graph", "resource allocation failed");
        return false;
    }

    // Each NR layer must have allocated its own texture set; a partial
    // allocation means a layer would run with another layer's history.
    for (auto& layer : nrInstances_) {
        if (!layer->created()) { framedoubler::log::error("graph", "NR layer allocation failed"); return false; }
    }

    // Persistent mapping of the NV12 upload ring (before any views).
    bool uploadsMapped = true;
    for (int i = 0; i < 2; ++i) {
        if (FAILED(upLuma_[i]->Map(0, nullptr, reinterpret_cast<void**>(&mappedLuma_[i]))) ||
            FAILED(upChroma_[i]->Map(0, nullptr, reinterpret_cast<void**>(&mappedChroma_[i])))) {
            uploadsMapped = false;
        }
    }
    if (!uploadsMapped) {
        framedoubler::log::error("graph", "NV12 upload persistent map failed");
        return false;
    }
    framedoubler::log::info("graph", "NV12 upload ring persistently mapped (2 buffer sets)");
    return true;
}

bool EnhanceGraph::ensureComparisonReferences()
{
    if(sourceReferences_[0])return true;
    if(comparisonReferenceAllocationFailed_)return false;

    const bool anyColor=desc_.color.enabled||std::any_of(desc_.additionalColors.begin(),
        desc_.additionalColors.begin()+desc_.additionalColorCount,[](const auto& color){return color.enabled;});
    const bool shareBase=workRgba_.Get()==srcRgba_.Get()&&!anyColor;
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>,2> source,base;
    for(size_t i=0;i<source.size();++i){
        source[i]=makeTexture(context_.device(),srcW_,srcH_,DXGI_FORMAT_R16G16B16A16_FLOAT,false);
        base[i]=shareBase?source[i]:makeTexture(context_.device(),workW_,workH_,DXGI_FORMAT_R16G16B16A16_FLOAT,false);
        if(!source[i]||!base[i]){
            comparisonReferenceAllocationFailed_=true;
            framedoubler::log::warn("comparison","could not allocate frame references");
            return false;
        }
    }
    std::move(source.begin(),source.end(),sourceReferences_);
    std::move(base.begin(),base.end(),baseReferences_);
    framedoubler::log::info("comparison",std::format("allocated frame references source={}x{} base={}x{} shared={}",
        srcW_,srcH_,workW_,workH_,shareBase));
    return true;
}

bool EnhanceGraph::initZeroAndDepthTextures()
{
    // Depth constants uploaded once (copies are safe before views exist).
    uint8_t* d = nullptr; uint8_t* zd = nullptr; uint8_t* zm = nullptr;
    uint8_t* fd = nullptr;
    upDepth_->Map(0, nullptr, reinterpret_cast<void**>(&d));
    upZeroDepth_->Map(0, nullptr, reinterpret_cast<void**>(&zd));
    upZeroMotion_->Map(0, nullptr, reinterpret_cast<void**>(&zm));
    if(upSrDepth_!=nullptr)upSrDepth_->Map(0,nullptr,reinterpret_cast<void**>(&fd));
    for (uint32_t y = 0; y < workH_; ++y) {
        float* dRow = reinterpret_cast<float*>(d + y * dPitch_);
        float* zdRow = reinterpret_cast<float*>(zd + y * dPitch_);
        uint16_t* zmRow = reinterpret_cast<uint16_t*>(zm + y * dPitch_);
        for (uint32_t x = 0; x < workW_; ++x) {
            dRow[x] = 0.9f;  // explicit constant far depth (video content)
            zdRow[x] = 0.5f; // NR zero-depth explicit fallback
            zmRow[x * 2] = 0; zmRow[x * 2 + 1] = 0;
        }
    }
    upDepth_->Unmap(0, nullptr);
    upZeroDepth_->Unmap(0, nullptr);
    upZeroMotion_->Unmap(0, nullptr);
    if(upSrDepth_!=nullptr){
        for(uint32_t y=0;y<srAuxH_;++y){
            float* row=reinterpret_cast<float*>(fd+size_t(y)*srDepthPitch_);
            for(uint32_t x=0;x<srAuxW_;++x)row[x]=0.9f;
        }
        upSrDepth_->Unmap(0,nullptr);
    }

    Status st = Status::Ok;
    ID3D12GraphicsCommandList* list = ring_->acquire(0, st);
    if (list == nullptr) return false;
    auto uploadTex = [&](ID3D12Resource* tex, const ComPtr<ID3D12Resource>& up, DXGI_FORMAT fmt,uint32_t width=0,uint32_t height=0,size_t pitch=0) {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition.pResource = tex;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        list->ResourceBarrier(1, &b);
        D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
        dst.pResource = tex;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource = up.Get();
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Footprint.Format = fmt;
        src.PlacedFootprint.Footprint.Width = width?width:workW_;
        src.PlacedFootprint.Footprint.Height = height?height:workH_;
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = static_cast<UINT>(pitch?pitch:dPitch_);
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        D3D12_RESOURCE_BARRIER back{};
        back.Transition.pResource = tex;
        back.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        back.Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;
        back.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        list->ResourceBarrier(1, &back);
    };
    uploadTex(depthTex_.Get(), upDepth_, DXGI_FORMAT_R32_FLOAT);
    uploadTex(nrZeroDepth_.Get(), upZeroDepth_, DXGI_FORMAT_R32_FLOAT);
    uploadTex(nrZeroMotion_.Get(), upZeroMotion_, DXGI_FORMAT_R16G16_FLOAT);
    // These are separate native-size resources, not aliases of NR guidance.
    // Keep uploads alive through the existing one-time initialization fence.
    std::vector<ComPtr<ID3D12Resource>> dlaaUploads;
    for(const auto& instance:dlaa_){
        if(!instance.width||instance.copy)continue;
        const size_t pitch=(size_t(instance.width)*4+255)&~size_t(255);
        for(bool depth:{false,true}){
            auto upload=makeUploadBuffer(context_.device(),pitch*instance.height);
            void* bytes=nullptr;
            if(!upload||FAILED(upload->Map(0,nullptr,&bytes))||!bytes)return false;
            std::memset(bytes,0,pitch*instance.height);
            if(depth)for(uint32_t y=0;y<instance.height;++y){
                auto* row=reinterpret_cast<float*>(static_cast<uint8_t*>(bytes)+y*pitch);
                std::fill_n(row,instance.width,0.9f);
            }
            upload->Unmap(0,nullptr);
            uploadTex(depth?instance.depth.Get():instance.zeroMotion.Get(),upload,
                depth?DXGI_FORMAT_R32_FLOAT:DXGI_FORMAT_R16G16_FLOAT,instance.width,instance.height,pitch);
            dlaaUploads.push_back(std::move(upload));
        }
        framedoubler::log::info("anti-alias",std::format("DLAA guidance initialized extent={}x{} depth=0.9 motion=0",instance.width,instance.height));
    }
    if(srZeroMotion_){void* data=nullptr;D3D12_RANGE read{0,0};if(FAILED(upSrZeroMotion_->Map(0,&read,&data))||!data)return false;std::memset(data,0,srDepthPitch_*srAuxH_);upSrZeroMotion_->Unmap(0,nullptr);uploadTex(srZeroMotion_.Get(),upSrZeroMotion_,DXGI_FORMAT_R16G16_FLOAT,srAuxW_,srAuxH_,srDepthPitch_);}
    if(srDepth_!=nullptr&&upSrDepth_!=nullptr){
        D3D12_RESOURCE_BARRIER b{};
        b.Transition.pResource=srDepth_.Get();
        b.Transition.StateBefore=D3D12_RESOURCE_STATE_COMMON;
        b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        list->ResourceBarrier(1,&b);
        D3D12_TEXTURE_COPY_LOCATION dst{},src{};
        dst.pResource=srDepth_.Get();
        dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource=upSrDepth_.Get();
        src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Footprint.Format=DXGI_FORMAT_R32_FLOAT;
        src.PlacedFootprint.Footprint.Width=srAuxW_;
        src.PlacedFootprint.Footprint.Height=srAuxH_;
        src.PlacedFootprint.Footprint.Depth=1;
        src.PlacedFootprint.Footprint.RowPitch=static_cast<UINT>(srDepthPitch_);
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        b.Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.StateAfter=D3D12_RESOURCE_STATE_COMMON;
        list->ResourceBarrier(1,&b);
    }
    // Keep recording/fence ownership in the ring. Closing this list directly
    // left slot 0 marked recording, so graph rebuild/shutdown closed it again.
    // This is the existing one-time initialization wait, never a per-pass wait.
    if(!ring_->submitAndSignal(0)||!ring_->waitIdle())return false;
    framedoubler::log::info("graph", "depth/zero guidance textures initialized");
    return true;
}

bool EnhanceGraph::initNvof()
{
    if(desc_.stillImage){mvecSource_="single-image (no temporal motion)";return true;}
    // Keep the zero-motion and VFG paths free of an unused optical-flow session.
    const bool inGraphFgFlow=fgEnabled_&&desc_.fgUsesFlow()&&
        (desc_.frameGenerationBackend==engine::FrameGenerationBackend::Dlss||desc_.frameGenerationBackend==engine::FrameGenerationBackend::Anr);
    // DLAA takes its motion from the same flow.
    if (desc_.noFeatures || !(nvofStandalone_ || inGraphFgFlow || (srEnabled_&&desc_.srUsesFlow()&&temporalSrPass(desc_)) || dlaaRequested())) {
        mvecSource_="zero motion (no external flow consumer)";
        framedoubler::log::info("graph", "optical-flow session skipped: no external motion consumer");
        return true;
    }
    if(desc_.opticalFlowBackend==engine::OpticalFlowBackend::GpuDis){
        gpuDis_=std::make_unique<guidance::GpuDisOpticalFlow>();
        if(!gpuDis_->initialize(context_.device(),nvofW_,nvofH_))return false;
        mvecSource_="gpu-dis FAST + bidirectional/photometric confidence";
        return true;
    }
    nvof_ = std::make_unique<ngx::NvOfSession>();
    if (nvofOutFence_ == nullptr) {
        if (FAILED(context_.device()->CreateFence(0, D3D12_FENCE_FLAG_NONE,
                IID_PPV_ARGS(&nvofOutFence_)))) {
            framedoubler::log::error("graph", "NVOF out fence creation failed");
            return false;
        }
    }
    if (nvofOutEvent_ == nullptr) {
        nvofOutEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    }
    ngx::NvOfSession::Desc nd{};
    nd.width = nvofW_; nd.height = nvofH_;
    nd.inFence = context_.fence();
    nd.outFence = nvofOutFence_.Get();
    nd.gridSize = nvofGrid_;nd.quality=uint32_t(desc_.flowQuality);
    // s6 contract: B8G8R8A8 inputs, raw R16G16_SINT + R8_UINT cost at grid
    // extent, passed explicitly; allocation failure = fail closed.
    if(flowConsistency_){nd.reverseFlow=nvofReverseTex_.Get();nd.reverseCost=nvofReverseCostTex_.Get();}
    Status st = Status::Ok;
    if (!nvof_->initialize(context_.device(), nvofInA_.Get(), nvofInB_.Get(),
            nvofRawTex_.Get(), nvofCostTex_.Get(), nd, st)) {
        framedoubler::log::error("graph", "NVOF init failed");
        return false;
    }
    selectedGrid_ = nvof_->caps().selectedGrid;
    return true;
}

Extent EnhanceGraph::firstSrMotionExtent() const
{
    if(!srEnabled_)return {};
    if(desc_.firstSrRuns(0))return {desc_.firstSrWidth,desc_.firstSrHeight};
    return {};
}

void EnhanceGraph::applyAdaMfgUnlock(HMODULE module)
{
    const auto& adapter = context_.adapter();
    // Hard architecture gate: 50 series keeps its native multi-frame path and is
    // never patched, and no other architecture is in scope either.
    // FRAMEDOUBLER_TEST_FORCE_ADA_UNLOCK runs the same patch on a non-Ada host so the
    // edit itself can be checked without 40-series hardware; never a product path.
    wchar_t forced[2]{};
    const bool forceOnAnyAdapter=GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FORCE_ADA_UNLOCK",forced,2)>0;
    if (!forceOnAnyAdapter&&!ngx::AdaMfgUnlock::adapterIsAda(adapter.vendorId, adapter.deviceId)) {
        return;
    }
    wchar_t disabled[2]{};
    if (GetEnvironmentVariableW(L"FRAMEDOUBLER_DISABLE_ADA_MFG_UNLOCK", disabled, 2) > 0) {
        framedoubler::log::warn("ada-mfg", "multi-frame unlock disabled by FRAMEDOUBLER_DISABLE_ADA_MFG_UNLOCK");
        return;
    }
    const auto modulePath = std::filesystem::path(desc_.runtimeAbsPath) / L"nvngx_dlssg.dll";
    if (module == nullptr) {
        framedoubler::log::warn("ada-mfg", std::format("DLSS-G runtime could not be opened for the unlock (path={} win32={})",
                                                runtime::pathText(modulePath), GetLastError()));
        return;
    }
    const auto scan = ngx::AdaMfgUnlock::scan(module);
    if (!scan.moduleValid || scan.archGateSites < ngx::AdaMfgUnlock::kMinArchGateSites ||
        scan.archGateSites > ngx::AdaMfgUnlock::kMaxArchGateSites ||
        scan.mfgGateSites != ngx::AdaMfgUnlock::kExpectedMfgGateSites || !scan.mfgGateValid ||
        scan.descriptorSlots == 0 ||
        scan.ptxBytes != ngx::AdaMfgUnlock::kExpectedPtxBytes ||
        scan.midpointCount != ngx::AdaMfgUnlock::kExpectedMidpoints || !scan.joinLabelUnique) {
        framedoubler::log::warn("ada-mfg", std::format("unlock refused: runtime build does not match the audited structure ({})",
                                                scan.detail));
        return;
    }
    const auto state = ngx::AdaMfgUnlock::apply(module, true);
    framedoubler::log::info("ada-mfg", std::format("adapter deviceId=0x{:04X} unlock applied={} gates={} mfgGate={} descriptors={} kernel={} ({})",
                                            adapter.deviceId, state.applied ? 1 : 0, state.archGateSites,
                                            state.mfgGatePatched ? 1 : 0, state.descriptorSlots,
                                            state.kernelPatched ? 1 : 0,
                                            std::string(state.detail.begin(), state.detail.end())));
}

// Must run before the NGX core initializes the DLSS-G provider: the provider
// resolves NvAPI_GPU_GetArchInfo once during its own initialization and caches
// the resulting architecture decision, so installing the spoof afterwards has
// no effect (measured 2026-09-17 on the local 5070: the cached entry was
// already populated and the capability verdict stayed unchanged).
void EnhanceGraph::prepareAmpereFgSpoof(HMODULE module)
{
    if (!fgEnabled_ || desc_.frameGenerationBackend != engine::FrameGenerationBackend::Dlss) {
        return;
    }
    wchar_t disabled[2]{};
    if (GetEnvironmentVariableW(L"FRAMEDOUBLER_DISABLE_AMPERE_MFG_UNLOCK", disabled, 2) > 0) {
        return;
    }
    const auto& adapter = context_.adapter();
    wchar_t forced[2]{};
    const bool forceOnAnyAdapter = GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FORCE_AMPERE_UNLOCK", forced, 2) > 0;
    if (!forceOnAnyAdapter && !ngx::AmpereMfgUnlock::adapterIsAmpere(adapter.vendorId, adapter.deviceId)) {
        return;
    }

    const auto modulePath = std::filesystem::path(desc_.runtimeAbsPath) / L"nvngx_dlssg.dll";
    if (module == nullptr) {
        framedoubler::log::warn("ampere-mfg", std::format("DLSS-G runtime could not be preloaded for the architecture spoof (path={} win32={})",
                                                   runtime::pathText(modulePath), GetLastError()));
        return;
    }
    // Preserve real architecture for DL4RT's hardware-specific network choice.
    // Upstream changes capability policy independently of the NVAPI query.
    // Architecture substitution remains available only for diagnostic tests.
    uint32_t spoofArchitecture = 0;
    {
        wchar_t overrideText[16]{};
        if (GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NVAPI_SPOOF_ARCH", overrideText, 16) > 0) {
            spoofArchitecture = static_cast<uint32_t>(std::wcstoul(overrideText, nullptr, 0));
        }
    }
    if (spoofArchitecture == 0) {
        framedoubler::log::info("ampere-mfg", "preserving real NVAPI architecture; applying scoped compatibility policy only");
        return;
    }
    ampereSpoofed_ = ngx::NvapiArchSpoof::install(module, spoofArchitecture);
    if (!ampereSpoofed_) {
        const auto state = ngx::NvapiArchSpoof::snapshot();
        framedoubler::log::warn("ampere-mfg", std::format("NVAPI architecture spoof unavailable ({}); the arch-gate retarget will be used instead",
                                                   std::string(state.detail.begin(), state.detail.end())));
    }
}

void EnhanceGraph::applyAmpereMfgUnlock(HMODULE module)
{
    const auto& adapter = context_.adapter();
    // Hard architecture gate: only RTX 30 (Ampere GA10x) takes this path. Ada
    // keeps its own unlock and Blackwell keeps its native multi-frame path.
    // FRAMEDOUBLER_TEST_FORCE_AMPERE_UNLOCK exists so the patch itself can be checked
    // on a non-Ampere host; it is not enabled in a product session.
    wchar_t forced[2]{};
    const bool forceOnAnyAdapter=GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FORCE_AMPERE_UNLOCK",forced,2)>0;
    if (!forceOnAnyAdapter&&!ngx::AmpereMfgUnlock::adapterIsAmpere(adapter.vendorId, adapter.deviceId)) {
        return;
    }
    wchar_t disabled[2]{};
    if (GetEnvironmentVariableW(L"FRAMEDOUBLER_DISABLE_AMPERE_MFG_UNLOCK", disabled, 2) > 0) {
        framedoubler::log::warn("ampere-mfg", "RTX 30 sm_86 unlock disabled by FRAMEDOUBLER_DISABLE_AMPERE_MFG_UNLOCK");
        return;
    }
    const auto modulePath = std::filesystem::path(desc_.runtimeAbsPath) / L"nvngx_dlssg.dll";
    if (module == nullptr) {
        framedoubler::log::warn("ampere-mfg", std::format("DLSS-G runtime could not be opened for the RTX 30 unlock (path={} win32={})",
                                                   runtime::pathText(modulePath), GetLastError()));
        return;
    }
    const auto scan = ngx::AmpereMfgUnlock::scan(module);
    if (!scan.moduleValid || !scan.identityMatched ||
        scan.slotRuns != ngx::AmpereMfgUnlock::kExpectedSlotRuns ||
        scan.slotPointers != ngx::AmpereMfgUnlock::kExpectedSlotRuns *
                                 ngx::AmpereMfgUnlock::kExpectedSlotsPerRun ||
        scan.programFatbins != ngx::AmpereMfgUnlock::kExpectedProgramFatbins ||
        scan.networkFatbins != ngx::AmpereMfgUnlock::kExpectedRdataNetworkFatbins ||
        scan.auxFatbins != ngx::AmpereMfgUnlock::kExpectedAuxFatbins ||
        scan.leaSites != ngx::AmpereMfgUnlock::kExpectedLeaSites ||
        scan.archGateSites < ngx::AmpereMfgUnlock::kMinArchGateSites ||
        scan.archGateSites > ngx::AmpereMfgUnlock::kMaxArchGateSites ||
        !scan.temporalSlotUnique) {
        framedoubler::log::warn("ampere-mfg", std::format("unlock refused: runtime build does not match the audited structure ({})",
                                                   scan.detail));
        return;
    }
    // The spoof was installed before the provider was initialized (see
    // prepareAmpereFgSpoof). When it is active the provider's own 0x1b0 compare
    // must stay byte-identical so the reported architecture matches it; only
    // the kernel rewrite runs here. Without the spoof the old retarget is kept.
    const auto spoofState = ngx::NvapiArchSpoof::snapshot();
    const bool spoofed = ampereSpoofed_ && spoofState.installed;
    const auto state = ngx::AmpereMfgUnlock::apply(module, !spoofed, adapter.luid);
    framedoubler::log::info("ampere-mfg", std::format("adapter deviceId=0x{:04X} unlock applied={} spoofed={} reportedArch=0x{:X} runs={} slots={} inventoryFatbins={} inventoryLea={} gates={} ({})",
                                               adapter.deviceId, state.applied ? 1 : 0,
                                               spoofed ? 1 : 0, spoofState.reportedArchitecture, state.slotRuns,
                                               state.slotPointers,
                                               state.programFatbins + state.networkFatbins + state.auxFatbins,
                                               state.leaSites, state.archGateSites,
                                               std::string(state.detail.begin(), state.detail.end())));
}

bool EnhanceGraph::initSpatialSr()
{
    if (!srEnabled_ || desc_.noFeatures) return true;
    const auto create = [&](unsigned index, uint32_t quality, Extent input, Extent output) {
        if (quality == engine::kVideoSrNis) {
            nisSr_[index] = std::make_unique<NisScaler>();
            return nisSr_[index]->initialize(context_.device(), *ring_, input, output, desc_.hdrWorking(),desc_.nisSharpness/100.f);
        }
        return true;
    };
    if ((desc_.dualSr && desc_.firstSrEnlarges() &&
         !create(0, desc_.videoSrQuality, {srcW_, srcH_}, {desc_.firstSrWidth, desc_.firstSrHeight})) ||
        !create(1, desc_.finalSrQuality(), {srInW_, srInH_}, {srOutW_, srOutH_})) {
        failedBackend_ = engine::FailedBackend::Sr;
        return false;
    }
    return true;
}

// HUD protection for graph frame generation; a pass that cannot be created leaves
// frame generation as it was and reports state 2.
bool EnhanceGraph::initHudProtect() {
    hudProtect_.reset();
    manualHud_.reset();
    if(!fgEnabled_)return true;
    const auto init=[&](auto& pass,const auto& regions,bool flow,float feather){
        if(HudProtect::regionBounds(workW_,workH_,regions).right==0)return true;
        pass=std::make_unique<HudProtect>();
        if(pass->initialize(context_.device(),outputFormat(),workW_,workH_,hdr10Output()?2u:desc_.hdrOutput?1u:0u,
                            regions,flow,kGeneratedPoolSlots,feather))return true;
        log::error("hud-protect","could not allocate HUD protection pass");
        return false;
    };
    return init(hudProtect_,engine::hudProtectRegions(desc_.hudProtect,desc_.exclusion),desc_.fgUsesFlow(),-1)&&
           init(manualHud_,engine::manualHudRegions(desc_.manualHud),false,desc_.manualHud.featherPixels);
}

ID3D12Resource* EnhanceGraph::fgInput(unsigned slot) const {
    if(crosshair_)return crosshair_->input(slot%2);
    return hudProtect_?hudProtect_->input(slot%2):unmaskedVideo(slot);
}

ID3D12Resource* EnhanceGraph::hudBackgroundMotion(unsigned slot) const {
    return hudProtect_?hudProtect_->motion(slot%2):nullptr;
}

ID3D12Resource* EnhanceGraph::hudProtectionCounters(unsigned slot) const {
    return hudProtect_?hudProtect_->counters(slot%2):nullptr;
}

void EnhanceGraph::composeHudProtect(ID3D12GraphicsCommandList* list,unsigned slot,unsigned parity,
                                     unsigned subframe,unsigned multiplier) {
    if(!hudProtect_&&!manualHud_)return;
    const auto stage=GpuStage(unsigned(GpuStage::HudCompose1)+subframe-1);
    gpuTimer_.mark(list,stage);
    auto* generated=genFrame_[slot].Get();
    if(hudProtect_)hudProtect_->compose(list,tracker_,slot,generated,parity,subframe*2<=multiplier?1-parity:parity);
    if(manualHud_)manualHud_->compose(list,tracker_,slot,generated,0,1-parity);
    gpuTimer_.mark(list,stage,true);
}

void EnhanceGraph::initCrosshairHold() {
    crosshair_.reset();
    if(!desc_.crosshairHold||!fgEnabled_)return;
    static_assert(kGeneratedPoolSlots<=FdOverlayPass::kMaxGenerated);
    auto pass=std::make_unique<FdOverlayPass>();
    if(!pass->initialize(context_.device(),workW_,workH_,outputFormat(),hdr10Output()?2u:desc_.hdrOutput?1u:0u)){
        framedoubler::log::warn("crosshair-hold",std::format("unavailable at {}x{}; frame generation continues",workW_,workH_));
        return;
    }
    crosshair_=std::move(pass);
}

void EnhanceGraph::composeCrosshair(ID3D12GraphicsCommandList* list,unsigned slot,unsigned parity,float fraction) {
    if(crosshair_&&!crosshair_->compose(list,tracker_,slot,parity,fraction))
        framedoubler::log::warn("crosshair-hold",std::format("compose skipped slot={} parity={}",slot,parity));
}

void EnhanceGraph::initFgAntiFlicker() {
    fgAntiFlicker_.reset();
    if(!desc_.fgAntiFlicker||!fgEnabled_||!fgCreated())return;
    if(desc_.hdrOutput&&!hdr10Output()){framedoubler::log::warn("fg-antiflicker","scRGB output unsupported; frame generation runs without it");return;}
    auto pass=std::make_unique<FgAntiFlicker>();
    if(!pass->initialize(context_.device(),outputFormat(),workW_,workH_,hdr10Output(),kGeneratedPoolSlots)){
        framedoubler::log::warn("fg-antiflicker",std::format("unavailable at {}x{}; frame generation runs without it",workW_,workH_));
        return;
    }
    fgAntiFlicker_=std::move(pass);
}

void EnhanceGraph::composeFgAntiFlicker(ID3D12GraphicsCommandList* list,unsigned slot,unsigned parity,unsigned subframe,unsigned multiplier,
                                        ID3D12Resource* predication,UINT64 predicationOffset,ID3D12Resource* disableFlag) {
    if(!fgAntiFlicker_)return;
    if(subframe==1)gpuTimer_.mark(list,GpuStage::FgAntiFlicker);
    fgAntiFlicker_->compose(list,tracker_,slot,genFrame_[slot].Get(),parity,float(subframe)/float(multiplier),
                            predication,predicationOffset,disableFlag);
    if(subframe==1)gpuTimer_.mark(list,GpuStage::FgAntiFlicker,true);
}

bool EnhanceGraph::initHudLock() {
    hudLock_.reset();
    // FrameDoubler: PushFPS's pass, one for Live HUD Lock and the still rule (FdHudStill.h).
    if((!desc_.hudLock&&!desc_.hudStill)||!fgEnabled_)return true;
    auto pass=std::make_unique<FdHudLock>();
    if(!pass->initialize(context_.device(),workW_,workH_,outputFormat(),
                         hdr10Output()?2u:desc_.hdrOutput?1u:0u,desc_.hudLock,desc_.hudStill)){
        framedoubler::log::error("hud-lock",std::format("Live HUD Lock unavailable at {}x{}; frame generation runs without it",workW_,workH_));
        return true;
    }
    hudLock_=std::move(pass);
    return true;
}
void EnhanceGraph::composeHudLock(ID3D12GraphicsCommandList* list,unsigned generatedSlot,unsigned heldParity,bool useNewerHud){
    (void)useNewerHud;  // FrameDoubler's dynamic HUD protection only
    if(hudLock_&&!hudLock_->compose(list,tracker_,generatedSlot,heldParity))
        framedoubler::log::warn("hud-lock",std::format("compose skipped slot={} held={}",generatedSlot,heldParity));
}

std::vector<diagnostics::GpuFrameTiming> EnhanceGraph::takeGpuTimings(){
    gpuTimer_.collect(contextFence());
    auto samples=gpuTimer_.takeCompleted();
    if(engine::deblurVideoSr(effectiveVideoSrQuality_)&&effectiveVideoSrQuality_>12&&
       srcW_>=3840&&srcH_>=2160&&desc_.liveSourceFps>0&&std::isfinite(desc_.liveSourceFps)){
        const double limitMs=850.0/desc_.liveSourceFps;
        for(const auto& sample:samples){
            const auto& sr=sample.gpu[size_t(GpuStage::Sr)];
            if(sample.identity.settingsRevision!=desc_.settingsRevision||!sr.milliseconds)continue;
            slowDeblurFrames_=*sr.milliseconds>limitMs?slowDeblurFrames_+1:0;
            if(slowDeblurFrames_>=4){
                effectiveVideoSrQuality_=effectiveVideoSrQuality_>13?13:12;
                slowDeblurFrames_=0;
                log::info("video-sr",std::format("deblur requested={} effective={} gpuMs={:.2f} budgetMs={:.2f}",desc_.videoSrQuality,effectiveVideoSrQuality_,*sr.milliseconds,limitMs));
                break;
            }
        }
    }
    return samples;
}

bool EnhanceGraph::initVfg()
{
    if(!fgEnabled_||desc_.frameGenerationBackend!=engine::FrameGenerationBackend::Vfg)return true;
    failedBackend_=engine::FailedBackend::Fg;
    vfgBackend_=std::make_unique<VfgBackend>();
    if(!vfgBackend_->initialize(context_,desc_.runtimeAbsPath,workW_,workH_,outputFormat(),desc_.fgMultiplier,desc_.vfgQuality,
         desc_.vfgAsyncSubmission,desc_.vfgFastFallback,desc_.vfgFlowResolution,desc_.vfgDirectMl?ring_->queue():nullptr))return false;
    fgCapsAvailable_=true;fgMultiFrameMax_=int(FrameBatch::Capacity)-1;
    return true;
}

// The local NGX identity (same loader contract as the probes).
static bool readNgxIdentity(const std::wstring& runtime, std::string& projectId, std::string& engineVersion)
{
    std::ifstream ids(runtime + L"\\..\\config\\ngx-local.json", std::ios::binary);
    const std::string idText((std::istreambuf_iterator<char>(ids)), std::istreambuf_iterator<char>());
    const auto scan = [&idText](const char* key) {
        const std::string needle = std::string("\"") + key + "\"";
        size_t p = idText.find(needle);
        if (p == std::string::npos) return std::string();
        p = idText.find('"', idText.find(':', p + needle.size()));
        if (p == std::string::npos) return std::string();
        return idText.substr(p + 1, idText.find('"', p + 1) - p - 1);
    };
    projectId = scan("ngxProjectId");
    engineVersion = scan("engineVersion");
    return !projectId.empty();
}

void EnhanceGraph::startEarlyNgxCore()
{
    discardEarlyNgxCore();
    // Only a device's first core, and never DLSS-G or ANR: those prepare the core differently.
    const bool nativeVideoSr = !nativeVideoSrDirectory_.empty();
    const bool needed = nrEnabled_ || desc_.convertVideoHdr() ||
        (srEnabled_ && (desc_.finalSrQuality() == 0 || desc_.firstSrRuns(0) || ngxVideoSrPass(desc_, nativeVideoSr)));
    const bool ngxFg = fgEnabled_ && desc_.frameGenerationBackend != engine::FrameGenerationBackend::Vfg;
    if (!needed || ngxFg || !coreCache_ || !coreCache_->empty() || desc_.noNgx || desc_.noFeatures ||
        !context_.adapter().isNvidia || !ngx::FgCompatibilitySession::processHealthy() ||
        GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NGX_EARLY_OFF", nullptr, 0))
        return;
    std::string projectId, engineVersion;
    if (!readNgxIdentity(desc_.runtimeAbsPath, projectId, engineVersion)) return;
    framedoubler::log::info("ngx", "core-host: early initialization started");
    earlyCore_ = std::async(std::launch::async, [this, device = context_.device(), runtime = desc_.runtimeAbsPath,
                                                  projectId = std::move(projectId), engineVersion = std::move(engineVersion),
                                                  videoSr = nativeVideoSrDirectory_]() {
        auto host = std::make_shared<ngx::NgxCoreHost>();
        Status st = Status::Ok;
        (void)host->initialize(device, runtime, projectId.c_str(), engineVersion.c_str(), st, std::wstring(), videoSr);
        earlyCoreStatus_ = st;
        return host;
    });
}

std::shared_ptr<ngx::NgxCoreHost> EnhanceGraph::joinEarlyNgxCore(Status& status)
{
    const auto started = std::chrono::steady_clock::now();
    std::shared_ptr<ngx::NgxCoreHost> host;
    try { host = earlyCore_.get(); } catch (...) {}
    if (!host) { host = std::make_shared<ngx::NgxCoreHost>(); status = Status::DeviceFailure; }
    else if (!host->initialized()) status = earlyCoreStatus_;
    framedoubler::log::info("ngx", std::format("core-host: early initialization joined ok={} waitMs={:.1f}", host->initialized(),
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count()));
    return host;
}

void EnhanceGraph::discardEarlyNgxCore()
{
    if (!earlyCore_.valid()) return;
    try { earlyCore_.get(); } catch (...) {}
    framedoubler::log::info("ngx", "core-host: unused early core closed");
}

bool EnhanceGraph::initNgxFeatures()
{
    const auto& adapter = context_.adapter();
    const bool dlssFg = fgEnabled_ && desc_.frameGenerationBackend == engine::FrameGenerationBackend::Dlss;
    const bool compatibilityRequested = dlssFg && ngx::FgCompatibilitySession::requested(adapter.vendorId, adapter.deviceId);
    const bool anr=fgEnabled_&&desc_.frameGenerationBackend==engine::FrameGenerationBackend::Anr;
    if(anr){
        failedBackend_=engine::FailedBackend::Fg;
        fgBackend_=std::make_unique<ngx::DlssFgBackend>();unsigned maximum=0;
        if(!fgBackend_->openAnr(context_.device(),desc_.runtimeAbsPath,maximum))return false;
        fgCapsAvailable_=true;fgMultiFrameMax_=int(maximum);
        if(desc_.fgMultiplier<2||desc_.fgMultiplier>maximum+1){log::error("anr","requested multiplier exceeds actual provider capability");return false;}
    }
    Status st = Status::Ok;
    failedBackend_=engine::FailedBackend::NgxCore;
    // DLSS-G performance mode: its runtime directory is searched before the
    // default one, so the NGX core (and its cache key) depends on it.
    dlssgLiteState_=ngx::kDlssgLiteNotRequested;dlssgDirectory_.clear();
    if(dlssFg&&desc_.dlssgLite){
        const bool adaNative2x=ngx::AdaMfgUnlock::adapterIsAda(adapter.vendorId,adapter.deviceId)&&desc_.fgMultiplier<=2;
        dlssgLiteState_=ngx::admitDlssgLite(ngx::dlssgLiteRuntimePresent(desc_.runtimeAbsPath),compatibilityRequested,
            adaNative2x,ngx::dlssgLiteRejected().load());
        if(dlssgLiteState_==ngx::kDlssgLiteActive)
            dlssgDirectory_=std::filesystem::absolute(ngx::dlssgLiteDirectory(desc_.runtimeAbsPath)).lexically_normal().wstring();
        framedoubler::log::info("dlssg-lite",std::format("requested=1 state={} ({}) multiplier={} directory={}",dlssgLiteState_,
            ngx::dlssgLiteStateName(dlssgLiteState_),desc_.fgMultiplier,utf8Of(dlssgDirectory_)));
    }
    // 310.9.16 is a different DLL: the compatibility patches never touch it.
    bool compatibilityGraph=compatibilityRequested&&dlssgLiteState_!=ngx::kDlssgLiteActive;
    const bool nativeVideoSr=!nativeVideoSrDirectory_.empty();
    const auto prepareCoreCache=[&]()->bool{
    if(coreCache_){
        ngx::NgxCoreCache::Key key;
        key.device=context_.device();
        key.runtimeDirectory=std::filesystem::absolute(desc_.runtimeAbsPath).lexically_normal().wstring();
        key.videoSrDirectory=nativeVideoSrDirectory_;
        key.nrRuntime=int(engine::currentNrRuntime(desc_.nrRuntime));
        // Only DLSS-G frame generation runs inside the NGX core; other FG backends leave the key alone.
        if(dlssFg){
            key.frameGeneration=true;key.dlssgDirectory=dlssgDirectory_;
            key.fgCompatibility=compatibilityGraph;
            key.fgBackend=int(desc_.frameGenerationBackend);key.fgMultiplier=desc_.fgMultiplier;
        }
        const bool enabled=!GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_DISABLE_NGX_CORE_REUSE",nullptr,0);
        if(!coreCache_->prepare(std::move(key),enabled))return false;
    }
    return true;
    };
    if(!prepareCoreCache())return false;
    if(desc_.convertVideoHdr()&&(desc_.noNgx||desc_.noFeatures)){failedBackend_=engine::FailedBackend::VideoHdr;return false;}
    if ((desc_.noNgx && !anr) || desc_.noFeatures || (!nrEnabled_&&!srEnabled_&&!fgEnabled_&&!desc_.convertVideoHdr()&&!dlaaRequested())) {
        framedoubler::log::info("graph", "NGX core/features skipped by disabled-feature configuration");
        return true;
    }
    const bool needNgxCore = nrEnabled_ ||(fgEnabled_ && !vfgBackend_ && !anr) || desc_.convertVideoHdr() ||
        (srEnabled_ && (desc_.finalSrQuality()==0 || desc_.firstSrRuns(0) || ngxVideoSrPass(desc_,nativeVideoSr))) || dlaaRequested();
    if (!needNgxCore) {
        framedoubler::log::info("graph", "NGX core skipped: no NGX stage requested");
    }
    if(needNgxCore){
    std::string projectId, engineVersion;
    if (!readNgxIdentity(desc_.runtimeAbsPath, projectId, engineVersion)) {
        framedoubler::log::error("graph", "ngx-local.json missing");
        return false;
    }

    coreHost_ = coreCache_ ? coreCache_->borrow() : nullptr;
    if (coreHost_ && earlyCore_.valid()) discardEarlyNgxCore();
    if(!ngx::FgCompatibilitySession::processHealthy()){
        failedBackend_=engine::FailedBackend::NgxCore;
        log::error("graph","compatibility rollback was not verified; restart required before NGX initialization");
        return false;
    }
    const bool freshCore = !coreHost_;
    ngx::FgCompatibilitySession* compatibility = nullptr;
    st = Status::Ok;
    bool earlyCore = false;
    const auto openCore=[&]()->bool{
    if (freshCore) {
        earlyCore = earlyCore_.valid();
        coreHost_ = earlyCore ? joinEarlyNgxCore(st) : std::make_shared<ngx::NgxCoreHost>();
    }
    compatibility = coreHost_->fgCompatibility();
    if (compatibilityGraph) {
        failedBackend_=engine::FailedBackend::Fg;
        if (freshCore) {
            compatibility = &coreHost_->createFgCompatibility();
            if (!compatibility->open(context_.device(), adapter.vendorId, adapter.deviceId, desc_.runtimeAbsPath)) return false;
            if (!compatibility->transfusionProfile()) {
                const auto module = compatibility->provider();
                prepareAmpereFgSpoof(module);
                applyAdaMfgUnlock(module);
                applyAmpereMfgUnlock(module);
            }
            if (!compatibility->prepareDriver(desc_.runtimeAbsPath, projectId.c_str(), engineVersion.c_str())) return false;
        }
        std::array<ID3D12Resource*,2> real={videoFrame_[0].Get(),videoFrame_[1].Get()};
        std::array<ID3D12Resource*,10> generated{};
        for(size_t i=0;i<generated.size();++i)generated[i]=genFrame_[i].Get();
        if (!compatibility || !compatibility->bindResources(real, generated)) return false;
    }

    failedBackend_=engine::FailedBackend::NgxCore;
    if (freshCore) {
        if (compatibility && !compatibility->beginInitialization()) return false;
        const bool initialized = earlyCore ? coreHost_->initialized() : coreHost_->initialize(context_.device(), desc_.runtimeAbsPath,
            projectId.c_str(), engineVersion.c_str(), st, dlssgDirectory_,nativeVideoSrDirectory_);
        const bool restored = !compatibility || compatibility->endInitialization(initialized);
        if (!initialized || !restored) return false;
    }
    return true;
    };
    if(!openCore())return false;

    if(!vfgBackend_&&!anr){fgCapsAvailable_ = false;fgMultiFrameMax_ = 0;}
    if (dlssFg) {
    failedBackend_=engine::FailedBackend::Fg;
    fgBackend_ = std::make_unique<ngx::DlssFgBackend>();
    fgBackend_->setCompatibility(compatibility);
    ngx::DlssFgBackend::Capability fgCaps{};
    bool fgAvailable = fgBackend_->queryCapability(*coreHost_, fgCaps, st);
    // 310.9.16 can load and still refuse this GPU or multiplier. Before any
    // feature exists, reopen this fresh core once on the default runtime.
    // FRAMEDOUBLER_TEST_DLSSG_LITE_REJECT takes this path on a GPU it accepts.
    const bool liteRefused=!fgAvailable||fgCaps.multiFrameCountMax+1<desc_.fgMultiplier||
        GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_DLSSG_LITE_REJECT",nullptr,0)>0;
    if(dlssgLiteState_==ngx::kDlssgLiteActive&&freshCore&&liteRefused){
        framedoubler::log::warn("dlssg-lite",std::format("performance runtime rejected available={} multiFrameMax={}; reopening on the default runtime",
            fgAvailable,fgCaps.multiFrameCountMax));
        fgBackend_.reset();coreHost_->shutdown();coreHost_.reset();
        ngx::dlssgLiteRejected()=true;
        dlssgLiteState_=ngx::kDlssgLiteRejectedUseStock;dlssgDirectory_.clear();
        compatibilityGraph=compatibilityRequested;
        st=Status::Ok;
        if(!prepareCoreCache()||!openCore())return false;
        failedBackend_=engine::FailedBackend::Fg;
        fgBackend_=std::make_unique<ngx::DlssFgBackend>();
        fgBackend_->setCompatibility(compatibility);
        fgCaps={};
        fgAvailable=fgBackend_->queryCapability(*coreHost_,fgCaps,st);
    }
    fgInitResult_=uint64_t(fgCaps.featureInitResult);
    driverRequirementNotice_.clear();
    if(!fgAvailable){
        if(fgCaps.needsUpdatedDriver){
            if(fgCaps.minDriverVersionMajor>0&&fgCaps.minDriverVersionMinor>=0)
                driverRequirementNotice_=std::format(L"当前 DLSS 补帧运行库要求至少 {}.{:02} 驱动（NGX 能力查询）",fgCaps.minDriverVersionMajor,fgCaps.minDriverVersionMinor);
            else driverRequirementNotice_=L"DLSS 补帧需要更新 NVIDIA 驱动";
        }else if(fgCaps.hagsRegistryMode==1){
            driverRequirementNotice_=L"硬件加速 GPU 计划已关闭。请到 Windows 设置 → 系统 → 显示 → 图形开启并重启电脑";
        }else if(uint64_t(fgCaps.featureInitResult)==uint64_t(NVSDK_NGX_Result_FAIL_FeatureNotSupported)){
            driverRequirementNotice_=L"当前显卡和运行库组合不支持 DLSS 补帧";
        }
    }
    if (!fgAvailable) {
        framedoubler::log::error("graph", "FG capability startup failed; see native results and compatibility stage above");
        return false;
    }
        // Publish the capability before validating the request so a rejected
        // multiplier still teaches the caller what this GPU supports.
        fgCapsAvailable_ = fgCaps.available;
        fgMultiFrameMax_ = fgCaps.multiFrameCountMax;
        if (ngx::AdaMfgUnlock::applied() && fgMultiFrameMax_ <= 1) {
            framedoubler::log::warn("ada-mfg", std::format("provider patch installed, but startup maximum remains {}; inspect provider generation and capability query", fgMultiFrameMax_));
        }
        // Test-only capability override: lets the Ada (40-series) ceiling and the
        // capability-driven UI/recovery paths be exercised on a 50-series host
        // without touching the runtime. Never set by the product UI.
        {
            wchar_t overrideText[16]{};
            if(GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FG_MULTIFRAME_MAX",overrideText,16)>0){
                const int forced=_wtoi(overrideText);
                if(forced>=0&&forced<=5){
                    fgMultiFrameMax_=forced;fgCaps.multiFrameCountMax=uint32_t(forced);
                    framedoubler::log::warn("capability",std::format("test-only FG MultiFrameCountMax override={}",forced));
                }
            }
        }
        framedoubler::log::info("graph", std::format("FG capability available={} multiFrameMax={}",
            fgCaps.available, fgCaps.multiFrameCountMax));
        // Test-only research path for the Ada (40-series) MFG unlock: with
        // FRAMEDOUBLER_TEST_FG_FORCE_MULTIPLIER=1 the reported capability no longer
        // rejects the request, so a 40-series host can show whether the runtime
        // generates real frames (or repeats/black) when the gate is bypassed at
        // the caller. Never reachable from the product UI.
        const bool forceAboveCapability=GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_FG_FORCE_MULTIPLIER",nullptr,0)>0;
        const bool aboveCapability=desc_.enableFg&&fgCaps.multiFrameCountMax<desc_.fgMultiplier-1;
        if(aboveCapability&&forceAboveCapability){
            framedoubler::log::warn("capability",std::format("test-only FG multiplier forced above capability request={} maxGeneratedFrames={}",desc_.fgMultiplier,fgCaps.multiFrameCountMax));
        }
        if(desc_.enableFg&&(desc_.fgMultiplier<2||desc_.fgMultiplier>6||(aboveCapability&&!forceAboveCapability))){framedoubler::log::error("graph",std::format("requested MFG multiplier unsupported request={} maxGeneratedFrames={}",desc_.fgMultiplier,fgCaps.multiFrameCountMax));return false;}
    }

    if(nrEnabled_){
    failedBackend_=engine::FailedBackend::Nr;
    if(!engine::validNrRuntime(desc_.nrRuntime))return false;
    const auto selectedNr=engine::currentNrRuntime(desc_.nrRuntime);
    auto nrDirectory=std::filesystem::path(desc_.runtimeAbsPath);
    if(selectedNr==engine::NrRuntime::Ampere)nrDirectory/=L"nr-ampere";
    if(selectedNr==engine::NrRuntime::NvidiaOriginal)nrDirectory/=L"nr-original";
    framedoubler::log::info("nr-runtime",std::format("selected={} requestedId={} path={}",engine::nrRuntimeName(selectedNr),int(desc_.nrRuntime),runtime::pathText(nrDirectory)));
    nrAdapter_ = std::make_unique<ngx::DlssNrRuntimeAdapter>();
    if (!nrAdapter_->load(nrDirectory.wstring(), st) ||
        !nrAdapter_->installCallerCompatibility(st) ||
        (selectedNr==engine::NrRuntime::Ampere && !nrAdapter_->installAmpereCompatibility(context_.device(), st)) ||
        !nrAdapter_->snippetInitExt(context_.device(), nrDirectory.c_str(), nrResult_, nrSeh_) ||
        nrResult_ != static_cast<uint64_t>(NVSDK_NGX_Result_Success)) {
        framedoubler::log::error("graph", std::format("NR snippet init failed 0x{:X}", nrResult_));
        return false;
    }
    nrSnippetInitialized_ = true;
    }
    failedBackend_=engine::FailedBackend::NgxCore;
    ngxParams_ = coreHost_->allocateParameters(st);
    if (ngxParams_ == nullptr) return false;

    srBackend_ = std::make_unique<ngx::DlssSrBackend>();
    if(desc_.convertVideoHdr()){
        auto* list=ring_->acquire(0,st);if(!list)return false;
        failedBackend_=engine::FailedBackend::VideoHdr;
        videoHdrBackend_=std::make_unique<ngx::TrueHdrBackend>();
        if(!videoHdrBackend_->create(*coreHost_,list,desc_.runtimeAbsPath))return false;
        failedBackend_=engine::FailedBackend::Infrastructure;
        if(!ring_->submitAndSignal(0)||!ring_->waitIdle())return false;
    }

    } // needNgxCore

    // NR layers: one instance per requested layer, each owning its textures and
    // history. The snippet session is shared (one adapter, one IAT shim), which
    // is exactly the structure Magpie uses for its multi-pass DLSSNR.
    if (nrEnabled_) {
        const size_t layers = nrLayerCount_;
        nrInstances_.clear();
        nrInstances_.reserve(layers);
        for (size_t index = 0; index < layers; ++index) {
            auto instance = std::make_unique<NrInstance>();
            const auto extent=desc_.nrLayersExtent[index];
            const auto full=desc_.nrFullExtent(index);
            const uint32_t fullW=full.width,fullH=full.height;
            // Only a single layer may alias the graph's stage input, and only
            // when the extents already match: that is what the original graph
            // did, and the path has to stay byte-identical. Extra layers read
            // the previous layer's output, which the downsample produces.
            ID3D12Resource* borrowed = nullptr;
            if (layers == 1) {
                const bool sameExtent = extent.width==fullW&&extent.height==fullH;
                if (sameExtent) borrowed = nrBaseInput();
            }
            auto* motion=extent.width==nrW_&&extent.height==nrH_?nrFlow_.Get():nullptr;
            if (!instance->create(context_.device(), extent.width, extent.height, fullW, fullH,
                                  nrZeroMotion_.Get(), nrZeroDepth_.Get(), borrowed, motion)) {
                framedoubler::log::error("graph", std::format("NR layer {} texture allocation failed", index + 1));
                return false;
            }
            // Parameters are seeded once, here. Layer 0 mirrors the flat product
            // settings; extra layers take their entry from the description, so a
            // stacked chain is configured the same way a single layer is.
            instance->model = index < desc_.nrLayersModel.size() ? desc_.nrLayersModel[index] : desc_.model;
            instance->residualSettings = index < desc_.nrLayersResidual.size() ? desc_.nrLayersResidual[index] : desc_.residual;
            instance->protection = index < desc_.nrLayersProtection.size() ? desc_.nrLayersProtection[index] : desc_.protection;
            instance->temporalEnabled = index < desc_.nrLayersTemporal.size() ? desc_.nrLayersTemporal[index] : desc_.nrTemporal;
            const auto& correction=instance->residualSettings.correction;
            framedoubler::log::info("nr-correction",std::format("build layer={} gain={} mode={} temporal={} hdr={} style={} amount={} manual={}/{}/{}/{}/{}/{}/{}/{}/{}",
                index+1,instance->residualSettings.total,correction.enabled?(correction.automatic?"auto":"manual"):"off",
                instance->temporalEnabled,desc_.hdrWorking(),instance->model.style,correction.autoAmount,
                correction.hue,correction.chroma,correction.highlight,correction.compression,correction.stability,
                correction.neutral,correction.colorKeep,correction.lumaKeep,correction.shadow));
            framedoubler::log::info("resolution",std::format("NR layer={} internal={}x{} composite={}x{} sharedMotion={}",
                index+1,extent.width,extent.height,fullW,fullH,motion!=nullptr));
            nrInstances_.push_back(std::move(instance));
        }
        framedoubler::log::info("graph", std::format("NR layers={} extent={}x{}", layers, nrW_, nrH_));
    }

    // NR feature create (8.5 create parameter contract), one handle per layer.
    for (size_t layerIndex = 0; nrEnabled_ && layerIndex < nrInstances_.size(); ++layerIndex) {
        auto* layer = nrInstances_[layerIndex].get();
        if(!createNrFeature(*layer))return false;
    }
    if(desc_.nrAutoPoolLayer&&!createAutoNrPool())return false;

    // Video Effects SR passes run on their own CUDA streams, without an NGX list.
    if(srEnabled_&&!desc_.noFeatures&&!nativeVideoSr&&vfxVideoSrPasses(desc_)){
        failedBackend_=engine::FailedBackend::Sr;
        if(engine::vfxVideoSr(finalVideoSrQuality(desc_))){
            vfxSrBackend_=std::make_unique<VfxSrBackend>();
            if(!vfxSrBackend_->initialize(context_,desc_.runtimeAbsPath,srInW_,srInH_,srOutW_,srOutH_,finalVideoSrQuality(desc_)))return false;
            framedoubler::log::info("video-sr",std::format("selected quality={} runtime=video-effects input={}x{} output={}x{}{}",finalVideoSrQuality(desc_),srcW_,srcH_,workW_,workH_,
                desc_.dualSr?std::format(" dual reduce={}x{} evaluate={}x{}",srInW_,srInH_,srOutW_,srOutH_):
                srResolveActive()?std::format(" supersample evaluate={}x{} output={}x{}",srOutW_,srOutH_,workW_,workH_):std::string()));
        }
        if(vfxFirstSrPass(desc_)){
            firstVfxSrBackend_=std::make_unique<VfxSrBackend>();
            if(!firstVfxSrBackend_->initialize(context_,desc_.runtimeAbsPath,srcW_,srcH_,desc_.firstSrWidth,desc_.firstSrHeight,desc_.videoSrQuality))return false;
        }
        failedBackend_=engine::FailedBackend::Infrastructure;
    }
    const bool dlssFinal=desc_.finalSrQuality()==0,dlssFirst=desc_.firstSrRuns(0);
    if (srEnabled_ && !desc_.noFeatures && (dlssFinal||dlssFirst||ngxVideoSrPass(desc_,nativeVideoSr))) {
        // DLSS SR: the final pass reads the source, or under double SR the reduced
        // first result; a first DLSS pass enlarges the source into the first result.
        ngx::DlssSrBackend::CreateDesc sd{};
        sd.inputWidth = desc_.dualSr?srInW_:srcW_; sd.inputHeight = desc_.dualSr?srInH_:srcH_;
        sd.outputWidth = workW_; sd.outputHeight = workH_;
        sd.perfQuality = 1; sd.enableOutputSubrects = false; sd.model = desc_.dlssSrModel;
        ID3D12GraphicsCommandList* list = ring_->acquire(0, st);
        if (list == nullptr) { failedBackend_=engine::FailedBackend::Infrastructure; return false; }
        failedBackend_=engine::FailedBackend::Sr;
        if(ngxVideoSrQuality(finalVideoSrQuality(desc_),nativeVideoSr)){videoSrBackend_=std::make_unique<ngx::VideoSrBackend>();if(!videoSrBackend_->create(*coreHost_,list,desc_.dualSr?srInW_:0,desc_.dualSr?srInH_:0,desc_.dualSr?srOutW_:0,desc_.dualSr?srOutH_:0))return false;framedoubler::log::info("video-sr",std::format("selected quality={} runtime={} hdrPq10={} input={}x{} output={}x{}{}",finalVideoSrQuality(desc_),nativeVideoSr?"native D3D12 NGX":"NGX legacy",hdrVideoSrPq_,srcW_,srcH_,workW_,workH_,
        desc_.dualSr?std::format(" dual reduce={}x{} evaluate={}x{}",srInW_,srInH_,srOutW_,srOutH_):
        srResolveActive()?std::format(" supersample evaluate={}x{} output={}x{}",srOutW_,srOutH_,workW_,workH_):std::string()));}
        if(ngxFirstVideoSrPass(desc_,nativeVideoSr)){firstVideoSrBackend_=std::make_unique<ngx::VideoSrBackend>();if(!firstVideoSrBackend_->create(*coreHost_,list,srcW_,srcH_,desc_.firstSrWidth,desc_.firstSrHeight)){
                // A shared create key reuses the final pass's feature; without one there is no fallback.
                if(!videoSrBackend_||!firstVideoSrBackend_->duplicateCreation())return false;
                firstVideoSrBackend_.reset();
                framedoubler::log::info("dual-sr","SDK create key shared; two ordered evaluations with separate textures");
            }
            if(firstVideoSrBackend_&&videoSrBackend_&&firstVideoSrBackend_->identity()==videoSrBackend_->identity()){framedoubler::log::error("dual-sr","runtime aliased the independent feature handles");return false;}
        }
        if(dlssFinal&&(!srBackend_->create(*coreHost_, list, ngxParams_, sd, st) || !srBackend_->created())) {
            framedoubler::log::error("graph", "SR create failed");
            return false;
        }
        if(dlssFirst){
            // Its own feature and history: the two DLSS SR passes differ in size.
            ngx::DlssSrBackend::CreateDesc first=sd;
            first.inputWidth=srcW_;first.inputHeight=srcH_;first.outputWidth=desc_.firstSrWidth;first.outputHeight=desc_.firstSrHeight;
            firstDlssSrBackend_=std::make_unique<ngx::DlssSrBackend>();
            if(!firstDlssSrBackend_->create(*coreHost_,list,ngxParams_,first,st)||!firstDlssSrBackend_->created()){
                framedoubler::log::error("dual-sr","first DLSS SR create failed");
                return false;
            }
        }
        failedBackend_=engine::FailedBackend::Infrastructure;
        if(!ring_->submitAndSignal(0)||!ring_->waitIdle())return false;
    }

    if(srEnabled_&&!desc_.noFeatures&&desc_.dualSr){
        // At the source size a first Video Effects / DLSS SR pass is a copy;
        // the standard family restores there too.
        const char* first=desc_.firstSrEnlarges()||engine::ngxVideoSr(desc_.videoSrQuality)?srRuntimeName(desc_.videoSrQuality,nativeVideoSr):"passthrough";
        framedoubler::log::info("dual-sr",std::format("passes=2 source={}x{} first={}x{} shrink={}x{} second={}x{} output={}x{} firstQuality={} secondQuality={} firstRuntime={} secondRuntime={}",srcW_,srcH_,desc_.firstSrWidth,desc_.firstSrHeight,srInW_,srInH_,srOutW_,srOutH_,workW_,workH_,desc_.videoSrQuality,desc_.dualSrQuality,
            first,srRuntimeName(desc_.dualSrQuality,nativeVideoSr)));
    }

    // DLAA instances: one DLSS feature each at its own size, with the DLSS SR
    // model. One that cannot be created passes the picture through with a
    // notice; playback and every other effect go on.
    for(uint32_t i=0;i<dlaa_.size();++i){
        auto& d=dlaa_[i];
        if(!d.width||d.copy)continue;
        ngx::DlssSrBackend::CreateDesc dd{};
        dd.inputWidth=dd.outputWidth=d.width;dd.inputHeight=dd.outputHeight=d.height;
        dd.perfQuality=1;dd.enableOutputSubrects=false;dd.model=desc_.dlssSrModel;dd.nativeResolution=true;
        ID3D12GraphicsCommandList* list=ring_->acquire(0,st);
        if(list==nullptr){failedBackend_=engine::FailedBackend::Infrastructure;return false;}
        d.backend=std::make_unique<ngx::DlssSrBackend>();
        const bool created=d.backend->create(*coreHost_,list,ngxParams_,dd,st)&&d.backend->created();
        if(!ring_->submitAndSignal(0)||!ring_->waitIdle())return false;
        if(!created){
            d.backend.reset();d.copy=true;st=Status::Ok;
            antiAliasNotice_+=std::format(L"抗锯齿实例 {} DLAA 创建失败，画面原样通过。",i+1);
            framedoubler::log::error("anti-alias",std::format("instance={} DLAA create failed; the instance passes the picture through",i));
            continue;
        }
        framedoubler::log::info("anti-alias",std::format("instance={} DLAA feature {}x{} model={}",i,d.width,d.height,desc_.dlssSrModel));
    }

    // Still images have no temporal pair and must not depend on FG support.
    // FG create + warm-up evaluate BEFORE descriptor views (the runtime
    // allocates internals at the first evaluate and would fail after views
    // exist on this system).
    if (fgEnabled_ && (desc_.frameGenerationBackend==engine::FrameGenerationBackend::Dlss||anr)) {
        ngx::DlssFgBackend::CreateDesc fd{};
        fd.width = workW_; fd.height = workH_;
        fd.renderWidth = workW_; fd.renderHeight = workH_;
        fd.backbufferFormat = outputFormat();
        fd.lite = dlssgLiteState_==ngx::kDlssgLiteActive;
        ID3D12GraphicsCommandList* list = ring_->acquire(0, st);
        if (list == nullptr) { failedBackend_=engine::FailedBackend::Infrastructure; return false; }
        failedBackend_=engine::FailedBackend::Fg;
        if (!fgBackend_->create(list, ngxParams_, fd, st) || !fgBackend_->created()) {
            framedoubler::log::error("graph", std::format("FG create failed 0x{:X}", fgBackend_->createResult()));
            return false;
        }
        failedBackend_=engine::FailedBackend::Infrastructure;
        if(!ring_->submitAndSignal(0)||!ring_->waitIdle())return false;

        ID3D12GraphicsCommandList* wlist = ring_->acquire(0, st);
        if (wlist == nullptr) return false;
        D3D12_RESOURCE_BARRIER b[4]{};
        for (int i = 0; i < 4; ++i) {
            b[i].Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
            b[i].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        }
        b[0].Transition.pResource = videoFrame_[0].Get();
        b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        b[1].Transition.pResource = nrZeroMotion_.Get();
        b[1].Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        b[2].Transition.pResource = depthTex_.Get();
        b[2].Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        b[3].Transition.pResource = genFrame_[0].Get();
        b[3].Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        wlist->ResourceBarrier(4, b);
        ngx::DlssFgBackend::EvalDesc fe{};
        fe.backbuffer = videoFrame_[0].Get();
        fe.depth = depthTex_.Get();
        fe.mvecs = nrZeroMotion_.Get();
        fe.outputInterpolated = genFrame_[0].Get();
        fe.reset = true;fe.hdr=hdr10Output();
        fe.multiFrameCount=desc_.enableFg?desc_.fgMultiplier-1:1;fe.multiFrameIndex=1;
        fe.frameId = 0; // warm-up has its own identity; product IDs start at 1
        fe.mvecScaleX = 1.0f;
        fe.mvecScaleY = 1.0f;
        bool warmOk = true;
        for(uint32_t sub=1;sub<=fe.multiFrameCount;++sub){
            fe.multiFrameIndex=sub;
            if (!fgBackend_->evaluate(wlist,ngxParams_,fe,st)) { warmOk=false; break; }
            D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=fe.outputInterpolated;wlist->ResourceBarrier(1,&u);
        }
        if(!warmOk){failedBackend_=engine::FailedBackend::Fg;return false;}
        for (int i = 0; i < 4; ++i) b[i].Transition.StateBefore = b[i].Transition.StateAfter;
        b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;
        b[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;
        b[2].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;
        b[3].Transition.StateAfter = D3D12_RESOURCE_STATE_COMMON;
        wlist->ResourceBarrier(4, b);
        if (!ring_->submitAndSignal(0) || !ring_->waitIdle()) return false;
        framedoubler::log::info("graph", std::format("FG warm-up evaluate done ok={} result=0x{:X}",
            warmOk ? 1 : 0, fgBackend_->createResult()));
    }
    return true;
}

// Stage-5 output stabiliser. It reads the graph's NR result and the image that
// fed NR, writes into its own ping-pong, and the caller copies the result back
// into residualRgba_. Copying back is deliberate: every downstream reader
// (SR, FG, tail colour, diagnostic views) keeps binding the same texture, so
// enabling the stabiliser cannot silently mis-bind a consumer.
bool EnhanceGraph::createNrFeature(NrInstance& layer) {
    Status st=Status::Ok;const uint32_t nrW=layer.width(),nrH=layer.height();
    namespace p=ngx::dlssnr;ngx::ParameterBlock pb(ngxParams_);
    pb.setU32(p::kWidth,nrW);pb.setU32(p::kHeight,nrH);
    pb.setU32(p::kInputWidth,nrW);pb.setU32(p::kInputHeight,nrH);
    pb.setU32(p::kOutputWidth,nrW);pb.setU32(p::kOutputHeight,nrH);
    pb.setU32(p::kOutputDotWidth,nrW);pb.setU32(p::kOutputDotHeight,nrH);
    pb.setU32(p::kUpscaling,0);pb.setF32(p::kScale,1.0f);pb.setF32(p::kScalingRatio,1.0f);
    pb.setVoid(p::kComputeScalingRatioCallback,reinterpret_cast<void*>(&ngx::DlssNrRuntimeAdapter::scalingRatioCallback));
    const auto preset=engine::nrRenderPreset(desc_.nrRuntime,layer.model);
    pb.setI32(p::kHintRenderPreset,preset);pb.setU32(p::kStdWidth,nrW);pb.setU32(p::kStdHeight,nrH);
    log::info("nr-model",std::format("runtime={} preset={} performance={} internal={}x{}",
        engine::nrRuntimeName(engine::currentNrRuntime(desc_.nrRuntime)),preset,
        engine::currentNrRuntime(desc_.nrRuntime)==engine::NrRuntime::Ampere&&layer.model.performance,nrW,nrH));
    pb.setI32(p::kPerfQualityValue,1);pb.setU32(p::kCreationNodeMask,1);pb.setU32(p::kVisibilityNodeMask,1);
    auto* list=ring_->acquire(0,st);
    if(!list){failedBackend_=engine::FailedBackend::Infrastructure;return false;}
    failedBackend_=engine::FailedBackend::Nr;
    layer.setParameters(coreHost_->allocateParameters(st));if(!layer.parameters())return false;
    NVSDK_NGX_Handle* created=nullptr;
    if(!nrAdapter_->snippetCreateFeature(list,ngxParams_,&created,nrResult_,nrSeh_)||
       nrResult_!=uint64_t(NVSDK_NGX_Result_Success)||!created){
        log::error("graph",std::format("NR {}x{} create failed 0x{:X} seh={}",nrW,nrH,nrResult_,nrSeh_));return false;
    }
    layer.setHandle(created);failedBackend_=engine::FailedBackend::Infrastructure;
    return ring_->submitAndSignal(0)&&ring_->waitIdle();
}

bool EnhanceGraph::createAutoNrPool() {
    if(GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NR_AUTO_POOL_REFUSE",nullptr,0)>0){
        failedBackend_=engine::FailedBackend::Nr;log::warn("nr-auto-pool","test-only API refusal; no allocation or pressure injected");return false;
    }
    const auto index=*desc_.nrAutoPoolLayer;
    const bool admitted=nrEnabled_&&!srEnabled_&&!fgEnabled_&&!desc_.hdrWorking()&&!desc_.stillImage&&
        !desc_.noFeatures&&!desc_.noNgx&&!desc_.runtimeNodeOrder&&!desc_.nrTemporal&&desc_.nrHoldStrength==0&&
        engine::currentNrRuntime(desc_.nrRuntime)==engine::NrRuntime::Ampere&&desc_.opticalFlowBackend==engine::OpticalFlowBackend::Nvidia&&
        context_.adapter().deviceId==0x2f04&&context_.adapter().isNvidia&&index<nrInstances_.size()&&nrInstances_.size()+4<=8&&
        workW_==1920&&workH_==1080&&desc_.nrLayersExtent[index]==Extent{1920,1080}&&
        std::none_of(nrInstances_.begin(),nrInstances_.end(),[](const auto& layer){return layer->temporalEnabled;});
    if(!admitted){failedBackend_=engine::FailedBackend::Nr;log::error("nr-auto-pool","experimental admission refused; product entry points do not request this pool");return false;}
    uint64_t budget=0,usage=0;const auto start=std::chrono::steady_clock::now();
    const auto& initial=*nrInstances_[index];
    constexpr unsigned percents[5]={100,85,70,55,40};
    uint64_t extraTextureBytes=0;
    for(unsigned level=1;level<5;++level){const uint32_t w=(1920*percents[level]/100)&~1u,h=(1080*percents[level]/100)&~1u;
        extraTextureBytes+=uint64_t(w)*h*36+uint64_t(workW_)*workH_*8;}
    if(!context_.videoMemoryInfo(budget,usage)||budget<=usage||extraTextureBytes>(budget-usage)/2||usage+extraTextureBytes>=budget/3){
        failedBackend_=engine::FailedBackend::Nr;log::error("nr-auto-pool","insufficient measured headroom; refusing extra pool");return false;}
    const auto beforeUsage=usage;
    for(unsigned level=1;level<5;++level) {
        const uint32_t w=(1920*percents[level]/100)&~1u,h=(1080*percents[level]/100)&~1u;
        auto layer=std::make_unique<NrInstance>();
        if(!layer->create(context_.device(),w,h,workW_,workH_,nrZeroMotion_.Get(),nrZeroDepth_.Get()))return false;
        layer->model=initial.model;layer->residualSettings=initial.residualSettings;layer->protection=initial.protection;
        nrAutoPool_[level]=std::move(layer);if(!createNrFeature(*nrAutoPool_[level]))return false;
        if(!context_.videoMemoryInfo(budget,usage)||budget<=usage||usage>=budget/3){
            failedBackend_=engine::FailedBackend::Nr;log::error("nr-auto-pool","SDK pool exceeds conservative measured headroom; refusing activation");return false;}
        log::info("nr-auto-pool",std::format("event=created level={} internal={}x{} usageMiB={}",level,w,h,usage>>20));
    }
    nrAutoLevel_=0;nrAutoPoolReady_=true;
    log::info("nr-auto-pool",std::format("event=ready layer={} handles={} createMs={:.3f} extraMiB={}",index,nrInstances_.size()+4,
        std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(),(usage-beforeUsage)>>20));
    return true;
}

bool EnhanceGraph::selectAutoNrLevel(unsigned level) {
    if(!nrAutoPoolReady_||!desc_.nrAutoPoolLayer||level>=nrAutoPool_.size())return false;
    if(level==nrAutoLevel_)return true;
    // The host must retire every presentation/CPU lease at this boundary.
    if(!realLeases_[0].expired()||!realLeases_[1].expired()||!nrAutoPool_[level])return false;
    const auto start=std::chrono::steady_clock::now();
    if(!ring_->drainQueue()||!ring_->discardRecording())return false;
    const auto index=*desc_.nrAutoPoolLayer,prior=nrAutoLevel_;const auto previousDesc=desc_;
    auto& old=*nrInstances_[index];auto& next=*nrAutoPool_[level];
    next.model=old.model;next.residualSettings=old.residualSettings;next.protection=old.protection;next.enabled=old.enabled;
    nrAutoPool_[prior]=std::move(nrInstances_[index]);nrInstances_[index]=std::move(nrAutoPool_[level]);
    const Extent extent{next.width(),next.height()};desc_.nrLayersExtent[index]=extent;
    if(desc_.fixedExecutionPlan)for(unsigned i=0;i<desc_.fixedExecutionPlan->stepCount;++i){auto& step=desc_.fixedExecutionPlan->steps[i];
        if(step.type==engine::EffectType::NrEnhance&&step.resourceIndex==index)step.processing=extent;}
    if(!createViews()){
        nrAutoPool_[level]=std::move(nrInstances_[index]);nrInstances_[index]=std::move(nrAutoPool_[prior]);desc_=previousDesc;
        const bool restored=createViews();log::error("nr-auto-pool",std::format("descriptor switch failed restored={}",restored));return false;
    }
    nrAutoLevel_=level;nrAutoResetPending_=true;invalidatePausedResidualCache();
    for(auto& layer:nrInstances_){layer->historyValid=false;layer->inputRevision=1;}
    log::info("nr-auto-pool",std::format("event=switch from={} to={} internal={}x{} switchMs={:.3f} reset=true",prior,level,extent.width,extent.height,
        std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()));
    return true;
}

bool EnhanceGraph::createNrHoldPass()
{
    nrHoldPass_.reset();
    // An independent node may be connected while NR itself is bypassed.
    // No NR output exists to stabilise in that case; never read an unwritten residual.
    if(desc_.nrHoldStrength<=0.0f||!nrEnabled_||!nrCreated())return true;
    if(!residualRgba_)return false;
    auto pass=std::make_unique<NrHoldPass>();
    // Take the extent from the texture we actually stabilise rather than
    // recomputing it from the plan: the two must agree or the dispatch grid
    // would not cover the image.
    const auto resolved=residualRgba_->GetDesc();
    const auto width=uint32_t(resolved.Width),height=resolved.Height;
    // The base the shader compares against is the same image NR consumed.
    if(!pass->initialize(context_.device(),width,height,residualRgba_.Get(),nrBaseInput())){
        framedoubler::log::warn("nr-hold","output stabiliser unavailable; continuing without it");
        return true; // a missing stabiliser must not fail the graph
    }
    nrHoldPass_=std::move(pass);
    framedoubler::log::info("nr-hold",std::format("output stabiliser active extent={}x{} strength={:.3f} tolerance={:.3f}",
        width,height,desc_.nrHoldStrength,desc_.nrHoldTolerance));
    return true;
}

// The first version carries one finished chain output on the source side of
// SR. Anything that would make that output depend on more than this frame's
// chain input is refused with a reason instead of guessed at.
std::string EnhanceGraph::nrReuseIneligibility() const
{
    if(!desc_.nrReusePreview)return "not a realtime preview graph";
    if(desc_.stillImage)return "still image";
    if(!nrEnabled_||!nrCreated())return "NR not created";
    if(!context_.adapter().isNvidia)return "NVIDIA NGX NR only";
    for(const auto& layer:nrInstances_)if(layer->handle()==nullptr)return "NVIDIA NGX NR only";
    if(desc_.hdrWorking())return "SDR only";
    if(!desc_.nrUsesFlow()||!nvofStandalone_)return "NR motion must use optical flow";
    if(desc_.splitNrAcrossSr())return "NR split across SR";
    if(preSrProtectionRgba_||interNrProtectionRgba_)return "protection between NR stages";
    if(desc_.runtimeNodeOrder)return "node mode";
    if(desc_.nrAutoPoolLayer)return "automatic NR size pool";
    if(!residualRgba_||!flowTex_||!nrFlow_)return "missing graph textures";
    return {};
}

bool EnhanceGraph::createNrReusePass()
{
    nrReusePass_.reset();nrReuseScheduler_.reset();nrReuseKeyValid_=false;nrReuseUnavailable_.clear();
    if(desc_.nrReuse==engine::NrReuseMode::Off||!desc_.nrReusePreview)return true;
    if(auto reason=nrReuseIneligibility();!reason.empty()){
        nrReuseUnavailable_=reason;
        framedoubler::log::info("nr-reuse",std::format("requested mode={} inactive reason=\"{}\"",int(desc_.nrReuse),reason));
        return true; // the preview keeps inferring every frame
    }
    std::vector<NrReusePass::MotionTarget> targets{{nrFlow_.Get(),nrW_,nrH_}};
    for(const auto& layer:nrInstances_)
        if(layer->motion()!=nrFlow_.Get())targets.push_back({layer->motion(),layer->width(),layer->height()});
    auto* source=nrBaseInput();
    const auto extent=residualRgba_->GetDesc();
    auto pass=std::make_unique<NrReusePass>();
    if(!pass->initialize(context_.device(),uint32_t(extent.Width),extent.Height,nvofW_,nvofH_,
                         source,residualRgba_.Get(),flowTex_.Get(),targets)){
        nrReuseUnavailable_="reuse resources unavailable";
        framedoubler::log::warn("nr-reuse","resources unavailable; the preview keeps inferring every frame");
        return true; // never fail the graph for an optional speed-up
    }
    nrReusePass_=std::move(pass);
    nrReuseScheduler_.setLevel(NrReuseScheduler::levelFor(desc_.nrReuse));
    framedoubler::log::info("nr-reuse",std::format("active mode={} level={} framesPerReuse={} chain={}x{} flow={}x{} layers={} motionTargets={} bytes={}MiB",
        int(desc_.nrReuse),nrReuseScheduler_.level(),NrReuseScheduler::framesPerReuse(nrReuseScheduler_.level()),
        uint32_t(extent.Width),extent.Height,nvofW_,nvofH_,nrInstances_.size(),targets.size(),nrReusePass_->bytes()>>20));
    return true;
}

void EnhanceGraph::setNrReuseLevel(unsigned level)
{
    if(!nrReuseAutomatic())return;
    const unsigned previous=nrReuseScheduler_.level();
    nrReuseScheduler_.setLevel(level);
    if(nrReuseScheduler_.level()!=previous)
        framedoubler::log::info("nr-reuse",std::format("automatic level={} framesPerReuse={} previous={}",
            nrReuseScheduler_.level(),NrReuseScheduler::framesPerReuse(nrReuseScheduler_.level()),previous));
}

ComputePass& EnhanceGraph::nrDownsampleEncodePass(const NrInstance& layer)
{
    if(layer.halfSizeInput())return downsampleEncode2xPass_;
    if(layer.threeToTwoInput()&&downsampleEncode3To2Pass_.pso)return downsampleEncode3To2Pass_;
    return downsampleEncodePass_;
}

bool EnhanceGraph::createComputePasses()
{
    std::vector<uint8_t> cs;
    if(desc_.exclusion.enabled&&(!exclusionPass_.loadShader("EffectExclusion.dxil",cs)||
       !exclusionPass_.create(context_.device(),cs,kOutputPoolSlots*12,4,2,28,0,true)))return false;
    for(auto& instance:additionalColorInstances_)if(instance&&!instance->createPass(context_.device()))return false;
    for(auto& instance:nodeColorInstances_)if(instance&&!instance->createPass(context_.device()))return false;
    const UINT layerSlots=UINT(nrInstances_.size());
    bool triedThreeToTwo=false;
    for(const auto& layer:nrInstances_){
        if(layer->inputIsBorrowed())continue;
        if(layer->threeToTwoInput()&&!triedThreeToTwo&&!downsampleEncode3To2Pass_.pso){
            triedThreeToTwo=true;
            auto& pass=downsampleEncode3To2Pass_;
            if(!pass.loadShader("NrDownsampleEncode3To2.dxil",cs)||!pass.create(context_.device(),cs,3*layerSlots,1,2)){
                pass={};
                log::warn("nr-downsample","3:2 shader unavailable; using the generic shader");
            }
        }
        auto& pass=nrDownsampleEncodePass(*layer);
        if(!pass.pso&&(!pass.loadShader(layer->halfSizeInput()?"NrDownsampleEncode2x.dxil":"NrDownsampleEncode.dxil",cs)||
                      !pass.create(context_.device(),cs,3*layerSlots,1,2)))return false;
    }
    // The residual composite runs once per layer: layer 0 uses the fixed slots
    // (base, NR input, decoded output), later layers get a three-slot group each.
    {
        const UINT residualLayers=UINT(std::max<size_t>(1,nrInstances_.size()));
        if(!residualPass_.loadShader("NrResidualComposite.dxil",cs)||
           !residualPass_.create(context_.device(),cs,4*residualLayers,3*residualLayers,residualLayers,40))return false;
        // The existing residual shader can mask the complete stack against its
        // original base. No extra texture: the final layer owns outputFull().
        if(nrInstances_.size()>1&&!stackProtectionPass_.create(context_.device(),cs,4,3,1,40))return false;
    }
    // Sets: 0 source flow, 1 NR, 2 work, 3.. NR layers, then the double SR pass motions.
    if(!flowAdaptPass_.loadShader("FlowAdapt.dxil",cs)||!flowAdaptPass_.create(context_.device(),cs,dlaaFlowSet(UINT(dlaa_.size())),1,1))return false;
    if(flowRefine_){
        if(!fgFlowAdaptPass_.create(context_.device(),cs,2,1,1))return false;
        if(!flowRefinePass_.loadShader("FlowRefine.dxil",cs)||!flowRefinePass_.create(context_.device(),cs,6,5,1))return false;
        if(!flowFillPass_.loadShader("FlowFill.dxil",cs)||!flowFillPass_.create(context_.device(),cs,4,3,1))return false;
    }
    // Stage-5 output stabiliser. Only allocated when the setting is non-zero:
    // a default session never pays for it and the dispatch is skipped below, so
    // the disabled path stays byte-identical to a build without this pass.
    // Always called: with the stabiliser off this releases a pass left by the
    // previous graph, which otherwise kept copying its last frame over the
    // live output (picture frozen after turning it off, 2026-10-02).
    if(!createNrHoldPass())return false;
    // NR inference reuse: like the stabiliser, always called so a rebuild
    // without it releases the previous graph's pass.
    if(!createNrReusePass())return false;
    // Keep the legacy ingress root signature when no independent colour grade
    // needs the FP32 side output. The extra UAV is part of the R5.3 contract
    // only for graphs that actually allocate preGradeRgba_.
    const UINT ingressUavCount = preGradeRgba_ ? 2u : 1u;
    // extraSrvCount covers t8..t14: the five colour-grade tables plus the three
    // Dolby Vision profile 7 enhancement layer planes (luma, chroma, curve).
    if (!yuvPass_.loadShader(desc_.p210Input?"P210ToLinearRgb.dxil":"YuvToLinearRgb.dxil", cs) || !yuvPass_.create(context_.device(), cs, 16, 2, ingressUavCount, 12+kColorGradeConstantCount+kDolbyVisionP5ConstantCount, 7)) return false;
    const char* rgbShader=desc_.packedInput==8?"Y210ToLinearRgb.dxil":
        desc_.packedInput?"PackedCaptureToLinear.dxil":desc_.yuy2Input?"Yuy2ToLinear.dxil":"RgbToLinear.dxil";
    if((desc_.rgbInput||desc_.yuy2Input||desc_.packedInput)&&(!rgbPass_.loadShader(rgbShader,cs)||!rgbPass_.create(context_.device(),cs,12,1,ingressUavCount,(desc_.packedInput?12:8)+kColorGradeConstantCount,4)))return false;
    // Descriptor budget grows with the NR stack: encode needs one SRV+UAV pair
    // per layer, decode needs three SRVs and one UAV per layer. The base 8
    // slots the single-layer graph always used are kept as the floor.
    const UINT nrLayerSlots = UINT(std::max<size_t>(1, nrInstances_.size()));
    if (!encPass_.loadShader("ParityEncode.dxil", cs) || !encPass_.create(context_.device(), cs, 2 * nrLayerSlots, nrLayerSlots, nrLayerSlots)) return false;
    if (!decPass_.loadShader("ParityDecode.dxil", cs) || !decPass_.create(context_.device(), cs, 4 * nrLayerSlots, 3 * nrLayerSlots, nrLayerSlots)) return false;
    if (!blitPass_.loadShader("ScaleBlit.dxil", cs) || !blitPass_.create(context_.device(), cs, 27, 1, 1)) return false;
    // Nv12Upload stays: frame-time CopyTextureRegion is poisoned by the
    // injected layer (SEH in NGX evaluate, r33-final3 evidence); the compute
    // upload is the proven frame-path ingestion on this system.
    if (!uploadPass_.loadShader("Nv12Upload.dxil", cs) || !uploadPass_.create(context_.device(), cs, 4, 1, 2)) return false;
    if (!densifyPass_.loadShader("NvofDensify.dxil", cs) ||
        !densifyPass_.create(context_.device(), cs, 7, 5, 2)) return false;
    if(desc_.hdrWorking()&&!hdrVideoSrPq_&&videoSrInput_&&(!hdrVideoSrPass_.loadShader("HdrVideoSrRestore.dxil",cs)||!hdrVideoSrPass_.create(context_.device(),cs,10,3,1)))return false;
    // Three-step SR: Lanczos-2 AA before and after RTX Video SR.
    if(srPrescaled_&&(!srPrescalePass_.loadShader("NrDownsample.dxil",cs)||!srPrescalePass_.create(context_.device(),cs,2,1,1)))return false;
    srResolveSrgb_=false;
    if(videoSrOutput_&&srResolveActive()){
        D3D12_FEATURE_DATA_D3D12_OPTIONS3 caps{};
        srResolveSrgb_=!desc_.hdrWorking()&&SUCCEEDED(context_.device()->CheckFeatureSupport(
            D3D12_FEATURE_D3D12_OPTIONS3,&caps,sizeof(caps)))&&caps.CastingFullyTypedFormatSupported;
        const char* shader = srOutW_ == 2*workW_ && srOutH_ == 2*workH_ ? "SrResolve2x.dxil" : "SrResolve.dxil";
        if(!srResolvePass_.loadShader(shader,cs)||!srResolvePass_.create(context_.device(),cs,10,3,1))return false;
    }
    if(firstSrInput_&&desc_.hdrWorking()&&!hdrVideoSrPq_&&(!firstSrRestorePass_.loadShader("HdrVideoSrRestore.dxil",cs)||!firstSrRestorePass_.create(context_.device(),cs,4,3,1)))return false;
    if (!stager_.initialize(context_.device(), 96)) {
        framedoubler::log::error("graph", "descriptor stager init failed");
        return false;
    }
    return true;
}

bool EnhanceGraph::submitGraph(uint32_t slot) {
    return ring_->submitAndSignal(slot);
}

bool EnhanceGraph::createViews()
{
    bindSignedHdrRestore(firstSrHdrRestore_,srStageInput(),firstSrLinear_.Get());
    bindSignedHdrRestore(srHdrRestore_,desc_.dualSr?srPrescaled_.Get():srStageInput(),workRgba_.Get());
    if(hudLock_||hudProtect_||manualHud_||crosshair_||fgAntiFlicker_){
        ID3D12Resource* const real[2]={videoFrame_[0].Get(),videoFrame_[1].Get()};
        std::array<ID3D12Resource*,kGeneratedPoolSlots> generated{};
        for(size_t i=0;i<kGeneratedPoolSlots;++i)generated[i]=genFrame_[i].Get();
        if(hudLock_)hudLock_->createViews(context_.device(),stager_,real,generated.data(),unsigned(generated.size()));
        if(hudProtect_)hudProtect_->createViews(context_.device(),stager_,real,generated.data(),
            desc_.fgUsesFlow()?(flowRefine_?fgBaseFlow_.Get():baseFlow_.Get()):nullptr);
        if(manualHud_)manualHud_->createViews(context_.device(),stager_,real,generated.data(),nullptr);
        if(crosshair_){
            ID3D12Resource* const base[2]={hudProtect_?hudProtect_->input(0):real[0],hudProtect_?hudProtect_->input(1):real[1]};
            crosshair_->createViews(context_.device(),stager_,real,base,generated.data(),unsigned(generated.size()));
        }
        if(fgAntiFlicker_){
            // The frames FG interpolated, without the crosshair hold's per-frame input.
            ID3D12Resource* const fgReal[2]={hudProtect_?hudProtect_->input(0):real[0],hudProtect_?hudProtect_->input(1):real[1]};
            ID3D12Resource* const disables[2]={vfgBackend_?nullptr:fgDisable_[0].Get(),vfgBackend_?nullptr:fgDisable_[1].Get()};
            fgAntiFlicker_->createViews(context_.device(),stager_,fgReal,generated.data(),disables);
        }
    }
    // Descriptor initialization is DEFAULT ON since the RAW-upload-SRV removal
    // (2026-09-06): texture SRV/UAV views keep the device alive and NVOF
    // executing (r33b-tu: 599/599 executes, real motion/confidence, 0
    // removals) and eliminate the uninitialized-slot dispatches behind GBV
    // id=938. FRAMEDOUBLER_VIEWS_OFF preserves the legacy behavior for A/B.
    const bool viewsOn = GetEnvironmentVariableW(L"FRAMEDOUBLER_VIEWS_OFF", nullptr, 0) == 0;
    const bool viewsTex = viewsOn;
    const bool viewsUav = viewsOn;
    if (!viewsOn) {
        framedoubler::log::warn("graph", "static views DISABLED (FRAMEDOUBLER_VIEWS_OFF; legacy behavior)");
        return true;
    }
    auto cpu = [this](const ComputePass& p, UINT slot) { return cpuHandleOf(p, slot); };
    auto gpu = [this](const ComputePass& p, UINT slot) { return gpuHandleOf(p, slot); };
    (void)gpu;
    // SRVs must go through the staging heap (CopyDescriptorsSimple into the
    // visible heap): direct CreateShaderResourceView writes into visible
    // heaps trigger the fabricated device-removed on this system (bare
    // stage 9 evidence; the safe path is proven 600/600).
    auto stagedSrv = [this](ID3D12Resource* resource, DXGI_FORMAT fmt,
                            ComputePass& pass, UINT slot) {
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = fmt;
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MostDetailedMip = 0;
        srv.Texture2D.MipLevels = 1;
        srv.Texture2D.PlaneSlice = 0;
        srv.Texture2D.ResourceMinLODClamp = 0.0f;
        stager_.stageSrv(resource, &srv, pass.heap.Get(), slot);
    };

    if(!sourcePostPasses_.empty())(void)chainSlotViews(sourcePostPasses_,srcRgba_.Get(),"source-size");
    if(!preNrPasses_.empty())(void)chainSlotViews(preNrPasses_,workRgba_.Get(),"pre-NR");
    for(size_t layer=1;layer<nrInstances_.size()&&layer<interNrPasses_.size();++layer){
        if(interNrPasses_[layer].empty())continue;
        auto* input=interNrProtectionRgba_&&layer==desc_.interNrProtectionTarget()?interNrProtectionRgba_.Get():nrInstances_[layer-1]->fullTarget();
        (void)chainSlotViews(interNrPasses_[layer],input,"inter-NR");
    }
    if(!preSrPasses_.empty())(void)chainSlotViews(preSrPasses_,preSrBaseInput(),"pre-SR");
    stagedSrv(srcRgba_.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, blitPass_, 15);
    // Reduced NR layers write the linear input and its proxy together.
    for(size_t layerIndex=0;layerIndex<nrInstances_.size();++layerIndex){
        const auto& layer=nrInstances_[layerIndex];
        if(layer->inputIsBorrowed())continue;
        auto& pass=nrDownsampleEncodePass(*layer);
        const UINT layers=UINT(nrInstances_.size()),k=UINT(layerIndex);
        stagedSrv(nrLayerBase(layerIndex),DXGI_FORMAT_R16G16B16A16_FLOAT,pass,k);
        makeUav(context_.device(),layer->input(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(pass,layers+2*k));
        makeUav(context_.device(),layer->proxy(),DXGI_FORMAT_R8G8B8A8_UNORM,cpu(pass,layers+2*k+1));
    }
    // The residual composite runs once per layer. Layer 0 keeps the original
    // slot triple (base, NR input, decoded output); every later layer owns the
    // group starting at 3k, whose base is the previous layer's finished result.
    //
    // Each layer also needs its OWN output descriptor. A single shared u0 meant
    // every layer's composite landed in the same texture while the barrier after
    // it named a different resource: layer 1 read a texture nothing had written,
    // which is what turned a two-layer stack black.
    for(size_t layerIndex=0;layerIndex<nrInstances_.size();++layerIndex){
        const UINT k=UINT(layerIndex);
        // The shader reads base (t0), the NR-extent input (t1) and the neural
        // result (t2); the heap keeps those three per layer, in order.
        ID3D12Resource* base=nrLayerBase(layerIndex);
        stagedSrv(base,DXGI_FORMAT_R16G16B16A16_FLOAT,residualPass_,3*k+0);
        stagedSrv(nrInstances_[layerIndex]->input(),DXGI_FORMAT_R16G16B16A16_FLOAT,residualPass_,3*k+1);
        stagedSrv(nrInstances_[layerIndex]->finalRgba(),DXGI_FORMAT_R16G16B16A16_FLOAT,residualPass_,3*k+2);
    }
    // Temporal stabilisation belongs to a layer, and its output is that layer's
    // composite target: what the residual pass writes, what the next layer reads,
    // and — for the last layer — what the output blit consumes. Initialising it
    // with the residual target keeps one destination per layer; a previous
    // version only ever initialised the single-layer case, so turning the switch
    // on in a stacked chain did nothing at all.
    {
        const UINT residualLayers = UINT(std::max<size_t>(1, nrInstances_.size()));
        for (size_t layerIndex = 0; layerIndex < nrInstances_.size(); ++layerIndex) {
            auto* layer = nrInstances_[layerIndex].get();
            const bool last = layerIndex + 1 == nrInstances_.size();
            // A stabilised layer composites into the temporal pass's raw input;
            // the pass then writes the layer's full-extent target. Either way
            // `fullTarget()` is the finished image the next layer reads.
            layer->stabilised = layer->temporalEnabled;
            ID3D12Resource* target = last && nrInstances_.size()==1 ? residualRgba_.Get() : layer->outputFull();
            layer->setFullTarget(target);
            ID3D12Resource* base = nrLayerBase(layerIndex);
            // Initialisation MUST come before the descriptor write: it is what
            // allocates the raw input the descriptor names. Writing the
            // descriptor first bound a null resource, so the composite went
            // nowhere and the final texture was never touched.
            if (layer->stabilised &&
                // With inference reuse the stabiliser reads the reuse pass's motion: the
                // ordinary flow after an inferred frame, the chained motion after a
                // reused one, so its history is always reprojected from where it was made.
                !layer->temporal().initialize(context_.device(), base, nrReusePass_?nrReusePass_->motion():flowTex_.Get(), target,
                    layerIndex < desc_.nrLayersAntiFlicker.size()
                        ? desc_.nrLayersAntiFlicker[layerIndex] : desc_.nrAntiFlicker)) return false;
            makeUav(context_.device(),
                    layer->stabilised ? layer->temporal().raw() : target,
                    DXGI_FORMAT_R16G16B16A16_FLOAT, cpu(residualPass_, 3 * residualLayers + UINT(layerIndex)));
        }
    }
    if(nrInstances_.size()>1){
        auto* original=nrBaseInput();
        stagedSrv(original,DXGI_FORMAT_R16G16B16A16_FLOAT,stackProtectionPass_,0);
        stagedSrv(original,DXGI_FORMAT_R16G16B16A16_FLOAT,stackProtectionPass_,1);
        auto* protectedInput=interNrProtectionRgba_?nrInstances_[desc_.interNrProtectionTarget()-1]->fullTarget():
            (preSrProtectionRgba_?nrInstances_[desc_.nrBeforeSrLayerCount()-1]->fullTarget():nrInstances_.back()->fullTarget());
        stagedSrv(protectedInput,DXGI_FORMAT_R16G16B16A16_FLOAT,stackProtectionPass_,2);
        auto* protectionOutput=interNrProtectionRgba_?interNrProtectionRgba_.Get():(preSrProtectionRgba_?preSrProtectionRgba_.Get():residualRgba_.Get());
        makeUav(context_.device(),protectionOutput,DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(stackProtectionPass_,3));
    }
    stagedSrv(flowTex_.Get(),DXGI_FORMAT_R16G16_FLOAT,flowAdaptPass_,0);
    makeUav(context_.device(),nrFlow_.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowAdaptPass_,1));
    makeUav(context_.device(),baseFlow_.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowAdaptPass_,2));
    for(size_t i=0;i<nrInstances_.size();++i)
        makeUav(context_.device(),nrInstances_[i]->motion(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowAdaptPass_,3+UINT(i)));
    if(firstSrFlow_)makeUav(context_.device(),firstSrFlow_.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowAdaptPass_,firstSrFlowSet()));
    for(UINT i=0;i<dlaa_.size();++i)if(dlaa_[i].adaptedMotion)
        makeUav(context_.device(),dlaa_[i].adaptedMotion.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowAdaptPass_,dlaaFlowSet(i)));
    if(flowRefine_){
        // FlowRefine: 0 raw grid vectors, 1 previous, 2 current, 3 NVOF backward grid vectors,
        // 4 unused (null); 5 refined. FlowFill: 0 refined, 1 current, 2 unused (null);
        // 3 filled. Adapt: 0 filled; 1 work-extent motion.
        D3D12_SHADER_RESOURCE_VIEW_DESC raw{};raw.Format=DXGI_FORMAT_R16G16_SINT;raw.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        raw.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;raw.Texture2D.MipLevels=1;
        stager_.stageSrv(nvofRawTex_.Get(),&raw,flowRefinePass_.heap.Get(),0);
        stagedSrv(nvofInA_.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,flowRefinePass_,1);stagedSrv(nvofInB_.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,flowRefinePass_,2);
        stager_.stageSrv(nvofReverseTex_.Get(),&raw,flowRefinePass_.heap.Get(),3);
        D3D12_SHADER_RESOURCE_VIEW_DESC single=raw;single.Format=DXGI_FORMAT_R32_UINT;
        stager_.stageSrv(nullptr,&single,flowRefinePass_.heap.Get(),4);
        makeUav(context_.device(),fgFlowRefined_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(flowRefinePass_,5));
        stagedSrv(fgFlowRefined_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,flowFillPass_,0);stagedSrv(nvofInB_.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,flowFillPass_,1);
        single.Format=DXGI_FORMAT_R16_FLOAT;stager_.stageSrv(nullptr,&single,flowFillPass_.heap.Get(),2);
        makeUav(context_.device(),fgFlowFilled_.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(flowFillPass_,3));
        stagedSrv(fgFlowFilled_.Get(),DXGI_FORMAT_R16G16_FLOAT,fgFlowAdaptPass_,0);
        makeUav(context_.device(),fgBaseFlow_.Get(),DXGI_FORMAT_R16G16_FLOAT,cpu(fgFlowAdaptPass_,1));
    }
    if(desc_.hdrWorking()&&!hdrVideoSrPq_&&videoSrInput_){
        stagedSrv(srcRgba_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,hdrVideoSrPass_,0);
        stagedSrv(videoSrInput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,1);
        stagedSrv(videoSrOutput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,2);
        makeUav(context_.device(),workRgba_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(hdrVideoSrPass_,3));
        stagedSrv(srStageInput(),DXGI_FORMAT_R16G16B16A16_FLOAT,hdrVideoSrPass_,4);
        stagedSrv(videoSrInput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,5);
        stagedSrv(videoSrOutput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,6);
        if(srPrescaled_){
            stagedSrv(srPrescaled_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,hdrVideoSrPass_,7);
            stagedSrv(videoSrInput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,8);
            stagedSrv(videoSrOutput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,hdrVideoSrPass_,9);
        }
    }
    // Three-step SR. Prescale: 0 resolved SR input, 1 shrunk input (UAV); ScaleBlit
    // encodes the shrunk input from blit slot 21. Resolve uses hdrVideoSrPass_'s
    // layout: (base, encoded input, SR result) at 0 source / 4 resolved SR input /
    // 7 shrunk input, 3 the work texture (UAV).
    if(srPrescaled_){
        stagedSrv(srPrescaleInput(),DXGI_FORMAT_R16G16B16A16_FLOAT,srPrescalePass_,0);
        makeUav(context_.device(),srPrescaled_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(srPrescalePass_,1));
        stagedSrv(srPrescaled_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,blitPass_,21);
    }
    if(firstSrInput_){
        stagedSrv(srStageInput(),DXGI_FORMAT_R16G16B16A16_FLOAT,blitPass_,22);
        makeUav(context_.device(),firstSrLinear_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(blitPass_,25));
        makeUav(context_.device(),firstSrInput_.Get(),videoSrFormat(),cpu(blitPass_,23));
        stagedSrv(firstSrOutput_.Get(),videoSrFormat(),blitPass_,24);
        if(desc_.hdrWorking()&&!hdrVideoSrPq_){
            stagedSrv(srStageInput(),DXGI_FORMAT_R16G16B16A16_FLOAT,firstSrRestorePass_,0);
            stagedSrv(firstSrInput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,firstSrRestorePass_,1);
            stagedSrv(firstSrOutput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,firstSrRestorePass_,2);
            makeUav(context_.device(),firstSrLinear_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(firstSrRestorePass_,3));
        }
    }
    if(videoSrOutput_&&srResolveActive()){
        ID3D12Resource* bases[3]={srcRgba_.Get(),srStageInput(),srPrescaled_?srPrescaled_.Get():srcRgba_.Get()};
        const UINT sets[3]={0,4,7};
        for(size_t i=0;i<3;++i){
            stagedSrv(bases[i],DXGI_FORMAT_R16G16B16A16_FLOAT,srResolvePass_,sets[i]);
            stagedSrv(videoSrInput_.Get(),videoSrFormat(),srResolvePass_,sets[i]+1);
            const auto format=srResolveSrgb_?DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:videoSrFormat();
            stagedSrv(videoSrOutput_.Get(),format,srResolvePass_,sets[i]+2);
        }
        makeUav(context_.device(),workRgba_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(srResolvePass_,3));
    }
    // Immutable per-resource views.
    if(desc_.rgbInput||desc_.yuy2Input||desc_.packedInput){
        stagedSrv(rgbTex_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,rgbPass_,0);
        makeUav(context_.device(),srcRgba_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,cpu(rgbPass_,1));
        if(preGradeRgba_)makeUav(context_.device(),preGradeRgba_.Get(),DXGI_FORMAT_R32G32B32A32_FLOAT,cpu(rgbPass_,2));
    }
    if (viewsTex) stagedSrv(lumaTex_.Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16_UNORM:DXGI_FORMAT_R8_UNORM, yuvPass_, 0);
    if (viewsTex) stagedSrv(chromaTex_.Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16G16_UNORM:DXGI_FORMAT_R8G8_UNORM, yuvPass_, 1);
    if (viewsUav) {
        makeUav(context_.device(), srcRgba_.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, cpu(yuvPass_, 2));
        if(preGradeRgba_)makeUav(context_.device(),preGradeRgba_.Get(),DXGI_FORMAT_R32G32B32A32_FLOAT,cpu(yuvPass_,3));
    }
    // NR encode/decode descriptors are per layer. Each layer gets the same
    // slot layout inside its own ranges, so one shader pair serves every layer:
    // slot 0 = the layer's input, slot 1 = its proxy (encode) or neural output
    // (decode), slot 2 = its neural output (decode), slot 3 = its decoded RGBA.
    {
        // Encode: SRV k = the layer's input, UAV (L+k) = its proxy.
        // Decode: SRVs 3k..3k+2 = input/proxy/neural, UAV (3L+k) = its decoded
        // output. The heap puts every SRV before every UAV, so the UAV index
        // carries the layer count.
        const UINT layers = UINT(std::max<size_t>(1, nrInstances_.size()));
        for (size_t layerIndex = 0; layerIndex < nrInstances_.size(); ++layerIndex) {
            auto* layer = nrInstances_[layerIndex].get();
            const UINT k = UINT(layerIndex);
            if (viewsTex) stagedSrv(layer->input(), DXGI_FORMAT_R16G16B16A16_FLOAT, encPass_, k);
            if (viewsUav) makeUav(context_.device(), layer->proxy(), DXGI_FORMAT_R8G8B8A8_UNORM, cpu(encPass_, layers + k));
            if (viewsTex) stagedSrv(layer->input(), DXGI_FORMAT_R16G16B16A16_FLOAT, decPass_, 3 * k + 0);
            if (viewsTex) stagedSrv(layer->proxy(), DXGI_FORMAT_R8G8B8A8_UNORM, decPass_, 3 * k + 1);
            if (viewsTex) stagedSrv(layer->neural(), DXGI_FORMAT_R8G8B8A8_UNORM, decPass_, 3 * k + 2);
            if (viewsUav) makeUav(context_.device(), layer->finalRgba(), DXGI_FORMAT_R16G16B16A16_FLOAT, cpu(decPass_, 3 * layers + k));
        }
    }
    if (viewsUav) makeUav(context_.device(), lumaTex_.Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16_UNORM:DXGI_FORMAT_R8_UNORM, cpu(uploadPass_, 2));
    if (viewsUav) makeUav(context_.device(), chromaTex_.Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16G16_UNORM:DXGI_FORMAT_R8G8_UNORM, cpu(uploadPass_, 3));
    // Software NV12 ingestion uses plane copies; no raw-SRV dispatch.
    // Blit pass layout (all static; per-use offsets chosen at bind time):
    //  0: srcRgba SRV        1: workRgba UAV      (SR bypass / NR-off blit)
    //  2: finalRgba SRV      3/4: videoFrame UAV  (section 5)
    //  5: nvofInB SRV        6: nvofInA UAV       (NVOF A:=B)
    //  7/8: videoFrame SRV   9: nvofInB UAV       (NVOF B:=video)
    // 10: genTex SRV        11/12: videoFrame SRV (presents)
    // 13/14: genTex SRV (slot 2)
    // 18: resolved SR input (pre-SR NR/protection/color, or original source)
    if(videoSrInput_&&viewsUav)makeUav(context_.device(),videoSrInput_.Get(),videoSrFormat(),cpu(blitPass_,16));
    if(videoSrOutput_&&viewsTex)stagedSrv(videoSrOutput_.Get(),videoSrFormat(),blitPass_,17);
    if (viewsTex) stagedSrv(srStageInput(),DXGI_FORMAT_R16G16B16A16_FLOAT,blitPass_,18);
    if(videoHdrInput_&&viewsUav)makeUav(context_.device(),videoHdrInput_.Get(),DXGI_FORMAT_R8G8B8A8_UNORM,cpu(blitPass_,19));
    if(videoHdrOutput_&&viewsTex)stagedSrv(videoHdrOutput_.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,blitPass_,20);
    if (viewsTex) stagedSrv(srcRgba_.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, blitPass_, 0);
    // Colour-grade tables: four SRVs at the extra table's fixed register base.
    if(colorActive_){
        D3D12_SHADER_RESOURCE_VIEW_DESC lutSrv{};
        lutSrv.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        lutSrv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;
        lutSrv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        lutSrv.Texture3D.MipLevels=1;
        for(auto* pass:{&yuvPass_,&rgbPass_}){
            if(!pass->heap)continue;
            stager_.stageSrv(colorCurveTex_.Get(),nullptr,pass->heap.Get(),8);
            stager_.stageSrv(colorHueTex_.Get(),nullptr,pass->heap.Get(),9);
            stager_.stageSrv(colorLumTex_.Get(),nullptr,pass->heap.Get(),10);
            stager_.stageSrv(colorLutTex_.Get(),&lutSrv,pass->heap.Get(),11);
        }
    }
    unsigned colorOrdinal=0;
    // When the ingress grade is disabled, independent instances must consume
    // the FP32 pre-grade conversion. Reading srcRgba_ here would quantize to
    // FP16 before the non-linear standalone grade and recreate the HDR drift.
    auto* colorInput=preGradeRgba_ ? preGradeRgba_.Get() : srcRgba_.Get();
    for(auto& instance:additionalColorInstances_)if(instance){
        // The last pass can write back to ingress once its input is scratch.
        // A single standalone pass uses one GPU CopyResource after dispatch.
        auto* target=(colorOrdinal+1==additionalColorActiveCount_&&colorOrdinal>0)?srcRgba_.Get():colorScratch_[colorOrdinal%2].Get();
        instance->createViews(context_.device(),stager_,colorInput,target);
        colorInput=target;++colorOrdinal;
    }
    if (viewsUav) makeUav(context_.device(), workRgba_.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, cpu(blitPass_, 1));
    auto* finalInput=nrEnabled_&&desc_.finalNrAfterSr()?residualRgba_.Get():(preNrColorOutput_?preNrColorOutput_:workRgba_.Get());
    if(!tailPasses_.empty()){
        finalInput=chainSlotViews(tailPasses_,finalInput,"tail");
        tailColorOutput_=finalInput;
    }
    if (viewsTex) stagedSrv(finalInput, DXGI_FORMAT_R16G16B16A16_FLOAT, blitPass_, 2);
    if (viewsUav) makeUav(context_.device(), videoFrame_[0].Get(), outputFormat(), cpu(blitPass_, 3));
    if (viewsUav) makeUav(context_.device(), videoFrame_[1].Get(), outputFormat(), cpu(blitPass_, 4));
    if (viewsTex) stagedSrv(nvofInB_.Get(), DXGI_FORMAT_B8G8R8A8_UNORM, blitPass_, 5);
    if (viewsUav) makeUav(context_.device(), nvofInA_.Get(), DXGI_FORMAT_B8G8R8A8_UNORM, cpu(blitPass_, 6));
    if (viewsTex) stagedSrv(videoFrame_[0].Get(), outputFormat(), blitPass_, 7);
    if (viewsTex) stagedSrv(videoFrame_[1].Get(), outputFormat(), blitPass_, 8);
    if (viewsUav) makeUav(context_.device(), nvofInB_.Get(), DXGI_FORMAT_B8G8R8A8_UNORM, cpu(blitPass_, 9));
    if (viewsTex) stagedSrv(genFrame_[0].Get(), outputFormat(), blitPass_, 10);
    if (viewsTex) stagedSrv(genFrame_[1].Get(), outputFormat(), blitPass_, 13);
    if (viewsTex) stagedSrv(videoFrame_[0].Get(), outputFormat(), blitPass_, 11);
    if (viewsTex) stagedSrv(videoFrame_[1].Get(), outputFormat(), blitPass_, 12);

    // Densify pass views: 0=rawFlow SRV(int2) 1=cost SRV(uint)
    // 2=previous RGB,3=current RGB,4=AMD SCD;5=flow UAV,6=confidence UAV.
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC rf{};
        rf.Format = DXGI_FORMAT_R16G16_SINT;
        rf.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        rf.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        rf.Texture2D.MostDetailedMip = 0;
        rf.Texture2D.MipLevels = 1;
        rf.Texture2D.PlaneSlice = 0;
        rf.Texture2D.ResourceMinLODClamp = 0.0f;
        if (viewsTex) stager_.stageSrv(nvofRawTex_.Get(), &rf, densifyPass_.heap.Get(), 0);
        D3D12_SHADER_RESOURCE_VIEW_DESC rc{};
        rc.Format = DXGI_FORMAT_R8_UINT;
        rc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        rc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        rc.Texture2D.MostDetailedMip = 0;
        rc.Texture2D.MipLevels = 1;
        rc.Texture2D.PlaneSlice = 0;
        rc.Texture2D.ResourceMinLODClamp = 0.0f;
        if (viewsTex) stager_.stageSrv(nvofCostTex_.Get(), &rc, densifyPass_.heap.Get(), 1);
        if(viewsTex){stagedSrv(nvofInA_.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,densifyPass_,2);stagedSrv(nvofInB_.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,densifyPass_,3);}
        if(viewsTex){rc.Format=DXGI_FORMAT_R32_UINT;stager_.stageSrv(nullptr,&rc,densifyPass_.heap.Get(),4);}
        D3D12_UNORDERED_ACCESS_VIEW_DESC uf{};
        uf.Format = DXGI_FORMAT_R16G16_FLOAT;
        uf.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        context_.device()->CreateUnorderedAccessView(flowTex_.Get(), nullptr, &uf, cpu(densifyPass_, 5));
        D3D12_UNORDERED_ACCESS_VIEW_DESC uc{};
        uc.Format = DXGI_FORMAT_R8_UNORM;
        uc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        context_.device()->CreateUnorderedAccessView(confTex_.Get(), nullptr, &uc, cpu(densifyPass_, 6));
    }
    if(exclusionPass_.heap){
        const unsigned outputs=desc_.exclusion.enabled?kOutputPoolSlots:2;
        for(unsigned output=0;output<outputs;++output){
            auto* enhanced=output<2?videoFrame_[output].Get():genFrame_[output-2].Get();
            auto* destination=output<2&&exclusionVideo_[output]?exclusionVideo_[output].Get():exclusionScratch_.Get();
            for(unsigned raw=0;raw<2;++raw){
                const unsigned base=(output*2+raw)*6;
                if(viewsTex){
                    stagedSrv(enhanced,outputFormat(),exclusionPass_,base);
                    stagedSrv(sourceReferences_[raw].Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,exclusionPass_,base+1);
                    stagedSrv(videoFrame_[output<2?1-raw:raw].Get(),outputFormat(),exclusionPass_,base+2);
                    stagedSrv(hudProtect_?hudProtect_->mask(raw):nullptr,DXGI_FORMAT_R8G8B8A8_UNORM,exclusionPass_,base+3);
                }
                if(viewsUav){
                    makeUav(context_.device(),destination,outputFormat(),cpu(exclusionPass_,base+4));
                    makeUav(context_.device(),destination,outputFormat(),cpu(exclusionPass_,base+5));
                }
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// process: the per-frame chain (verbatim from the probe lambda).
// ---------------------------------------------------------------------------

// Custom (P5): copy the enhancement layer luma plane into its own texture. The EL
// arrives as a CPU frame (software decode) at half the base resolution, so this is
// one row-wise copy per frame; no parity slot is needed because the upload and the
// dispatch that reads it are submitted in the same command list.
bool EnhanceGraph::uploadElLuma(ID3D12GraphicsCommandList* list, const AVFrame* frame) {
    if (list == nullptr || frame == nullptr || frame->data[0] == nullptr) return false;
    const auto w = uint32_t(frame->width), h = uint32_t(frame->height);
    if (w == 0 || h == 0) return false;
    if (!elLumaTexture_ || elLumaW_ != w || elLumaH_ != h) {
        elLumaTexture_ = makeTexture(context_.device(), w, h, DXGI_FORMAT_R16_UINT, false);
        if (!elLumaTexture_) return false;
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = uint64_t(w) * 2ull * h;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_UNKNOWN;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(context_.device()->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&elLumaUpload_)))) {
            elLumaTexture_.Reset();
            return false;
        }
        elLumaW_ = w;
        elLumaH_ = h;
        framedoubler::log::info("dovi-el-gpu", std::format("enhancement layer texture {}x{} r16_uint", w, h));
    }
    const uint32_t srcPitch = uint32_t(frame->linesize[0]);
    const uint32_t dstPitch = w * 2u;
    void* mapped = nullptr;
    if (FAILED(elLumaUpload_->Map(0, nullptr, &mapped)) || mapped == nullptr) return false;
    for (uint32_t y = 0; y < h; ++y)
        std::memcpy(static_cast<uint8_t*>(mapped) + size_t(y) * dstPitch,
                    frame->data[0] + size_t(y) * srcPitch, dstPitch);
    elLumaUpload_->Unmap(0, nullptr);
    tracker_.transition(list, elLumaTexture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = elLumaTexture_.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = elLumaUpload_.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R16_UINT;
    src.PlacedFootprint.Footprint.Width = w;
    src.PlacedFootprint.Footprint.Height = h;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = dstPitch;
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    tracker_.transition(list, elLumaTexture_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    return true;
}

bool EnhanceGraph::uploadElChroma(ID3D12GraphicsCommandList* list, const AVFrame* frame) {
    if (list == nullptr || frame == nullptr || frame->data[1] == nullptr || frame->data[2] == nullptr) return false;
    const auto w = uint32_t((frame->width + 1) / 2), h = uint32_t((frame->height + 1) / 2);
    if (w == 0 || h == 0) return false;
    if (!elChromaTexture_ || elChromaW_ != w || elChromaH_ != h) {
        elChromaTexture_ = makeTexture(context_.device(), w, h, DXGI_FORMAT_R16G16_UINT, false);
        if (!elChromaTexture_) return false;
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = uint64_t(w) * 4ull * h;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_UNKNOWN;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(context_.device()->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&elChromaUpload_)))) {
            elChromaTexture_.Reset();
            return false;
        }
        elChromaW_ = w;
        elChromaH_ = h;
        framedoubler::log::info("dovi-el-gpu", std::format("enhancement layer chroma texture {}x{} r16g16_uint", w, h));
    }
    const uint32_t dstPitch = w * 4u;
    void* mapped = nullptr;
    if (FAILED(elChromaUpload_->Map(0, nullptr, &mapped)) || mapped == nullptr) return false;
    for (uint32_t y = 0; y < h; ++y) {
        const auto* srcU = reinterpret_cast<const uint16_t*>(frame->data[1] + size_t(y) * size_t(frame->linesize[1]));
        const auto* srcV = reinterpret_cast<const uint16_t*>(frame->data[2] + size_t(y) * size_t(frame->linesize[2]));
        auto* row = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(mapped) + size_t(y) * dstPitch);
        for (uint32_t x = 0; x < w; ++x) {
            row[x * 2 + 0] = srcU[x];
            row[x * 2 + 1] = srcV[x];
        }
    }
    elChromaUpload_->Unmap(0, nullptr);
    tracker_.transition(list, elChromaTexture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = elChromaTexture_.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = elChromaUpload_.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R16G16_UINT;
    src.PlacedFootprint.Footprint.Width = w;
    src.PlacedFootprint.Footprint.Height = h;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = dstPitch;
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    tracker_.transition(list, elChromaTexture_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    return true;
}

bool EnhanceGraph::uploadElCurve(ID3D12GraphicsCommandList* list) {
    constexpr uint32_t kWidth = uint32_t(kDoviP7Components * kDoviP7CurveVec4);
    constexpr uint32_t kHeight = 1;
    if (!elCurveTexture_) {
        elCurveTexture_ = makeTexture(context_.device(), kWidth, kHeight, DXGI_FORMAT_R32G32B32A32_FLOAT, false);
        if (!elCurveTexture_) return false;
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = uint64_t(kWidth) * 16ull * kHeight;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_UNKNOWN;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(context_.device()->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&elCurveUpload_)))) {
            elCurveTexture_.Reset();
            return false;
        }
    }
    float packed[kDoviP7Components * kDoviP7CurveVec4][4] = {};
    for (int c = 0; c < kDoviP7Components; ++c)
        for (int v = 0; v < kDoviP7CurveVec4; ++v)
            for (int k = 0; k < 4; ++k) packed[c * kDoviP7CurveVec4 + v][k] = p7Curve_[c][v][k];
    void* mapped = nullptr;
    if (FAILED(elCurveUpload_->Map(0, nullptr, &mapped)) || mapped == nullptr) return false;
    std::memcpy(mapped, packed, sizeof(packed));
    elCurveUpload_->Unmap(0, nullptr);
    tracker_.transition(list, elCurveTexture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = elCurveTexture_.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = elCurveUpload_.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    src.PlacedFootprint.Footprint.Width = kWidth;
    src.PlacedFootprint.Footprint.Height = kHeight;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = kWidth * 16u;
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    tracker_.transition(list, elCurveTexture_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    return true;
}

void EnhanceGraph::composeExclusion(ID3D12GraphicsCommandList* list,unsigned output,unsigned rawParity,bool historyValid) {
    if(!desc_.exclusion.enabled)return;
    const bool generated=output>=2;
    auto* enhanced=generated?genFrame_[output-2].Get():videoFrame_[output].Get();
    auto* destination=!generated&&exclusionVideo_[output]?exclusionVideo_[output].Get():exclusionScratch_.Get();
    auto* original=sourceReferences_[rawParity].Get();
    auto* held=videoFrame_[generated?rawParity:1-rawParity].Get();
    const unsigned flags=(generated?2u:0u)|4u|(historyValid?16u:0u);
    constexpr auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    constexpr auto write=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    constexpr auto common=D3D12_RESOURCE_STATE_COMMON;
    tracker_.transition(list,enhanced,read);
    tracker_.transition(list,original,read);
    if(historyValid)tracker_.transition(list,held,read);
    tracker_.transition(list,destination,write);
    float constants[28]={uintBits(workW_),uintBits(workH_),desc_.exclusion.featherPixels,
        hdr10Output()?2.f:desc_.hdrOutput?1.f:0.f,desc_.hdrOutput&&!desc_.hdrInput?203.f/80.f:1.f,
        outputDitherStep(),uintBits(flags),uintBits(engine::exclusionModes(desc_.exclusion))};
    for(unsigned i=0;i<4;++i){
        const auto region=engine::protectionConstants(desc_.exclusion.regions[i]);
        std::copy(region.begin(),region.end(),constants+8+i*4);
    }
    const auto base=(output*2+rawParity)*6;
    exclusionPass_.bind(list,constants,gpuHandleOf(exclusionPass_,base).ptr,gpuHandleOf(exclusionPass_,base+4).ptr);
    list->Dispatch((workW_+15)/16,(workH_+15)/16,1);
    if(generated){
        tracker_.transition(list,destination,D3D12_RESOURCE_STATE_COPY_SOURCE);
        tracker_.transition(list,enhanced,D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(enhanced,destination);
    }
    tracker_.transition(list,enhanced,common);
    tracker_.transition(list,destination,common);
    tracker_.transition(list,original,common);
    if(historyValid)tracker_.transition(list,held,common);
}

bool EnhanceGraph::process(const AVFrame* frame, double ptsMs, bool reset, FrameOutputs& out, uint64_t sourceFrameId, const ColorDescription* color, const HardwareSurfaceInput* hardwareSurface, bool retainReferences, const FgAdmission& admitFg, unsigned previewMultiplier, bool pausedResidualRefresh, const std::function<void()>& previewCheckpoint, const AVFrame* doviEl, const DoviP7Constants* doviP7)
{
    doviElFrame_ = doviEl;   // Custom (P5): borrowed for this frame only
    p7Ready_ = doviP7 != nullptr && doviP7->ready;
    if (p7Ready_) {
        std::memcpy(p7Params_, doviP7->params, sizeof(p7Params_));
        std::memcpy(p7Curve_, doviP7->curve, sizeof(p7Curve_));
    }
    retainReferences=retainReferences||desc_.exclusion.enabled;
    if(retainReferences)retainReferences=ensureComparisonReferences();
    else comparisonReferenceAllocationFailed_=false;
    reset=reset||nrAutoResetPending_;nrAutoResetPending_=false;
    frameFlowValid_=false;
    // Whole-chain duplicate reuse failed the unchanged-output experiment.
    // This narrower path only handles repeated edits of the SAME paused
    // frame, after one complete reset evaluation under this configuration.
    const bool pausedEligible=pausedResidualRefresh&&reset&&context_.adapter().isNvidia&&nrEnabled_&&nrInstances_.size()==1&&
        !nrInstances_[0]->temporalEnabled&&!nrInstances_[0]->stabilised&&
        desc_.nrRuntime==engine::NrRuntime::Original&&!desc_.enableSr&&!desc_.enableFg&&
        !srEnabled_&&!fgEnabled_&&!desc_.videoHdr.enabled&&!desc_.hdrInput&&!desc_.hdrOutput&&
        !colorGradeActive()&&!tailColorActiveCount_&&!preNrColorActiveCount_&&
        !preSrColorActiveCount_&&!interNrColorActiveCount_&&!slotPassesActive()&&!desc_.exclusion.enabled&&desc_.nrHoldStrength==0&&
        (!hardwareSurface||!hardwareSurface->present())&&
        !GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_DISABLE_PAUSED_NR_RESIDUAL_REUSE",nullptr,0);
    const bool reusePausedNr=pausedEligible&&pausedNrCacheValid_&&pausedNrResidualOnly_&&
        frame==pausedNrFrame_&&sourceFrameId==pausedNrSourceId_&&ptsMs==pausedNrPts_;
    if(pausedResidualRefresh&&realFrameIndex_<3)log::info("paused-nr-cache",std::format("event=eligibility eligible={} valid={} residualOnly={} sameFrame={} sameId={} samePts={} layers={} temporal={} stabilised={} sr={} fg={} color={} hdr={} hold={} applied={}",pausedEligible,pausedNrCacheValid_,pausedNrResidualOnly_,frame==pausedNrFrame_,sourceFrameId==pausedNrSourceId_,ptsMs==pausedNrPts_,nrInstances_.size(),nrInstances_.empty()?false:nrInstances_[0]->temporalEnabled,nrInstances_.empty()?false:nrInstances_[0]->stabilised,srEnabled_,fgEnabled_,colorGradeActive(),desc_.hdrWorking(),desc_.nrHoldStrength,bool(lastAppliedSettings_)));
    pausedNrCacheValid_=false; // Every failure path remains an invalid cache.
    diagnostics::CpuStallTrace cpuTrace("graph-cpu-stall",sourceFrameId,30.0);
    failedBackend_=engine::FailedBackend::Infrastructure;
    out = FrameOutputs{};
    out.ptsMs = ptsMs;
    if(!sourceFrameId)sourceFrameId=realFrameIndex_+1;
    // The per-frame diagnostic context is only consumed when a warning or
    // error is logged; reuse one member event and refresh the cheap fields
    // (the string members are set once per graph, sweep 2026-09-22 A4).
    diagnostics::DiagnosticEvent& diagnostic=frameDiagnostic_;
    if(diagnostic.stage.empty()){diagnostic.stage="frame";diagnostic.runtimeHash="unverified-user-replaceable";}
    diagnostic.identity={epoch_+uint64_t(reset),desc_.settingsRevision,sourceFrameId};diagnostic.batch=realFrameIndex_+1;
    diagnostic.resolution.source={srcW_,srcH_};diagnostic.resolution.base={workW_,workH_};diagnostic.resolution.nr={nrW_,nrH_};diagnostic.resolution.flow={nvofW_,nvofH_};diagnostic.resolution.fg=diagnostic.resolution.output={workW_,workH_};
    if(diagnosticFlowPerf_!=actualFlowPerf()){diagnosticFlowPerf_=actualFlowPerf();diagnostic.flowApplied=std::to_string(diagnosticFlowPerf_);}
    if(diagnostic.fallbackReason!=mvecSource_)diagnostic.fallbackReason=mvecSource_;
    Logger::diagnosticContext(diagnostic);
    static const bool graphOff = GetEnvironmentVariableW(L"FRAMEDOUBLER_GRAPH_OFF", nullptr, 0) != 0;
    const bool captureWarmup=captureWarmupHeap_!=nullptr;
    if ((!frame&&!captureWarmup)||!initialized_||!std::isfinite(ptsMs)) return false;
    // Reject before CPU plane access, swscale, or command-slot acquisition.
    // Source-side resize handling must rebuild the graph before submitting a
    // new extent; all upload sizes/strides still belong to this graph's extent.
    if (!captureWarmup&&(frame->width <= 0 || frame->height <= 0 || uint32_t(frame->width) != srcW_ || uint32_t(frame->height) != srcH_ || !av_pix_fmt_desc_get(static_cast<AVPixelFormat>(frame->format)))) {
        framedoubler::log::error("graph", std::format("frame contract rejected: expected={}x{} actual={}x{} format={}", srcW_, srcH_, frame->width, frame->height, frame->format));
        return false;
    }
    const auto resolved=captureWarmup?ColorDescription{}:resolveFrameColor(*frame,color?*color:ColorDescription{});
    lastSourceColor_=resolved;
    if(resolved.isHdrPath()&&!desc_.hdrOutput&&!toneMapPeakNits_){
        const auto peak=hdrToneMapPeak(resolved);toneMapPeakNits_=peak.nits;
        log::info("hdr-tone-map",std::format("method=BT2390-luminance sourcePeakNits={} peakSource={} targetPeakNits=203 blackNits=0 gamut=neutral-ray-soft-knee staticPerGraph=1",peak.nits,peak.source));
    }
    if(!captureWarmup&&desc_.hdrInput&&!resolved.isHdrPath()){
        framedoubler::log::error("hdr","HDR source transfer changed to SDR; reopen/rebuild required");return false;
    }
    if(resolved.matrix==YuvMatrix::BT2020CL){framedoubler::log::error("graph","BT.2020 constant-luminance requires a dedicated conversion; refusing NCL substitution");return false;}
    if(resolved.isHdrPath()&&!resolved.scRgb&&(resolved.matrix!=YuvMatrix::BT2020NCL||resolved.primaries!=ColorPrimaries::BT2020)){
        framedoubler::log::error("hdr","Unsupported PQ/HLG colorimetry: requires signaled/fallback BT2020 NCL and BT2020 primaries");return false;
    }
    if(!captureWarmup&&(reset||!realFrameIndex_))framedoubler::log::info("color",std::format("range={} assumed={} matrix={} assumed={} transfer={} assumed={} display709={} preserveSdrCodes={} workingTransfer={}",int(resolved.range),resolved.rangeAssumed,int(resolved.matrix),resolved.matrixAssumed,int(resolved.transfer),resolved.transferAssumed,resolved.displayReferred709,resolved.preserveSdrCodeValues,workingTransferCode(resolved)));
    if(resolved.isHdrPath()&&!resolved.scRgb&&(reset||!realFrameIndex_)){
        framedoubler::log::info("hdr-route",std::format("input={} range={} matrix=BT2020-NCL primaries=BT2020 decode={} working={} output={} toneMap={} hdrReferenceWhiteNits=203 hlgReferencePeakNits=1000; SDR workingTransfer field is unused for PQ/HLG",
            resolved.transfer==TransferFunction::HLG?"HLG":"PQ",resolved.range==ColorRange::Full?"full":"limited",
            resolved.transfer==TransferFunction::HLG?"inverse-OETF+OOTF-gamma1.2":"ST2084-EOTF-absolute-nits",
            desc_.hdrWorking()?"linear-BT709-scRGB-1=80nits":"linear-BT709-SDR-relative",
            hdr10Output()?"PQ-BT2020-RGB10":desc_.hdrOutput?"scRGB-FP16":"sRGB-RGB8",
            desc_.hdrOutput?"none":"BT2390-luminance+neutral-ray-gamut-compression"));
    }
    const bool gpuRgb=frame&&desc_.rgbInput&&frame->format==AV_PIX_FMT_D3D11&&hardwareSurface&&hardwareSurface->present();
    if(resolved.scRgb&&(!gpuRgb||resolved.transfer!=TransferFunction::Linear||resolved.primaries!=ColorPrimaries::BT709||hardwareSurface->texture->GetDesc().Format!=DXGI_FORMAT_R16G16B16A16_FLOAT))return false;
    const bool packedHdr=desc_.packedInput==6||desc_.packedInput==7||desc_.packedInput==8;
    if (resolved.isHdrPath()&&(!desc_.hdrInput||(!resolved.scRgb&&desc_.rgbInput)||desc_.yuy2Input||(desc_.packedInput&&!packedHdr))) {
        framedoubler::log::error("graph", "HDR input requires an explicit YUV HDR contract; RGB/YUY2 HDR ingress is unsupported"); return false;
    }
    if(std::abs(ptsMs)>9e13){framedoubler::log::error("timeline","PTS outside representable range");return false;}
    if(prevValid_&&(std::llround(ptsMs*10000)-std::llround(prevPtsMs_*10000)<4||ptsMs-prevPtsMs_>1000)){
        out.detectedReset=ResetReason::PtsDiscontinuity;
        reset=true;framedoubler::log::info("timeline","non-monotonic or discontinuous PTS; atomic history reset");
    }
    if (reset) { prevValid_ = false; scene_.reset(); sceneLastSourceId_=0; previousLuma_.clear();cadence_.reset(); }

    const uint32_t parity = static_cast<uint32_t>(realFrameIndex_ % 2);
    if(!realLeases_[parity].expired()||!generatedLeases_[parity].expired()){
        framedoubler::log::error("frame-pool",std::format("slot={} still leased; refusing overwrite, batch={}",parity,realFrameIndex_+1));return false;
    }
    for(unsigned i=parity;i<kGeneratedPoolSlots;i+=2)if(!generatedLeases_[i].expired()){framedoubler::log::error("frame-pool","generated subframe still leased; refusing overwrite");return false;}
    if (graphOff) {
        prevPtsMs_ = ptsMs;
        prevValid_ = true;
        ++realFrameIndex_;
        out.realFrameIndex = realFrameIndex_;
        out.videoSlot = parity;
        out.passthrough = true;
        return true;
    }
    uint32_t slot = 0;
    cpuTrace.mark("validate");
    if (uploadFences_[parity] && !context_.waitForFenceValue(uploadFences_[parity])) return false;
    // Presentation returns the shared output to COMMON before this parity
    // can be written again. Direct graph callers also need the GPU dependency.
    if(presentationFences_[parity]){
        const HRESULT hr=ring_->queue()->Wait(presentationFences_[parity].Get(),presentationValues_[parity]);
        if(FAILED(hr)){framedoubler::log::error("graph",std::format("presentation handoff wait hr=0x{:X}",unsigned(hr)));return false;}
    }
    hardwareInputFrames_[parity].reset();
    // Set when this frame's own upload buffer feeds the GPU copy (see
    // CaptureUploadFrame.h); its read fence is recorded after submission.
    CaptureUploadFrame* gpuDirectFrame=nullptr;
    if(frame&&(frame->format==AV_PIX_FMT_D3D12||frame->format==AV_PIX_FMT_D3D11)){
        auto* retained=av_frame_clone(frame);
        if(!retained)return false;
        hardwareInputFrames_[parity]=std::shared_ptr<AVFrame>(retained,[](AVFrame* value){av_frame_free(&value);});
    }
    Status st = Status::Ok;

    // 1. Source NV12: D3D12VA texture directly (GPU) or CPU upload.
    ID3D12Resource* nv12Texture = nullptr;
    ID3D12GraphicsCommandList* list = ring_->acquireNext(slot, st);
    if (list == nullptr) { framedoubler::log::error("graph", "ring acquire"); return false; }
    // The ring handed this slot out after its fence: the face status it carried is ready.
    if(faceTracker_)faceTracker_->collect(slot);
    cpuTrace.mark("acquire");
    if(!captureWarmup)gpuTimer_.frame({epoch_,desc_.settingsRevision,realFrameIndex_+1},ring_->fence());
    gpuTimer_.mark(list,GpuStage::Color);

    // Both CPU source layouts feed the same bounded scene/cadence history.
    auto analyzeLuma = [&](std::vector<uint8_t>& sample) {
        auto& hist=lumaHistogram_;std::fill(hist.begin(),hist.end(),0.0);double sad=0;
        for(auto v:sample)hist[v]+=1.0/sample.size();
        if(previousLuma_.size()==sample.size())for(size_t i=0;i<sample.size();++i)sad+=std::abs(int(sample[i])-int(previousLuma_[i]))/(255.0*sample.size());
        cadence_.observe(ptsMs,sad,previousLuma_.size()==sample.size());
        out.measuredContentRate=cadence_.confirmedRate(desc_.contentRate);
        if(cadence_.conflicts(desc_.contentRate)&&realFrameIndex_%60==0)framedoubler::log::warn("cadence","requested content-rate identification conflicts with observed motion; preserving source timestamps");
        // This sample once also marked a pair a duplicate (SAD < 0.0001) and
        // discarded its generated frame after it was computed. 64x36 points
        // miss small real changes the whole-picture dedup keeps (PictureCompare.h):
        // a still screen ran at 30 real + 15 generated fps (field log 2026-11-02),
        // and a pair of equal pictures generates an equal picture anyway.
        // Source ids advance per received/decoded frame, including frames the
        // engine skipped or the capture mailbox replaced; normalise by that step.
        const uint64_t sourceStep=sceneLastSourceId_&&sourceFrameId>sceneLastSourceId_?sourceFrameId-sceneLastSourceId_:1;
        sceneLastSourceId_=sourceFrameId;
        const auto analysis=scene_.analyze(realFrameIndex_,hist,sad,static_cast<uint64_t>(std::max(0.0,ptsMs)*1000),sourceStep);
        if(analysis.isSceneCut||analysis.isCadenceBreak){
            if(out.detectedReset==ResetReason::None)out.detectedReset=analysis.isSceneCut?ResetReason::SceneCut:ResetReason::CadenceBreak;
            reset=true;prevValid_=false;if(analysis.isSceneCut)++metrics_.sceneCutCount;
            framedoubler::log::info("scene",std::format("history boundary frame={} ptsMs={} cutCandidate={} cadenceBreak={} sad={} histogramDistance={}",
                realFrameIndex_,ptsMs,analysis.isSceneCut,analysis.isCadenceBreak,analysis.sadScore,analysis.histogramDistance));
        }
        std::swap(previousLuma_,sample);
    };

    if(captureWarmup){
        // The conversion below writes an owned texture without a source lease.
    }else if(gpuRgb){
        auto* texture=hardwareSurface->texture;const auto td=texture->GetDesc();
        if(td.Width!=srcW_||td.Height!=srcH_||(td.Format!=DXGI_FORMAT_B8G8R8A8_UNORM&&td.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT))return false;
        if(hardwareSurface->waitFence&&FAILED(ring_->queue()->Wait(hardwareSurface->waitFence,hardwareSurface->waitValue)))return false;
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=td.Format;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
        stager_.stageSrv(texture,&srv,rgbPass_.heap.Get(),3+parity);
        tracker_.transition(list,texture,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }else if(desc_.rgbInput||desc_.yuy2Input||desc_.packedInput){
        const bool packed=desc_.packedInput!=0;
        if(packed?frame->format!=packedIngressFormat(desc_.packedInput):(desc_.yuy2Input?frame->format!=AV_PIX_FMT_YUYV422:(frame->format!=AV_PIX_FMT_RGBA&&frame->format!=AV_PIX_FMT_BGRA&&frame->format!=AV_PIX_FMT_RGB0&&frame->format!=AV_PIX_FMT_BGR0))){
            framedoubler::log::error("graph",std::format("direct capture input contract mismatch packing={} frameFormat={}",desc_.packedInput,int(frame->format)));return false;
        }
        const unsigned ingressRowBytes=packed?packedIngressRowBytes(desc_.packedInput,srcW_):srcW_*(desc_.yuy2Input?2:4);
        if(frame->width!=int(srcW_)||frame->height!=int(srcH_)||!frame->data[0]||std::abs(int64_t(frame->linesize[0]))<int64_t(ingressRowBytes))return false;
        const unsigned ingressTexels=packed?packedIngressTexels(desc_.packedInput,srcW_):desc_.yuy2Input?srcW_/2:srcW_;
        // Live capture frame already in an upload buffer of this device
        // (CaptureUploadFrame.h): the GPU copies from the frame's own buffer.
        if(auto* upload=(packed||desc_.yuy2Input)?captureUploadFrame(frame):nullptr;upload&&upload->direct&&upload->proxyValid&&upload->planes==1&&
           upload->device.Get()==context_.device()&&frame->data[0]==upload->mapped&&upload->width==srcW_&&upload->height==srcH_&&
           upload->pitch>=ingressTexels*4&&upload->pixelBytes==(packed&&desc_.packedInput>=6?4u:packed&&desc_.packedInput==1?3u:2u))gpuDirectFrame=upload;
        if(!gpuDirectFrame)for(uint32_t y=0;y<srcH_;++y){
            auto* dst=mappedRgb_[parity]+y*rgbPitch_;const auto* src=frame->data[0]+ptrdiff_t(y)*frame->linesize[0];
            if(packed||desc_.yuy2Input||frame->format==AV_PIX_FMT_RGBA)std::memcpy(dst,src,size_t(ingressRowBytes));
            else for(uint32_t x=0;x<srcW_;++x){
                const bool bgr=frame->format==AV_PIX_FMT_BGRA||frame->format==AV_PIX_FMT_BGR0;
                dst[x*4]=src[x*4+(bgr?2:0)];dst[x*4+1]=src[x*4+1];dst[x*4+2]=src[x*4+(bgr?0:2)];
                dst[x*4+3]=(frame->format==AV_PIX_FMT_BGRA)?src[x*4+3]:255;
            }
        }
        if(!desc_.stillImage){
            auto& sample=lumaSample_;sample.clear();sample.reserve(64*36);
            const bool bgr=frame->format==AV_PIX_FMT_BGRA||frame->format==AV_PIX_FMT_BGR0;
            // Upload-backed frames carry the same 64x36 pixels, sampled by the
            // capture callback; the write-combined buffer is never read here.
            const uint8_t* sampleData=gpuDirectFrame?gpuDirectFrame->proxy:frame->data[0];
            const ptrdiff_t samplePitch=gpuDirectFrame?ptrdiff_t(gpuDirectFrame->proxyPitch()):ptrdiff_t(frame->linesize[0]);
            for(unsigned y=0;y<36;++y)for(unsigned x=0;x<64;++x){
                const unsigned sx=gpuDirectFrame?x:x*srcW_/64,sy=gpuDirectFrame?y:y*srcH_/36;
                if(packed)sample.push_back(packedIngressLuma(sampleData,samplePitch,desc_.packedInput,sx,sy));
                else{const auto* p=sampleData+ptrdiff_t(sy)*samplePitch+sx*(desc_.yuy2Input?2:4);
                    sample.push_back(desc_.yuy2Input?p[0]:uint8_t((54*unsigned(p[bgr?2:0])+183*unsigned(p[1])+19*unsigned(p[bgr?0:2])+128)>>8));}
            }
            analyzeLuma(sample);
        }
        tracker_.transition(list,rgbTex_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=rgbTex_.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource=gpuDirectFrame?gpuDirectFrame->resource.Get():upRgb_[parity].Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UNORM,ingressTexels,srcH_,1,gpuDirectFrame?gpuDirectFrame->pitch:UINT(rgbPitch_)};
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        tracker_.transition(list,rgbTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    } else if (frame->format == AV_PIX_FMT_D3D12 || frame->format == AV_PIX_FMT_D3D11) {
        // Two hardware sources feed the same import: D3D12VA hands the surface
        // over inside the AVFrame, D3D11VA through the packet (NT-handle shared
        // texture + D3D11 fence). Both become one NV12/P010 D3D12 texture plus
        // one GPU-side wait; the shader samples by texel index inside the
        // visible extent, so decoder allocation padding is never read.
        ID3D12Fence* waitFence = nullptr;
        uint64_t waitValue = 0;
        UINT nv12Slice = 0;
        if (frame->format == AV_PIX_FMT_D3D12) {
            auto* d3dFrame = reinterpret_cast<AVD3D12VAFrame*>(frame->data[0]);
            if (d3dFrame == nullptr || d3dFrame->texture == nullptr) {
                framedoubler::log::error("graph", "null d3d12va frame");
                return false;
            }
            nv12Texture = d3dFrame->texture;
            nv12Slice = static_cast<UINT>(d3dFrame->subresource_index);
            waitFence = d3dFrame->sync_ctx.fence;
            waitValue = d3dFrame->sync_ctx.fence_value;
        } else {
            if (hardwareSurface == nullptr || !hardwareSurface->present()) {
                framedoubler::log::error("graph", "d3d11va frame has no hardware surface view");
                return false;
            }
            nv12Texture = hardwareSurface->texture;
            nv12Slice = hardwareSurface->subresourceIndex;
            waitFence = hardwareSurface->waitFence;
            waitValue = hardwareSurface->waitValue;
        }
        if (waitFence != nullptr) {
            if (FAILED(ring_->queue()->Wait(waitFence, waitValue))) {
                framedoubler::log::error("graph", "nv12 fence wait");
                return false;
            }
        }
        const bool isArray = nv12Texture->GetDesc().DepthOrArraySize > 1;
        D3D12_SHADER_RESOURCE_VIEW_DESC lumaSrv{};
        lumaSrv.Format = nv12Texture->GetDesc().Format==DXGI_FORMAT_P010?DXGI_FORMAT_R16_UNORM:DXGI_FORMAT_R8_UNORM;
        lumaSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        lumaSrv.Texture2D.MostDetailedMip = 0;
        lumaSrv.Texture2D.MipLevels = 1;
        lumaSrv.Texture2D.ResourceMinLODClamp = 0.0f;
        if (isArray) {
            lumaSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
            lumaSrv.Texture2DArray.MostDetailedMip = 0;
            lumaSrv.Texture2DArray.MipLevels = 1;
            lumaSrv.Texture2DArray.FirstArraySlice = nv12Slice;
            lumaSrv.Texture2DArray.ArraySize = 1;
            lumaSrv.Texture2DArray.PlaneSlice = 0;
        } else {
            lumaSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            lumaSrv.Texture2D.MostDetailedMip = 0;
            lumaSrv.Texture2D.MipLevels = 1;
            lumaSrv.Texture2D.PlaneSlice = 0;
        }
        // Slots 0/1 remain the CPU-upload views. Hardware views rotate with
        // hardwareInputFrames_/uploadFences_; never overwrite an in-flight SRV.
        stager_.stageSrv(nv12Texture, &lumaSrv, yuvPass_.heap.Get(), 3 + parity * 2);
        D3D12_SHADER_RESOURCE_VIEW_DESC chromaSrv{};
        chromaSrv.Format = nv12Texture->GetDesc().Format==DXGI_FORMAT_P010?DXGI_FORMAT_R16G16_UNORM:DXGI_FORMAT_R8G8_UNORM;
        chromaSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        chromaSrv.Texture2D.MostDetailedMip = 0;
        chromaSrv.Texture2D.MipLevels = 1;
        chromaSrv.Texture2D.ResourceMinLODClamp = 0.0f;
        if (isArray) {
            chromaSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
            chromaSrv.Texture2DArray.MostDetailedMip = 0;
            chromaSrv.Texture2DArray.MipLevels = 1;
            chromaSrv.Texture2DArray.FirstArraySlice = nv12Slice;
            chromaSrv.Texture2DArray.ArraySize = 1;
            chromaSrv.Texture2DArray.PlaneSlice = 1;
        } else {
            chromaSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            chromaSrv.Texture2D.MostDetailedMip = 0;
            chromaSrv.Texture2D.MipLevels = 1;
            chromaSrv.Texture2D.PlaneSlice = 1;
        }
        stager_.stageSrv(nv12Texture, &chromaSrv, yuvPass_.heap.Get(), 4 + parity * 2);
        tracker_.transition(list, nv12Texture, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    } else {
        const auto uploadFormat=desc_.p210Input?AV_PIX_FMT_P210LE:
            desc_.captureBitDepth==16?AV_PIX_FMT_P016:desc_.wideYuvInput()?AV_PIX_FMT_P010:AV_PIX_FMT_NV12;
        if(desc_.p210Input&&frame->format!=uploadFormat){
            framedoubler::log::error("graph","P210 graph received a different pixel format");return false;
        }
        const auto chromaRows=desc_.chromaHeight(srcH_);
        const bool sameLayout=frame->format==uploadFormat;
        const unsigned sampleBytes=desc_.wideYuvInput()?2u:1u;
        const bool directUpload=sameLayout||(!desc_.wideYuvInput()&&(frame->format==AV_PIX_FMT_YUV420P||frame->format==AV_PIX_FMT_YUVJ420P));
        uint8_t* planes[4] = { directUpload?mappedLuma_[parity]:nv12Buf_.data(), directUpload?mappedChroma_[parity]:nv12Buf_.data() + lumaSize_ };
        const int strides[4] = { static_cast<int>(lumaPitch_), static_cast<int>(chromaPitch_) };
        // Live capture frame already in an upload buffer of this device: no
        // CPU copy at all, the GPU copies from the frame's own buffer.
        if(auto* upload=sameLayout?captureUploadFrame(frame):nullptr;upload&&upload->direct&&upload->proxyValid&&upload->device.Get()==context_.device()&&
           frame->data[0]==upload->mapped&&upload->width==srcW_&&upload->height==srcH_&&upload->planes==2&&upload->pixelBytes==sampleBytes)gpuDirectFrame=upload;
        if(gpuDirectFrame){
        }else if(sameLayout){
            // Native semiplanar capture already matches the upload textures.
            // Copy rows once, preserving every code value and signed stride.
            const size_t rowBytes[2]={size_t(srcW_)*sampleBytes,size_t((srcW_+1)/2)*2*sampleBytes};
            const unsigned rows[2]={srcH_,chromaRows};
            for(unsigned plane=0;plane<2;++plane){
                const auto pitch=int64_t(frame->linesize[plane]);
                if(!frame->data[plane]||uint64_t(pitch<0?-pitch:pitch)<rowBytes[plane]){
                    framedoubler::log::error("color","Invalid native YUV plane or row stride");return false;
                }
            }
            for(unsigned plane=0;plane<2;++plane){
                // Capture frames are allocated with the upload pitch: copy the
                // whole plane in one streaming memcpy (all but the last row's
                // padding is a superset of rowBytes).
                if(frame->linesize[plane]==int(strides[plane])&&rows[plane]>1)
                    std::memcpy(planes[plane],frame->data[plane],size_t(strides[plane])*(rows[plane]-1)+rowBytes[plane]);
                else for(unsigned y=0;y<rows[plane];++y)
                    std::memcpy(planes[plane]+size_t(y)*strides[plane],frame->data[plane]+ptrdiff_t(y)*frame->linesize[plane],rowBytes[plane]);
            }
        }else{
        nv12Ctx_ = sws_getCachedContext(nv12Ctx_, frame->width, frame->height,
            static_cast<AVPixelFormat>(frame->format),
            frame->width, frame->height, uploadFormat, SWS_POINT,
            nullptr, nullptr, nullptr);
        if (nv12Ctx_ == nullptr) { framedoubler::log::error("graph", "sws"); return false; }
        const int colorSpace=resolved.matrix==YuvMatrix::BT2020NCL?SWS_CS_BT2020:resolved.matrix==YuvMatrix::BT601?SWS_CS_ITU601:SWS_CS_ITU709;
        const int* coefficients=sws_getCoefficients(colorSpace);
        const int full=resolved.range==ColorRange::Full?1:0;
        if(sws_setColorspaceDetails(nv12Ctx_,coefficients,full,coefficients,full,0,1<<16,1<<16)<0)return false;
        if(sws_scale(nv12Ctx_, frame->data, frame->linesize, 0, frame->height, planes, strides)!=frame->height){framedoubler::log::error("color","Software plane conversion failed");return false;}
        }
        // Analyze CPU luma, never write-combined upload memory. The high byte
        // of P010/P016 retains the existing 8-bit scene/cadence proxy exactly.
        const auto* sampleLuma=directUpload?frame->data[0]:planes[0];
        const auto samplePitch=directUpload?ptrdiff_t(frame->linesize[0]):ptrdiff_t(lumaPitch_);
        auto& sample=lumaSample_;sample.clear();sample.reserve(64*36);
        static_assert(CaptureUploadFrame::kProxyWidth==64&&CaptureUploadFrame::kProxyHeight==36);
        // Same 64x36 points, sampled by the capture callback from the driver
        // sample: the upload buffer is write-combined and is never read here.
        if(gpuDirectFrame)for(unsigned i=0;i<64*36;++i)sample.push_back(gpuDirectFrame->proxy[i*sampleBytes+(sampleBytes-1)]);
        else for(unsigned y=0;y<36;++y)for(unsigned x=0;x<64;++x)
            sample.push_back(sampleLuma[ptrdiff_t(y*srcH_/36)*samplePitch+(x*srcW_/64)*sampleBytes+(sampleBytes-1)]);
        analyzeLuma(sample);
        if(!directUpload){for (uint32_t y = 0; y < srcH_; ++y)
            std::memcpy(mappedLuma_[parity] + y * lumaPitch_, planes[0] + y * lumaPitch_, srcW_*(desc_.wideYuvInput()?2:1));
        for (uint32_t y = 0; y < chromaRows; ++y)
            std::memcpy(mappedChroma_[parity] + y * chromaPitch_, planes[1] + y * chromaPitch_, ((srcW_+1)/2)*(desc_.wideYuvInput()?4:2));}
        auto copyPlane = [&](ID3D12Resource* texture, ID3D12Resource* upload,
                             DXGI_FORMAT format, UINT width, UINT height, UINT pitch, UINT64 offset = 0) {
            tracker_.transition(list, texture, D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
            dst.pResource = texture;
            dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            src.pResource = upload;
            src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            src.PlacedFootprint.Offset = offset;
            src.PlacedFootprint.Footprint = {format, width, height, 1, pitch};
            list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        };
        copyPlane(lumaTex_.Get(), gpuDirectFrame?gpuDirectFrame->resource.Get():upLuma_[parity].Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16_UNORM:DXGI_FORMAT_R8_UNORM,
                  srcW_, srcH_, gpuDirectFrame?gpuDirectFrame->pitch:static_cast<UINT>(lumaPitch_));
        copyPlane(chromaTex_.Get(), gpuDirectFrame?gpuDirectFrame->resource.Get():upChroma_[parity].Get(), desc_.wideYuvInput()?DXGI_FORMAT_R16G16_UNORM:DXGI_FORMAT_R8G8_UNORM,
                  (srcW_+1)/2, chromaRows, gpuDirectFrame?gpuDirectFrame->pitch:static_cast<UINT>(chromaPitch_), gpuDirectFrame?gpuDirectFrame->chromaOffset:0);
        tracker_.transition(list, lumaTex_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list, chromaTex_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    if (desc_.stageMark) desc_.stageMark("upload");
    cpuTrace.mark("upload");
    if(previewCheckpoint&&!reset)previewCheckpoint();

    // 2. YUV -> RGBA16F.
    if(colorActive_&&colorDirty_&&!uploadColorTables(list,slot))return false;
    auto convertInput=[&](bool grade, ID3D12Resource* target, UINT uavSlot){
    tracker_.transition(list, target, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    if(captureWarmup){
        const bool packed=desc_.rgbInput||desc_.yuy2Input||desc_.packedInput;
        const auto& pass=packed?rgbPass_:yuvPass_;
        const auto gpu=gpuHandleOf(pass,(packed?1:2)+uavSlot);
        const auto cpu=captureWarmupHeap_->GetCPUDescriptorHandleForHeapStart();
        makeUav(context_.device(),target,target->GetDesc().Format,cpu);
        ID3D12DescriptorHeap* heaps[]={pass.heap.Get()};list->SetDescriptorHeaps(1,heaps);
        constexpr float neutral[]={0.18f,0.18f,0.18f,1.0f};
        list->ClearUnorderedAccessViewFloat(gpu,cpu,target,neutral,0,nullptr);
    }else if(desc_.rgbInput||desc_.yuy2Input||desc_.packedInput){
        float c[12+kColorGradeConstantCount]={uintBits(srcW_),uintBits(srcH_),uintBits(resolved.transfer==TransferFunction::PQ?4u:resolved.transfer==TransferFunction::HLG?5u:workingTransferCode(resolved)),uintBits(resolved.range==ColorRange::Limited?1u:0u),
            resolved.range==ColorRange::Full?0.0f:1.0f,resolved.matrix==YuvMatrix::BT2020NCL?2.0f:resolved.matrix==YuvMatrix::BT601?0.0f:1.0f,resolved.primaries==ColorPrimaries::BT2020?1.0f:0.0f,uintBits(desc_.packedInput)};
        if(desc_.packedInput){
            c[8]=desc_.hdrWorking()?1.f:0.f;c[9]=toneMapPeakNits_;c[10]=203.f;
            c[11]=uintBits(unsigned(resolved.chromaLocation));
            if(desc_.packedInput==8&&resolved.range==ColorRange::Limited&&resolved.fullRangeChroma)c[4]=2.f;
        }else if(desc_.yuy2Input)c[7]=uintBits(unsigned(resolved.chromaLocation));
        if(grade)packColorGradeConstants(colorTables_,c+(desc_.packedInput?12:8));
        if(resolved.scRgb){c[4]=desc_.hdrWorking()?1.f:2.f;c[5]=toneMapPeakNits_;}
        rgbPass_.bind(list,c,gpuHandleOf(rgbPass_,gpuRgb?3+parity:0).ptr,gpuHandleOf(rgbPass_,1+uavSlot).ptr,gpuHandleOf(rgbPass_,8).ptr);
        list->Dispatch((srcW_+15)/16,(srcH_+15)/16,1);
    }else{
        // 0 full range, 1 limited, 2 limited luma with full-range chroma (Elgato non-MK.2 P010).
        float constants[12+kColorGradeConstantCount+kDolbyVisionP5ConstantCount] = { resolved.range==ColorRange::Full?0.0f:resolved.fullRangeChroma?2.0f:1.0f,
            resolved.matrix==YuvMatrix::BT2020NCL?2.0f:resolved.matrix==YuvMatrix::BT601?0.0f:1.0f,
            resolved.transfer==TransferFunction::HLG?5.0f:resolved.transfer==TransferFunction::PQ?4.0f:float(workingTransferCode(resolved)), (nv12Texture?(nv12Texture->GetDesc().Format==DXGI_FORMAT_P010?1.0f:0.0f):(desc_.captureBitDepth==16?2.0f:desc_.wideYuvInput()?1.0f:0.0f)),
            uintBits(srcW_), uintBits(srcH_), uintBits((desc_.hdrWorking()?1u:0u)|(resolved.primaries==ColorPrimaries::BT2020?2u:0u)),
            uintBits(resolved.reconstructChroma?std::max(1u,unsigned(resolved.chromaLocation)):0u),toneMapPeakNits_,203.0f,0,0 };
        if(grade)packColorGradeConstants(colorTables_,constants+12);
        // Dolby Vision profile 5: written on every frame because the enable flag
        // lives inside the block, so switching source content back to ordinary
        // video clears it without any extra graph state.
        packDolbyVisionP5Constants(resolved.dolbyVisionP5,constants+12+kColorGradeConstantCount);
        // Custom (P5): when this frame's RPU is expressible, the same lanes carry
        // the reconstruction parameters (profile 5 and 7 are exclusive) and the
        // enhancement layer luma goes to t12.
        if (doviElFrame_ != nullptr) {
            static unsigned p7Dbg = 0;
            if (++p7Dbg <= 3 || p7Dbg % 200 == 0)
                framedoubler::log::info("dovi-el-gpu", std::format("dbg p7Ready={} el={}x{} fmt={}",
                    p7Ready_ ? 1 : 0, doviElFrame_->width, doviElFrame_->height, int(doviElFrame_->format)));
        }
        bool p7Bound = false;
        if (p7Ready_ && doviElFrame_ != nullptr && uploadElLuma(list, doviElFrame_) &&
            uploadElChroma(list, doviElFrame_) && uploadElCurve(list)) {
            std::memcpy(constants + 12 + kColorGradeConstantCount, p7Params_, sizeof(p7Params_));
            // Custom (P7) diagnostic: dv3.x asks the shader to show the reconstruction gap.
            if (std::getenv("FRAMEDOUBLER_DOVI_P7_DUMP") != nullptr) constants[12 + kColorGradeConstantCount + 27] = 3.0f;
            D3D12_SHADER_RESOURCE_VIEW_DESC elSrvDesc{};
            elSrvDesc.Format = DXGI_FORMAT_R16_UINT;
            elSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            elSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            elSrvDesc.Texture2D.MipLevels = 1;
            stager_.stageSrv(elLumaTexture_.Get(), &elSrvDesc, yuvPass_.heap.Get(), 12);
            D3D12_SHADER_RESOURCE_VIEW_DESC elChromaSrvDesc{};
            elChromaSrvDesc.Format = DXGI_FORMAT_R16G16_UINT;
            elChromaSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            elChromaSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            elChromaSrvDesc.Texture2D.MipLevels = 1;
            stager_.stageSrv(elChromaTexture_.Get(), &elChromaSrvDesc, yuvPass_.heap.Get(), 13);
            D3D12_SHADER_RESOURCE_VIEW_DESC elCurveSrvDesc{};
            elCurveSrvDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
            elCurveSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            elCurveSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            elCurveSrvDesc.Texture2D.MipLevels = 1;
            stager_.stageSrv(elCurveTexture_.Get(), &elCurveSrvDesc, yuvPass_.heap.Get(), 14);
            p7Bound = true;
        }
        yuvPass_.bind(list, constants, gpuHandleOf(yuvPass_, nv12Texture ? 3 + parity * 2 : 0).ptr, gpuHandleOf(yuvPass_, 2+uavSlot).ptr,gpuHandleOf(yuvPass_,8).ptr);
        {
            static unsigned p7BoundCount = 0;
            const unsigned before = p7BoundCount;
            if (p7Bound) ++p7BoundCount;
            static bool dvLogged = false;
            if (p7Bound && !dvLogged) {
                dvLogged = true;
                const float* p7 = constants + 12 + kColorGradeConstantCount;
                framedoubler::log::info("dovi-el-gpu", std::format("bound first frame dv6.w={:.1f} dv0.x={:.0f}",
                    p7[27], p7[0]));
            }
            // Only once the layer has actually been bound: an ordinary source never
            // binds it, and logging "bound=0" every frame then wrote 5400+ identical
            // lines per play, burying the rest of the log.
            if (p7Bound && (p7BoundCount <= 3 || (before != p7BoundCount && p7BoundCount % 100 == 0)))
                framedoubler::log::info("dovi-el-gpu", std::format("bound={} frames={} ready={} el={}",
                    p7Bound ? 1 : 0, p7BoundCount, p7Ready_ ? 1 : 0, doviElFrame_ ? 1 : 0));
        }
        list->Dispatch((srcW_ + 15) / 16, (srcH_ + 15) / 16, 1);
    }
    tracker_.uavBarrier(list, target);
    };
    // Grading is fused into input conversion. Retain a genuinely ungraded
    // reference only when comparison requests it, then run the normal input.
    // A beauty node restoring faces needs the same ungraded picture this frame.
    const bool beautyRestore=beautyNodesActive_&&beautyRestoreRequested();
    const bool beautyCopy=beautyOriginal_&&beautyRestore;
    if((colorGradeActive()||desc_.exclusion.enabled)&&(retainReferences||beautyCopy)){
        convertInput(false,srcRgba_.Get(),0);
        tracker_.transition(list,srcRgba_.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE);
        if(retainReferences){
            tracker_.transition(list,sourceReferences_[parity].Get(),D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(sourceReferences_[parity].Get(),srcRgba_.Get());
            tracker_.transition(list,sourceReferences_[parity].Get(),D3D12_RESOURCE_STATE_COMMON);
        }
        if(beautyCopy){
            tracker_.transition(list,beautyOriginal_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(beautyOriginal_.Get(),srcRgba_.Get());
            tracker_.transition(list,beautyOriginal_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }
    }
    if(preGradeRgba_&&!colorActive_)convertInput(false,preGradeRgba_.Get(),1);
    else convertInput(colorActive_,srcRgba_.Get(),0);
    // A failure only drops the effects (logged once); the graded picture continues.
    if(colorActive_)(void)colorDetail_.run(list,tracker_,srcRgba_.Get(),desc_.color,desc_.hdrWorking());
    if(additionalColorActiveCount_){
        for(size_t i=0;i<additionalColorInstances_.size();++i)if(auto& instance=additionalColorInstances_[i]){
            // additionalColorInstances_[i] is Color parameter i+1.
            gpuTimer_.mark(list,diagnostics::colorNodeStage(unsigned(i+1)));
            if(!instance->dispatch(list,tracker_,slot,srcW_,srcH_,desc_.hdrWorking()))return false;
            gpuTimer_.mark(list,diagnostics::colorNodeStage(unsigned(i+1)),true);
        }
    }
    if(additionalColorActiveCount_==1){
        tracker_.transition(list,colorScratch_[0].Get(),D3D12_RESOURCE_STATE_COPY_SOURCE);
        tracker_.transition(list,srcRgba_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(srcRgba_.Get(),colorScratch_[0].Get());
    }
    tracker_.transition(list, srcRgba_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    if(gpuRgb)tracker_.transition(list,hardwareSurface->texture,D3D12_RESOURCE_STATE_COMMON);
    if (nv12Texture != nullptr) {
        tracker_.transition(list, nv12Texture, D3D12_RESOURCE_STATE_COMMON);
    }
    gpuTimer_.mark(list,GpuStage::Color,true);
    if (desc_.stageMark) desc_.stageMark("yuv");
    cpuTrace.mark("color");
    if(previewCheckpoint&&!reset)previewCheckpoint();
    // Beauty: this frame's original, then faces for every beauty node, before any
    // effect node runs. Detection reads the original when it holds this frame.
    beautyOriginalValid_=false;
    if(beautyNodesActive_){
        beautyOriginalValid_=beautyOriginal_?beautyCopy:beautyOriginalSource_!=nullptr;
        if(faceTracker_&&faceTracker_->ready()){
            ID3D12Resource* faces=beautyOriginal_&&!beautyCopy?srcRgba_.Get():beautyOriginalSource_;
            tracker_.transition(list,faces,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            gpuTimer_.mark(list,GpuStage::BeautyDetect);
            beauty::FaceTracker::Frame frameFaces;
            frameFaces.source=faces;frameFaces.width=srcW_;frameFaces.height=srcH_;frameFaces.hdr=desc_.hdrWorking();
            frameFaces.slot=slot;frameFaces.frameId=sourceFrameId;frameFaces.ptsMs=ptsMs;frameFaces.reset=reset;
            frameFaces.still=desc_.stillImage;
            if(!faceTracker_->record(list,tracker_,frameFaces)){
                if(!beautyDetectFailureLogged_)framedoubler::log::error("beauty-detect","face tracking could not be recorded; beauty nodes keep the last faces");
                beautyDetectFailureLogged_=true;
            }
            gpuTimer_.mark(list,GpuStage::BeautyDetect,true);
            if (desc_.stageMark) desc_.stageMark("beauty-faces");
        }
    }
    if(!sourcePostPasses_.empty()&&!sourcePostAfterFlow()){
        if(!dispatchSlotPasses(list,sourcePostPasses_,slot,"source-size",!sourcePostExecutionLogged_,reset))return false;
        tracker_.transition(list,sourcePostOutput_,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        sourcePostExecutionLogged_=true;
        if (desc_.stageMark) desc_.stageMark("source-size-pass");
        cpuTrace.mark("sourcePass");
    }

    // Video Effects hand-off: copy in, submit, queue signal -> CUDA run -> queue
    // wait, then copy out on the next list of this slot. No CPU wait.
    auto runVfx=[&](VfxSrBackend& vfx,ID3D12Resource* input,ID3D12Resource* output)->bool{
        tracker_.transition(list,input,D3D12_RESOURCE_STATE_COPY_SOURCE);
        if(!vfx.copyIn(list,input)){failedBackend_=engine::FailedBackend::Sr;return false;}
        tracker_.transition(list,input,D3D12_RESOURCE_STATE_COMMON);
        if(!submitGraph(slot))return false;
        if(!vfx.run(ring_->queue())){failedBackend_=engine::FailedBackend::Sr;return false;}
        list=ring_->acquireNext(slot,st);if(!list)return false;
        tracker_.transition(list,output,D3D12_RESOURCE_STATE_COPY_DEST);
        if(!vfx.copyOut(list,output)){failedBackend_=engine::FailedBackend::Sr;return false;}
        tracker_.transition(list,output,D3D12_RESOURCE_STATE_COMMON);
        return true;
    };
    const float vsrStrength=nativeVideoSrDirectory_.empty()?-1.f:desc_.vsrStrength/100.f;
    // First double SR pass on RTX Video SR: encode the stage input, evaluate,
    // then leave the linear first result (HDR restored against the source).
    auto firstVideoSr=[&]()->bool{
        {
            tracker_.transition(list,srStageInput(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            tracker_.transition(list,firstSrInput_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            const float encFirst[8]={uintBits(srcW_),uintBits(srcH_),uintBits(srcW_),uintBits(srcH_),hdrVideoSrPq_?2.f:desc_.hdrWorking()?3.f:1.f,0,0,0};
            blitPass_.bind(list,encFirst,gpuHandleOf(blitPass_,22).ptr,gpuHandleOf(blitPass_,23).ptr);
            list->Dispatch((srcW_+15)/16,(srcH_+15)/16,1);tracker_.uavBarrier(list,firstSrInput_.Get());
            tracker_.transition(list,firstSrInput_.Get(),D3D12_RESOURCE_STATE_COMMON);tracker_.transition(list,firstSrOutput_.Get(),D3D12_RESOURCE_STATE_COMMON);
            if(firstVfxSrBackend_){if(!runVfx(*firstVfxSrBackend_,firstSrInput_.Get(),firstSrOutput_.Get()))return false;}
            else if(engine::vfxVideoSr(desc_.videoSrQuality)&&!desc_.firstSrEnlarges()){
                // Video Effects families only enlarge; at the source size the first result is the source.
                tracker_.transition(list,firstSrInput_.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE);tracker_.transition(list,firstSrOutput_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
                list->CopyResource(firstSrOutput_.Get(),firstSrInput_.Get());
                tracker_.transition(list,firstSrInput_.Get(),D3D12_RESOURCE_STATE_COMMON);tracker_.transition(list,firstSrOutput_.Get(),D3D12_RESOURCE_STATE_COMMON);
            }else{
                auto* first=firstVideoSrBackend_?firstVideoSrBackend_.get():videoSrBackend_.get();
                if(!first||!first->evaluate(list,firstSrInput_.Get(),firstSrOutput_.Get(),desc_.videoSrQuality,vsrStrength)){failedBackend_=engine::FailedBackend::Sr;return false;}
            }
            tracker_.uavBarrier(list,firstSrOutput_.Get());tracker_.transition(list,firstSrOutput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            tracker_.transition(list,firstSrLinear_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            const float decFirst[8]={uintBits(desc_.firstSrWidth),uintBits(desc_.firstSrHeight),uintBits(desc_.firstSrWidth),uintBits(desc_.firstSrHeight),hdrVideoSrPq_?-2.f:-1.f,0,0,0};
            if(desc_.hdrWorking()&&!hdrVideoSrPq_){
                tracker_.transition(list,firstSrInput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                firstSrRestorePass_.bind(list,decFirst,gpuHandleOf(firstSrRestorePass_,0).ptr,gpuHandleOf(firstSrRestorePass_,3).ptr);
            }else blitPass_.bind(list,decFirst,gpuHandleOf(blitPass_,24).ptr,gpuHandleOf(blitPass_,25).ptr);
            list->Dispatch((desc_.firstSrWidth+15)/16,(desc_.firstSrHeight+15)/16,1);tracker_.uavBarrier(list,firstSrLinear_.Get());
            tracker_.transition(list,firstSrLinear_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);++metrics_.srEvaluateCount;
        }
        return true;
    };
    // Double SR reduces the first AI result in linear light before the second pass.
    auto reduceFirstSr=[&]{
        if(!srPrescaled_)return;
        tracker_.transition(list,srPrescaleInput(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list,srPrescaled_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const uint32_t fromW = desc_.dualSr ? desc_.firstSrWidth : srcW_;
        const uint32_t fromH = desc_.dualSr ? desc_.firstSrHeight : srcH_;
        recordLanczos2Reduce(list,srPrescalePass_,fromW,fromH,srInW_,srInH_,desc_.hdrWorking(),0,1);
        tracker_.uavBarrier(list,srPrescaled_.Get());
        tracker_.transition(list,srPrescaled_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    };
    // RTX Video SR into the work texture: the single pass, or the second of a double SR.
    auto finalVideoSr=[&]()->bool{
        const bool prescaled=srPrescaled_!=nullptr;
        tracker_.transition(list,videoSrInput_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float enc[8]={uintBits(srInW_),uintBits(srInH_),uintBits(srInW_),uintBits(srInH_),hdrVideoSrPq_?2.f:desc_.hdrWorking()?3.f:1.f,0,0,0};
        blitPass_.bind(list,enc,gpuHandleOf(blitPass_,prescaled?21:desc_.nrBeforeSr||sourcePostOutput_?18:0).ptr,gpuHandleOf(blitPass_,16).ptr);list->Dispatch((srInW_+15)/16,(srInH_+15)/16,1);tracker_.uavBarrier(list,videoSrInput_.Get());
        tracker_.transition(list,videoSrInput_.Get(),D3D12_RESOURCE_STATE_COMMON);tracker_.transition(list,videoSrOutput_.Get(),D3D12_RESOURCE_STATE_COMMON);
        if(vfxSrBackend_){if(!runVfx(*vfxSrBackend_,videoSrInput_.Get(),videoSrOutput_.Get()))return false;}
        else if(!videoSrBackend_->evaluate(list,videoSrInput_.Get(),videoSrOutput_.Get(),desc_.dualSr?desc_.dualSrQuality:effectiveVideoSrQuality_,vsrStrength)){failedBackend_=engine::FailedBackend::Sr;return false;}
        tracker_.uavBarrier(list,videoSrOutput_.Get());tracker_.transition(list,videoSrOutput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);tracker_.transition(list,workRgba_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        // HDR restore and the resolve take the base that was encoded.
        const UINT restoreSet=prescaled?7:desc_.nrBeforeSr||sourcePostOutput_?4:0;
        if(srResolveActive()){
            if(!hdrVideoSrPq_)tracker_.transition(list,videoSrInput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            recordLanczos2Reduce(list,srResolvePass_,srOutW_,srOutH_,workW_,workH_,
                                 desc_.hdrWorking(),restoreSet,3,hdrVideoSrPq_?2u:unsigned(srResolveSrgb_));
        }else{
            const float dec[8]={uintBits(workW_),uintBits(workH_),uintBits(workW_),uintBits(workH_),hdrVideoSrPq_?-2.f:-1.f,0,0,0};
            if(desc_.hdrWorking()&&!hdrVideoSrPq_){
                tracker_.transition(list,videoSrInput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                hdrVideoSrPass_.bind(list,dec,gpuHandleOf(hdrVideoSrPass_,restoreSet).ptr,gpuHandleOf(hdrVideoSrPass_,3).ptr);
            }else blitPass_.bind(list,dec,gpuHandleOf(blitPass_,17).ptr,gpuHandleOf(blitPass_,1).ptr);
            list->Dispatch((workW_+15)/16,(workH_+15)/16,1);
        }
        tracker_.uavBarrier(list,workRgba_.Get());tracker_.transition(list,workRgba_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        ++metrics_.srEvaluateCount;
        return true;
    };
    auto runVideoSr=[&]()->bool{
        gpuTimer_.mark(list,GpuStage::Sr);
        if(desc_.dualSr&&!firstVideoSr())return false;
        reduceFirstSr();
        if(!finalVideoSr())return false;
        gpuTimer_.mark(list,GpuStage::Sr,true);
        return true;
    };
    // Guidance from original source-space color before SR/NR. Queue waits are GPU-side.
    bool haveFlow = false;
    const bool runMotion = nvofStandalone_ || (fgEnabled_&&desc_.fgUsesFlow()) || (srEnabled_&&desc_.srUsesFlow()&&temporalSrPass(desc_)) || dlaaRequested();
    if (runMotion && (gpuDis_ || (nvof_ && nvof_->initialized()))) {
        const float dims[8] = {uintBits(nvofW_),uintBits(nvofH_),uintBits(nvofW_),uintBits(nvofH_),0,0,0,0};
        if (prevValid_) {
            tracker_.transition(list,nvofInB_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            tracker_.transition(list,nvofInA_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            blitPass_.bind(list,dims,gpuHandleOf(blitPass_,5).ptr,gpuHandleOf(blitPass_,6).ptr);
            list->Dispatch((nvofW_+15)/16,(nvofH_+15)/16,1);
            tracker_.uavBarrier(list,nvofInA_.Get());
            tracker_.transition(list,nvofInA_.Get(),D3D12_RESOURCE_STATE_COMMON);
        }
        tracker_.transition(list,nvofInB_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float encodedDims[8] = {uintBits(srcW_),uintBits(srcH_),uintBits(nvofW_),uintBits(nvofH_),desc_.hdrWorking()?3.0f:1.0f,0,0,0};
        blitPass_.bind(list,encodedDims,gpuHandleOf(blitPass_,15).ptr,gpuHandleOf(blitPass_,9).ptr);
        list->Dispatch((nvofW_+15)/16,(nvofH_+15)/16,1);
        tracker_.uavBarrier(list,nvofInB_.Get());
        tracker_.transition(list,nvofInB_.Get(),D3D12_RESOURCE_STATE_COMMON);
        if(gpuDis_ && prevValid_){
            gpuTimer_.mark(list,GpuStage::Flow);
            tracker_.transition(list,flowTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
            tracker_.transition(list,confTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
            // The next ring submission signals this value; the parity upload
            // fence above retires all uses before these descriptors are reused.
            if(!gpuDis_->dispatch(list,ring_->queue(),context_.fence(),ring_->lastSignaledValue()+1,parity,
                nvofInA_.Get(),nvofInB_.Get(),flowTex_.Get(),confTex_.Get(),previousSource_,sourceFrameId))return false;
            tracker_.transition(list,flowTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            ++metrics_.gpuDisExecuteCount;haveFlow=true;
            gpuTimer_.mark(list,GpuStage::Flow,true);
        }
        if (prevValid_ && !gpuDis_) {
            gpuTimer_.mark(list,GpuStage::Flow);
            if(!submitGraph(slot))return false;
            cpuTrace.mark("flowPrepare");
            haveFlow=nvof_->execute(ring_->lastSignaledValue(),st);
            cpuTrace.mark("nvofExecute");
            if(!haveFlow) { ++metrics_.nvofFrameFailures; mvecSource_="zero-motion-fallback (NVOF execute failed)"; }
            else {
                ++metrics_.nvofExecuteCount;
                auto waitForFlow=[&](){
                    const auto value=nvof_->nextOutValue()-1;
                    const HRESULT hr=ring_->queue()->Wait(nvofOutFence_.Get(),value);
                    if(FAILED(hr))framedoubler::log::error("graph",std::format("NVOF output queue wait value={} hr=0x{:X}",value,unsigned(hr)));
                    return SUCCEEDED(hr);
                };
                if(!waitForFlow())return false;
            }
            list=ring_->acquireNext(slot,st);if(!list)return false;
            if(!flowRefine_||!haveFlow)gpuTimer_.mark(list,GpuStage::Flow,true);
            if(haveFlow) {
                tracker_.transition(list,nvofRawTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,nvofCostTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,flowTex_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                tracker_.transition(list,confTex_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                tracker_.transition(list,nvofInA_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,nvofInB_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                const float dc[8]={uintBits(rawW_),uintBits(rawH_),uintBits(nvofW_),uintBits(nvofH_),
                    uintBits(selectedGrid_),uintBits(0),uintBits(32),uintBits(desc_.validateMotion?3u:0u)};
                densifyPass_.bind(list,dc,gpuHandleOf(densifyPass_,0).ptr,gpuHandleOf(densifyPass_,5).ptr);
                list->Dispatch((nvofW_+15)/16,(nvofH_+15)/16,1);
                tracker_.uavBarrier(list,flowTex_.Get());tracker_.uavBarrier(list,confTex_.Get());
                if(flowRefine_){
                    // FG motion (graph DLSS/ANR): per-pixel candidate
                    // choice, then disocclusion fill.
                    tracker_.transition(list,fgFlowRefined_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    if(flowConsistency_)tracker_.transition(list,nvofReverseTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    // Flags: 1 NVOF backward output.
                    const uint32_t refineFlags=flowConsistency_?1u:0u;
                    const float rc[8]={uintBits(rawW_),uintBits(rawH_),uintBits(nvofW_),uintBits(nvofH_),uintBits(selectedGrid_),.004f,uintBits(refineFlags),0};
                    flowRefinePass_.bind(list,rc,gpuHandleOf(flowRefinePass_,0).ptr,gpuHandleOf(flowRefinePass_,5).ptr);
                    list->Dispatch((nvofW_+15)/16,(nvofH_+15)/16,1);
                    tracker_.uavBarrier(list,fgFlowRefined_.Get());
                    tracker_.transition(list,fgFlowRefined_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    tracker_.transition(list,fgFlowFilled_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    // A chosen vector off by more than 2 flow pixels (forward-backward) is filled,
                    // from pixels within 0.5 (consistent background/body: ~0.2 at P90).
                    const bool occlusion=flowConsistency_;
                    const float fc[8]={uintBits(nvofW_),uintBits(nvofH_),.06f,.002f,occlusion?2.f:0.f,occlusion?.5f:0.f,uintBits(0u),0};
                    flowFillPass_.bind(list,fc,gpuHandleOf(flowFillPass_,0).ptr,gpuHandleOf(flowFillPass_,3).ptr);
                    list->Dispatch((nvofW_+15)/16,(nvofH_+15)/16,1);
                    tracker_.uavBarrier(list,fgFlowFilled_.Get());
                    tracker_.transition(list,fgFlowFilled_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    if(flowConsistency_)tracker_.transition(list,nvofReverseTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
                }
                tracker_.transition(list,nvofInA_.Get(),D3D12_RESOURCE_STATE_COMMON);
                tracker_.transition(list,nvofInB_.Get(),D3D12_RESOURCE_STATE_COMMON);
                tracker_.transition(list,nvofRawTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
                tracker_.transition(list,nvofCostTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
                tracker_.transition(list,flowTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,confTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
            }
        }
    }

    // 3. SR into workRgba (or 1:1 blit bypass).
    cpuTrace.mark("flowFinish");
    if(previewCheckpoint&&!reset)previewCheckpoint();
    if(haveFlow){
        auto adapt=[&](ID3D12Resource* output,uint32_t w,uint32_t h,uint32_t descriptor){
            tracker_.transition(list,output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            const float c[8]={uintBits(nvofW_),uintBits(nvofH_),uintBits(w),uintBits(h),0,0,0,0};
            flowAdaptPass_.bind(list,c,gpuHandleOf(flowAdaptPass_,0).ptr,gpuHandleOf(flowAdaptPass_,descriptor).ptr);
            list->Dispatch((w+15)/16,(h+15)/16,1);tracker_.uavBarrier(list,output);tracker_.transition(list,output,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        };
        adapt(nrFlow_.Get(),nrW_,nrH_,1);adapt(baseFlow_.Get(),workW_,workH_,2);
        // First DLSS uses first-result pixels.
        if(firstSrFlow_){
            const auto extent=firstSrMotionExtent();
            adapt(firstSrFlow_.Get(),extent.width,extent.height,firstSrFlowSet());
        }
        for(UINT i=0;i<dlaa_.size();++i){
            const auto& d=dlaa_[i];
            if(d.adaptedMotion&&!d.copy)adapt(d.adaptedMotion.Get(),d.width,d.height,dlaaFlowSet(i));
        }
        if(flowRefine_){
            tracker_.transition(list,fgBaseFlow_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            const float c[8]={uintBits(nvofW_),uintBits(nvofH_),uintBits(workW_),uintBits(workH_),0,0,0,0};
            fgFlowAdaptPass_.bind(list,c,gpuHandleOf(fgFlowAdaptPass_,0).ptr,gpuHandleOf(fgFlowAdaptPass_,1).ptr);
            list->Dispatch((workW_+15)/16,(workH_+15)/16,1);tracker_.uavBarrier(list,fgBaseFlow_.Get());
            tracker_.transition(list,fgBaseFlow_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            // Include refinement/fill/adaptation in the existing optical-flow
            // timing. Otherwise the performance panel silently omits this work.
            gpuTimer_.mark(list,GpuStage::Flow,true);
        }
        for(size_t i=0;i<nrInstances_.size();++i){const auto* layer=nrInstances_[i].get();
            if(layer->motion()!=nrFlow_.Get())adapt(layer->motion(),layer->width(),layer->height(),3+UINT(i));
        }
    }
    frameFlowValid_=haveFlow;
    // A source-size slot with DLAA runs here, with this frame's motion. Nothing
    // above reads its output: the optical flow encodes the converted input.
    if(!sourcePostPasses_.empty()&&sourcePostAfterFlow()){
        if(!dispatchSlotPasses(list,sourcePostPasses_,slot,"source-size",!sourcePostExecutionLogged_,reset))return false;
        tracker_.transition(list,sourcePostOutput_,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        sourcePostExecutionLogged_=true;
        if (desc_.stageMark) desc_.stageMark("source-size-pass");
        cpuTrace.mark("sourcePass");
    }
    // NR inference reuse (NrReuse.h), decided after this frame's flow and before
    // any NR layer records work: a reused frame skips the whole NR chain. Only a
    // preview graph that asked for it has the pass; every other graph is unchanged.
    bool nrReuseFrame=false,nrAfterReuse=false;
    if(nrReusePass_&&nrEnabled_&&nrCreated()){
        if(reset){nrReuseScheduler_.reset();nrReuseKeyValid_=false;}
        nrAfterReuse=nrReuseScheduler_.lastReused();
        if(haveFlow){
            nrReusePass_->compose(list,tracker_,nrAfterReuse);
            nrReuseFrame=nrReuseScheduler_.next(nrReuseKeyValid_&&!reset&&!pausedResidualRefresh&&!reusePausedNr);
            // The inferred frame after a reused one: NR's own history is the
            // frame before the reused one, so its motion input is the chained
            // motion back to that frame, not this frame's one-step flow.
            if(!nrReuseFrame&&nrAfterReuse&&desc_.nrUsesFlow()){
                nrReusePass_->writeMotionTargets(list,tracker_);++metrics_.nrReuseChainedMotion;
            }
        }else nrReuseScheduler_.next(false);
    }
    if(reset){++metrics_.resetCount;++epoch_;}
    out.historyReset=reset;
    out.batch.batchId=realFrameIndex_+1;out.batch.identity={epoch_,desc_.settingsRevision,sourceFrameId};
    out.batch.a100ns=static_cast<int64_t>(std::llround(prevPtsMs_*10000));
    out.batch.b100ns=static_cast<int64_t>(std::llround(ptsMs*10000));gpuTimer_.identity(out.batch.identity);
    // Double SR with a DLSS SR or NIS pass. The first pass leaves
    // the linear first result, its exact-area reduction feeds the second pass, and
    // each temporal pass takes motion at its own extents with the constant far
    // depth; zero motion where the user chose it or this frame has no flow.
    const auto runNis = [&](unsigned index, ID3D12Resource* input, ID3D12Resource* output) {
        nisSr_[index]->dispatch(list, slot, tracker_, input, output);
    };
    auto runMixedDualSr=[&]()->bool{
        gpuTimer_.mark(list,GpuStage::Sr);
        const bool validMotion=desc_.srUsesFlow()&&haveFlow;
        const double deltaMs=(prevPtsMs_>=0.0&&ptsMs>prevPtsMs_)?(ptsMs-prevPtsMs_):16.6;
        auto readable=[&](std::initializer_list<ID3D12Resource*> resources){for(auto* r:resources)tracker_.transition(list,r,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);};
        auto dlss=[&](ngx::DlssSrBackend& backend,ID3D12Resource* color,ID3D12Resource* motion,ID3D12Resource* output)->bool{
            auto& restore=output==firstSrLinear_.Get()?firstSrHdrRestore_:srHdrRestore_;
            auto* target=restore.raw?restore.raw.Get():output;
            readable({color,motion,srDepth_.Get()});tracker_.transition(list,target,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            ngx::DlssSrBackend::EvalDesc ed{};
            ed.color=color;ed.output=target;ed.depth=srDepth_.Get();ed.motionVectors=motion;ed.reset=reset;
            if(!backend.evaluate(list,ngxParams_,ed,st)){failedBackend_=engine::FailedBackend::Sr;framedoubler::log::error("dual-sr","DLSS SR evaluate failed");return false;}
            finishTemporalOutput(list,restore,output);return true;
        };
        auto* zero=srZeroMotion_.Get();
        // 1. Source -> linear first result.
        if(engine::rtxVideoSr(desc_.videoSrQuality)){if(!firstVideoSr())return false;}
        else if(desc_.firstSrEnlarges()){
            auto* input=srStageInput();
            if(firstDlssSrBackend_){
                if(!dlss(*firstDlssSrBackend_,input,validMotion?firstSrFlow_.Get():zero,firstSrLinear_.Get()))return false;
            }else if(nisSr_[0]){
                runNis(0,input,firstSrLinear_.Get());
            }else{failedBackend_=engine::FailedBackend::Sr;framedoubler::log::error("dual-sr","first SR pass has no backend");return false;}
            ++metrics_.srEvaluateCount;
        }
        // 2. Exact-area reduction of the first result.
        reduceFirstSr();
        // 3. Reduction -> work texture.
        if(engine::rtxVideoSr(desc_.dualSrQuality)){if(!finalVideoSr())return false;}
        else{
            if(desc_.dualSrQuality==0&&srBackend_&&srBackend_->created()){
                if(!dlss(*srBackend_,srPrescaled_.Get(),validMotion?baseFlow_.Get():zero,workRgba_.Get()))return false;
            }else if(nisSr_[1]){
                runNis(1,srPrescaled_.Get(),workRgba_.Get());
            }else{failedBackend_=engine::FailedBackend::Sr;framedoubler::log::error("dual-sr","second SR pass has no backend");return false;}
            ++metrics_.srEvaluateCount;
        }
        gpuTimer_.mark(list,GpuStage::Sr,true);
        return true;
    };
    // Each pass of a mixed double SR has its backend (none under the FRAMEDOUBLER_NO_*
    // diagnostics); a bypassed first pass does not need a backend.
    auto dualPassReady=[&](uint32_t quality,bool first)->bool{
        if(first&&!desc_.firstSrEnlarges()&&!engine::ngxVideoSr(quality))return true;
        if(engine::spatialVideoSr(quality))return nisSr_[first?0:1]!=nullptr;
        if(quality==0)return first?(firstDlssSrBackend_&&firstDlssSrBackend_->created()):(srBackend_&&srBackend_->created());
        if(engine::vfxVideoSr(quality)&&nativeVideoSrDirectory_.empty())return first?firstVfxSrBackend_!=nullptr:vfxSrBackend_!=nullptr;
        return first?(firstVideoSrBackend_||videoSrBackend_):videoSrBackend_!=nullptr;
    };
    auto runSr=[&]()->bool{
    if(desc_.splitNrAcrossSr())tracker_.transition(list,srStageInput(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    // Without its backends a mixed double SR takes the ordinary resize below,
    // never the single-backend branches written for the other passes.
    const bool mixed=srEnabled_&&mixedDualSr(desc_);
    if(mixed&&dualPassReady(desc_.videoSrQuality,true)&&dualPassReady(desc_.dualSrQuality,false)){
        if(!runMixedDualSr())return false;
    } else if(!mixed&&srEnabled_&&(nisSr_[1])){
        gpuTimer_.mark(list,GpuStage::Sr);
        runNis(1,srStageInput(),workRgba_.Get());
        ++metrics_.srEvaluateCount;
        gpuTimer_.mark(list,GpuStage::Sr,true);
    } else if(!mixed&&srEnabled_&&(videoSrBackend_||vfxSrBackend_)){
        if(!runVideoSr())return false;
    } else if (!mixed && srEnabled_ && srBackend_ && srBackend_->created()) {
        gpuTimer_.mark(list,GpuStage::Sr);
        auto* target=srHdrRestore_.raw?srHdrRestore_.raw.Get():workRgba_.Get();
        tracker_.transition(list,target,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        ngx::DlssSrBackend::EvalDesc ed{};
        ed.color = srStageInput();
        tracker_.transition(list,ed.color,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        ed.output = target;
        ed.depth = nrZeroDepth_.Get();
        ed.motionVectors = haveFlow&&desc_.srUsesFlow()?baseFlow_.Get():nrZeroMotion_.Get();
        if(desc_.srMotionProbe)ed.motionVectors=desc_.srMotionProbe;
        ed.reset = reset;
        if (!srBackend_->evaluate(list, ngxParams_, ed, st)) {
            failedBackend_=engine::FailedBackend::Sr;
            framedoubler::log::error("graph", "sr evaluate failed");
            return false;
        }
        ++metrics_.srEvaluateCount;gpuTimer_.mark(list,GpuStage::Sr,true);
        finishTemporalOutput(list,srHdrRestore_,workRgba_.Get());
    } else if(workRgba_.Get()!=srcRgba_.Get()) {
        tracker_.transition(list,srStageInput(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list, workRgba_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float constants[8] = {
            uintBits(srcW_), uintBits(srcH_),
            uintBits(workW_), uintBits(workH_), 0, 0, 0, 0 };
        blitPass_.bind(list, constants, gpuHandleOf(blitPass_,18).ptr, gpuHandleOf(blitPass_, 1).ptr);
        list->Dispatch((workW_ + 15) / 16, (workH_ + 15) / 16, 1);
        tracker_.uavBarrier(list, workRgba_.Get());
        tracker_.transition(list, workRgba_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    if (desc_.stageMark) desc_.stageMark("sr");
    cpuTrace.mark("sr");
    if(previewCheckpoint&&!reset)previewCheckpoint();
    return true;};
    auto runBoundaryColor=[&](bool beforeSr)->bool{
    const auto& passes=beforeSr?preSrPasses_:preNrPasses_;
    if(!passes.empty()){
        auto& logged=beforeSr?preSrColorExecutionLogged_:preNrColorExecutionLogged_;
        if(!dispatchSlotPasses(list,passes,slot,beforeSr?"pre-SR":"pre-NR",!logged,reset))return false;
        if(desc_.stageMark)desc_.stageMark(beforeSr?"pre-sr-color":"pre-nr-color");
        logged=true;
    }
    return true;};
    if(!desc_.nrBeforeSr&&!runSr())return false;
    if(!desc_.splitNrAcrossSr()&&!runBoundaryColor(false))return false;
    if(desc_.nrBeforeSr&&retainReferences){
        tracker_.transition(list,workRgba_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float c[8]={uintBits(srcW_),uintBits(srcH_),uintBits(workW_),uintBits(workH_),0,0,0,0};
        blitPass_.bind(list,c,gpuHandleOf(blitPass_,0).ptr,gpuHandleOf(blitPass_,1).ptr);list->Dispatch((workW_+15)/16,(workH_+15)/16,1);tracker_.uavBarrier(list,workRgba_.Get());
    }
    if(retainReferences){
        // Comparison references belong to this real-frame lease. Avoid the two
        // full-frame copies when comparison is disabled.
        auto retain=[&](ID3D12Resource* src,ID3D12Resource* dst){tracker_.transition(list,src,D3D12_RESOURCE_STATE_COPY_SOURCE);tracker_.transition(list,dst,D3D12_RESOURCE_STATE_COPY_DEST);list->CopyResource(dst,src);tracker_.transition(list,dst,D3D12_RESOURCE_STATE_COMMON);tracker_.transition(list,src,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);};
        if(!colorGradeActive()&&!desc_.exclusion.enabled)retain(srcRgba_.Get(),sourceReferences_[parity].Get());
        if(baseReferences_[parity].Get()!=sourceReferences_[parity].Get())retain(workRgba_.Get(),baseReferences_[parity].Get());
    }


    // A downstream NR layer consumes the CURRENT upstream residual/temporal
    // result. Record that result before submitting the next layer's encode,
    // not in a second loop after all layers have already evaluated.
    auto compositeNrLayer = [&](size_t layerIndex) {
        auto* layer=nrInstances_[layerIndex].get();
        if(layer->handle()==nullptr||!layer->enabled)return;
        const bool temporallyStabilised=layer->stabilised;
        ID3D12Resource* destination=temporallyStabilised?layer->temporal().raw():layer->fullTarget();
        const auto& r=layer->residualSettings;
        // One exclusion stage protects against ALL NR layers, not only the
        // last layer's delta. Keep unmasked per-layer histories in a stack.
        const auto protection=nrInstances_.size()>1?engine::ProtectionSettings{}:layer->protection;
        tracker_.transition(list,destination,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        float c[40]={r.total,r.darken,r.brighten,r.color,r.luminance,protection.enabled?1.0f:0.0f,protection.featherPixels,desc_.hdrWorking()?1.0f:0.0f};
        for(size_t i=0;i<4;++i){const auto q=engine::protectionConstants(protection.regions[i]);c[8+i*4]=q[0];c[9+i*4]=q[1];c[10+i*4]=q[2];c[11+i*4]=q[3];}
        const auto controls=r.correction.constants(desc_.hdrWorking(),layer->model.style);
        std::copy(controls.begin(),controls.end(),c+24);
        const auto shape=fdEnhanceShape().constants();
        std::copy(shape.begin(),shape.end(),c+36);
        const UINT residualLayers=UINT(std::max<size_t>(1,nrInstances_.size()));
        residualPass_.bind(list,c,gpuHandleOf(residualPass_,3u*UINT(layerIndex)).ptr,
                           gpuHandleOf(residualPass_,3u*residualLayers+UINT(layerIndex)).ptr);
        list->Dispatch((layer->fullWidth()+15)/16,(layer->fullHeight()+15)/16,1);
        tracker_.uavBarrier(list,destination);
        tracker_.transition(list,destination,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        // After a reused frame the stabiliser's history is two source frames old.
        const double sinceHistoryMs=nrAfterReuse?ptsMs-nrReuseInferredPts_:ptsMs-prevPtsMs_;
        if(temporallyStabilised)layer->temporal().run(list,tracker_,reset,haveFlow,sinceHistoryMs,r.total,protection,r.correction,desc_.hdrWorking());
    };

    // 4. NR layers, in order. Each layer encodes its input to the 8-bit parity
    // proxy, evaluates its own Feature-18 handle, and decodes back to linear
    // FP16. Layer k reads layer k-1's decoded output, so the stack is a chain,
    // not several parallel filters. Per layer: its own handle, parameter block,
    // textures and history (src/pipeline/NrInstance.h).
    //
    // The snippet requires encode and evaluate on separate submissions, so each
    // layer costs two lists: one for encode+decode prep, one for the evaluate
    // (the original single-layer code did exactly the same, hence the identical
    // output). The ring is drained by submission, never by a CPU wait.
    if(reusePausedNr){
        nrInstances_[0]->inputRevision=1;
        ++metrics_.pausedNrResidualReuses;
        log::info("paused-nr-cache",std::format("event=reuse source={} revision={} count={}",sourceFrameId,desc_.settingsRevision,metrics_.pausedNrResidualReuses));
    }
    if (nrEnabled_ && nrCreated()&&!reusePausedNr&&!nrReuseFrame) {
        for (size_t layerIndex = 0; layerIndex < nrInstances_.size(); ++layerIndex) {
            const bool preSrProtection=preSrProtectionRgba_&&layerIndex==desc_.nrBeforeSrLayerCount();
            const bool interNrProtection=interNrProtectionRgba_&&layerIndex==desc_.interNrProtectionTarget();
                if(preSrProtection||interNrProtection){
                    auto* original=nrBaseInput();
                    auto* prefix=nrInstances_[layerIndex-1]->fullTarget();
                    auto* output=interNrProtection?interNrProtectionRgba_.Get():preSrProtectionRgba_.Get();
                    const auto extent=desc_.nrFullExtent(layerIndex-1);
                    tracker_.transition(list,original,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    tracker_.transition(list,prefix,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    tracker_.transition(list,output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    // The original and upstream stack share this boundary's
                    // extent. Later NR layers consume the masked result.
                    float c[40]={1,1,1,1,1,1,desc_.protection.featherPixels,1.f};
                    for(size_t i=0;i<4;++i){const auto q=engine::protectionConstants(desc_.protection.regions[i]);c[8+i*4]=q[0];c[9+i*4]=q[1];c[10+i*4]=q[2];c[11+i*4]=q[3];}
                    stackProtectionPass_.bind(list,c,gpuHandleOf(stackProtectionPass_,0).ptr,gpuHandleOf(stackProtectionPass_,3).ptr);
                    list->Dispatch((extent.width+15)/16,(extent.height+15)/16,1);
                    tracker_.uavBarrier(list,output);
                    tracker_.transition(list,output,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    if(desc_.stageMark)desc_.stageMark(interNrProtection?"inter-nr-protection":"pre-sr-protection");
                }
            if(desc_.splitNrAcrossSr()&&layerIndex==desc_.nrBeforeSrLayerCount()){
                if(!runBoundaryColor(true)||!runSr()||!runBoundaryColor(false))return false;
            }
            auto* layer = nrInstances_[layerIndex].get();
            if(layer->handle()==nullptr||!layer->enabled)continue;
            if(size_t(layerIndex)<interNrPasses_.size()&&!interNrPasses_[layerIndex].empty()){
                if(!dispatchSlotPasses(list,interNrPasses_[layerIndex],slot,"inter-NR",!interNrColorExecutionLogged_,reset))return false;
                if(desc_.stageMark)desc_.stageMark("inter-nr-color");
            }
            const uint32_t nrW=layer->width(),nrH=layer->height();
            const UINT layers=UINT(nrInstances_.size()),k=UINT(layerIndex);
            const bool hdr=desc_.hdrWorking();

            tracker_.transition(list,layer->proxy(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if(layer->inputIsBorrowed()){
                tracker_.transition(list,layer->input(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                const float constants[8]={1.f,1.f,1.f,hdr?1.f:0.f,uintBits(nrW),uintBits(nrH),0.f,0.f};
                encPass_.bind(list,constants,gpuHandleOf(encPass_,k).ptr,gpuHandleOf(encPass_,layers+k).ptr);
                list->Dispatch((nrW+15)/16,(nrH+15)/16,1);
            }else{
                tracker_.transition(list,layer->input(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                auto& pass=nrDownsampleEncodePass(*layer);
                recordLanczos2Reduce(list,pass,layer->fullWidth(),layer->fullHeight(),nrW,nrH,hdr,k,layers+2*k);
                tracker_.uavBarrier(list,layer->input());
                tracker_.transition(list,layer->input(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            }
            tracker_.uavBarrier(list,layer->proxy());
            tracker_.transition(list,layer->proxy(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            if(layerIndex==0&&desc_.stageMark)desc_.stageMark("encode");
            cpuTrace.mark("nrPrepare");

            // 4b. Evaluate on a FRESH list: a snippet constraint that the
            // single-layer path also honoured.
            if (!submitGraph(slot)) { framedoubler::log::error("graph", "submit before nr"); return false; }
            ID3D12GraphicsCommandList* nlist = ring_->acquireNext(slot, st);
            if (nlist == nullptr) { framedoubler::log::error("graph", "acquire nr list"); return false; }
            cpuTrace.mark("nrAcquire");
            list = nlist;
            {
                const auto& model = layer->model;
                namespace p = ngx::dlssnr;
                ngx::ParameterBlock pb(layer->parameters());
                pb.setD3D12Resource(p::kColor, layer->proxy());
                pb.setD3D12Resource(p::kOutput, layer->neural());
                pb.setD3D12Resource(p::kMVec, haveFlow&&desc_.nrUsesFlow() ? layer->motion() : layer->zeroMotion());
                pb.setD3D12Resource(p::kDepth, layer->zeroDepth());
                pb.setU32(p::kColorSubrectWidth, nrW); pb.setU32(p::kColorSubrectHeight, nrH);
                pb.setU32(p::kOutputSubrectWidth, nrW); pb.setU32(p::kOutputSubrectHeight, nrH);
                pb.setU32(p::kMVecSubrectWidth, nrW); pb.setU32(p::kMVecSubrectHeight, nrH);
                pb.setU32(p::kDepthSubrectWidth, nrW); pb.setU32(p::kDepthSubrectHeight, nrH);
                pb.setF32(p::kMVecScaleX, 1.0f); pb.setF32(p::kMVecScaleY, 1.0f);
                pb.setI32(p::kDepthInverted, 1);
                pb.setI32(p::kIndicatorInvertX, 0);
                pb.setI32(p::kIndicatorInvertY, 0);
                pb.setI32(p::kEnabled, 1);
                // A layer resets on a frame reset, and also when an upstream
                // layer changed: Magpie's inputRevision contract.
                const bool layerReset = reset || layer->inputRevision != 1;
                pb.setI32(p::kReset, layerReset ? 1 : 0);
                pb.setI32(p::kStyle, model.style);
                pb.setF32(p::kIntensity, model.intensity);
                pb.setF32(p::kLocalToneStrength, model.tone);
                pb.setF32(p::kLocalStructureStrength, model.structure);
                pb.setF32(p::kSkinStructureStrength, model.skin);
                pb.setI32(p::kUseAutoMask, model.autoMask);
                pb.setI32(p::kUICorrection, model.uiCorrection);
                if (desc_.nrParameterProbe) desc_.nrParameterProbe(layer->parameters(), layer->proxy(), layer->neural(), nrW, nrH);
                static bool injectedFailureConsumed = false;
                if (!injectedFailureConsumed && model.style == 2 && GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_REJECT_NR_STYLE2", nullptr, 0)) {
                    injectedFailureConsumed = true;
                    framedoubler::log::error("settings-test", "injected NR execution rejection before NGX; rollback exercise, not a hardware failure");
                    return false;
                }
                if (GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_NR_RUNTIME_FAILURE", nullptr, 0)) {
                    failedBackend_ = engine::FailedBackend::Nr;
                    framedoubler::log::error("backend-recovery-test", "test-only NR runtime rejection before Evaluate; exercises partially recorded command cleanup, not a hardware failure");
                    return false;
                }
                gpuTimer_.mark(nlist, GpuStage::Nr);
                // Node span: this layer's evaluate + parity decode on its own
                // list. The small encode/composite passes stay in stage spans.
                gpuTimer_.mark(nlist, diagnostics::nrLayerStage(unsigned(layerIndex)));
                uint64_t er = 0; uint32_t es = 0;
                cpuTrace.mark("nrParameters");
                if(previewCheckpoint&&!reset)previewCheckpoint();
                if (!nrAdapter_->snippetEvaluateFeature(nlist, layer->handle(), layer->parameters(), er, es) ||
                    er != static_cast<uint64_t>(NVSDK_NGX_Result_Success)) {
                    diagnostic.stage = "NR Evaluate"; diagnostic.ngx = er; diagnostic.seh = es;
                    Logger::diagnosticContext(diagnostic);
                    framedoubler::log::error("graph", std::format("NR layer {} evaluate failed 0x{:X} seh={}", layerIndex + 1, er, es));
                    failedBackend_ = engine::FailedBackend::Nr;
                    return false;
                }
                cpuTrace.mark("nrEvaluate");
                if(previewCheckpoint&&!reset)previewCheckpoint();
                gpuTimer_.mark(nlist, GpuStage::Nr, true);
                ++metrics_.nrEvaluateCount;
                if (haveFlow) ++metrics_.nrMotionFrames;
                tracker_.uavBarrier(nlist, layer->neural());
                tracker_.transition(nlist, layer->neural(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

                // 4c. Parity decode to the layer's own linear output.
                tracker_.transition(nlist, layer->finalRgba(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                const float constants[8] = {1.0f, 1.0f, 1.0f, desc_.hdrWorking() ? 1.0f : 0.0f,
                    uintBits(nrW), uintBits(nrH), 0.0f, uintBits(layer->model.hdrHighlightProtection ? 1u : 0u)};
                {
                    const UINT layers = UINT(std::max<size_t>(1, nrInstances_.size()));
                    decPass_.bind(nlist, constants, gpuHandleOf(decPass_, 3u * UINT(layerIndex)).ptr,
                                  gpuHandleOf(decPass_, 3u * layers + UINT(layerIndex)).ptr);
                }
                nlist->Dispatch((nrW + 15) / 16, (nrH + 15) / 16, 1);
                tracker_.uavBarrier(nlist, layer->finalRgba());
                tracker_.transition(nlist, layer->finalRgba(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                gpuTimer_.mark(nlist, diagnostics::nrLayerStage(unsigned(layerIndex)), true);
                layer->historyValid = true;
                layer->inputRevision = 1;
            }
            if (layerIndex + 1 < nrInstances_.size()) compositeNrLayer(layerIndex);
            if(desc_.splitNrAcrossSr()&&desc_.stageMark)desc_.stageMark("nr-layer");
        }
        if(std::any_of(interNrPasses_.begin(),interNrPasses_.end(),[](const auto& passes){return !passes.empty();}))interNrColorExecutionLogged_=true;
    }
    if (desc_.stageMark) desc_.stageMark("nr");
    cpuTrace.mark("nr");
    if(previewCheckpoint&&!reset)previewCheckpoint();

    // 5. Final residual composite. Intermediate layers were composed before
    // their consumers above. Keep the single-layer command order unchanged.
    if(nrEnabled_&&nrCreated()){
        gpuTimer_.mark(list,GpuStage::Residual);
        // A reused frame writes the chain output itself: its own source plus
        // the previous frame's NR change carried along the flow.
        if(nrReuseFrame){
            // A zero-length NR sample per layer: the stage means then show the
            // NR time per source frame (what reuse saves), while the P95 keeps
            // the cost of one inference.
            for(size_t i=0;i<nrInstances_.size();++i){
                gpuTimer_.mark(list,diagnostics::nrLayerStage(unsigned(i)));
                gpuTimer_.mark(list,diagnostics::nrLayerStage(unsigned(i)),true);
            }
            gpuTimer_.mark(list,GpuStage::Nr);gpuTimer_.mark(list,GpuStage::Nr,true);
            nrReusePass_->reuse(list,tracker_,desc_.protection);++metrics_.nrReuseFrames;
        }
        if(!nrReuseFrame&&!nrInstances_.empty())compositeNrLayer(nrInstances_.size()-1);
        if(!nrReuseFrame&&nrInstances_.size()>1){
            auto* final=nrInstances_.back()->fullTarget();
            if(desc_.protection.enabled&&!preSrProtectionRgba_&&!interNrProtectionRgba_){
                auto* original=nrBaseInput();
                tracker_.transition(list,original,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,final,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                tracker_.transition(list,residualRgba_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                // Each layer already applies its own SDR/HDR residual policy.
                // This final exclusion mask must preserve the stack's signed
                // temporal output, including pixels outside protected regions.
                float c[40]={1,1,1,1,1,1,desc_.protection.featherPixels,1.f};
                for(size_t i=0;i<4;++i){const auto q=engine::protectionConstants(desc_.protection.regions[i]);c[8+i*4]=q[0];c[9+i*4]=q[1];c[10+i*4]=q[2];c[11+i*4]=q[3];}
                stackProtectionPass_.bind(list,c,gpuHandleOf(stackProtectionPass_,0).ptr,gpuHandleOf(stackProtectionPass_,3).ptr);
                list->Dispatch(((desc_.nrBeforeSr?srcW_:workW_)+15)/16,((desc_.nrBeforeSr?srcH_:workH_)+15)/16,1);
                tracker_.uavBarrier(list,residualRgba_.Get());
            }else{
                // Byte-exact unprotected output, avoiding residual subtraction
                // roundoff and keeping the additional cost explicit.
                tracker_.transition(list,final,D3D12_RESOURCE_STATE_COPY_SOURCE);
                tracker_.transition(list,residualRgba_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
                list->CopyResource(residualRgba_.Get(),final);
                tracker_.transition(list,final,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            }
            tracker_.transition(list,residualRgba_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }
        // Keep an inferred frame's chain output and input, before the
        // stabiliser changes the output, while a following frame may reuse it.
        if(nrReusePass_){
            const bool keep=!nrReuseFrame&&nrReuseScheduler_.reuseMayFollow();
            if(keep)nrReusePass_->store(list,tracker_);
            nrReuseKeyValid_=keep;
            if(!nrReuseFrame)nrReuseInferredPts_=ptsMs;
        }
        // The stabiliser below closes this span: a second Residual pair would
        // overwrite the composite's timestamps and drop its time from the load.
        if(!nrHoldPass_)gpuTimer_.mark(list,GpuStage::Residual,true);
    }

    // 5b. Output stabiliser (anti-flicker, default off). Runs after the last NR
    // layer and the residual composite, before SR/FG, so it can only smooth what
    // NR emitted -- never a generated frame. The pass writes its own target and
    // the result is copied back into residualRgba_, which deliberately leaves
    // every downstream binding (SR, FG, tail colour, diagnostics) untouched.
    if(nrHoldPass_){
        if(!(nrEnabled_&&nrCreated()))gpuTimer_.mark(list,GpuStage::Residual);
        nrHoldPass_->run(list,tracker_,reset,desc_.nrHoldStrength,desc_.nrHoldTolerance);
        if(nrHoldPass_->active()&&nrHoldPass_->result()!=residualRgba_.Get()){
            auto* stabilised=nrHoldPass_->result();
            tracker_.transition(list,stabilised,D3D12_RESOURCE_STATE_COPY_SOURCE);
            tracker_.transition(list,residualRgba_.Get(),D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(residualRgba_.Get(),stabilised);
            tracker_.transition(list,residualRgba_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }
        gpuTimer_.mark(list,GpuStage::Residual,true);
    }

    if(!desc_.splitNrAcrossSr()&&!runBoundaryColor(true))return false;
    if(desc_.nrBeforeSr&&!desc_.splitNrAcrossSr()&&!runSr())return false;
    if(!tailPasses_.empty()){
        if(!dispatchSlotPasses(list,tailPasses_,slot,"tail",!tailColorExecutionLogged_,reset))return false;
        if(desc_.stageMark)desc_.stageMark("tail-color");
        tailColorExecutionLogged_=true;
        cpuTrace.mark("tailColor");
    }
    if(videoHdrBackend_){
        gpuTimer_.mark(list,GpuStage::VideoHdr);
        tracker_.transition(list,videoHdrInput_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float encode[8]={uintBits(workW_),uintBits(workH_),uintBits(workW_),uintBits(workH_),1,0,0,0};
        blitPass_.bind(list,encode,gpuHandleOf(blitPass_,2).ptr,gpuHandleOf(blitPass_,19).ptr);
        list->Dispatch((workW_+15)/16,(workH_+15)/16,1);tracker_.uavBarrier(list,videoHdrInput_.Get());
        tracker_.transition(list,videoHdrInput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list,videoHdrOutput_.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        if(!videoHdrBackend_->evaluate(list,videoHdrInput_.Get(),videoHdrOutput_.Get(),desc_.videoHdr)){
            failedBackend_=engine::FailedBackend::VideoHdr;return false;
        }
        tracker_.uavBarrier(list,videoHdrOutput_.Get());
        tracker_.transition(list,videoHdrOutput_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        gpuTimer_.mark(list,GpuStage::VideoHdr,true);
    }
    // 5. Working frame -> SDR RGBA8 videoFrame[parity] + NVOF chain.
    {
        const UINT srcSlot = videoHdrBackend_?20:2;
        const UINT uavSlot = 3 + parity;
        tracker_.transition(list, tailColorOutput_?tailColorOutput_:(nrEnabled_ && nrCreated() && desc_.finalNrAfterSr()) ? residualRgba_.Get() : (preNrColorOutput_?preNrColorOutput_:workRgba_.Get()),
            D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(list, videoFrame_[parity].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        const float constants[8] = {
            uintBits(workW_), uintBits(workH_),
            uintBits(workW_), uintBits(workH_), hdr10Output()?2.0f:desc_.hdrOutput?0.0f:1.0f, outputDitherStep(), 0, 0 };
        blitPass_.bind(list, constants, gpuHandleOf(blitPass_, srcSlot).ptr, gpuHandleOf(blitPass_, uavSlot).ptr);
        list->Dispatch((workW_ + 15) / 16, (workH_ + 15) / 16, 1);
        tracker_.uavBarrier(list, videoFrame_[parity].Get());
        tracker_.transition(list, videoFrame_[parity].Get(), D3D12_RESOURCE_STATE_COMMON);

    }
    auto* fgMotion=desc_.fgMotionProbe?desc_.fgMotionProbe:
        haveFlow&&desc_.fgUsesFlow()?(flowRefine_?fgBaseFlow_.Get():baseFlow_.Get()):nrZeroMotion_.Get();
    if(hudProtect_){
        const bool useFgFlow=haveFlow&&desc_.fgUsesFlow()&&!desc_.fgMotionProbe;
        hudProtect_->prepare(list,tracker_,gpuTimer_,parity,reset||!prevValid_,useFgFlow,ring_->fence());
        if(!reset&&prevValid_&&useFgFlow)
            fgMotion=hudProtect_->fixMotion(list,tracker_,gpuTimer_,parity,fgMotion);
    }
    const bool crosshairReady=crosshair_&&crosshair_->update(list,tracker_,parity,reset||!prevValid_,ring_->fence());
    auto* fgFrame=crosshairReady?fgInput(parity):hudProtect_?hudProtect_->input(parity):unmaskedVideo(parity);
    previousSource_=sourceFrameId;
    const bool fgBackendAvailable=fgEnabled_&&fgCreated();
    const unsigned fgMultiplier=previewMultiplier&&fgBackendAvailable?std::clamp(previewMultiplier,2u,desc_.fgMultiplier):desc_.fgMultiplier;
    out.fgCandidates=fgBackendAvailable?fgMultiplier-1:0;
    bool resetFg=reset||!prevValid_||fgHistorySkipped_;
    const bool historyValid=!resetFg;
    // FRAMEDOUBLER_TEST_VFG_SKIP_RESETS_HISTORY=1 restores the pre-2026-10-10 rule
    // (a VFG pair skipped for budget resets history) for same-EXE A/B runs.
    static const bool vfgSkipResetsHistory=GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_VFG_SKIP_RESETS_HISTORY",nullptr,0)>0;
    auto decision=fgBackendAvailable?(admitFg?admitFg(out.batch,resetFg):FgDecision::Evaluate):FgDecision::Skip;
    // For VFG a budget seed is a hidden reset Run whose only purpose is to keep
    // history; recording B below keeps it without any Run.
    if(vfgBackend_&&decision==FgDecision::Seed&&historyValid&&!vfgSkipResetsHistory)decision=FgDecision::Skip;
    const bool runFg=decision!=FgDecision::Skip;
    // An overloaded preview pair may afford one reset evaluation now. Seed
    // on this real input so the following pair does not lose another group.
    const bool reseedRejected=decision==FgDecision::Seed;
    out.fgBudgetSeed=reseedRejected;
    if(reseedRejected)resetFg=true;
    // Reduced groups only make sense with valid history; on a reset the
    // seed path already runs a single evaluation.
    const bool reduced=decision==FgDecision::Reduced&&!resetFg;
    out.fgReduced=reduced;
    out.fgFast=vfgBackend_&&!vfgBackend_->directMl()&&!resetFg&&(decision==FgDecision::Fast||decision==FgDecision::FastForBudget);
    out.fgFastForBudget=out.fgFast&&decision==FgDecision::FastForBudget;
    out.fgMixedForBudget=vfgBackend_&&!resetFg&&fgMultiplier==3&&decision==FgDecision::MixedForBudget;
    // A reset has no usable A/B pair. Seed one complete 2X evaluation group;
    // all later subframes would repeat reset work and cannot be presented.
    const uint32_t fgCalls=(resetFg||reduced)?1:fgMultiplier-1;
    const unsigned outputMultiplier=reduced?2u:fgMultiplier;
    if(runFg&&resetFg){
        if(reseedRejected)out.fgSkippedBeforeEval=out.fgCandidates-fgCalls;
        else out.fgSkippedForReset=out.fgCandidates-fgCalls;
    }
    if(reduced)out.fgSkippedBeforeEval=out.fgCandidates-fgCalls;
    out.fgRecovery=runFg&&(fgHistorySkipped_||reseedRejected);
    // VFG history is our explicit A/B input pair, not provider state. A pair
    // skipped for budget still records B, so the next pair interpolates from a
    // valid A: no reset, no hidden seed Run, no second lost group.
    const bool vfgRecordOnly=vfgBackend_&&fgBackendAvailable&&!runFg&&historyValid&&!vfgSkipResetsHistory;
    if(fgBackendAvailable&&!runFg){out.fgSkippedBeforeEval=out.fgCandidates;fgHistorySkipped_=!vfgRecordOnly;}
    if((runFg||vfgRecordOnly)&&vfgBackend_){
        // First timestamp precedes the producer signal/CUDA dependency wait;
        // the matching end follows the consumer copy. The direct-queue span
        // therefore includes actual cross-queue work, not CPU wall time.
        if(runFg){gpuTimer_.mark(list,GpuStage::FgBatch);gpuTimer_.mark(list,GpuStage::Fg1);}
        tracker_.transition(list,fgFrame,D3D12_RESOURCE_STATE_COPY_SOURCE);
        using CaptureMode=VfgBackend::CaptureMode;
        const auto mode=vfgRecordOnly?CaptureMode::HistoryOnly:
            resetFg?CaptureMode::ResetPair:CaptureMode::ComparePair;
        if(!vfgBackend_->capture(list,fgFrame,parity,mode)){failedBackend_=engine::FailedBackend::Fg;return false;}
        tracker_.transition(list,fgFrame,D3D12_RESOURCE_STATE_COMMON);
    }
    composeExclusion(list,parity,parity,!reset&&prevValid_);
    // Live HUD Lock learns from this real frame against the previous one (enhanced colours).
    if(hudLock_&&!hudLock_->update(list,tracker_,parity,!prevValid_))framedoubler::log::warn("hud-lock","update skipped");
    if(fgAntiFlicker_)fgAntiFlicker_->recordReal(list,tracker_,parity,reset||!prevValid_);
    if(!runFg)gpuTimer_.resolve(list);
    if (!submitGraph(slot)) return false;
    if(hudProtect_)hudProtect_->submitted(ring_->lastSignaledValue());
    if(crosshairReady)crosshair_->submitted(ring_->lastSignaledValue());
    if(!runFg)gpuTimer_.submitted(ring_->lastSignaledValue());
    out.videoFenceValue = ring_->lastSignaledValue();
    out.videoFenceObject = ring_->fence();

    // FG reads enhanced SDR color, not the pre-NR guidance input.
    if (runFg && fgCreated()) {
      for(uint32_t sub=1;sub<=fgCalls;++sub){
        const uint32_t generatedSlot=parity+(sub-1)*2;
        const bool useNewerHud=!resetFg&&sub*2>outputMultiplier;
        if(vfgBackend_){
            // GPU producer -> CUDA interpolation -> GPU consumer. No per-frame
            // CPU fence waits/readback; the bounded command ring owns reuse.
            const bool fast=out.fgFast||(out.fgMixedForBudget&&sub!=engine::vfgPrimarySubframe(outputMultiplier));
            if(!vfgBackend_->generate(parity,sub,resetFg?2u:outputMultiplier,resetFg,fast,previewCheckpoint)){failedBackend_=engine::FailedBackend::Fg;return false;}
            auto* flist=ring_->acquireNext(slot,st);if(!flist)return false;
            auto* generated=genFrame_[generatedSlot].Get();
            const bool dml=vfgBackend_->directMl();
            tracker_.transition(flist,generated,dml?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_COPY_DEST);
            if(!vfgBackend_->copyOutput(flist,generated,generatedSlot,resetFg)){failedBackend_=engine::FailedBackend::Fg;return false;}
            if(dml)tracker_.uavBarrier(flist,generated);
            if(!resetFg)composeFgAntiFlicker(flist,generatedSlot,parity,sub,outputMultiplier,vfgBackend_->shotChangeResults(),UINT64(generatedSlot%2)*8u);
            if(crosshairReady&&!resetFg)composeCrosshair(flist,generatedSlot,parity,float(sub)/float(outputMultiplier));
            composeHudLock(flist,generatedSlot,resetFg?parity:1-parity,useNewerHud);
            if(!resetFg)composeHudProtect(flist,generatedSlot,parity,sub,outputMultiplier);
            composeExclusion(flist,generatedSlot+2,resetFg?parity:1-parity,true);
            tracker_.transition(flist,genFrame_[generatedSlot].Get(),D3D12_RESOURCE_STATE_COMMON);
            const auto timingStage=GpuStage(unsigned(GpuStage::Fg1)+sub-1);gpuTimer_.mark(flist,timingStage,true);
            if(sub<fgCalls)gpuTimer_.mark(flist,GpuStage(unsigned(GpuStage::Fg1)+sub));
            else{gpuTimer_.mark(flist,GpuStage::FgBatch,true);gpuTimer_.resolve(flist);}
            if(!submitGraph(slot))return false;
            if(sub==fgCalls)gpuTimer_.submitted(ring_->lastSignaledValue());
            // VFG work is already submitted here; an older frame due now goes out.
            if(previewCheckpoint&&!reset)previewCheckpoint();
            ++out.fgEvaluated;out.hasGenerated=!resetFg;out.genSlot=parity;
            out.genFenceValue=ring_->lastSignaledValue();out.genFenceObject=ring_->fence();out.generatedPtsMs=(prevPtsMs_+ptsMs)*0.5;
            if(out.hasGenerated){
                ++metrics_.fgSubmittedCandidates;
                BatchFrame f;f.identity=out.batch.identity;f.kind=FrameKind::Generated;f.validity=GenerationValidity::Pending;f.subframe=sub;
                f.pts100ns=FrameBatch::interpolate(out.batch.a100ns,out.batch.b100ns,sub,outputMultiplier);
                f.lease=std::make_shared<FrameLease>();f.lease->texture=genFrame_[generatedSlot];f.lease->slot=generatedSlot;
                f.lease->readyFence=out.genFenceValue;f.lease->readyFenceObject=out.genFenceObject;generatedLeases_[generatedSlot]=f.lease;out.batch.append(std::move(f));
            }
            continue;
        }
        auto* flist=ring_->acquireNext(slot,st); if(!flist)return false;
        // 边缘神盾: the refined vectors, same current->previous work-pixel units as baseFlow_.
        auto* motion=fgMotion;
        tracker_.transition(flist,fgFrame,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        if(!desc_.fgMotionProbe)tracker_.transition(flist,motion,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(flist,depthTex_.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        tracker_.transition(flist,genFrame_[generatedSlot].Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        // One status resource for the whole input-frame pair, just like the
        // unchanged input parameters. Later MFG calls may retain its value.
        if(sub==1){
            tracker_.transition(flist,fgDisable_[parity].Get(),D3D12_RESOURCE_STATE_COPY_DEST);
            flist->CopyBufferRegion(fgDisable_[parity].Get(),0,fgDisableInit_.Get(),0,4);
        }
        tracker_.transition(flist,fgDisable_[parity].Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        ngx::DlssFgBackend::EvalDesc fe{};
        fe.hdr=hdr10Output();fe.backbuffer=fgFrame; fe.depth=depthTex_.Get(); fe.mvecs=motion;
        fe.outputInterpolated=genFrame_[generatedSlot].Get(); fe.reset=resetFg;
        fe.outputDisableInterpolation=fgDisable_[parity].Get();
        fe.multiFrameCount=fgCalls;fe.multiFrameIndex=sub;
        fe.frameId=realFrameIndex_+1;
        // ANR consumes current->previous pixel motion directly. NVIDIA DLSSG
        // consumes normalized reverse motion. Verified against exact translated
        // image truth; keep this conversion at the consumer, not in shared flow.
        fe.mvecScaleX=(haveFlow||desc_.fgMotionProbe)&&desc_.frameGenerationBackend!=engine::FrameGenerationBackend::Anr?-1.0f/static_cast<float>(workW_):1.0f;
        fe.mvecScaleY=(haveFlow||desc_.fgMotionProbe)&&desc_.frameGenerationBackend!=engine::FrameGenerationBackend::Anr?-1.0f/static_cast<float>(workH_):1.0f;
        if(sub==1)gpuTimer_.mark(flist,GpuStage::FgBatch);
        const auto timingStage=static_cast<GpuStage>(unsigned(GpuStage::Fg1)+sub-1);gpuTimer_.mark(flist,timingStage);
        cpuTrace.mark("fgPrepare");
        if(previewCheckpoint&&!reset)previewCheckpoint();
        if(!fgBackend_->evaluate(flist,ngxParams_,fe,st)){failedBackend_=engine::FailedBackend::Fg;return false;}
        if((desc_.exclusion.enabled||hudProtect_||manualHud_||hudLock_||fgAntiFlicker_)&&desc_.frameGenerationBackend==engine::FrameGenerationBackend::Anr){
            // ANR's Vulkan bridge fulfills the recorded evaluation when this
            // list is submitted. Post-generation composition in the same list
            // runs before that output exists and is then overwritten. Submit
            // the producer before recording its consumer; queue ordering owns
            // the dependency, with no CPU wait or additional source frame.
            if(!submitGraph(slot))return false;
            flist=ring_->acquireNext(slot,st);if(!flist)return false;
        }
        cpuTrace.mark("fgEvaluate");
        if(previewCheckpoint&&!reset)previewCheckpoint();
        ++out.fgEvaluated;
        gpuTimer_.mark(flist,timingStage,true);if(sub==fgCalls)gpuTimer_.mark(flist,GpuStage::FgBatch,true);
        tracker_.uavBarrier(flist,genFrame_[generatedSlot].Get());
        tracker_.uavBarrier(flist,fgDisable_[parity].Get());
        tracker_.transition(flist,fgDisable_[parity].Get(),D3D12_RESOURCE_STATE_COPY_SOURCE);
        flist->CopyBufferRegion(fgDisableReadback_[generatedSlot].Get(),0,fgDisable_[parity].Get(),0,4);
        if(!resetFg)composeFgAntiFlicker(flist,generatedSlot,parity,sub,outputMultiplier,nullptr,0,fgDisable_[parity].Get());
        if(crosshairReady&&!resetFg)composeCrosshair(flist,generatedSlot,parity,float(sub)/float(outputMultiplier));
        composeHudLock(flist,generatedSlot,resetFg?parity:1-parity,useNewerHud);
        if(!resetFg)composeHudProtect(flist,generatedSlot,parity,sub,outputMultiplier);
        composeExclusion(flist,generatedSlot+2,resetFg?parity:1-parity,true);
        tracker_.transition(flist,fgFrame,D3D12_RESOURCE_STATE_COMMON);
        tracker_.transition(flist,genFrame_[generatedSlot].Get(),D3D12_RESOURCE_STATE_COMMON);
        tracker_.transition(flist,depthTex_.Get(),D3D12_RESOURCE_STATE_COMMON);
        if(sub==fgCalls)gpuTimer_.resolve(flist);
        if(!submitGraph(slot))return false;
        if(sub==fgCalls)gpuTimer_.submitted(ring_->lastSignaledValue());
        out.hasGenerated=!resetFg;
        out.genSlot=parity; out.genFenceValue=ring_->lastSignaledValue();
        out.genFenceObject=ring_->fence();
        out.generatedPtsMs=(prevPtsMs_+ptsMs)*0.5;
        if(out.hasGenerated){
            ++metrics_.fgSubmittedCandidates;
            BatchFrame f;f.identity=out.batch.identity;f.kind=FrameKind::Generated;f.validity=GenerationValidity::Pending;f.subframe=sub;
            f.pts100ns=FrameBatch::interpolate(out.batch.a100ns,out.batch.b100ns,sub,outputMultiplier);
            f.lease=std::make_shared<FrameLease>();f.lease->texture=genFrame_[generatedSlot];f.lease->slot=generatedSlot;f.lease->readyFence=out.genFenceValue;f.lease->readyFenceObject=out.genFenceObject;generatedLeases_[generatedSlot]=f.lease;out.batch.append(std::move(f));
        }
      }
    }
    failedBackend_=engine::FailedBackend::None;
    if(runFg)fgHistorySkipped_=false;
    // uploadFences_ doubles as the DLSS presentation-queue handoff fence for
    // the real frame (presentationReadyFence): it must cover the FG lists that
    // transition videoFrame_[parity] back to COMMON. Recording it before FG
    // (sweep A2, tried 2026-09-22) raised cross-queue barrier errors.
    uploadFences_[parity]=ring_->lastSignaledValue();
    // The capture callback must not rewrite this frame's buffer before the
    // lists submitted above have read it.
    if(gpuDirectFrame)gpuDirectFrame->gpuRead(context_.fence(),uploadFences_[parity]);

    prevPtsMs_ = ptsMs;
    prevValid_ = true;
    ++realFrameIndex_;
    out.realFrameIndex = realFrameIndex_;
    out.videoSlot = parity;
    BatchFrame real;real.identity=out.batch.identity;real.pts100ns=out.batch.b100ns;real.lease=std::make_shared<FrameLease>();real.lease->texture=exclusionVideo_[parity]?exclusionVideo_[parity]:videoFrame_[parity];real.lease->sourceReference=sourceReferences_[parity];real.lease->baseReference=baseReferences_[parity];real.lease->slot=parity;real.lease->readyFence=out.videoFenceValue;real.lease->readyFenceObject=out.videoFenceObject;real.lease->referencesValid=retainReferences;realLeases_[parity]=real.lease;out.batch.append(std::move(real));
    if(framedoubler::log::verboseFrameLogs())framedoubler::log::info("frame-batch",std::format("batch={} epoch={} revision={} source={} a={} b={} count={} realSlot={} realFence={} genSlot={} genFence={}",out.batch.batchId,epoch_,out.batch.identity.settingsRevision,out.batch.identity.sourceFrameId,out.batch.a100ns,out.batch.b100ns,out.batch.count,parity,out.videoFenceValue,out.genSlot,out.genFenceValue));
    if(pausedEligible&&lastAppliedSettings_){
        pausedNrCacheValid_=true;pausedNrFrame_=frame;pausedNrSourceId_=sourceFrameId;pausedNrPts_=ptsMs;
        pausedNrSettings_=lastAppliedSettings_;
    }
    return true;
}

ID3D12Fence* EnhanceGraph::presentationReadyFenceObject(unsigned slot,bool generated)const
{
    if(generated&&slot<kGeneratedPoolSlots){if(auto lease=generatedLeases_[slot].lock())return lease->readyFenceObject.Get();}
    return context_.fence();
}

bool EnhanceGraph::resolveFrame(FrameOutputs& out,uint32_t index)
{
    if(index>=out.batch.count)return false;
    auto& frame=out.batch.frames[index];
    if(!frame.lease||!frame.lease->ready())return false;
    if(frame.kind!=FrameKind::Generated||frame.validity!=GenerationValidity::Pending)return true;
    if(vfgBackend_){
        const auto state=vfgBackend_->submissionState(frame.lease->slot);
        if(state==VfgBackend::SubmissionState::Pending)return false;
        if(state==VfgBackend::SubmissionState::Failed){
            frame.validity=GenerationValidity::Failed;failedBackend_=engine::FailedBackend::Fg;
            return true;
        }
    }
    if(vfgBackend_){
        frame.validity=GenerationValidity::Valid;++metrics_.fgGeneratedFrames;
        return true;
    }
    // Readback heaps may stay mapped; the 4-byte status is read directly.
    auto& mapped=fgDisableMapped_[frame.lease->slot];
    if(!mapped){D3D12_RANGE range{0,4};void* data=nullptr;const HRESULT hr=fgDisableReadback_[frame.lease->slot]->Map(0,&range,&data);
        if(FAILED(hr)){frame.validity=GenerationValidity::Failed;framedoubler::log::error("fg-status",std::format("Map hr=0x{:X}",unsigned(hr)));return true;}mapped=static_cast<const volatile uint8_t*>(data);}
    const bool disabled=*mapped!=0;
    metrics_.fgProviderDisabled+=disabled;
    frame.validity=disabled?GenerationValidity::Disabled:GenerationValidity::Valid;
    if(disabled)++metrics_.fgDisabledFrames;else ++metrics_.fgGeneratedFrames;
    if(framedoubler::log::verboseFrameLogs())framedoubler::log::info("fg-status",std::format("batch={} frame={} epoch={} revision={} subframe={} fence={} providerDisabled={} valid={}",out.batch.batchId,out.realFrameIndex,out.batch.identity.epoch,out.batch.identity.settingsRevision,frame.subframe,frame.lease->readyFence,disabled,!disabled));
    return true;
}

bool EnhanceGraph::resolveGeneration(FrameOutputs& out)
{
    bool complete=true,anyValid=false;
    for(uint32_t i=0;i<out.batch.count;++i){
        if(!resolveFrame(out,i))complete=false;
        const auto& frame=out.batch.frames[i];
        anyValid|=frame.kind==FrameKind::Generated&&frame.validity==GenerationValidity::Valid;
    }
    // Warmup evaluates may have no exposed generated leases, but their status
    // and resources must finish before full-batch completion is reported.
    if(!out.gpuComplete())complete=false;
    if(complete)out.hasGenerated=anyValid;
    return complete;
}
bool EnhanceGraph::vfgAdaMediumMemoryFault() const {
    return vfgBackend_&&vfgBackend_->adaMediumMemoryFault();
}
uint64_t EnhanceGraph::failedNgxResult() const {
    switch(failedBackend_) {
    case engine::FailedBackend::Nr:return nrResult_;
    case engine::FailedBackend::Sr:return srBackend_?srBackend_->createResult():0;
    case engine::FailedBackend::Fg:return fgBackend_&&fgBackend_->createResult()?fgBackend_->createResult():fgInitResult_;
    default:return 0;
    }
}

bool EnhanceGraph::applySettings(const engine::EnhancementSettings& s){
    if(!s.validate().empty()||s.videoDenoiseEnabled!=desc_.videoDenoiseEnabled)return false;
    if(s.hdrOutputMode!=desc_.hdrOutputMode||
       (desc_.enableFg&&s.fgMotion!=desc_.fgMotion)||
       (desc_.enableSr&&s.srMotion!=desc_.srMotion)||
       (desc_.enableNr&&s.nrMotion!=desc_.nrMotion))return false;
    // These change the admitted split topology/reference contract. Refuse
    // before mutating any live parameter; the controller must rebuild.
    if((desc_.splitNrAcrossSr()||interNrProtectionRgba_)&&(!s.nr||s.protection.enabled!=desc_.protection.enabled||
       (s.protection.enabled&&!desc_.protectionBeforeSr()&&!interNrProtectionRgba_)))return false;
    auto nextNr=desc_;engine::describeNrLayers(s,nextNr);
    if(desc_.enableNr&&!desc_.nrLayersSizePolicy.empty()&&nextNr.nrLayersSizePolicy!=desc_.nrLayersSizePolicy)return false;
    if(desc_.enableNr&&(nextNr.nrTemporal!=desc_.nrTemporal||
       (nextNr.nrTemporal&&nextNr.nrAntiFlicker!=desc_.nrAntiFlicker)))return false;
    if(s.nr&&desc_.enableNr){
        if(s.activeNrLayerCount()!=nrInstances_.size())return false;
        for(size_t i=0;i<nrInstances_.size();++i){
            const auto& model=i<nextNr.nrLayersModel.size()?nextNr.nrLayersModel[i]:nextNr.model;
            if(engine::nrModelSelection(s.nrRuntime,model)!=
                engine::nrModelSelection(desc_.nrRuntime,nrInstances_[i]->model))return false;
            const bool temporal=i<nextNr.nrLayersTemporal.size()?nextNr.nrLayersTemporal[i]:nextNr.nrTemporal;
            if(temporal!=nrInstances_[i]->temporalEnabled)return false;
            const auto tier=i<nextNr.nrLayersAntiFlicker.size()?nextNr.nrLayersAntiFlicker[i]:nextNr.nrAntiFlicker;
            const auto previousTier=i<desc_.nrLayersAntiFlicker.size()?desc_.nrLayersAntiFlicker[i]:desc_.nrAntiFlicker;
            if(temporal&&tier!=previousTier)return false;
        }
    }
    // A non-NVIDIA adapter keeps the user's requested NR setting in the UI
    // but has this NGX-only stage explicitly disabled in the graph. Do not
    // reject unrelated live settings in that degraded, playable state.
    if(s.nr&&desc_.enableNr&&!nrCreated())return false;
    const bool usesSharedFlow=dlaaRequested()||nvofStandalone_||(desc_.enableFg&&desc_.fgUsesFlow())||
        (srEnabled_&&desc_.srUsesFlow()&&temporalSrPass(desc_));
    if(usesSharedFlow&&s.opticalFlowBackend!=desc_.opticalFlowBackend)return false;
    // The FG motion refinement (graph DLSS/ANR) owns textures,
    // passes and NVOF's direction.
    if(desc_.enableFg&&desc_.fgUsesFlow()&&s.fgMotionRefine!=desc_.fgMotionRefine)return false;
    // The DLSS-G performance mode selects the runtime and a create-time parameter.
    if(desc_.enableFg&&desc_.frameGenerationBackend==engine::FrameGenerationBackend::Dlss&&s.dlssgLite!=desc_.dlssgLite)return false;
    if(desc_.enableFg&&s.fgAntiFlicker!=desc_.fgAntiFlicker)return false;
    // DLSS allocates multiplier-specific feature/output resources.
    if((desc_.enableNr&&s.nrRuntime!=desc_.nrRuntime)||
       (desc_.enableFg&&(std::max(2u,s.multiplier)!=desc_.fgMultiplier||s.frameGenerationBackend!=desc_.frameGenerationBackend||
        (desc_.frameGenerationBackend==engine::FrameGenerationBackend::Vfg&&(s.vfgQuality!=desc_.vfgQuality||s.vfgAutoRegulate!=desc_.vfgAutoRegulate||s.vfgFlowResolution!=desc_.vfgFlowResolution||s.vfgDirectMl!=desc_.vfgDirectMl))))||
       (desc_.enableSr&&(engine::currentVideoSrQuality(s.videoSrQuality)!=desc_.videoSrQuality||
         ((desc_.videoSrQuality==0||(desc_.dualSr&&desc_.dualSrQuality==0))&&s.dlssSrModel!=desc_.dlssSrModel)))||
       (dlaaRequested()&&s.dlssSrModel!=desc_.dlssSrModel)||
       (s.multiplier>1&&s.frameGenerationBackend==engine::FrameGenerationBackend::Dlss&&(!fgCapsAvailable_||s.multiplier-1>uint32_t(fgMultiFrameMax_))))return false;
    // The colour master switch changes the graph shape (tables + shader branch)
    // and must rebuild; every other colour field is a live uniform update.
    if(s.color.enabled!=desc_.color.enabled)return false;
    if(s.additionalColorCount!=desc_.additionalColorCount)return false;
    for(unsigned i=0;i<s.additionalColorCount;++i){
        const auto& a=s.additionalColors[i];const auto& b=desc_.additionalColors[i];
        if(a.enabled!=b.enabled||(a.enabled&&(a.lutName!=b.lutName||a.lutInputSpace!=b.lutInputSpace)))return false;
    }
    // Anti-aliasing method, quality tier and temporal mode choose shaders and
    // textures (rebuild); the MLAA threshold / strength and history weights are uniforms.
    engine::describeAntiAlias(s,nextNr);
    for(unsigned i=0;i<engine::kMaxAntiAliasInstances;++i)if(!nextNr.antiAlias[i].sameStructure(desc_.antiAlias[i]))return false;
    // Beauty: a node exists while it is enabled; everything inside it is a uniform.
    engine::describeBeauty(s,nextNr);
    for(unsigned i=0;i<engine::kMaxBeautyInstances;++i)if(!nextNr.beauty[i].sameStructure(desc_.beauty[i]))return false;
    if(s.videoHdr.enabled!=desc_.videoHdr.enabled)return false;
    // Output stabiliser: its pass is allocated at build time, so on/off rebuilds; strength and
    // tolerance are uniforms. Neither used to reach a running graph (field report
    // 2026-10-01: switching it on mid-play did nothing until something else rebuilt).
    if(s.exclusion.enabled!=desc_.exclusion.enabled)return false;
    if(fgEnabled_&&(s.activeManualHud()!=desc_.manualHud||
        engine::hudProtectRegions(s.hudProtect,s.exclusion)!=engine::hudProtectRegions(desc_.hudProtect,desc_.exclusion)))return false;
    if((s.nrHoldStrength>0.0f)!=(desc_.nrHoldStrength>0.0f))return false;
    // NR inference reuse: a preview graph allocates its pass only when built
    // with reuse on, so on/off rebuilds; Auto and the manual ratios are live.
    if(desc_.nrReusePreview&&s.nr&&(s.nrReuse!=engine::NrReuseMode::Off)!=(desc_.nrReuse!=engine::NrReuseMode::Off))return false;
    // Switching the referenced .cube re-stages a descriptor, which needs the
    // queue drained: treat it as a rebuild (parameters stay live).
    if(s.color.enabled&&(s.color.lutNameString()!=desc_.color.lutNameString()||s.color.lutInputSpace!=desc_.color.lutInputSpace))return false;
    pausedNrResidualOnly_=false;
    if(pausedNrSettings_){
        auto residualEdit=*pausedNrSettings_;residualEdit.revision=s.revision;
        residualEdit.residual=s.residual;
        // Single-layer settings may use the flat legacy slot while preserving
        // the array for later activation. Residual-only edits of those stored
        // slots are also residual edits, never a model/topology change.
        for(unsigned i=0;i<engine::kMaxNrInstances;++i)residualEdit.nrLayers[i].residual=s.nrLayers[i].residual;
        pausedNrResidualOnly_=residualEdit==s;
    }
    if(!pausedNrResidualOnly_)pausedNrCacheValid_=false;
    if(s.nisSharpness!=desc_.nisSharpness){
        for(auto& scaler:nisSr_)if(scaler&&!scaler->setSharpness(s.nisSharpness/100.f))return false;
        desc_.nisSharpness=s.nisSharpness;
    }
    desc_.vsrStrength=s.vsrStrength;
    lastAppliedSettings_=s;
    desc_.videoHdr=s.videoHdr;
    // The static HDR output tuning is live - the present blit reads the curve and
    // the presenter sends the metadata - so a change has to reach desc_ here. It is
    // not part of the rebuild decision.
    // Keep the same baseline at initialization and live updates. Resolution
    // happens once in VideoPresenter, which knows the actual output monitor.
    desc_.hdrCurve=s.hdrCurve;desc_.hdrMetadata=s.hdrMetadata;
    // Live as well: the presenter decides per frame, so toggling it never needs a
    // graph rebuild. The change is rare, so it is worth one line: a settings
    // round trip that loses the flag is otherwise invisible.
    if(desc_.doviFollow!=s.doviFollow)
        framedoubler::log::info("hdr-dovi",std::format("Dolby Vision follow {} -> {}",desc_.doviFollow?"on":"off",s.doviFollow?"on":"off"));
    desc_.doviFollow=s.doviFollow;
    if(!(s.color==desc_.color)){
        desc_.color=s.color;
        if(s.color.enabled){
            if(nodeColorInstances_[0])nodeColorInstances_[0]->refresh(s.color);
            else refreshColorTables();
        }
    }
    for(unsigned i=0;i<s.additionalColorCount;++i)if(!(s.additionalColors[i]==desc_.additionalColors[i])){
        desc_.additionalColors[i]=s.additionalColors[i];
        if(s.additionalColors[i].enabled){
            if(additionalColorInstances_[i])additionalColorInstances_[i]->refresh(s.additionalColors[i]);
            if(nodeColorInstances_[i+1])nodeColorInstances_[i+1]->refresh(s.additionalColors[i]);
        }
    }
    desc_.antiAlias=nextNr.antiAlias;
    for(size_t i=0;i<antiAliasPasses_.size();++i)if(antiAliasPasses_[i])antiAliasPasses_[i]->refresh(desc_.antiAlias[i]);
    desc_.videoDenoise=s.videoDenoise;
    desc_.beauty=nextNr.beauty;desc_.beautyDetection=nextNr.beautyDetection;
    for(size_t i=0;i<beautyPasses_.size();++i)if(beautyPasses_[i])beautyPasses_[i]->refresh(desc_.beauty[i]);
    if(faceTracker_)faceTracker_->configure(desc_.beautyDetection,beautyMinConfidence());
    desc_.contentRate=s.content;desc_.model=s.model;desc_.residual=s.residual;desc_.protection=s.protection;desc_.exclusion=s.exclusion;desc_.hudProtect=s.hudProtect;desc_.settingsRevision=s.revision;
    desc_.manualHud=s.activeManualHud();
    desc_.nrHoldStrength=s.nrHoldStrength;desc_.nrHoldTolerance=s.nrHoldTolerance;
    if(desc_.nrReusePreview&&s.nr){
        const auto previousReuse=desc_.nrReuse;desc_.nrReuse=s.nrReuse;
        if(nrReusePass_&&desc_.nrReuse!=previousReuse){
            // A manual ratio pins the level; Auto starts from inferring every
            // frame and lets the engine's controller raise it.
            nrReuseScheduler_.setLevel(NrReuseScheduler::levelFor(desc_.nrReuse));
            framedoubler::log::info("nr-reuse",std::format("live mode={} level={}",int(desc_.nrReuse),nrReuseScheduler_.level()));
        }
    }
    // Every live change resets NR's own history below, so the next frame
    // infers instead of carrying a change made with the old parameters.
    nrReuseScheduler_.reset();nrReuseKeyValid_=false;
    desc_.nrLayersModel=std::move(nextNr.nrLayersModel);
    desc_.nrLayersResidual=std::move(nextNr.nrLayersResidual);
    desc_.nrLayersTemporal=std::move(nextNr.nrLayersTemporal);
    desc_.nrLayersAntiFlicker=std::move(nextNr.nrLayersAntiFlicker);
    desc_.nrLayersProtection=std::move(nextNr.nrLayersProtection);
    for(size_t i=0;i<nrInstances_.size();++i){
        auto& layer=*nrInstances_[i];
        if(s.nr){
            layer.model=i<desc_.nrLayersModel.size()?desc_.nrLayersModel[i]:s.model;
            layer.residualSettings=i<desc_.nrLayersResidual.size()?desc_.nrLayersResidual[i]:s.residual;
            const auto& correction=layer.residualSettings.correction;
            framedoubler::log::info("nr-correction",std::format("live revision={} layer={} gain={} mode={} temporal={} style={} amount={} manual={}/{}/{}/{}/{}/{}/{}/{}/{}",
                s.revision,i+1,layer.residualSettings.total,correction.enabled?(correction.automatic?"auto":"manual"):"off",
                layer.temporalEnabled,layer.model.style,correction.autoAmount,
                correction.hue,correction.chroma,correction.highlight,correction.compression,correction.stability,
                correction.neutral,correction.colorKeep,correction.lumaKeep,correction.shadow));
            layer.protection=i<desc_.nrLayersProtection.size()?desc_.nrLayersProtection[i]:s.protection;
        }
        layer.temporal().reset();
        // Reset this feature and its downstream consumers after input/parameter
        // changes, not just the final temporal filter. Rejected settings above
        // leave both the parameters and the history untouched.
        ++layer.inputRevision;
    }
    desc_.fgMultiplier=std::max(2u,s.multiplier);
    const bool temporalMotion=s.usesNrTemporal();
    desc_.enableNvofStandalone=s.nr&&!desc_.stillImage&&(desc_.nrUsesFlow()||temporalMotion);nvofStandalone_=desc_.enableNvofStandalone;
    setNrEnabled(s.nr);setFgEnabled(s.multiplier>1);
    framedoubler::log::info("settings",std::format("requested revision={} intensity={} tone={} structure={} skin={} style={} autoMask={} UI={} residual={}/{}/{}/{}/{} multiplier={}",s.revision,s.model.intensity,s.model.tone,s.model.structure,s.model.skin,s.model.style,s.model.autoMask,s.model.uiCorrection,s.residual.total,s.residual.darken,s.residual.brighten,s.residual.color,s.residual.luminance,s.multiplier));
    return true;
}
void EnhanceGraph::setNrEnabled(bool on)
{
    const bool wasEnabled=nrEnabled_;
    nrEnabled_=on&&nrCreated();
    if(tailColorOutput_){
        // Live colour edits also call this setter. Keep the final blit bound
        // to the tail, rather than silently bypassing every downstream grade.
        // A genuine NR bypass changes only the first tail pass's input.
        if(wasEnabled!=nrEnabled_&&!tailPasses_.empty()){
            const auto& first=tailPasses_.front();
            auto* input=nrEnabled_&&desc_.finalNrAfterSr()?residualRgba_.Get():(preNrColorOutput_?preNrColorOutput_:workRgba_.Get());
            bindSlotPassInput(first,input);
        }
        return;
    }
    // Refresh the section-5 blit SRV exactly as the probe did at runtime
    // (direct write into the visible heap - proven safe for this refresh).
    makeSrv(context_.device(),
        nrEnabled_&&desc_.finalNrAfterSr() ? residualRgba_.Get() : (preNrColorOutput_?preNrColorOutput_:workRgba_.Get()),
        DXGI_FORMAT_R16G16B16A16_FLOAT, cpuHandleOf(blitPass_, 2));
}

ID3D12Fence* EnhanceGraph::contextFence()const{return context_.fence();}
uint32_t EnhanceGraph::actualFlowPerf()const{return nvof_?nvof_->caps().actualPerfLevel:0;}
bool EnhanceGraph::vfgFastReady() const { return vfgBackend_&&vfgBackend_->fastReady(); }
bool EnhanceGraph::vfgDirectMlActive() const { return vfgBackend_&&vfgBackend_->directMl(); }
bool EnhanceGraph::fgCreated() const
{
    return (vfgBackend_&&vfgBackend_->created()) || (fgBackend_ && fgBackend_->created());
}

uint64_t EnhanceGraph::lastNvofSignal() const
{
    return (nvof_ && nvof_->initialized()) ? (nvof_->nextOutValue() - 1) : 0;
}

bool EnhanceGraph::usesComputeQueue() const {return ring_->queue()&&ring_->queue()->GetDesc().Type==D3D12_COMMAND_LIST_TYPE_COMPUTE;}

bool EnhanceGraph::nvofSessionInitialized() const
{
    return nvof_ && nvof_->initialized();
}

uint64_t EnhanceGraph::nvofNextOutValue() const
{
    return (nvof_ && nvof_->initialized()) ? nvof_->nextOutValue() : 0;
}

ID3D12Resource* EnhanceGraph::videoFrameResource(uint32_t slot) const
{
    return slot<2?(exclusionVideo_[slot]?exclusionVideo_[slot].Get():videoFrame_[slot].Get()):nullptr;
}

ID3D12Resource* EnhanceGraph::generatedFrameResource(uint32_t slot) const
{
    return slot < kGeneratedPoolSlots ? genFrame_[slot].Get() : nullptr;
}

// ---------------------------------------------------------------------------
// shutdown: s10 ownership-order teardown of everything the graph owns.
// The NVOF out-fence drain must ALREADY have happened (caller), while the
// ring and fences were alive.
// ---------------------------------------------------------------------------
void EnhanceGraph::shutdown()
{
    pausedNrCacheValid_=pausedNrResidualOnly_=false;pausedNrFrame_=nullptr;
    lastAppliedSettings_.reset();pausedNrSettings_.reset();
    discardEarlyNgxCore();
    if (!initialized_ && !coreHost_ && !nrAdapter_ && !nvof_ && !srcRgba_) return;
    for(unsigned i=0;i<2;++i)if(presentationFences_[i]&&ring_&&ring_->initialized()){
        const HRESULT hr=ring_->queue()->Wait(presentationFences_[i].Get(),presentationValues_[i]);
        if(FAILED(hr))framedoubler::log::error("graph",std::format("presentation teardown wait hr=0x{:X}",unsigned(hr)));
    }
    const bool queueDrained=!ring_||ring_->drainForRelease();
    const bool recordingDiscarded=!ring_||!ring_->initialized()||ring_->discardRecording();
    presentationFences_={};presentationValues_={};
    for(auto& input:hardwareInputFrames_)input.reset();
    Status st = Status::Ok;
    if (nv12Ctx_ != nullptr) { sws_freeContext(nv12Ctx_); nv12Ctx_ = nullptr; }
    bool featuresReleased=true;

    // Release every layer's handle before the session goes away. The snippet
    // requires release before Shutdown1, and each handle was created on this
    // same session, so the order is simply back-to-front of creation.
    for(auto& layer:nrInstances_){
        if(layer->handle()==nullptr)continue;
        uint64_t layerResult=0;uint32_t layerSeh=0;
        const bool safe=nrAdapter_->snippetReleaseFeature(layer->handle(),layerResult,layerSeh);
        featuresReleased=featuresReleased&&safe&&layerResult==uint64_t(NVSDK_NGX_Result_Success)&&layerSeh==0;
        layer->setHandle(nullptr);
    }
    for(auto& layer:nrAutoPool_)if(layer&&layer->handle()){
        uint64_t result=0;uint32_t seh=0;const bool safe=nrAdapter_->snippetReleaseFeature(layer->handle(),result,seh);
        featuresReleased=featuresReleased&&safe&&result==uint64_t(NVSDK_NGX_Result_Success)&&seh==0;layer->setHandle(nullptr);
    }
    gpuDis_.reset();
    srDepth_.Reset();
    srZeroMotion_.Reset();upSrZeroMotion_.Reset();
    upSrDepth_.Reset();
    vfgBackend_.reset();
    nisSr_={};
    if (fgBackend_) featuresReleased=fgBackend_->release()&&featuresReleased;
    if(firstVideoSrBackend_){featuresReleased=firstVideoSrBackend_->release()&&featuresReleased;firstVideoSrBackend_.reset();}
    if(videoSrBackend_){featuresReleased=videoSrBackend_->release()&&featuresReleased;videoSrBackend_.reset();}
    vfxSrBackend_.reset();firstVfxSrBackend_.reset();
    if(videoHdrBackend_)featuresReleased=videoHdrBackend_->release()&&featuresReleased;
    videoHdrBackend_.reset();videoHdrInput_.Reset();videoHdrOutput_.Reset();
    if (srBackend_) featuresReleased=srBackend_->release()&&featuresReleased;
    if(firstDlssSrBackend_){featuresReleased=firstDlssSrBackend_->release()&&featuresReleased;firstDlssSrBackend_.reset();}
    for(auto& d:dlaa_)if(d.backend){featuresReleased=d.backend->release()&&featuresReleased;d.backend.reset();}

    // NVOF teardown in THREE phases (ownership rule proven by t10-L0-r2):
    // a. unregisterAll() while the textures are still alive;
    // b. release the four registered textures (DLL still loaded);
    // c. shutdown() = nvOFDestroy + FreeLibrary.
    if (nvof_ && nvof_->initialized()) {
        framedoubler::Status us = framedoubler::Status::Ok;
        if (!nvof_->unregisterAll(us)) {
            framedoubler::log::error("graph", std::format("nvof unregisterAll failed status={}", static_cast<int>(us)));
        }
    }
    nvofCostTex_.Reset();
    nvofRawTex_.Reset();
    nvofReverseCostTex_.Reset();nvofReverseTex_.Reset();
    nvofInB_.Reset();
    nvofInA_.Reset();
    if (nvof_) nvof_->shutdown();

    if (nvofOutEvent_ != nullptr) { CloseHandle(nvofOutEvent_); nvofOutEvent_ = nullptr; }
    // Each NR instance owns a core-allocated parameter block independently of
    // the shared graph parameters. Destroy it after feature release, while the
    // core is still alive, rather than relying on its shutdown leak fallback.
    if (coreHost_ && coreHost_->initialized()) {
        unsigned releasedNrParameters = 0;
        for(auto layer=nrAutoPool_.rbegin();layer!=nrAutoPool_.rend();++layer)if(*layer&&(*layer)->parameters()){
            coreHost_->destroyParameters((*layer)->parameters());(*layer)->setParameters(nullptr);++releasedNrParameters;
        }
        for (auto layer = nrInstances_.rbegin(); layer != nrInstances_.rend(); ++layer) {
            if ((*layer)->parameters() == nullptr) continue;
            coreHost_->destroyParameters((*layer)->parameters());
            (*layer)->setParameters(nullptr);
            ++releasedNrParameters;
        }
        if (releasedNrParameters != 0) {
            framedoubler::log::info("graph", std::format("NR parameter blocks explicitly destroyed={}", releasedNrParameters));
        }
    }
    if (coreHost_ && coreHost_->initialized() && ngxParams_ != nullptr) {
        coreHost_->destroyParameters(ngxParams_);
        ngxParams_ = nullptr;
    }
    if (nrAdapter_) {
        // Same order as nr_harness: features and parameter blocks are gone, so the
        // snippet shuts down before its IAT shim is restored and the DLL is freed.
        if (nrSnippetInitialized_) {
            uint64_t result = 0;
            uint32_t seh = 0;
            if (!nrAdapter_->snippetShutdown1(context_.device(), result, seh) || result != uint64_t(NVSDK_NGX_Result_Success) || seh != 0) {
                featuresReleased = false;
                framedoubler::log::error("graph", std::format("NR snippet Shutdown1 failed result=0x{:X} seh=0x{:X}", result, seh));
            }
            nrSnippetInitialized_ = false;
        }
        nrAdapter_->restoreCallerCompatibility();
        nrAdapter_->unload();
    }
    log::info("graph", "shutdown: core retention/device health check begin");
    bool retainCore=coreHost_&&coreCache_&&coreCache_->owns(coreHost_)&&initialized_&&featuresReleased&&coreHost_->healthy()&&
        failedBackend_==engine::FailedBackend::None&&SUCCEEDED(context_.device()->GetDeviceRemovedReason())&&
        coreHost_->liveParameterBlockCount()==0&&queueDrained&&recordingDiscarded;
    if (retainCore && coreHost_->fgCompatibility()) retainCore = coreHost_->fgCompatibility()->unbindResources();
    log::info("graph", std::format("shutdown: core retention/device health check complete retain={}", retainCore));
    if(retainCore){
        log::info("ngx-core-cache","event=retain liveParameters=0 featuresReleased=1");
    }else if(coreHost_){
        // Remove the graph's borrow before asking the session to close. On a
        // failed graph it must not survive for a later rebuild.
        if(coreCache_&&coreCache_->owns(coreHost_)){
            coreHost_.reset();(void)coreCache_->close("graph-failure-or-device-removed");
        }else coreHost_->shutdown();
    }else if(coreCache_&&(!initialized_||failedBackend_!=engine::FailedBackend::None)){
        // A failure before NGX initialization can still leave the previous
        // clean core in this device session; do not carry it through recovery.
        (void)coreCache_->close("graph-failed-before-core-borrow");
    }
    ampereSpoofed_=false;

    // Staged explicit release (scope-end destructors then have nothing left).
    decPass_ = ComputePass{};
    rgbPass_={};rgbTex_.Reset();
    for(unsigned i=0;i<2;++i){if(upRgb_[i]&&mappedRgb_[i])upRgb_[i]->Unmap(0,nullptr);mappedRgb_[i]=nullptr;upRgb_[i].Reset();}
    downsampleEncodePass_={};downsampleEncode2xPass_={};downsampleEncode3To2Pass_={};
    residualPass_={};stackProtectionPass_={};flowAdaptPass_={};
    for(auto& layer:nrInstances_)layer->close();
    nrInstances_.clear();
    for(auto& layer:nrAutoPool_)layer.reset();nrAutoLevel_=0;nrAutoPoolReady_=nrAutoResetPending_=false;
    residualRgba_.Reset();preSrProtectionRgba_.Reset();interNrProtectionRgba_.Reset();nrFlow_.Reset();baseFlow_.Reset();
    fgFlowRefined_.Reset();fgFlowFilled_.Reset();fgBaseFlow_.Reset();flowRefinePass_={};flowFillPass_={};fgFlowAdaptPass_={};flowRefine_=flowConsistency_=false;
    for(unsigned i=0;i<kGeneratedPoolSlots;++i){if(fgDisableMapped_[i]&&fgDisableReadback_[i]){D3D12_RANGE written{0,0};fgDisableReadback_[i]->Unmap(0,&written);}fgDisableMapped_[i]=nullptr;fgDisable_[i].Reset();fgDisableReadback_[i].Reset();generatedLeases_[i].reset();genFrame_[i].Reset();}for(auto& lease:realLeases_)lease.reset();fgDisableInit_.Reset();
    encPass_ = ComputePass{};
    blitPass_ = ComputePass{};hdrVideoSrPass_={};srPrescalePass_={};srResolvePass_={};firstSrRestorePass_={};
    yuvPass_ = ComputePass{};
    for(auto i=additionalColorInstances_.rbegin();i!=additionalColorInstances_.rend();++i)i->reset();
    for(auto i=nodeColorInstances_.rbegin();i!=nodeColorInstances_.rend();++i)i->reset();
    nodeColorOutputs_={};tailColorActiveCount_=preNrColorActiveCount_=preSrColorActiveCount_=interNrColorActiveCount_=sourcePostColorActiveCount_=0;
    sourcePostPasses_.clear();preSrPasses_.clear();preNrPasses_.clear();tailPasses_.clear();
    for(auto& passes:interNrPasses_)passes.clear();
    videoDenoisePass_={};videoDenoiseOutput_.Reset();videoDenoiseInput_=nullptr;
    for(auto& pass:antiAliasPasses_)pass.reset();
    antiAliasOutputs_={};
    dlaa_={};antiAliasNotice_.clear();frameFlowValid_=false;
    srHdrRestore_={};firstSrHdrRestore_={};
    for(auto& pass:beautyPasses_)pass.reset();
    beautyOutputs_={};
    if(faceTracker_)faceTracker_->shutdown();
    faceTracker_.reset();beautyOriginal_.Reset();beautyFacesFallback_.Reset();beautyShapesFallback_.Reset();beautyOriginalSource_=nullptr;
    beautyNodesActive_=beautyOriginalValid_=beautyDetectFailureLogged_=false;beautyNotice_.clear();
    sourcePostOutput_=nullptr;
    preSrColorOutput_=nullptr;preSrColorExecutionLogged_=false;
    interNrColorOutputs_={};interNrColorExecutionLogged_=false;
    tailColorOutput_=preNrColorOutput_=nullptr;tailColorExecutionLogged_=preNrColorExecutionLogged_=false;
    colorScratch_={};additionalColorActiveCount_=0;
    colorTableUploads_.clear();
    colorLutStaging_={};colorLutUpload_.clear();colorLutPending_=colorLutSize_=colorLutStagingSlot_=0;
    colorCurveTex_.Reset();colorHueTex_.Reset();colorLumTex_.Reset();colorLutTex_.Reset();
    colorActive_=false;colorDirty_=true;colorTables_={};colorLutNotice_.clear();
    stager_={};
    toneMapPeakNits_=0;
    densifyPass_ = ComputePass{};
    confTex_.Reset();
    flowTex_.Reset();
    depthTex_.Reset();
    nrZeroMotion_.Reset();
    nrZeroDepth_.Reset();
    genFrame_[0].Reset();
    genFrame_[1].Reset();
    videoFrame_[0].Reset();
    videoFrame_[1].Reset();
    finalRgba_.Reset();
    neuralTex_.Reset();
    proxyTex_.Reset();
    exclusionPass_={};exclusionScratch_.Reset();
    hudProtect_.reset();
    manualHud_.reset();
    hudLock_.reset();
    crosshair_.reset();
    fgAntiFlicker_.reset();
    for(auto& r:exclusionVideo_)r.Reset();
    for(auto& r:sourceReferences_)r.Reset();for(auto& r:baseReferences_)r.Reset();workRgba_.Reset();
    comparisonReferenceAllocationFailed_=false;
    preGradeRgba_.Reset();srcRgba_.Reset();videoSrInput_.Reset();videoSrOutput_.Reset();srPrescaled_.Reset();
    nativeVideoSrDirectory_.clear();hdrVideoSrPq_=false;slowDeblurFrames_=0;effectiveVideoSrQuality_=0;
    firstSrInput_.Reset();firstSrOutput_.Reset();firstSrLinear_.Reset();firstSrFlow_.Reset();srAuxW_=srAuxH_=0;
    nrHoldPass_.reset();
    nrReusePass_.reset();
    colorDetail_.close();
    chromaTex_.Reset();
    lumaTex_.Reset();
    upZeroMotion_.Reset();
    upZeroDepth_.Reset();
    upDepth_.Reset();
    upChroma_[0].Reset();
    upChroma_[1].Reset();
    upLuma_[0].Reset();
    upLuma_[1].Reset();
    nvofOutFence_.Reset();
    nvof_.reset();
    fgBackend_.reset();
    srBackend_.reset();
    nrAdapter_.reset();
    coreHost_.reset();
    gpuTimer_.close();initialized_ = false;
    framedoubler::log::info("graph", "shutdown complete (ordered)");
    (void)st;
}

} // namespace framedoubler::pipeline
