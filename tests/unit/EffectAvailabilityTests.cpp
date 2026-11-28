#include "framedoubler/ui/EffectAvailability.h"
#include <iostream>
using namespace framedoubler::ui;
int main() {
    unsigned checks=0, failures=0;
    const EffectGpu devices[] = {{0,false,false,false},{0x10DE,true,true,false},
        {0x10DE,true,false,true},{0x10DE,true,false,false},
        {0x10DE,false,false,false},{0x1002,false,false,false},
        {0x1002,false,false,false},{0x8086,false,false,false}};
    const bool expected[][5] = {{0,0,0,0,0},{1,1,1,1,1},{1,0,1,1,1},
        {1,0,1,0,1},{0,0,0,0,1},{0,0,0,0,1},{0,0,0,0,1},{0,0,0,0,1}};
    for (unsigned device=0;device<8;++device) {
        for (int feature=0;feature<5;++feature) {
            ++checks;
            if (hardwareSupports(HardwareEffect(feature),devices[device])!=expected[device][feature]) ++failures;
        }
    }
    auto verify=[&](bool ok){++checks;if(!ok)++failures;};
    EffectGpu amdGpu{};amdGpu.vendor=0x1002;
    verify(!hardwareSupports(HardwareEffect::NvidiaNrSf,amdGpu));
    EffectGpu ampereGpu{};ampereGpu.vendor=0x10DE;ampereGpu.rtx=true;ampereGpu.ampere=true;
    verify(hardwareSupports(HardwareEffect::Vfg,ampereGpu));
    verify(!hardwareSupports(HardwareEffect::NvidiaNr50,ampereGpu));
    ampereGpu.vendor=0x1002;verify(!hardwareSupports(HardwareEffect::Vfg,ampereGpu));
    // Both merge sides use Ampere: VFG compatibility and streaming Video SR.
    ampereGpu.vendor=0x10DE;
    verify(hardwareSupports(HardwareEffect::NvidiaAmpere,ampereGpu));
    verify(hardwareSupports(HardwareEffect::NvidiaAmpere,devices[1]));
    verify(hardwareSupports(HardwareEffect::NvidiaAmpere,devices[2]));
    verify(!hardwareSupports(HardwareEffect::NvidiaAmpere,devices[3]));
    verify(!hardwareSupports(HardwareEffect::NvidiaAmpere,devices[6]));
    std::cout<<checks<<" checks, "<<failures<<" failures\n";
    return failures ? 1 : 0;
}
