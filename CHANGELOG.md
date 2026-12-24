# 변경 기록

이 프로젝트에서 달라진 주요 내용을 모두 이 파일에 기록합니다.

작성 방식은 [Keep a Changelog](https://keepachangelog.com/ko/1.1.0/)를, 버전 번호는
[유의적 버전](https://semver.org/lang/ko/)을 따릅니다. 최신 버전이 맨 위에 오고, 각 버전은
`새 기능` · `변경` · `수정`으로 나눠 적습니다. 아직 배포하지 않은 변경은 맨 위에 다음 버전
번호로 모으고 `[배포 예정]`을 붙여 두었다가, 배포할 때 그 자리에 배포일을 적습니다.

This file records every notable change to FrameDoubler. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow
[Semantic Versioning](https://semver.org/). The newest version comes first. Starting with 3.3.0,
each version is written in Korean and English; earlier entries are in Korean only.
`[배포 예정]` marks a version that has not been released yet.

## [3.3.0] - 2026-12-24

### 한국어

#### 새 기능

- GTA 6 자막의 위치와 색을 직접 바꾸는 편집 창을 추가했습니다. 설정 → 자막 강화 → GTA 6 → ‘자막 위치와 색’에서 예시 자막을 끌어 옮기고, 채널마다 글자 색·진하기·크기·맞춤·최대 가로 폭을 고를 수 있습니다. 캡처 중이면 현재 게임 화면을 배경으로 놓고 맞출 수 있습니다.
- GitHub에서 NVIDIA 런타임을 받는 속도가 느리거나 연결이 끊기면 설치 창에서 Google Drive를 안내합니다. 직접 받은 ZIP을 ‘받은 ZIP 설치’에서 고르면 앱이 파일을 확인하고 설치합니다.
- 설정 → 정보 맨 아래에 후원 항목을 추가했습니다.

#### 변경

- 처음 설치했을 때 초해상도의 기본 방식을 AI 디블러에서 ‘RTX 비디오 SR · 표준’으로 바꿨습니다. 낮은 해상도의 화면을 대상 크기까지 키웁니다. 이전 버전에서 저장된 방식은 그대로 유지합니다.
- 캡처 카드에서 동작하지 않던 항목을 없앴습니다. 설정 → 성능의 ‘시작 시 보정 구성 요소 미리 준비’는 켜도 캡처를 여는 시간이 줄지 않고 그래픽 메모리만 사용했습니다. NR 레이어의 크기 ‘자동(부하별)’은 항상 1080p로 처리되었으므로 저장된 값도 1080p로 불러옵니다. 오디오 화면의 음성 트랙 목록은 캡처에서 늘 비어 있었습니다.
- 캡처 화면에는 영향을 주지 않던 설정을 없앴습니다. 화면 탭의 ‘Dolby Vision / HDR10+ 설정’, 설정 → 캡쳐의 ‘디코딩’과 ‘자동 디인터레이스’는 영상 파일을 재생할 때만 쓰던 항목입니다. HDR 출력과 화질은 그대로입니다.
- RGB 캡처 화면을 GPU로 보낼 때 색상 변환과 프레임 복사에 드는 CPU 사용량을 줄였습니다.
- 프레임 생성과 화질 옵션을 표시할 때 설정 전체를 반복해서 복사하는 작업을 줄였습니다.
- 자막의 투명 여백을 더 빠르게 찾고 자막과 HUD를 한 번에 전송하도록 개선했습니다.
- 색상 조절 중 바뀐 커브만 다시 계산합니다. 초해상도 품질 목록도 영상 처리 엔진과 같은 기준으로 표시합니다.
- 여러 영상 효과를 함께 쓸 때 처리 순서를 더 빨리 계산하고 색상 보정용 GPU 버퍼를 줄였습니다. LUT를 바꿀 때 새 데이터를 준비한 뒤에만 교체합니다.
- 인물 보정에서 모델을 GPU에 올린 뒤 CPU에 남던 가중치를 해제하고, 얼굴 추적에 필요한 상태만 읽도록 개선했습니다.
- 인물 보정 모델을 더 빠르게 불러옵니다. 파일의 크기나 내부 참조가 잘못된 경우 모델 적용을 중단합니다.
- NR 화질 개선을 한 레이어로 사용할 때 출력 텍스처를 중복 할당하지 않도록 해 GPU 메모리 사용량을 줄였습니다.
- 캡처 카드의 일반 스테레오 소리와 Dolby·DTS 신호를 구분하는 데 드는 CPU 사용량을 줄였습니다.
- 압축 영상 입력에서 쓰지 않는 프레임 버퍼를 줄이고 연결 종료 시 디코딩 대기열과 버퍼를 함께 정리합니다.
- 캡처 카드가 지원하는 형식을 중복 조회하지 않도록 해 해상도·프레임률·픽셀 형식 목록을 더 빨리 준비합니다.
- MJPEG 등 압축 영상으로 연결된 캡처 카드에서 프레임마다 반복하던 입력 버퍼 할당과 색 변환 설정을 줄였습니다.
- 녹화와 즉시 리플레이의 오디오를 처리할 때 변환용 메모리와 AAC 패킷을 재사용하도록 개선했습니다.
- Windows 시스템 인코더로 실시간 녹화할 때 영상 처리가 끝나면 즉시 다음 프레임을 받을 수 있도록 대기 시간을 줄였습니다.
- 음량이 설정값에 도달하면 불필요한 계산을 건너뛰고, 준비가 끝난 출력 장치만 활성 장치로 표시합니다.
- 캡처 오디오의 음량과 비정상 샘플을 검사할 때 CPU 사용량을 줄였습니다.
- 녹화와 즉시 리플레이에 소리를 전달할 때 오디오 처리 스레드의 작업량을 줄였습니다.
- NVIDIA VFG의 DirectML + HLSL 보통·높음 품질에서 모델 생성 시간을 줄이고, GPU에 필요한 고정 데이터를 한 번에 전송합니다. 프레임 합성 시 보간에 쓰는 주소 계산을 공유합니다.
- 여러 효과를 함께 사용할 때 처리 순서와 단계별 해상도를 계산하는 시간을 줄였습니다.
- 색상 보정표(.cube)를 더 빠르게 읽고, 색상 프리셋을 저장하거나 삭제할 때 중복된 파일 쓰기를 줄였습니다.
- NVIDIA 런타임을 FrameDoubler 릴리스 한 곳에서 받습니다. 설정의 ‘내려받기 경로’ 선택은 없앴으며, 이미 설치한 런타임은 다시 받지 않고 그대로 사용합니다.
- 캡처 카드 설정의 ‘캡처 형식은 어떻게 고르나요?’를 누르면 도움말이 열립니다. NV12, YUY2, RGB, P010 가운데 무엇을 골라야 하는지 새로 정리했습니다.
- 모든 게임에서 쓰는 음성 자막과 번역 설정을 새 ‘자막’ 탭으로 옮겼습니다. ‘자막 강화’ 탭에는 표시 방법과 GTA 6 설정만 있습니다.
- GTA 6 자막 구역은 이제 자막을 놓을 위치만 정하며 크기와 길이를 제한하지 않습니다. 자막끼리 겹치거나 HUD 보호 영역에 걸리면 가까운 빈 자리로 비켜납니다.
- 자막마다 자리를 직접 정할 수 있게 되어 설정 → 자막 강화의 ‘하단 중앙 자막 위치’와 ‘GTA 6 자막 배치’를 없앴습니다. GTA 6 자막은 항상 채널별로 표시합니다. ‘한곳에 모아 보기’를 쓰던 경우 업데이트하면 채널별 배치로 바뀌고, 직접 조절한 하단 높이는 기본 높이로 돌아갑니다.
- ‘경찰 무전 표시’ 설정을 ‘경찰 무전’ 행으로 합쳐 표시 방식·크기·언어를 한 줄에서 고를 수 있습니다.
- 온디맨드(팟캐스트) 자막은 어느 위치에서나 화면 너비의 80%까지 넓게 펼쳐 줄 수를 줄입니다.
- 앱에 남아 있던 ‘Beta’와 ‘실험 기능’ 표시를 없앴습니다. NR 레이어의 ‘실험 기능’ 묶음은 ‘기타’로 이름을 바꿨습니다.
- 설정의 ‘재생’을 ‘캡쳐’로 바꾸고 화면 아이콘을 적용했습니다. HDR 출력과 스크린샷 설정은 같은 위치에 있습니다.
- 설정 → 정보에서 제품 소개를 한 줄로 줄이고, 원저작자 표시는 배포 폴더의 `licenses/CREDITS.txt`로 옮겼습니다.
- 설정 → 정보 아래쪽에 표시하던 진단 내용 상자를 없앴습니다. 같은 내용은 ‘진단’ 항목의 복사 버튼으로 복사할 수 있습니다.
- 업데이트 창의 변경 내용을 앱 언어에 맞춰 보여 줍니다. 한국어에서는 한국어로, 다른 언어에서는 영어로 표시합니다.
- GPU 우선순위에 ‘자동’을 추가했습니다. 30fps 게임을 CUDA 방식의 NVIDIA VFG 높음 2배로 플레이할 때 GPU에 여유가 있으면 우선순위를 높여 지연을 줄입니다. 과부하가 이어지거나 생성 프레임이 반복해서 늦으면 ‘높음’으로 돌아갑니다. 기존에 직접 선택한 값은 유지합니다.

#### 수정

- 런타임 설치 때 기존 파일을 확인하거나 이전 버전과 임시 파일을 정리하는 동안 창이 잠시 멈추는 문제를 수정했습니다.
- 내 PC 최적화를 취소하거나 되돌릴 때 이전에 입력한 FPS를 복원합니다. 프레임 생성이 꺼져 있어도 최적화나 신호 제안을 되돌리면 마지막 배율이 유지됩니다. 빠른 설정에서 최적화 적용 여부를 확인하고 다시 측정할 수 있습니다.
- 빠른 설정과 캡처 진단에서 최저 지연을 서로 번갈아 켜고 꺼도 이전 화면 동기화, 출력 제한, 자동 전체 화면 설정이 복원됩니다.
- 녹화에서 NVENC 적응형 양자화(AQ)를 켜도 선택이 저장되지 않던 문제를 고쳤습니다. 즉시 리플레이에도 같은 설정을 적용합니다.
- 캡처 시작 시 표시되는 SDR·HDR과 입력 해상도 글자를 키우고, 전체 화면으로 전환하면 표시 크기도 화면에 맞게 바뀌도록 수정했습니다.
- 상세 프레임 로그에서 각 GPU 처리 단계의 소요 시간이 누락되던 문제를 고쳤습니다.
- 캡처 중에는 화면 탭의 ‘지연 P95’와 복사한 진단 정보의 지연 시간이 항상 0으로 나오던 문제를 수정했습니다. 이제 프리뷰 아래 그래프와 같은 PC 내부 지연을 표시합니다.
- 중국어 간체의 RTSS·수직 동기화 안내에 실제와 다른 실행 파일 이름이 나오던 문제를 수정했습니다.
- 프리셋 이름을 `原画`, `流畅`, `均衡`, `极致` 가운데 하나로 저장하면 앱을 다시 시작할 때 프리셋이 사라지던 문제를 수정했습니다.
- 압축 영상으로 연결된 캡처 카드에서 소리를 다시 연결할 때마다 디코딩용 버퍼가 하나씩 줄어, 여러 번 반복되면 화면이 멈출 수 있던 문제를 수정했습니다.
- 설치 경로에 이모지처럼 Windows 언어 설정으로 표현할 수 없는 글자가 있으면 RTX 30·40 시리즈에서 DLSS 프레임 생성을 준비하지 못하던 문제를 수정했습니다.
- NVIDIA 런타임 설치를 백그라운드로 돌리면 설치가 끝나거나 실패해도 알 수 없던 문제를 수정했습니다. 이제 창을 다시 보여 주며, 다시 시작을 나중으로 미룰 수 있습니다.
- NVIDIA 런타임과 음성 모델을 설치할 때 파일을 확인하고 저장하는 동안 창이 잠시 멈추던 현상을 줄였습니다.
- LUT 파일(.cube)의 입력 범위가 0~1이 아닐 때 색이 틀리게 적용되던 문제를 수정했습니다. `LUT_3D_INPUT_RANGE`가 있거나 BOM이 붙은 파일도 가져올 수 있습니다.
- 이름이 긴 프리셋을 복제하지 못하던 문제를 수정했습니다.
- Windows 오디오 입력이 여러 번 끊긴 뒤에는 다시 연결할 때까지 최대 5초를 기다리던 문제를 수정했습니다. 소리가 정상으로 돌아온 뒤에는 1초 만에 다시 연결합니다.
- 프리셋이나 색상 설정을 저장하는 도중 전원이 꺼지면 빈 파일이 남을 수 있던 문제를 수정했습니다.
- RTX 비디오 초해상도 강도나 NIS 선명도만 조절한 뒤 다시 시작하면 변경한 값이 저장되지 않는 문제를 수정했습니다.
- 자막과 HUD 크기가 바뀌는 중 화면 제출이 반복해서 취소되면 이전 자막 텍스처가 쌓여 GPU 메모리 사용량이 증가하는 문제를 수정했습니다.
- 설정 바로가기가 늦게 표시되는 항목도 찾도록 수정했습니다. 다른 탭을 열거나 직접 스크롤하면 자동 이동이 멈춥니다. 작은 창에서도 선택한 탭이 보이도록 했습니다. HDR 고급 설정은 펼칠 때만 불러옵니다.
- DeckLink 입력 이름과 프리셋 저장 실패 안내가 선택한 언어로 표시되도록 수정했습니다.
- 캡처 세션이 빠르게 바뀌면 직전 세션의 프레임 통계가 잠시 표시될 수 있는 문제를 수정했습니다. 지연 통계를 계산할 때 임시 메모리를 재사용합니다.
- CUDA 프레임 생성에서 같은 출력 위치에 여러 작업이 대기할 때 이전 작업의 완료를 최신 프레임의 성공으로 잘못 판단할 수 있는 문제를 수정했습니다.
- NR의 설정을 그래픽 드라이버에 전달하다 오류가 발생하면 해당 처리를 중단하고 복구 경로로 돌아가도록 했습니다.
- NVIDIA 광학 흐름 초기화 실패 후 재시도할 때 이전 세션이 남는 문제를 고치고, 장치에서 출력 버퍼를 해제한 뒤 해당 버퍼를 다시 사용하지 않도록 했습니다.
- DLSS 프레임 생성과 초해상도에서 초기화가 실패했는데도 기능이 준비된 것으로 처리하거나 잘못된 핸들을 해제할 수 있는 문제를 수정했습니다.
- RTX Video 초해상도와 HDR 초기화가 실패할 때 확보한 자원을 즉시 반환하고, 재시도 중 같은 자원을 두 번 해제하지 않도록 수정했습니다.
- 영상 창을 다시 만든 뒤 입력 형식 배지가 표시되지 않는 문제를 고치고, 배지를 그릴 때 쓰는 메모리를 줄였습니다.
- 캡쳐 재연결 시 이전 오디오 장치 정보와 프레임 알림이 남는 문제를 수정했습니다. 오디오 복구 여부를 확인할 때 장치 경로를 반복해서 분석하는 작업도 줄였습니다.
- Elgato 캡쳐 장치를 바꿀 때 이전 장치의 톤 매핑 설정을 잘못 복원할 수 있는 문제를 수정했습니다. 4K X에서 전용 속성 인터페이스를 제공하지 않아도 USB 영상 제어를 통해 HDR 정보를 확인합니다.
- Magewell 저지연 캡처에서 프레임을 전달할 수 없는 경우 전송 버퍼와 장치를 정리한 뒤 일반 캡처로 복귀하도록 개선했습니다.
- DeckLink 캡처를 중지했거나 신호 준비에 실패한 뒤 이전 연결 정보로 캡처를 시작하지 않도록 수정했습니다.
- WASAPI 입력을 열거나 다시 연결하는 동안 음량 조절과 영상 동기화가 장치 응답을 기다리는 현상을 줄였습니다.
- AVerMedia 장치 전환에 실패한 뒤 이전 장치를 다시 선택했을 때, 실제로 연결되지 않았는데도 연결된 것으로 판단하는 문제를 수정했습니다.
- 같은 이름의 캡처 카드가 여러 대일 때 AVerMedia 오디오 장치를 정확한 경로로 찾고, 오디오 형식 변경에 실패한 뒤 원래 형식이 돌아오면 소리를 다시 연결합니다.
- 캡처 장치 연결을 끊은 뒤 늦게 도착한 오디오를 무시하고, Y210·P210 캡처 해상도를 바꿀 때 필요한 버퍼 크기를 올바르게 계산합니다.
- GPU가 캡처 영상을 읽는 동안 임시 메모리가 부족하면 해당 프레임을 건너뛰어 화면 손상을 방지합니다.
- 압축 캡처에서 시각 정보가 없는 프레임은 디코더의 시간 통계에서 제외합니다. D3D11 영상의 해상도가 바뀌면 공유 화면도 새 크기에 맞춰 준비합니다.
- 실시간 NVENC 녹화 시작 시 영상 크기와 색 형식을 먼저 확인하고, 초기화에 실패하면 다음 시도 전에 할당한 자원을 정리합니다.
- 구형 프리셋을 가져오다가 저장에 실패해도 저장되지 않은 항목이 목록에 남던 문제를 수정했습니다.
- 경찰 무전의 상황 카드와 무전 대사 배경이 내용과 관계없이 구역 너비만큼 넓게 표시되던 문제를 고쳤습니다. 이제 글자 길이에 맞춰 줄어듭니다.
- 영어처럼 이름표가 긴 언어에서 상황 카드의 항목 이름이 잘리던 문제를 고쳤습니다.
- 일부 언어에서 자막 설정, 자막 채널과 설정 메뉴 이름이 엉뚱한 뜻으로 번역되어 있던 문제를 고쳤습니다.
- 아랍어에서 설정 이름이 도움말 표시와 떨어지거나 겹치던 문제를 고쳤습니다.
- 도움말에서 DLSS 성능 모드가 RTX 50 시리즈에서만 동작한다고 잘못 안내하던 내용을 바로잡았습니다. RTX 40 시리즈의 2X에서도 쓸 수 있습니다.
- GTA 6 채널별 자막을 처음 표시할 때 창이 잠시 멈추거나 짧은 자막이 보이지 않던 문제를 줄였습니다.
- GPU로 화면을 그릴 때 자막용 그래픽 장치가 응답을 잃으면 앱이 종료될 수 있던 문제를 수정했습니다. 자막 표시를 한 번 복구하고 실패하면 대체 방식으로 표시합니다.
- 전체 화면에서 프로 모드로 돌아올 때 영상 크기를 두 번 바꾸면서 생기던 지연을 줄였습니다.
- 캡처 오디오 형식을 바꿀 때 이전 형식의 대기 데이터가 섞이지 않게 하고, 샘플 크기나 채널 정보가 잘못된 입력을 처리 전에 걸러냅니다.
- 압축 오디오 출력 장치를 다시 연결할 때 이전 연결의 소리 조각과 오류 표시가 남을 수 있던 문제를 고쳤습니다.
- 일부 캡처 카드에서 압축 오디오의 길이를 잘못 읽어 Dolby 소리가 나오지 않던 문제와 오디오 형식 재시도 중 종료될 수 있던 문제를 고쳤습니다.
- 캡처 카드에서 Dolby·DTS 신호가 나뉘거나 늦게 도착할 때 압축된 데이터가 순간적으로 큰 잡음으로 재생될 수 있던 문제를 고쳤습니다.
- 캡처 카드가 소리를 긴 단위로 모아서 보낼 때 재생 버퍼가 비어 소리가 튀거나 끊길 수 있던 문제를 줄였습니다.
- PC 듣기 음량을 100%보다 높였을 때 소리가 출력 범위를 넘어 잘려도 진단 로그에 항상 0으로 기록되던 문제를 고쳤습니다.

### English

#### New features

- Added an editor for the position and color of GTA 6 subtitles. In Settings → Enhanced Sub → GTA 6 → “Subtitle position and color”, drag the sample subtitles into place and set the text color, strength, size, alignment and maximum width of each channel. While capturing, you can use the current game picture as the background.
- When the NVIDIA runtime downloads slowly from GitHub or the connection drops, the setup window points you to Google Drive. Choose the ZIP you downloaded with “Install downloaded ZIP” and the app checks and installs it.
- Added a support link at the bottom of Settings → About.

#### Changes

- New installations now use ‘RTX Video SR · Standard’ for super resolution instead of AI deblur. It upscales lower-resolution pictures to the target size. A method saved by an earlier version is kept.
- Removed options that did nothing with a capture card. “Prewarm enhancement components at startup” in Settings → Performance used graphics memory without making capture open faster. The NR layer size “Auto (by load)” always ran at 1080p, so saved values now load as 1080p. The audio track list was always empty for capture.
- Removed settings that had no effect on captured video: Dolby Vision / HDR10+ settings on the Display tab, and Decode and Automatic deinterlacing in Settings → Capture. They applied only to video file playback. HDR output and picture quality are unchanged.
- Reduced CPU work when converting and copying RGB capture frames for the GPU.
- Reduced repeated copying of settings when displaying frame generation and image quality controls.
- Sped up transparent border detection and combined subtitle and HUD uploads into one staging buffer.
- The color controls recalculate only edited curves. Super resolution quality choices now use the same tier mapping as the video engine.
- Multiple effects now resolve their processing order faster. Color grading uses fewer GPU upload buffers and keeps the previous LUT until its replacement is ready.
- Face enhancement releases CPU weights after upload and reads back only the status needed for tracking.
- Face enhancement models load faster. Loading stops if a model has invalid sizes or references.
- Reduced GPU memory usage for single-layer NR by reusing the existing output texture.
- Reduced CPU work when distinguishing stereo PCM from Dolby and DTS signals on capture cards.
- Compressed capture now uses fewer frame buffers and releases queued packets and buffers together on disconnect.
- Fewer repeated format checks speed up resolution, frame rate, and pixel format lists for capture cards that offer many modes.
- Compressed capture, including MJPEG, now reuses input buffers and color conversion settings between frames.
- Recording and instant replay now reuse audio conversion buffers and AAC packet storage.
- Live recording with the Windows system encoder now responds to completion events directly, reducing the wait between frames.
- Reduced audio processing once the target volume is reached and show an output device as active only after it opens successfully.
- Reduced CPU work when measuring capture audio levels and checking for invalid samples.
- Audio delivery to recording and instant replay takes less work on the audio thread.
- NVIDIA VFG builds DirectML + HLSL models faster at Medium and High quality and uploads static data to the GPU in one batch. Frame synthesis also reuses sampling coordinates across channels.
- Calculating the order and resolution of processing steps takes less time when several effects are in use.
- Color lookup tables (.cube) load faster. Saving or deleting a color preset now writes the file only once.
- The NVIDIA runtime is now downloaded from the FrameDoubler release only. The “Download source” choice in Settings is gone. A runtime you already installed keeps working without another download.
- “How do I choose a capture format?” in the capture card settings now opens Help, which explains when to pick NV12, YUY2, RGB or P010.
- Speech subtitles and translation for any game moved to the new “Subtitles” tab. “Enhanced Sub” now holds only the display and GTA 6 settings.
- A GTA 6 subtitle zone now only sets where subtitles appear and does not limit their size or length. Subtitles that would overlap each other or a protected HUD area move to the nearest free spot.
- Removed “Bottom-center caption position” and “GTA 6 Subtitle Layout” from Settings → Enhanced Sub, because you can now place each subtitle yourself. GTA 6 subtitles are always shown by channel. If you used “Group Together”, updating switches you to the by-channel layout, and a custom bottom height returns to the default.
- Merged the police radio display setting into the “Police radio” row, so view, size and language are on one line.
- On demand (podcast) subtitles spread up to 80% of the screen width in any position, so they take fewer lines.
- Removed the remaining “Beta” and “Experimental” labels from the app. The “Experimental” group in the NR layers is now called “Other”.
- Renamed Playback to Capture in Settings and replaced the play icon with a display icon. HDR output and screenshot settings remain in the same place.
- Shortened the product description in Settings → About and moved project credits to `licenses/CREDITS.txt` in the portable package.
- Removed the diagnostics box at the bottom of Settings → About. The Copy button next to “Diagnostics” copies the same information.
- The update window now shows what changed in your language: Korean when the app is in Korean, English in every other language.
- Added “Auto” to GPU priority. When you play a 30fps game with NVIDIA VFG High 2X on CUDA and the GPU has headroom, FrameDoubler raises its priority to reduce latency. It goes back to “High” if the GPU stays overloaded or generated frames keep arriving late. A value you picked yourself is kept.

#### Fixes

- Kept the window responsive while checking existing runtime files and cleaning up temporary files and the previous version.
- Canceling or undoing PC optimization restores your custom FPS. Undoing optimization or a signal suggestion restores the previous multiplier even if frame generation was off. Quick settings shows the applied state and lets you run optimization again.
- Switching lowest latency on in quick settings and off in capture diagnostics, or vice versa, now restores the previous display sync, frame cap and automatic fullscreen settings.
- The NVENC adaptive quantization (AQ) switch now saves its state and updates instant replay as well as recording.
- Enlarged the SDR/HDR and resolution label shown when capture starts. It now resizes when you enter or leave full screen.
- Restored per-stage GPU timings in verbose frame logs.
- Fixed “Latency P95” on the Display tab and the latency in copied diagnostics always showing 0 during capture. They now show the PC latency used by the chart below the preview.
- Fixed a wrong program file name in the Simplified Chinese hints for RTSS and vertical sync.
- Fixed presets named `原画`, `流畅`, `均衡` or `极致` disappearing when the app restarted.
- Fixed the picture freezing after the sound was reconnected several times on capture cards that send compressed video. Each reconnection used to lose one decoding buffer.
- Fixed DLSS Frame Generation failing to start on RTX 30 and 40 Series cards when the install path has characters that the Windows language setting cannot represent, such as emoji.
- Fixed missing notices when an NVIDIA runtime installation finished or failed in the background. The window now comes back, and you can restart later.
- Reduced the pauses in the window while the NVIDIA runtime and speech models are being checked and saved.
- Fixed wrong colors from LUT files (.cube) whose input range is not 0 to 1. Files with `LUT_3D_INPUT_RANGE` or a BOM can now be imported too.
- Fixed presets with long names that could not be duplicated.
- Fixed a wait of up to 5 seconds before a Windows audio input reconnected after several earlier drops. Once the sound has recovered, the next reconnection starts after 1 second.
- Fixed a case where a power loss while saving presets or color settings could leave an empty file.
- Fixed changes to RTX Video Super Resolution strength or NIS sharpness being lost on restart when no other setting changed.
- Fixed GPU memory growth when frames were repeatedly cancelled while subtitles or the HUD changed size.
- Settings shortcuts now wait for controls to load. Switching tabs or scrolling manually cancels automatic scrolling, and the selected tab stays visible in smaller windows. Advanced HDR controls load only when expanded.
- DeckLink input names and preset save errors now use the selected language.
- Fixed a brief display of stale frame statistics when capture sessions changed rapidly. Latency calculations now reuse temporary storage.
- Fixed a CUDA frame generation issue where an earlier job could mark a newer frame as ready when multiple jobs shared an output slot.
- NR now stops and enters recovery if the graphics driver fails while applying its settings.
- Fixed leftover NVIDIA optical flow sessions after initialization retries and prevented submissions after output buffers were unregistered.
- Fixed DLSS Frame Generation and Super Resolution treating failed initialization as a usable feature or releasing an invalid handle.
- RTX Video Super Resolution and HDR now clean up resources immediately after initialization failures and avoid duplicate releases during retries.
- Fixed the input format badge disappearing after video window recreation and reduced the memory needed to draw it.
- Cleared stale audio device details and frame notifications on capture reconnect. Audio recovery checks now reuse the input selection made at connection time.
- Fixed tone mapping being restored to the wrong Elgato device when switching inputs. The 4K X can now report HDR through USB video controls even when its dedicated property interface is unavailable.
- Magewell low-latency capture now releases its transfer buffers and device before falling back to normal capture if frame delivery throws an exception.
- DeckLink capture no longer starts with stale signal information after a stop or failed signal setup.
- Volume changes and video sync no longer wait for a WASAPI input session to finish opening or reconnecting.
- Fixed AVerMedia audio reporting a successful connection when returning to the previous device after a failed switch.
- When multiple capture cards share a name, AVerMedia audio now prefers the exact device path. If a format change fails, audio reconnects when the original format returns.
- Late audio samples are ignored after a capture device disconnects. Buffer sizes are now calculated correctly when switching Y210 or P210 capture resolutions.
- If temporary memory runs out while the GPU is reading a capture frame, the incoming frame is skipped to prevent image corruption.
- Compressed capture now ignores missing timestamps in decoder statistics and refreshes shared D3D11 textures when the input resolution changes.
- Live NVENC recording now checks the input dimensions and pixel format before starting and releases resources after a failed start so the next attempt can start cleanly.
- Fixed an issue where importing legacy presets could leave unsaved entries in the list if saving failed.
- Fixed the police radio situation card and radio line filling the whole width of their zone regardless of content. They now shrink to fit the text.
- Fixed item names being cut off in the situation card in languages with longer labels, such as English.
- Fixed wrong translations for subtitle settings, subtitle channels and settings menu names in some languages.
- Fixed setting names drifting away from or overlapping the help mark in Arabic.
- Corrected the help text that said DLSS performance mode works only on the RTX 50 series. It also works at 2X on the RTX 40 series.
- Reduced the brief freeze, and short subtitles that never appeared, when GTA 6 channel subtitles are first shown.
- Fixed a problem that could close the app when the subtitle graphics device stopped responding while the window was drawn by the GPU. The app restores the subtitle display once and switches to a fallback if that fails.
- Reduced the delay when returning from full screen to Pro mode, caused by resizing the picture twice.
- Fixed stale audio data during format changes and rejected inconsistent sample sizes or channel layouts before processing capture audio.
- Fixed leftover audio fragments and stale errors when reconnecting a compressed audio output device.
- Fixed missing Dolby audio on some capture cards when reading encoded packet lengths, and a crash when retrying an unsupported audio format.
- Fixed compressed Dolby or DTS data that could play as a burst of loud noise when it arrived split or late from the capture card.
- Reduced crackling and dropouts caused by an empty playback buffer when a capture card sends audio in long blocks.
- Fixed the diagnostic log always recording 0 for clipped audio when local monitoring was louder than 100%.

---

## [3.2.11] - 2026-12-20

### 변경

- 창이 1초 이상 응답하지 않으면 원인 파악에 도움이 되도록 앱 로그에 지연 시간과 호출 위치를 기록합니다.
- NR 레이어의 피부 항목을 ‘인물 피부 보정’ 스위치와 ‘피부 질감 강도’로 바꾸고 모델 강도 바로 아래로 옮겼습니다. 피부 질감 강도(0.00~2.00, 기본 1.00)를 낮추면 피부가 부드러워지고 높이면 피부결이 살아납니다.

### 수정

- 프로 모드 등 시작 화면을 준비한 뒤 창을 표시하도록 바꾸고, 설정을 처음 열거나 언어 목록과 업데이트 안내를 표시할 때 잠시 조작이 멈추던 현상을 줄였습니다.
- 업데이트 후 첫 실행이나 그날 처음 실행할 때 앱과 GTA 6 자막의 업데이트를 확인하면서 창이 멈출 수 있던 문제를 수정했습니다. 앱 업데이트 파일을 준비하고 내려받는 동안에도 창을 조작할 수 있습니다.
- NR 화질 개선에서 피부 값을 지정해도 화면에 반영되지 않던 문제를 수정했습니다. 인물 피부 보정을 켜면 자동 마스크도 함께 켜져 주로 인물의 피부에 적용됩니다. 이전에 피부 값을 지정해 둔 프로필은 업데이트 후 그 값이 적용됩니다.

---

## [3.2.10] - 2026-12-19

### 새 기능

- GTA 6 경찰 무전 표시를 ‘상세’와 ‘간편’ 중에서 고를 수 있습니다. 기본값인 상세는 상황 카드를 유지하고, 간편은 화자와 최신 무전만 한 줄로 표시합니다.
- NVIDIA VFG의 DirectML 높음 품질에서 흐름 해상도를 기본 540p에서 448p 또는 384p로 낮춰 GPU 부하를 줄일 수 있습니다. 빠른 움직임의 윤곽이 흐려질 수 있으며 보통 품질과 별도로 저장합니다.
- 캡처 카드 설정에서 콘솔별로 장치, 영상 형식, 입력 색상과 오디오 입력을 이름으로 저장하고 불러올 수 있습니다. 저장한 입력을 찾지 못하면 현재 선택을 유지합니다.
- 녹화 중 잠시 멈췄다가 같은 파일에 이어서 저장할 수 있습니다. 프로 모드, 전체 화면, 간단 모드에서 일시정지와 재개 버튼을 누르거나 설정에서 단축키를 지정하세요. 멈춘 동안 게임 화면과 소리, 마이크, 세로 사본은 녹화에서 빠지고 즉시 리플레이는 계속 동작합니다.

### 변경

- GTA 6 경찰 무전은 왼쪽·오른쪽 상단에 배치합니다. 상세 보기에서는 바로 아래 구역을 비워 두고, 글자 크기를 유지한 채 상황 카드를 내용에 맞게 펼칩니다. 무전 대사 배경은 문장 길이에 맞춰 늘어납니다.
- GTA 6 하단 중앙의 온디맨드와 주변 인물 대사는 양옆이 비고 보호 영역과 겹치지 않으면 화면 너비의 60%까지 넓게 표시합니다.
- HUD 잠금을 켜면 모서리의 고정 글자를 더 빨리 보호합니다. VFG에서는 두 입력에 모두 보이는 미니맵 테두리와 방향 표시의 흔들림도 줄였습니다.
- 캡처 카드가 재연결을 마치거나 일시정지 중에 설정을 바꾸면 다음 확인 주기를 기다리지 않고 바로 반영합니다.

### 수정

- GTA 6 경찰 상황 카드에서 장소·차량·복장이 영어나 빈칸으로 나오던 경우를 줄이고 용의자 키를 cm로 표시했습니다. 무전 대사에도 적용하려면 기본 자막을 2026.12.19.1로 업데이트하세요.
- 프로 모드에서 처리 부하가 두 값 사이를 빠르게 오갈 때 원형 그래프가 한쪽 값에 멈춰 보이던 문제를 수정했습니다.
- 창을 끌다가 취소하고 전체 화면으로 전환하면 작은 창의 영상이 그대로 늘어나 흐릿해지던 문제를 수정했습니다.
- 캡처 카드의 시간 정보가 잠시 흔들려도 영상이 이어지면 프레임 생성과 NR 보정 이력을 유지합니다.
- 프로 모드에서 통계를 갱신할 때 DirectML 구성 요소를 반복해서 확인하면서 메모리 사용량이 늘어나던 문제를 수정했습니다.
- NVIDIA VFG의 DirectML 보통·높음 품질에서 장시간 사용할수록 메모리 사용량이 늘어나는 문제를 줄이고 첫 생성 프레임의 대기 시간을 단축했습니다.
- NR 화질 개선에서 깜빡임 방지 단계를 바꾸면 각 층에 바로 적용됩니다. ‘저주파 시간 재구성’이 밝기 변화를 부드럽게 처리하도록 고치고, 보호 영역을 지정해도 그 밖의 화면에는 보정이 유지되도록 했습니다.

---

## [3.2.9] - 2026-12-18

### 새 기능

- G-SYNC 모니터에서 전체 화면으로 볼 때 어두운 장면이 깜빡이는 현상을 막는 ‘고정 주사율’을 추가했습니다. 이 깜빡임은 아래쪽 제어바를 띄우거나 녹화하는 동안에만 잠시 사라지고, 제어바를 숨기거나 녹화를 마치면 다시 나타납니다. 프로 모드 → 화면 → NVIDIA G-SYNC 설정에서 ‘고정 주사율’을 누르고 다시 시작하면 FrameDoubler에서만 G-SYNC를 끄므로 깜빡임이 생기지 않습니다. 다른 게임의 G-SYNC는 그대로이며 ‘원래 설정 복원’으로 되돌릴 수 있습니다. 도움말에 원인과 PS5 VRR 안내를 추가했습니다.
- Magewell Pro Capture·Eco Capture에서 5.1·7.1 LPCM과 Dolby 캡처 오디오를 받습니다. 캡처 오디오에서 영상 장치의 오디오나 같은 카드의 입력을 고르면 Magewell SDK로 HDMI의 모든 채널을 읽고, SDK 오디오를 쓸 수 없으면 기존 스테레오 입력으로 돌아갑니다.

### 변경

- NVIDIA G-SYNC 설정의 ‘복구’ 버튼 이름을 실제 동작에 맞춰 ‘G-SYNC 사용’으로 바꾸고, 아직 설정하지 않은 상태는 ‘드라이버 설정을 따름’으로 표시합니다.
- 7.1 캡처 오디오를 녹화하거나 즉시 리플레이로 저장하면 스테레오 대신 AAC 5.1로 합쳐 저장합니다.
- 프로 모드와 설정에서 첫 화면이 더 빨리 보이도록 창을 먼저 그리고 선택 메뉴는 처음 열 때 준비합니다. NVIDIA VFG의 왕관은 글꼴에 관계없이 같은 아이콘으로 표시합니다.
- 첫 실행과 업데이트 직후의 대기 시간을 줄이기 위해 화면 구성 파일을 미리 컴파일해 실행 파일에 넣었습니다.
- 실행할 때 오버레이 프로그램을 한 번에 확인하고, 첫 화면이 열린 뒤 이전 버전에서 쌓인 화면 캐시를 정리합니다.
- 표시 언어와 영어 문구만 읽도록 바꿔 앱 시작과 언어 전환의 대기 시간을 줄였습니다.
- 앱을 열 때 자동 선택 또는 직접 지정한 그래픽카드의 지원 여부를 다른 준비 작업과 함께 확인하고, 색상·화면 설정과 대화상자는 처음 사용할 때 불러옵니다.
- 소프트웨어 화면에서 애니메이션을 그리는 간격을 모니터 주사율에 맞춰 유휴 상태에서 화면을 다시 그리는 횟수를 줄였습니다.

### 수정

- RTX 40 시리즈에서 이전 CUDA VFG 보통 품질 오류 때문에 DirectML 보통까지 낮음으로 바뀌던 문제를 고쳤습니다. 높음 자동 조절에서 문제가 된 보통 모델을 불러오지 않으며, 프로 모드에서 이전 오류 기록을 지우고 보통 품질을 다시 시도할 수 있습니다.
- HDR 영상에서 NR 화질 개선을 켜고 시점을 돌릴 때 검은 화면 가장자리와 모서리가 순간적으로 밝아지던 현상을 줄였습니다.

---

## [3.2.8] - 2026-12-17

### 새 기능

- GTA 6 자막이 설치되어 있으면 앱을 시작할 때 하루 한 번 새 번역을 확인합니다. 새 번역이 있으면 알림에 버전과 설치 위치를 안내하고 설정에도 표시합니다. 설치하려면 설정 → 자막 강화에서 ‘번역 업데이트’를 누르세요.
- 공통 자막 크기와 GTA 6 채널별 자막 크기에 ‘작게’보다 한 단계 작은 ‘아주 작게’를 추가했습니다.

### 변경

- 슬라이더를 움직일 때 바뀐 설정을 사용하는 화면 요소만 갱신해 CPU 사용량을 줄였습니다.
- 자막 위치와 시간 보정, 마이크 음량, 화면 잘라내기 등의 슬라이더는 움직이는 즉시 반영하고 설정 파일에는 0.3초 단위로 모아 저장합니다.
- 프로 모드에서 캡처 중 성능 수치와 오디오 레벨을 필요한 주기에 맞춰 갱신해 화면 표시의 CPU 사용량을 줄였습니다.
- 자막 자료와 음성·번역 모델을 받다가 연결이 끊기면 재시도까지 남은 시간과 횟수를 표시합니다. 내려받기가 진행되면 횟수를 초기화하고, 진행이 없으면 연속 세 번까지 다시 시도합니다. 서버가 이어받기를 지원하면 끊긴 지점부터 받고, 지원하지 않으면 해당 조각만 다시 받습니다. GTA 6 설치 자료의 크기가 목록과 다르면 목록을 한 번 더 확인합니다.
- 모든 자막에 ‘보통’을 기준으로 60%·80%·100%·120%·140%의 다섯 단계를 적용했습니다. 도움말에서 채널별 글자 크기를 픽셀 단위로 확인할 수 있습니다. 크게·TV 모드에서 경찰 무전이 표시되는 방식과 가사의 다음 줄이 생략되는 경우도 안내합니다.
- GTA 6 강화 자막의 번역 품질을 개선하였기 때문에 송그릴 자막 마이그레이션과 업데이트 지원을 종료했습니다. 기존에 송그릴 번역을 사용한 경우 앱을 실행하면 설치된 기본 자막으로 자동 전환됩니다. 채널별 언어와 표시 설정은 그대로 유지됩니다.
- AI 디블러에서 대상 크기를 고르면 지원되는 확대 방식으로 전환합니다. 초해상도 카드에 실제 입력과 출력 해상도를 표시합니다.
- 캡처 카드 설정에서 픽셀 형식 바로 아래에 입력 색상을 배치했습니다. HDR 정보가 없어 SDR로 추정하거나 HDR을 SDR로 표시할 때 확인 방법을 안내합니다.

### 수정

- GTA 6에서 자막 크기를 크게 또는 TV 모드로 설정하면 빈 공간에 맞춰 경찰 상황 카드와 무전 박스를 넓힙니다. 긴 무전은 줄을 바꿔 한 번에 표시하고, 기본 위치에서는 왼쪽에 맞춥니다.
- 움직임 줄이기를 켰을 때 GTA 6 경찰 무전의 문구가 단어 중간에서 끊기던 문제를 고쳤습니다. 한 단어가 박스보다 길 때만 글자 단위로 나눕니다.
- GTA 6 경찰 무전에서 자막 글꼴을 바꾸면 쉼표 등 문장 부호 아래가 잘리던 문제를 고쳤습니다.
- 캡처 화면이 처음 나타나면 앱 창이 키보드 입력을 받지 못해 F7 스크린샷·F8 녹화 등 단축키가 동작하지 않을 수 있던 문제를 고쳤습니다.
- 캡처 화면이 멈췄을 때 FPS·지연 시간·오디오 레벨에 마지막 측정값이 반영되지 않던 문제를 고쳤습니다.
- GTA 6 자막 번역 업데이트를 자동으로 확인하다가 연결이 끊기거나 목록 검증에 실패하면 같은 날에도 다음 실행 때 다시 확인합니다.
- 이전 설정에 동영상 파일이 마지막 입력으로 남아 있어도 시작할 때 재생을 시도하지 않습니다. 캡처 카드 자동 재개와 파일 변환은 그대로 사용할 수 있습니다.
- 홈을 떠나거나 캡처가 시작되면 시작 음악이 약 0.5초 동안 잦아들며 멈춥니다. 게임 소리와 겹치던 문제를 고쳤습니다.
- 프로 모드에서 프리셋을 바꿔도 조준선 유지 등 일부 설정이 이전 값으로 남던 문제를 고쳤습니다. 새 프리셋은 품질·프레임 생성·색상·오디오·화면의 꺼진 항목과 기본값도 함께 저장합니다. 저장한 값이 하나라도 달라지면 ‘사용자 설정’으로 표시합니다.
- 일부 다중 채널 캡처 카드에서 오디오 입력을 자동으로 설정하면 PCM 소리가 간헐적으로 사라지던 문제를 고쳤습니다.
- 가상 카메라에서 HDR을 SDR로 보낼 때 스크린샷과 같은 방식으로 밝기와 색을 조정해 밝은 영역의 색 차이를 더 잘 유지합니다.
- 색 보정을 적용한 HDR 녹화·즉시 리플레이·파일 변환에서 10비트 색을 저장할 때 밝기와 색상 값이 미세하게 낮아지던 문제를 고쳤습니다.
- 빠른 설정과 캡처 진단에서 원본 크기를 유지하는 AI 디블러나 축소 출력을 화면 확대가 적용된 것으로 판단하던 문제를 고쳤습니다.
- HDR 신호와 색 보정, 캡처 형식, 녹화·파일 변환 상태에 다른 언어가 섞이던 문제를 고쳤습니다.
- 15개 언어에서 도움말과 일부 오류 안내를 선택한 언어로 표시하고, 언어를 바꾸면 대기 상태와 화면 동기화 안내도 즉시 갱신합니다.
- 일부 언어에서 파일 선택 창의 확장자 필터가 올바르게 구분되지 않던 문제를 고쳤습니다.
- HDR 캡처를 RTX 비디오 SR 표준·스트리밍 방식으로 확대할 때 머리카락처럼 어두운 부분의 미세한 색과 명암 차이가 뭉개지는 현상을 줄였습니다.
- 캡처 카드의 P010·P016 형식에 입력 색상과 관계없이 SDR이 표시되던 문제를 고쳤습니다.

---

## [3.2.7] - 2026-12-16

### 변경

- GTA 6 기본 자막 전체(경찰 무전, 라디오와 온디맨드, 노래 가사, 주변 NPC 대사)를 검수했습니다. 기본 자막 업데이트는 버전별 번역 파일을 받습니다. 새 목록이 아직 공개되지 않았으면 기존 목록에서 업데이트를 확인합니다.

### 수정

- GTA 6 채널별 자막에서 그림자 스타일을 선택해도 경찰 무전의 화자와 대사 박스가 보입니다. 무전이 길어지거나 여러 줄이 동시에 나와도 상황 카드와 각 대사 박스, 글자 크기를 유지합니다.
- RTX Video HDR을 켠 채 캡처 카드를 연결하면 HDR 화면으로 전환된 뒤 GTA 6 자막과 일반 음성 자막이 사라지던 문제를 고쳤습니다.
- 캡처 카드가 오디오를 한꺼번에 보내거나 아주 짧게 나눠 보낼 때 GTA 6 자막과 일반 음성 자막이 처음 몇 줄 뒤에 끊기던 문제를 고쳤습니다.
- GTA 6 자막이 꺼진 효과의 보호 구역을 피하던 문제를 고쳤습니다. 빈 구역이 부족하면 다른 자막과 HUD를 최대한 덜 가리는 위치에 표시합니다.
- 일반 음성 자막을 켤 때 로컬 번역을 준비하는 동안 화면 조작과 GTA 6 자막이 멈추던 문제를 개선했습니다.
- NR을 초해상도보다 먼저 처리하고 최종 해상도를 낮출 때 일부 NR 레이어의 깊이·움직임 버퍼가 작게 할당되던 문제를 고쳤습니다.
- 그래픽 메모리 준비와 효과 전환에 실패했을 때 오류 처리와 이전 설정 복원을 보완했습니다. 초기화 실패와 실행 실패를 구분해 안내하고, 실행 중 오류가 난 효과는 끕니다.
- 일부 캡처 카드에서 오디오 도착 시각이 조금씩 밀리거나 끊김 신호가 반복될 때 자막 인식이 멈추던 문제를 고쳤습니다.
- 캡처 중 자막 인식 프로그램이 갑자기 종료되거나 오디오에 응답하지 않으면 자동으로 다시 시작합니다. 같은 문제가 1분 안에 반복되면 오류를 표시합니다.
- 프레임 생성 중 ‘자동 · 화면 중앙’이나 ‘조준선 유지’를 켜도 화면을 돌리면 중앙의 작은 점이 좌우로 떨리던 문제를 고쳤습니다.

---

## [3.2.6] - 2026-12-15

### 새 기능

- 녹화나 즉시 리플레이를 시작할 때 캡처 카드에서 5.1 소리가 들어오면 MP4에 5.1 AAC로 저장합니다. PC에서 스테레오로 듣거나 소리를 꺼도 여섯 채널을 유지합니다.
- GTA 6 채널마다 자막 크기를 따로 지정할 수 있습니다. ‘공통’을 선택한 채널은 공통 자막 크기를 따릅니다. 개별 크기는 한곳에 모아 보기에도 적용됩니다.
- GTA 6 노래 가사와 곡 정보를 라디오 대사와 별도로 켜고 끌 수 있습니다. 경찰 무전, 온디맨드(팟캐스트), 노래 가사, 주변 인물 대사마다 한국어와 원어 중 하나를 선택합니다. 기존 자료에서 원어를 선택하면 기본 자막 업데이트로 안내합니다.
- GTA 6 채널별 자막 위치에 미니맵 위의 **왼쪽 하단**과 조작 안내 위의 **오른쪽 하단**을 추가했습니다. 화면 중앙은 비워 두고, 이곳에 지정했던 자막은 각 채널의 기본 위치에 표시합니다.

### 변경

- 도움말에 5.1 녹화 조건, 녹화 분할과 인코딩, OBS 자막 표시, 기본 자막 업데이트와 단축키 등 빠진 안내를 보완했습니다.
- 자막 크기는 작게·보통·크게·TV 모드 네 단계이며 기본값은 보통입니다. 기존 ‘아주 작게’는 ‘작게’로 이어집니다. 노래 가사 크기는 경찰 무전과 팟캐스트·주변 인물 대사의 중간으로 조정했습니다.
- GTA 6 자막 설정의 ‘라디오와 팟캐스트’를 ‘온디맨드(팟캐스트)’로 바꾸고 바로 아래에 ‘노래 가사’를 배치했습니다.
- 밝은 배경에서 자막을 읽기 쉽도록 외곽선을 2px 두껍게 했습니다. 그림자는 불투명도 80%로 5시 방향을 따라 기존의 두 배까지 뻗도록 조정했습니다.
- 하단 중앙 자막 위치를 짧은 세로 슬라이더와 숫자 칸에서 조절합니다. 기본값은 10%이며, 위아래 방향키로 −8%에서 15%까지 1%씩 조절할 수 있습니다. 미리보기에서 게임 자체 자막은 고정되어 있어 겹침을 확인하기 쉽습니다.
- 주변 인물 대사의 기본 위치를 미니맵 위 왼쪽 하단으로 옮겼습니다. 직접 저장한 위치는 유지됩니다.
- 설정의 모든 탭에서 옵션 묶음을 본문 가운데에 맞췄습니다.
- GTA 6 자막 위치 선택 화면을 옵션 가운데에 배치했습니다. 여덟 구역을 같은 크기로 맞추고 나침반, 지도, 차량 상태, 게임 자막과 조작 안내 위치를 표시합니다.
- GTA 6 주변 인물과 라디오·팟캐스트 자막의 좌우 여백을 줄였습니다. 왼쪽 구역은 왼쪽에, 오른쪽 구역은 오른쪽에 줄을 맞추고 화면 상단과 하단에서만 가운데 정렬합니다.
- 내장 글꼴과 번역을 무손실 압축하고, 시작 음악의 길이를 유지하면서 파일 크기를 줄였습니다. 포터블에는 사용하는 Qt 스타일만 담고 Qt 구성 요소 목록은 압축해 보관합니다.
- 캡처를 시작할 때 "향상 기능 준비 중" 시간을 줄였습니다. VFG DirectML은 준비하는 동안 CPU를 거의 모두 쓰던 문제를 고쳐, 준비 중에도 미리보기와 다른 프로그램이 끊기지 않습니다. NR 등 NVIDIA 기능을 함께 켜면 그 초기화를 프레임 생성 준비와 동시에 진행합니다. 4K 캡처에서 VFG DirectML 높음과 NR을 켜면 약 5.4초가 약 2.3초로, VFG CUDA와 NR을 켜면 약 2.8초가 약 2.5초로 줄었습니다.
- 프로 모드의 "GPU 처리 단계" 카드를 **PC 내부 지연 구성** 카드로 바꿨습니다. 프리뷰 아래 지연 그래프와 같은 합계를 단계별로 나눠, 실제로 켜져 있는 GPU 단계와 프레임 생성이 화면 간격을 맞추려고 기다리는 시간, 대기열·전달 시간을 요소마다 다른 색의 원형 그래프로 보여 줍니다. 꺼진 기능의 "측정되지 않음" 줄은 더 이상 나오지 않고, 카드의 도움말 버튼에서 각 요소의 뜻을 볼 수 있습니다.
- 일반 테마의 시작 음악은 시작 화면이 홈일 때만 재생합니다. 다른 화면으로 시작하거나 자동으로 재개를 켜 두면 재생하지 않습니다. 음악을 끄는 버튼은 홈 오른쪽 아래에 있습니다.

### 수정

- 프로 모드를 열 때 PC 내부 지연 카드의 제목 너비를 반복해서 계산하던 문제를 고쳤습니다.
- 긴 곡 제목과 가수 이름, 원어 가사 끝이 말줄임표로 잘리던 문제를 고쳤습니다. 앞뒤 가사도 구역의 너비를 모두 사용해 줄을 바꿉니다.
- 가사 한 줄이 끝난 직후 다음 줄과 잠시 겹치던 문제를 고쳤습니다.
- GTA 6 자막을 옮길 때 좌우 높이와 여백이 달라지던 문제를 고쳤습니다. 화면 가운데 열에서는 경찰 상황 카드와 무전 대사도 각각 중앙에 맞춥니다.
- 같은 대사가 중복되거나 사라지는 무전이 새 자막과 겹치던 문제를 고쳤습니다. 일반 음성 자막 자리도 피하고, 좁은 구역에서는 곡 정보와 대사 배경이 잘리지 않도록 조정합니다.
- 프로 모드 즐겨찾기에서 처리 순서를 다시 눌러도 목록이 닫히지 않고 다시 열리던 문제를 고쳤습니다. 이제 한 번 누르면 열리고 다시 누르면 닫힙니다.

---

## [3.2.5] - 2026-12-14

### 새 기능

- 프로 모드와 설정 → 녹화에 **가상 카메라**를 추가했습니다. 64비트 OBS의 비디오 캡처 장치에서 FrameDoubler Virtual Camera를 선택하면 프레임 생성과 화질 효과를 적용한 화면을 받을 수 있습니다. 오디오는 OBS에서 따로 추가하세요.
- 기간 한정 테마를 추가했습니다.
- 송그릴 자막 마이그레이션에 **수동 업데이트**를 추가했습니다. GitHub에 올라오지 않은 새 버전도 받은 ZIP을 `runtime_local\songgrylls` 폴더에 넣으면 ZIP 안의 버전을 확인하고, 설치된 버전보다 새로울 때만 검증해 적용합니다. 파일 이름을 바꿔도 인식하며 적용한 ZIP은 폴더에서 정리합니다.
- 설정 → 정보 → 업데이트와 지원에 **Discord** 버튼을 추가했습니다. 질문과 오류·자막 제보, 의견을 나누는 FrameDoubler 커뮤니티로 바로 이동합니다.

### 변경

- 프로 모드의 빠른 설정을 캡처 진단 옆 번개 아이콘으로 옮겼습니다. 즐겨찾기의 처리 순서는 켜진 효과만 한 줄에 표시합니다. 누르면 꺼진 효과를 포함한 전체 순서를 확인하고 해당 설정으로 이동할 수 있습니다.
- 즉시 리플레이를 프로 모드 상단에서 빼고 설정 → 녹화에 모았습니다. 설정 → 단축키에서 켜기와 끄기에 쓸 키를 지정할 수 있습니다. 저장은 기존 단축키를 사용하며 기본값은 F9입니다.
- 프로 모드, 파일 변환, 설정 화면은 처음 열 때 준비합니다. 시작할 때 필요한 메모리를 줄이고, 종료할 때는 창을 정리하는 동안 캡처와 영상 출력도 함께 멈추도록 개선했습니다.
- VFG와 DLSS의 프레임 대기 시간 계산에 쓰는 메모리를 재사용합니다. 3배와 4배에서는 GPU 처리가 안정된 뒤 남는 대기 시간을 더 빨리 줄입니다.

### 수정

- 다른 곳을 눌렀을 때 가상 카메라 버튼에 색 테두리가 남아 녹화나 카메라가 켜진 것으로 보이던 문제를 고쳤습니다.
- 녹화 중 장면이 바뀔 때마다 남은 시간이 크게 오르내리던 문제를 고쳤습니다. 설정한 화질에 따른 목표 비트레이트와 녹화 경과 시간을 기준으로 표시하고, 저장 공간이 크게 변하면 다시 계산합니다.

---

## [3.2.4] - 2026-12-13

### 새 기능

- 설정 → 자막 강화 → **게임 자막용 하단 여백**에서 음수(최저 -8%)를 선택하면 화면 하단 중앙의 자막을 게임 자체 자막 아래로 내릴 수 있습니다. 기본값은 15%입니다.
- 설정 → 단축키에서 **마이크 음소거** 키를 지정할 수 있습니다. 녹화와 리플레이의 마이크가 켜져 있을 때 동작합니다. 지정한 키를 클릭하면 옆의 ×로 개별 단축키를 해제할 수 있습니다.
- 파일 변환 목록에서 **완료한 항목만** 한 번에 지울 수 있습니다. 저장된 영상과 실패·취소한 작업은 그대로 남습니다.
- 설정 → 자막 강화에 **SUITE**를 내장 글꼴로 추가하고 기본 자막 글꼴로 지정했습니다. 기존에 직접 선택한 글꼴은 그대로 유지됩니다.

### 변경

- 앱을 켤 때 쓰지 않는 재생목록 작업 스레드를 시작하거나 예전 노드 편집기 위치를 읽지 않도록 했습니다.
- 변환 진행률이 바뀔 때 해당 행과 하단 진행 표시만 갱신합니다.
- 송그릴 자막 마이그레이션 하단의 출처 링크를 **GitHub**로 줄였습니다. 누르면 [원본 저장소](https://github.com/sogngrylls/GTA6-Veyra-Korean-Patch)가 열립니다.

### 수정

- GTA 6 경찰 무전의 상황 카드와 대사 줄이 문구 길이에 따라 좌우로 움직이던 문제를 고쳤습니다. 왼쪽 구역에서는 왼쪽 끝을, 오른쪽 구역에서는 오른쪽 끝을 맞춥니다.
- 음성 인식 상태에 표시되던 옛 앱 이름을 제거하고 자막 파일 검증과 VFG 설정 오류 안내를 지원 언어에 맞게 표시합니다.
- 스크린샷, 전체 화면, 모드 전환 등의 단축키를 길게 눌렀을 때 같은 동작이 반복되지 않도록 했습니다.
- 파일 변환 대기 중 원본이 바뀌거나 사라지면 해당 항목만 **원본 확인**으로 표시합니다. 변환 중에도 대기열 변경을 저장합니다.
- 게임 프리셋을 내보낼 때 파일이 온전히 저장된 뒤에만 기존 파일을 교체합니다.

---

## [3.2.3] - 2026-12-13

### 새 기능

- 설정 → 자막 강화 또는 구성 요소에 **송그릴 자막 마이그레이션**을 추가했습니다. [송그릴(SongGrylls)](https://www.youtube.com/@SongGrylls) 제작 [GTA6-Veyra-Korean-Patch](https://github.com/sogngrylls/GTA6-Veyra-Korean-Patch/releases/latest)의 최신 정식판에서 경찰 무전·주변 인물·라디오와 팟캐스트 번역만 골라 적용합니다. ‘업데이트 확인 및 적용’을 누르면 새 버전이 있을 때만 원본을 받아 검증하고 전환합니다. 기본 번역으로 언제든 돌아갈 수 있습니다.
- 설정 → 자막 강화 → 자막 크기에 **TV 모드**를 추가했습니다. 거실에서 TV와 1.5~2m 떨어져 볼 때 ‘크게’보다 한 단계 더 큰 자막을 선택할 수 있습니다.

### 수정

- GTA 6 한국어 대사에 ‘무(無)’처럼 한자를 괄호 안에 병기하면 자막 전체가 사라지던 문제를 고쳤습니다.
- GTA 6 채널별 배치에서 자막 크기를 바꿔도 경찰 상황 카드와 무전 대사, 가사와 곡 정보가 같은 크기로 표시되던 문제를 고쳤습니다.

---

## [3.2.2] - 2026-12-12

### 새 기능

- GTA 6 자막을 설치한 뒤 GitHub에서 번역 버전을 확인하고 경찰 무전, 주변 인물 대사, 라디오·팟캐스트와 가사만 한 번에 업데이트할 수 있습니다. 공통 런타임과 음성 인식 자료는 그대로 사용합니다.
- 자막을 사용하는 중에는 업데이트를 위해 인식을 잠시 멈췄다가 자동으로 다시 시작합니다. 설치 전에 파일을 검증하고 교체에 실패하면 기존 번역을 복원합니다.

### 변경

- ‘녹화와 스크린샷에 자막 포함’을 기본으로 켰습니다. 이전에 직접 끈 경우에는 꺼진 상태를 유지합니다.
- 윤곽 보호의 기본값을 꺼짐으로 바꾸고 프로 모드 기본 즐겨찾기에 VFG 처리 방식과 NVIDIA 저지연을 추가했습니다.
- 프리셋과 게임 프리셋을 저장할 때 이름을 입력한 뒤 Enter를 눌러 저장할 수 있습니다.
- 기본 자막 글꼴을 나눔스퀘어 네오로, 하단 여백을 영상 높이의 15%로 바꿨습니다. GTA 6 주변 인물 대사는 기본으로 왼쪽 중앙에 표시합니다. 직접 저장한 설정은 유지됩니다.

### 수정

- 자막 위치 설정에서 노래 가사를 선택하면 구역 그림의 크기와 위치가 바뀌던 문제를 고쳤습니다.
- GTA 6 노래 가사와 곡 정보의 좌우 여백을 같은 폭으로 줄였습니다. 화면 상단·중앙·하단에 배치하면 곡 제목, 아티스트와 가사를 영상 가운데에 맞춥니다.

---

## [3.2.1] - 2026-12-12

### 새 기능

- 설정 → 자막 강화에서 맑은 고딕, 나눔스퀘어 네오, 프리텐다드 중 하나를 선택하고 자막 모양을 미리 볼 수 있습니다. 나눔스퀘어 네오와 프리텐다드는 내장하고 맑은 고딕은 Windows에 설치된 글꼴을 사용합니다.
- 게임 자체 자막이 들어갈 하단 여백을 영상 높이의 0~25%로 조절할 수 있습니다. 기본값은 20%이며, 0%를 선택하면 기존 배치로 돌아갑니다.

### 수정

- 설정 메뉴에서 이름이 잘리지 않도록 한국어는 ‘자막 강화’, 영어는 ‘Enhanced Sub’로 줄이고 Beta 배지는 유지했습니다.
- 4K에서 자막을 낮은 해상도로 그린 뒤 확대해 글자가 흐려지던 문제를 수정했습니다. 작은 미리보기에서 녹화하거나 스크린샷을 저장할 때도 영상 해상도를 반영합니다.

---

## [3.2.0] - 2026-12-12

### 새 기능

- 전체 화면 캡처 독 옵션에서 프레임 생성 배율(1X는 끄기)과 초해상도를 바로 바꿀 수 있습니다.
- 프로 모드의 조준점 및 HUD 보호에서 최대 4개 영역을 직접 그려 프레임 생성 중 보호할 수 있습니다.
- GTA 6 자막 설치를 마치면 `runtime_local/gamesub`에 넣은 설치용 ZIP과 분할 파일을 검증해 자동으로 지웁니다.
- 프리셋에 HUD 보호를 선택해 저장할 수 있습니다. 수동 보호 영역을 지정하면 자막이 그 영역을 피해서 표시됩니다.
- 설정 → 자막 강화 (beta) → GTA 6에서 자막 자료를 한 번에 설치합니다. GTA 6 게임 자막을 켜면 라디오·팟캐스트, 노래 가사, 주변 인물 대사, 경찰 무전이 모두 표시됩니다. 프로 모드의 자막 버튼과 Shift+F7도 같은 기능을 전환합니다.
- GameSub 내려받기 경로로 GitHub와 Google Drive를 고릅니다. 시작할 때나 실행 중에 `runtime_local/gamesub`에서 필요한 ZIP과 분할 파일을 모두 찾으면 설치 여부를 묻습니다. ‘설치’를 선택하면 파일을 검증하고 설치합니다.
- 캡처 카드의 게임 음성을 인식하고 로컬에서 번역하는 옵션을 추가했습니다. 음성 인식 모델을 설치한 뒤 원문, 번역 또는 두 언어를 함께 표시할 수 있습니다.
- 자막은 프로 모드, 간단 모드, 전체 화면의 영상에 표시됩니다. 녹화와 스크린샷에 자막을 담으려면 설정에서 포함 옵션을 켜세요.
- 게임 자막을 채널별 위치에 표시하거나 영상 중앙에 모을 수 있습니다. 자막 크기는 ‘작게’, 스타일은 ‘외곽선’이 기본이며, ‘아주 작게’와 다른 크기·스타일을 설정에서 고를 수 있습니다. 검은 배경은 글자 주변에 표시하며 기본 불투명도는 50%입니다.
- 일반 게임의 음성 자막과 GTA 6에서 한곳에 모은 자막의 높이를 화면 상단·화면 중앙·화면 하단으로 각각 조절할 수 있습니다.
- GTA 6 채널별 배치에서 미리보기의 일곱 구역 중 경찰 무전, 라디오·팟캐스트, 주변 인물 대사, 노래 가사의 위치를 각각 고릅니다. HUD 보호 영역과 자막이 겹치면 가까운 빈 구역에 표시합니다. 노래 가사는 이전 줄과 다음 줄 사이에서 현재 줄을 강조하며 가사 가까이에 녹색 곡 제목과 하늘색 아티스트 이름을 표시하고 어두운 외곽선을 둘렀습니다.
- GTA 6 전체 자막 스위치 아래에서 경찰 무전, 라디오·팟캐스트, 주변 인물 대사를 각각 켜고 끌 수 있습니다.

### 변경

- 프로 모드 프리뷰의 CC 버튼은 게임 자막을 켜면 녹색 배경으로, 끄면 사선 아이콘으로 표시합니다.
- 포터블의 환경 설정과 프리셋은 `user_data`에, 설치한 자막 자료와 음성 모델은 `lib`에 저장합니다. 업데이트에서 기존 자료를 옮기고 시작이 확인되면 이전 위치를 정리합니다.
- 서로 떨어진 수동 HUD 영역을 따로 합성해 GPU의 처리 범위를 줄였습니다.
- GTA 6 라디오·팟캐스트, 노래 가사, 주변 인물 대사와 경찰 무전의 한국어 번역을 보강했습니다. 검토한 NPC 번역은 대화 묶음에서도 같은 문장으로 표시합니다.
- GTA 6 자막 자료를 설치할 때 경찰 무전 인덱스를 무손실로 복원해 내려받는 용량을 약 38% 줄였습니다.
- 4K→1440p처럼 가로·세로를 정확히 3:2로 줄이는 NR 단계의 GPU 처리 시간을 줄였습니다.
- 같은 화면 형식에서 캡처 효과를 바꾸면 원본 미리보기와 녹화를 유지하면서 새 효과를 준비합니다. 전환에 실패하면 직전 설정을 다시 적용합니다.
- 수직 동기화에서 고정 60·120Hz의 표시 시점을 측정해 프레임 제출 시점을 미세 조정합니다. 가변 주사율에서는 DXGI가 시점을 확인한 프레임 간격을 진단 로그에 기록합니다.

### 수정

- 15개 언어에서 게임 자막 설정의 제목·표시 옵션과 색 보정 LUT의 보관 경로를 해당 언어로 표시합니다.
- 업데이트 복원 중 파일이 잠기면 복구할 이전 파일을 백업에 보관합니다. 새 실행 파일이 시작되지 않으면 이전 버전을 복원합니다.
- 일반 음성 자막과 한곳에 모은 GTA 6 자막에서 원문과 번역 사이의 줄바꿈을 보존합니다. 자막을 끄면 표시 레이어를 해제하고, 캡처 입력을 기다리는 동안 인식 타이머를 멈춥니다.
- 저장된 GTA 6 설치 목록에서 일부 구성 요소가 빠졌을 때 포터블에 포함된 목록으로 로컬 ZIP을 확인합니다.
- 얼굴 보정 모델을 GPU에 올리는 동안 장치가 중단되면 초기화 실패를 감지하고 처리 중인 자원을 안전하게 해제합니다.
- YUY2·UYVY·YVYU와 색차 위치가 지정된 v210 캡처에서 HUD 글자와 색 경계를 해당 위치에 맞춥니다.
- 간단 모드에서 제어바용 빈 여백을 없애고 영상 비율을 유지하면서 창을 모니터 작업 영역 안에 맞춥니다.
- 배포용 QML 캐시 해시가 없거나 손상됐을 때 화면 코드와 모듈 정의만 읽어 캐시 폴더를 결정합니다.
- 캡처 오디오 자동 연결에서 드라이버의 지원 형식 목록에만 있는 5.1·7.1채널 PCM도 협상합니다. 다채널 연결이 실패하면 기존 형식으로 다음 후보를 시도합니다.
- VRR에서 주사율 카운터가 비어도 DXGI가 보고한 표시 프레임 ID를 진단에 집계합니다. 고정 주사율에서는 확인된 반복 표시를 반영해 교체된 프레임 수의 하한을 계산합니다.
- 게임 자막 강화 설정에서 GTA 6 전용 자막과 일반 음성 모델의 설치 방법을 구분하고 각 항목을 상세 도움말과 연결했습니다.
- GTA 6 자막 자료가 필요할 때 스위치 아래 설치 안내를 밝은 주황색으로 강조합니다.
- GTA 6 게임 자막의 켜짐·꺼짐 선택을 저장해 재시작하거나 새 빌드로 교체해도 유지합니다.
- GTA 6 음악 인식기가 교정된 곡 정보 DB를 열지 못해 모든 방송국에서 가사가 나오지 않던 문제를 수정했습니다. 기존 자막 설치에도 적용됩니다.
- 뒤늦게 인식된 주변 인물 대사가 잠깐 깜빡이고 사라지던 문제를 수정했습니다. 새 대사가 시작되면 바로 교체합니다.
- 전체 화면 캡처 독의 옵션과 메뉴가 영상 위를 누르면 닫힙니다.
- 저장한 항목을 바꾸면 프리셋 이름이 ‘사용자 설정’으로 바뀝니다. 새 프리셋은 NVIDIA 저지연 등 화면 출력 옵션과 프레임 생성 세부 옵션도 저장할 수 있습니다.
- 경찰 상황 카드 아래의 무전 대사는 GameSub가 계산한 읽기 시간을 모두 사용합니다. 늦게 인식한 무전도 읽을 시간을 확보합니다.
- 짧은 캡처 오디오 공백 중에도 이미 표시한 자막을 정해진 시각까지 유지합니다. 늦게 인식한 짧은 경찰 무전을 표시하고, 노래의 각 줄은 곡 전체의 유지 시각과 별개로 강조를 끝냅니다.
- 오른쪽 가사와 라디오·팟캐스트·주변 인물 대사의 글자를 줄였습니다. 자막은 4K에서도 영상 크기에 비례합니다. 외곽선 스타일에서 검은 테두리 위에 밝은 글자를 그려 한글과 가사를 읽기 쉽게 했습니다.
- 채널별 배치에서 경찰 상황 정보와 현재 무전 대사를 다른 영역에 표시합니다. 확인된 차량과 위험 정보는 상황 카드에, 화자와 대사는 그 아래에 나옵니다.
- GTA 6 경찰 상황 카드의 위치·차량·인상착의·지원 정보에 중국어 원문이 그대로 나오던 문제를 수정했습니다. 인상착의 미확인 상태의 한 줄 알림도 문구가 잘리지 않도록 맞췄습니다.
- GTA 6 자막에서 직역과 빠진 대사를 바로잡았습니다. 번역 보기에서 중국어 원문이 섞이는 문제를 수정하고, 긴 대사와 현재 가사는 지정한 구역에 맞춰 끝까지 표시합니다.
- 경찰 상황 카드에서 무기 소지나 신원 확인 배지가 표시돼도 ‘파악된 인상착의’ 제목을 끝까지 보여 줍니다.
- 왼쪽 가사의 시작 위치를 영상 가장자리 쪽으로 옮기고 곡 정보와 들여쓰기를 맞췄습니다. ‘그림자’ 스타일에서 무전 자막 줄의 배경을 걷고 글자에 그림자를 적용합니다.
- 인식된 경찰 무전이 영상에 빠지거나 이전 대사가 화면에 남는 문제를 수정했습니다. 호출부호만 있는 무전도 표시하며, 자막 배경의 불투명도는 0~100%로 조절하고 50%로 되돌릴 수 있습니다.
- 캡처 장치 목록을 읽을 때 DirectShow 드라이버의 조회 오류를 격리하고, 선택한 오디오 입력의 5.1·7.1 PCM만 확인합니다.
- 캡처 카드 연결이 실패하면 원인에 맞춰 장치 목록을 새로 고치거나, 카메라 권한과 캡처 형식 설정으로 이동할 수 있습니다.
- NR 저주파 안정화 셰이더를 패키지에 포함합니다. 전용 셰이더를 사용할 수 없는 환경에서는 Flow 안정화로 이어서 처리합니다.
- 창이 가려지거나 최소화됐을 때 녹화를 계속하고, 창을 다시 열면 미리보기의 표시 타이밍을 새로 맞춥니다.
- GPU 작업이 끝나기를 기다리다 실패한 경우에도 장치 상태를 확인한 뒤 화면과 효과 자원을 해제합니다.

---

## [3.1.8] - 2026-12-08

### 새 기능

- NVIDIA VFG의 보통·높음 품질에서 CUDA와 DirectML + HLSL 중 처리 방식을 고를 수 있습니다. 기본값은 CUDA입니다.
- 게임 중에 F1·F2로 저장한 프리셋을 이전·다음으로 바꾸고, F3으로 프레임 생성 배율을 1X(끄기) → 2X → 3X → 4X 순서로 바꿉니다. 키는 설정 → 단축키에서 바꿀 수 있습니다. F1~F3을 이미 다른 동작에 지정했다면 그 지정을 유지합니다.
- 설정 → 재생에서 ‘전체 화면에서 Windows HDR 자동 켜기’를 켜면, HDR 입력이나 RTX Video HDR을 전체 화면으로 볼 때 Windows HDR을 켜고, 전체 화면에서 나오거나 프로그램을 닫으면 다시 끕니다. 직접 켜 둔 HDR은 그대로 둡니다. 기본값은 끔입니다.

### 변경

- 프로 모드의 프레임 생성 목록에서 캡처 카드에 적용되지 않던 ‘프레임 생성 간격 고정’을 제거했습니다.
- RTX 40에서 DLSS 프레임 생성이 2X일 때 DLSS 성능 모드(베타)를 켤 수 있습니다. 3X 이상과 RTX 30은 기본 런타임을 그대로 씁니다. 성능 모드 런타임이 GPU를 받아들이지 않으면 기본 런타임으로 다시 시작합니다.
- 설정 → 녹화의 녹화 비트레이트에 50·60Mbps를 추가했습니다.
- 프로그램 폴더에서 Qt가 함께 넣던 셰이더 컴파일러 DLL 두 개(`D3Dcompiler_47.dll`, `dxcompiler.dll`)를 뺐습니다. FrameDoubler는 실행 중에 셰이더를 컴파일하지 않으므로 동작은 같고, 설치 크기가 약 30MB 줄었습니다.
- 프로 모드 화면 탭의 지연 P95와 목표 대기 P95를 최근 2초 기준으로 계산합니다. 이전에는 최근 1,200개(60fps에서 약 20초)를 기준으로 해서, 한 번 끊긴 기록이 오래 남았습니다.
- HDR 입력에서 NR 화질 개선의 하이라이트 보호를 기본으로 끕니다. 보호가 켜져 있으면 NR이 화면을 어둡게 조정한 장면에서 조명이 번지는 경계에 밝은 띠가 생겼습니다. 가장 밝은 곳의 원래 밝기와 색을 지키려면 NR 레이어의 보정량에서 ‘HDR 하이라이트 보호’를 켭니다.
- 마이크의 세부 설정을 설정 → 오디오 → 마이크로 옮겼습니다. 장치, 음량, 음소거, 별도 트랙과 필터(저역 잡음 필터, 노이즈 게이트, 컴프레서, 이퀄라이저)를 레벨을 보면서 한 화면에서 조정합니다. 프로 모드 → 오디오에는 켜기, 레벨, 음량, 음소거와 ‘마이크 세부 설정’ 바로 가기를 두고, 설정 → 녹화 → 소리에는 마이크 스위치와 설정 버튼을 둡니다. 옮긴 항목에 단 즐겨찾기 별은 ‘마이크 세부 설정’으로 이어집니다.
- NVIDIA 런타임을 Veyra GitHub에서 내려받을 때 최신 Veyra 2.2.5 릴리스(약 800MB)를 사용합니다. 설치되는 파일은 같은 310.9.16 런타임이며, 이미 설치한 런타임은 그대로 사용합니다.

### 수정

- 자동 배율 선택이 중복 제거로 확인한 게임 FPS를 사용합니다. 60Hz 신호로 들어오는 30fps 게임은 출력 목표가 60fps면 2X, 120fps면 4X를 고릅니다.
- 프로 모드 상태 막대에서 녹화 경과 시간과 남은 시간이 잘리던 문제를 수정했습니다.
- VFG 보통 품질의 메모리 접근 오류가 기록된 PC에서 높음 품질이 낮음으로 내려가던 문제를 수정했습니다. 이제 높음은 그대로 쓰고 VFG 자동 조절만 끕니다. 엔진이 VFG 품질이나 자동 조절을 바꾸면 화면 위쪽에 이유를 알리고, 프로 모드의 품질과 자동 조절 표시도 실제 적용값으로 맞춥니다.
- 캡처 중 창 크기를 조절하면 프레임이 끊기던 문제를 수정했습니다. 크기를 조절하는 동안에는 기존 화면 버퍼를 늘려 보여 주고, 조절이 끝나면 한 번만 다시 만듭니다.
- VFG를 DirectML + HLSL로 처리할 때 빠르게 앞으로 움직이는 장면에서 화면 가장자리, 특히 아래쪽에 밝은 테두리가 깜빡이던 문제를 수정했습니다.
- GPU 사용률이 녹화 중 영상 인코더처럼 같은 종류의 엔진 여러 개가 함께 일할 때 실제보다 높게 표시되던 문제를 수정했습니다. 작업 관리자처럼 엔진마다 따로 계산합니다.
- 캡처 오디오 채널이 자동일 때 캡처 카드가 오디오 핀을 여러 개 제공하면 가장 많은 PCM 채널을 지원하는 핀을 고릅니다. 첫 핀이 스테레오 전용인 카드에서도 5.1·7.1 PCM을 받을 수 있습니다.
- 어두운 장면에서 NR 출력 안정기가 거의 작동하지 않던 문제를 수정했습니다. 검은색에 가까운 영역의 작은 캡처 노이즈를 화면 변화로 보지 않고, 허용치 근처에서는 안정 효과를 서서히 줄여 깜빡임을 막습니다. NR 깜빡임 억제도 어두운 영역에서 이전 프레임의 보정을 덜 끌고 가도록 기준을 밝기에 맞췄습니다.
- 슬라이더를 조금씩 천천히 끌면 움직이지 않고, 레일을 길게 눌렀다 놓으면 무시되던 문제를 수정했습니다. 레일을 누르면 노브가 바로 그 자리로 오고 그대로 이어서 끌 수 있습니다. 슬라이더 위에서 시작한 세로 드래그는 값을 바꾸지 않고 패널을 스크롤합니다.
- 캡처 중 GPU가 고른 배율(3X·4X)을 제때 처리하지 못하면 프레임 생성이 거의 멈춰 게임의 원래 FPS로 떨어지던 문제를 수정했습니다. 이제 처리할 수 있는 배율로 한 단계씩 낮추고, GPU에 여유가 생기면 원래 배율로 돌아갑니다. 4K 화면에서 VFG 높음 4X가 30fps로 떨어지던 PC는 3X로 약 90fps를 냅니다.
- 단축키로 숫자 키패드의 Alt+Enter, 도움말 창의 Ctrl+F·Alt+←·→, 파일 변환 구간 편집의 I·O를 지정할 수 있어서, 지정하면 두 단축키가 모두 작동하지 않던 문제를 수정했습니다. 이 키들은 이제 고정 키로 거부하고, 쓰이지 않는 B·Z·X·T·Y·Ctrl+O는 지정할 수 있습니다.
- NR 출력 안정기의 변화 허용치처럼 범위가 좁은 슬라이더에서 방향키가 범위 밖의 값을 저장하거나 끝으로 건너뛰던 문제를 수정했습니다.
- 음량·오디오 지연 슬라이더를 한 번 끈 뒤에는 다른 화면에서 바꾼 값이 표시되지 않던 문제를 수정했습니다.

---

## [3.1.7] - 2026-12-06

### 새 기능

- 제목 표시줄의 최소화 버튼 왼쪽에 현재 버전을 표시합니다. 누르면 해당 버전의 GitHub 릴리스 페이지가 열립니다.
- 프로 모드의 프레임 생성 항목과 화면 탭의 동기화·가변 주사율·출력 상한, 설정의 HDR 보간 깜빡임 완화에 도움말 버튼을 추가했습니다. 도움말의 기능 위치 열기를 누르면 해당 카드를 펼치고 그 항목까지 스크롤해 강조합니다. 또한 프레임 생성 항목을 늘렸습니다. 처음 시작하는 순서, VFG와 DLSS 프레임 생성 고르기, 배율과 모니터 주사율, VFG 품질·혼합 품질·흐름 해상도, DLSS 세부 설정, 자동·적응형 배율, 프레임 페이싱 보정, HUD와 조준선 보호, 증상별 화질 문제, 입력 지연, 문제 해결을 초보자도 따라 할 수 있게 설명합니다.

### 변경

- 프로 모드 프리뷰 아래의 캡처 상태 옆에 캡처 경과 시간을 다시 표시합니다. 창이 좁으면 지연 추이 그래프를 둘째 줄에 표시하며, 시간이 늘어나도 배치가 바뀌지 않습니다.
- 제목 표시줄의 창 버튼을 더블클릭해도 창이 함께 최대화되지 않습니다.

### 수정

- DirectShow 오디오가 멈췄을 때 캡처 화면을 반복해서 재시작하지 않습니다. 오디오가 영상과 함께 다시 시작되지 않으면 화면을 복구하고 캡처 카드 오디오 설정을 안내합니다.
- 낮은 프레임률의 콘솔 영상에서도 생성 프레임의 마감 여유를 조정합니다.
- 표시 모드가 바뀌거나 DXGI 통계가 초기화될 때 표시 진단에 이전 세션의 수치가 섞이는 문제를 수정했습니다. 진단 로그에 DXGI가 확인한 프레임 수와 고정 주사율 표시 관측 가능 여부를 따로 기록합니다.
- 프리셋을 삭제할 때 이름을 표시하고 확인받습니다. 키보드로 확인창을 열면 취소 버튼에 먼저 포커스를 둡니다.
- VFG 자동 조절이 동작하지 않는 낮음·혼합 품질의 2X에서도 켤 수 있게 표시되던 문제를 수정했습니다.
- 조준점 및 HUD 보호, 안티에일리어싱의 프레임 누적, 녹화의 2패스 인코딩, 호환성의 오버레이 호환성에서 꺼짐 선택지와 진단의 HUD 선명하게 유지 끄기 버튼이 '닫기'로 표시되던 문제를 수정했습니다. VFG 혼합 품질의 한국어 이름을 '높음+보통', '보통+낮음'으로 맞췄습니다.

---

## [3.1.6] - 2026-12-05

### 새 기능

- 사이드바 도움말에서 기능별 설명을 목차와 검색으로 찾을 수 있습니다. Ctrl+F로 제목과 본문을 검색하고, 관련 문서와 실제 설정 위치로 이동할 수 있습니다. 시작 가이드는 홈에서 엽니다.
- VFG 자동 조절을 켠 3배 캡처에서, 높음 품질이 처리 예산을 넘으면 높음과 보통을 섞어 3배 출력을 유지할 수 있습니다.

### 변경

- 프로 모드 프리뷰 아래에 최근 12초의 PC 내부 지연 추이를 표시합니다. 그래프의 폭은 고정되며 전체 화면에서도 측정값을 계속 갱신합니다. 그래프에 마우스를 올리면 최근값과 최고값을, 캡처 상태 배지에 마우스를 올리면 입력 형식을 확인할 수 있습니다.
- 비교 화면의 참조 텍스처를 필요할 때만 준비해 일반 캡처의 GPU 메모리 사용량을 줄였습니다.

### 수정

- 프로 모드 색상 탭에서 원본 보기 버튼을 누르고 있는 동안 색상 스위치와 버튼 위치가 움직이지 않도록 수정했습니다.
- 전체 화면 제어바의 커버 모서리를 매끄럽게 표시합니다. 게임 커버가 없으면 FrameDoubler 로고를 보여 줍니다.
- 재실행 후 마지막으로 적용한 프리셋 이름과 게임 커버를 복원합니다. VFG 품질이 다른 프리셋을 구분하고, ‘파엠 만자천홍’으로 저장한 이름도 게임 커버에 연결합니다.
- DirectShow PCM을 함께 쓰는 무압축 캡처에서, 영상 콜백이 지속적으로 느려지면 기존 자동 재연결 경로로 복구합니다.
- 파일 변환 대기열에서 위·아래 방향키로 영상을 고르면 미리보기와 파일 정보도 함께 바뀝니다. 좁은 창에서는 목록에 머무르며 Enter로 미리보기를 엽니다.
- 지연 표시, 전체 화면 FPS, 상태 막대, 캡처 알림과 각종 대화상자의 글자와 숫자를 하나의 폰트로 통일했습니다. 일본어·중국어의 한자는 지역별 글꼴로 표시합니다.

---

## [3.1.5] - 2026-12-03

### 새 기능

- 간단 모드와 전체 화면에서 녹화 중 클립 마커를 남길 수 있습니다. 설정에서 클립 마커 단축키를 지정할 수 있습니다.
- 보관함의 구간 저장에서 시작·끝 장면을 보고 키프레임에 맞춘 실제 저장 범위를 미리 확인할 수 있습니다.
- 프로 모드 오디오 탭에서 녹화·리플레이용 마이크를 켜고 장치, 음량, 음소거, 별도 트랙, 필터를 바로 설정할 수 있습니다. 마이크는 기본으로 꺼져 있으며 켰을 때만 녹화에 들어갑니다. 설정 → 녹화의 마이크 설정과 같은 값을 쓰며, 켠 상태에서 탭을 보는 동안 녹화에 들어갈 마이크 레벨을 표시합니다.
- 프로 모드 프레임 생성 카드에 `디테일 깜빡임 억제`를 추가했습니다. 풀잎처럼 움직이는 잔무늬가 생성 프레임에서 어두워지거나 흐려져 깜빡이는 현상을 줄입니다. SDR과 HDR 모두 쓸 수 있고, 정지한 부분은 건드리지 않으며, 장면 전환에서는 적용하지 않습니다. 기본으로 꺼져 있습니다.
- 프로 모드 프레임 생성 카드에 `VFG 흐름 해상도`를 추가했습니다. VFG 보통 품질(보통이 들어간 혼합 품질 포함)이 움직임을 읽는 해상도를 540p·720p·864p·1080p 중에서 고릅니다. 높일수록 풀잎과 글자 같은 잔무늬가 선명해지지만 GPU 부담이 늘고, 1080p는 아주 빠르게 움직이는 화면에 약합니다. 기본값은 540p이며 이때는 기존과 같습니다.
- 프로 모드 초해상도의 기본 방식으로 AI 디블러를 추가했습니다. 지원 런타임에서 원본 크기로 윤곽을 복원하며, 4K 실시간 처리 예산을 넘으면 품질을 낮춥니다. RTX 비디오 강도와 NVIDIA NIS 선명도를 조절할 수 있습니다. GPU 자원을 많이 사용하므로 다른 효과와 함께 쓰면 처리 시간이 늘어날 수 있고, 영상에 따라 샤프닝이 과하게 들어갈 수 있습니다.

### 변경

- 프로 모드의 캡처 상태를 프리뷰 아래로 옮겼습니다. 스피커 버튼으로 PC 듣기를 바로 끄고 켜며, 꺼지면 사선 아이콘을 표시합니다.
- 녹화를 정상 종료하면 일반 MP4 색인을 씁니다. 기록 중 프로그램이 종료되면 저장된 조각을 재생할 수 있습니다.
- NR 입력을 축소할 때 모델 입력도 같은 GPU 패스에서 만들어 준비 시간을 줄입니다.
- 프로 모드의 기본 즐겨찾기에 초해상도 카드를 추가했습니다.
- 프레임 생성 카드에서 윤곽 보호와 움직임 추정 품질을 바로 조절할 수 있습니다. NVIDIA NVOF 선택 상자를 정리하고 첫 사용 안내의 중복 프레임 제거 위치를 갱신했습니다.
- 리플레이 버튼에 저장 가능한 길이와 이전 신호 여부를 표시합니다. 이전 신호를 저장할 때는 당시 게임 이름을 사용합니다.
- RTX 비디오 초해상도는 지원 런타임에서 네이티브 D3D12로 처리합니다. HDR은 10비트 PQ로 전달해 밝은 부분을 보존합니다.

### 수정

- 캡처 카드 자동 연결은 Windows 장치 관계를 먼저 확인해 이름이 달라진 오디오 입력도 같은 카드에 연결합니다.
- HDR에서 NR 화질 개선을 쓸 때 암부 계조와 색을 더 안정적으로 유지하고, 축소 과정의 어두운 테두리와 밝기 띠를 줄입니다.
- 녹화, 리플레이·구간 저장, 파일 변환 중에 앱을 닫거나 재시작하면 작업을 정리한 뒤 진행할 수 있습니다. 끝나지 않은 변환 항목은 다음 실행에서 복원할 수 있습니다.
- 자동 연결은 16:9를 먼저 고릅니다. 이름으로 연결할 캡처 카드를 하나로 고를 수 없으면 캡처 카드 설정을 엽니다.
- 원본이 없는 변환 작업은 대기열에 보존하고 파일이 돌아오면 이어갈 수 있습니다. 출력 폴더가 없어졌으면 해당 경로를 표시하고 다시 고르게 합니다.
- 리플레이는 파일 쓰기와 닫기가 끝난 뒤 알림과 보관함에 표시합니다. 같은 이름의 기존 파일은 보존합니다.
- 저지연 대기열과 수직 동기화를 함께 켠 캡처에서 표시 신호가 오지 않으면 화면이 멈춘 채 남던 문제를 고쳤습니다. 250ms 안에 다시 표시를 이어 가고, 다음 프레임은 원본부터 보여 줍니다.
- GPU 작업이 끝났는지 실제 완료 값으로 확인한 뒤 자원을 다시 씁니다. 앞선 대기의 신호가 남아 있어 아직 쓰는 자원을 덮어쓸 수 있던 경우를 막았습니다.
- 캡처 영상이 끊긴 동안에는 오디오만 따로 다시 연결하지 않습니다. 영상 재연결과 겹쳐 캡처 그래프를 한 번 더 멈추던 경우가 사라졌습니다.
- MJPEG 캡처에서 영상 타임스탬프와 수신 간격이 연속이면 드라이버의 잘못된 끊김 표시로 프레임 생성과 NR 이력이 초기화되지 않습니다.
- 무압축 DirectShow 캡처에서 드라이버 타임스탬프는 정상인데 영상 수신이 1초 이상 간격으로 계속 느려지면 캡처 카드 연결을 복구합니다.
- 호환 60→30에서 정지 화면 뒤 움직임이 시작되면 첫 움직임 프레임부터 표시 간격을 맞춥니다.
- 중복 프레임 제거와 프레임 생성을 함께 쓰면 정지 화면을 학습한 게임 화면 간격에 맞춰 갱신해 같은 프레임의 재처리를 줄입니다.

---

## [3.1.4] - 2026-12-02

### 새 기능

- 다중 채널을 지원하는 캡처 카드에서 PS5의 돌비 오디오를 5.1로 받습니다. AVerMedia 카드(GC553G2 등)는 Assist Central Pro에서 다중 채널을 켜고, 다른 제조사 카드는 제조사 프로그램에서 설정한 뒤 PS5 오디오 포맷을 Dolby Audio로 두면 됩니다. 선형 PCM으로 바꾸면 끊김 없이 스테레오로 돌아갑니다. 출력 장치가 스테레오이면 섞어서 재생하고, 녹화 파일은 스테레오로 저장합니다.
- 돌비 신호를 받지 못하면 그 이유를 캡처 카드 설정의 `Dolby / DTS 비트스트림` 아래에 표시합니다. 카드 입력이 Windows에서 꺼져 있을 때, 지원하지 않는 돌비 형식일 때, 카드의 다중 채널 기능에 연결하지 못했을 때를 구분합니다.
- 프로 모드 오디오 탭에 캡처 입력과 PC 출력의 채널별 신호 레벨을 표시합니다. 입력은 음량·음소거 적용 전의 실제 신호라 `이 PC에서 듣기`를 꺼도 보입니다. 무음, 오디오 미수신, 돌비를 PCM으로 읽지 못함, PC 듣기 꺼짐, 음소거를 구분해 알려 줍니다.
- 파일 변환 미리보기에서 영상을 왼쪽·오른쪽으로 90도 돌리거나 좌우로 뒤집을 수 있습니다. 파일마다 따로 정하며, 결과 파일은 미리보기와 같은 방향으로 저장되고 가로·세로와 화면 비율도 맞춰집니다. 휴대폰처럼 회전 정보가 있는 영상은 보이는 방향 그대로 변환하고, 설정한 방향은 변환 대기열을 복원할 때도 유지됩니다.
- 보관함에서 녹화 중에 남긴 마커를 바로 구간의 시작이나 끝으로 고를 수 있습니다. 마커가 없는 녹화와 읽을 수 없는 마커 파일은 따로 안내합니다.
- 간단 모드와 전체 화면의 오른쪽 위에 F8 녹화(준비 중, 녹화 시간, 마무리 중)와 F9 리플레이 저장 상태를 표시합니다. 제어바가 숨겨져 있으면 녹화 시간만, 제어바가 보이면 남은 녹화 가능 시간도 함께 보여 줍니다.
- 즉시 리플레이를 저장한 뒤에도 녹화처럼 저장 알림 카드에서 파일을 열거나 보관함으로 이동할 수 있습니다.
- 전체 화면의 캡처 독에 스크린샷·녹화·리플레이 저장 버튼을 추가했습니다. 기본 모니터 독은 입력 영상 형식과 캡처 오디오의 채널별 피크를 보여 줍니다. 독 옵션이나 설정 → 모양에서 미니멀 독으로 바꾸고 배경 투명도를 조절할 수 있습니다.
- 보관함을 녹화·리플레이·스크린샷으로 나눠 볼 수 있고, `목록 더 보기`로 최근 100개 밖의 파일도 표시합니다. 이름 검색은 폴더 전체에서 찾습니다.

### 변경

- 프로 모드 하단 상태 막대에 캡처 오디오 형식(`돌비 5.1 · AC-3`, `LPCM 2.0`)을 표시합니다. 출력 프레임률·1% low·GPU 사용률은 한데 모으고, 캡처·오디오·녹화 항목은 사이를 띄워 배치합니다.
- 캡처 화면의 재생·일시정지, 탐색 막대, 90도 회전을 정리했습니다. 재생 단축키는 파일 변환 미리보기에서 사용합니다.
- 홈, 간단 모드, 프로 모드, 제목 표시줄, 상태 막대가 캡처 상태(연결 중, 캡처 중, 신호 없음, 검은 화면 수신, 복구 중, 연결 끊김)를 같은 문구와 색으로 표시합니다. 신호가 없거나 복구 중이면 화면 가운데에 안내를 띄우고, 자동 복구가 멈추면 `다시 연결`과 `캡처 카드 설정`을 바로 보여 줍니다.
- 캡처 진단에서 진단 정보를 복사할 수 있습니다. 앱 버전, 캡처 상태와 장치, 입력 형식, 캡처 오디오, 프레임 생성, 중복 프레임 제거, 화면 주사율과 HDR을 담고, 파일 경로와 장치 식별자·시리얼은 지웁니다.

### 수정

- 프로 모드 상태 막대에서 녹화 시간과 남은 시간을 온전히 볼 수 있습니다. 입력·오디오 형식은 길면 줄여서 보여 주고, 출력 해상도는 프로 모드 미리보기 헤더와 상세 정보에서 확인할 수 있습니다. 녹화 준비·마무리와 리플레이 저장 중도 표시합니다.
- 캡처 형식에 표시되는 `저지연` 같은 번역 문구에도 인터페이스 글꼴을 적용합니다.
- 다중 채널을 켜 캡처 카드의 녹음 입력이 둘이 되어도, 처음 연결할 때 그 카드의 오디오 입력을 자동으로 고릅니다.
- 캡처 중 캡처 카드의 오디오 입력이 사라지면(Assist Central Pro에서 다중 채널을 바꿀 때 등) 몇 초마다 영상까지 멈췄다 다시 시작하던 문제를 고쳤습니다. 이제 영상은 그대로 두고, 같은 이름의 입력이 다시 나타나면 그 입력으로 이어서 받습니다. 저장한 오디오 입력도 다음 실행 때 이름으로 다시 찾습니다.
- 전에 고른 오디오 입력이 없어도 캡처 영상은 연결됩니다. 안내가 표시되면 캡처 카드 설정에서 오디오 입력을 다시 고를 수 있습니다.
- 같은 영상을 여러 구간이나 트랙 설정으로 변환할 때 모든 작업을 복원합니다. 변환 프리셋, 인코더, 비트레이트, 저장 폴더 등도 다음 실행에서 다시 표시합니다.
- 녹화, 리플레이 저장, 파일 변환이 끝날 때까지 앱 업데이트를 기다립니다.
- 보관함에 JPG·WebP 스크린샷과 원본·비교 사본을 표시합니다. 게임 이름의 파일명 금지 문자도 정리합니다.
- 작은 파일 변환 창에서도 선택한 영상 정보를 볼 수 있습니다. 변환 실패 원인과 캡처 우선으로 멈춘 상태를 화면에 표시합니다.
- 입력 신호 권장 설정은 모니터 주사율에 맞는 목표를 제안합니다. 여러 번 적용한 뒤 한 번에 적용 전 설정으로 돌아갈 수 있습니다.
- 여러 녹화 구간을 동시에 저장할 때 파일을 따로 만들고, 보관함에서 저장 중과 실패 원인을 표시합니다.
- 탐색, 프로 모드 탭과 즐겨찾기, 파일 변환, 대화상자를 키보드로 조작할 수 있습니다. 초점이 있는 항목을 테두리로 표시합니다.
- 입력 신호 권장 설정과 캡처 형식 오류, 파일 변환 진행 문구를 15개 언어에서 다듬었습니다.

---

## [3.1.3] - 2026-11-30

### 새 기능

- 녹화 중 저장 공간으로 남은 시간을 예상해 표시합니다. 드라이브의 여유가 줄어들면 캡처를 유지하면서 녹화 파일을 마무리합니다.
- 설정 → 재생에서 스크린샷을 PNG·JPG·WebP 중 원하는 형식으로 저장할 수 있습니다. HDR 화면은 저장할 때 SDR로 변환합니다.
- 캡처 카드로 게임을 볼 때 전체 화면 제어바에서 현재 프리셋 이름과 일치하는 게임 커버를 표시합니다. `GTA VI`, `GTA 6`, `Grand Theft Auto VI`, `Grand Theft Auto 6`처럼 같은 게임의 이름은 80×80 커버 한 장을 공유합니다. 일치하는 커버를 찾으면 저장해 다음에 재사용합니다.
- 빠른 설정과 내 설정 점검 맨 위에 입력 신호 카드를 추가했습니다. 캡처 해상도·주사율, 측정한 게임 프레임률, 프레임 생성 결과, 모니터 주사율을 함께 보여 줍니다. 신호에 맞는 중복 제거·프레임 생성 설정을 한 번에 적용하고 되돌릴 수 있습니다. 신호가 바뀌거나 화면이 멈춰 있으면 값이 안정될 때까지 제안을 미룹니다.
- 설정 → 재생에서 `원본과 비교 이미지도 저장`을 켜면, 캡처 중 F7로 같은 입력 프레임의 보정 결과와 원본, 둘을 나란히 놓은 비교 이미지를 함께 저장합니다. 원본은 보정 결과와 같은 크기와 색 기준으로 저장합니다.
- 보관함에서 녹화·리플레이의 원하는 구간만 새 파일로 저장할 수 있습니다. 다시 인코딩하지 않아 바로 저장되며, 시작은 바로 앞 키프레임에 맞춰집니다. 녹화·리플레이·스크린샷 이름에 저장한 게임 프리셋 이름을 넣고, 보관함에서 파일 이름이나 게임 이름으로 찾을 수 있습니다.
- 앱을 끄거나 업데이트해도 끝내지 못한 파일 변환 대기열(순서·구간·트랙·출력 위치)을 기억합니다. 다음 실행 때 파일 변환 화면에서 복원하거나 버릴 수 있고, 원본이 없어진 파일은 빼고 바뀐 원본은 처음 설정으로 되돌립니다.
- 파일 변환에 `캡처 중 변환` 선택을 추가했습니다. `플레이 우선`을 고르면 캡처 중에는 변환을 멈춰 게임 화면의 지연을 지키고, 캡처가 끝나면 변환을 이어서 완성합니다. `변환 우선`은 기존의 캡처 화면 닫기, `함께 실행`은 기존 기본 동작입니다.

### 변경

- 캡처 화면에 맞춰 창 크기 프리셋을 조정했습니다. 설정에 나열된 크기 버튼을 누르면 열린 창에 바로 적용됩니다.

### 수정

- NVIDIA VFG가 시작 준비 중 실패해도 캡처 원본을 계속 보여 주고, 사용 가능한 화질 개선을 적용합니다.
- GitHub 요청이 제한되면 업데이트를 다시 확인할 수 있는 시각과 공식 릴리스 링크를 표시합니다.
- 캡처 영상이 잠깐 돌아왔다가 다시 끊길 때 재연결 횟수가 계속 초기화되던 문제를 수정했습니다.

---

## [3.1.2] - 2026-11-29

### 새 기능

- 프로 모드 오른쪽 패널 맨 왼쪽에 ⭐ 즐겨찾기 탭을 추가했습니다. 카드나 설정 이름 옆의 빈 별을 누르면 노란 별로 채워지고, 즐겨찾기 탭에 그 항목만 모여 바로 조작할 수 있습니다. 처음에는 프레임 생성 방식·배율·중복 프레임 제거·VFG 품질·NR이 즐겨찾기되어 있고, 프로 모드는 즐겨찾기 탭으로 열립니다. 처리 순서 표시는 즐겨찾기 탭 위쪽으로 옮겼습니다.
- 캡처 카드 드라이버가 제공하면 10비트 4:2:2 Y210·P210 형식으로 캡처합니다. HDR10은 입력 색상을 HDR · PQ로 두고 P010·Y210·P210 중 하나를 고릅니다.
- Elgato 캡처 카드는 같은 PCI 장치의 오디오 입력(4K60 Pro MK.2)이나 모델명이 같은 DirectShow 오디오(4K X 등)를 자동으로 고릅니다. 후보가 둘 이상이면 이전처럼 직접 고릅니다.
- 모니터가 둘 이상이면 설정 → 시작 및 창에서 전체 화면을 표시할 모니터를 고를 수 있습니다. 고른 모니터가 연결되어 있지 않으면 현재 모니터를 쓰고, 전체 화면 도중 그 모니터의 연결이 끊기면 창 모드로 돌아옵니다.

### 변경

- 왼쪽 탐색 막대의 아이콘을 항목마다 다른 색으로 구분했습니다(간단 모드 골드, 도움말 하늘색, 설정 은회색).
- 설정 → 모양의 측면 배경(기본 이미지·사용자 지정·슬라이드 쇼·배경 밝기)을 없앴습니다. 영상 좌우 여백은 프로 모드 화면 탭의 "주변 배경 채우기"로 채울 수 있습니다.
- 탭이 늘어난 만큼 프로 모드 오른쪽 패널의 기본 너비를 넓혔습니다. 아래쪽 카드는 GPU 처리 단계 카드를 줄이고 프레임률 카드를 넓혔습니다. 첫 실행 창 크기(1280×800)에서도 세 카드가 모두 보이고, 좁을 때 GPU 처리 단계 카드의 내용은 가운데에 놓입니다. NR 화질 개선 카드와 색상 탭의 밝게·색상 구역은 접힌 상태로 시작합니다.
- 캡처 카드를 연결하면 첫 화면이 들어오기를 기다리는 동안 화질 개선·프레임 생성 준비를 함께 시작합니다. 첫 보간 화면이 NR을 끈 경우 약 0.4초, 켠 경우 약 0.6초 빨리 나옵니다.
- 프리셋 관리 창과 프리셋 메뉴에 남아 있던 노드 모드 구분(목록 모드·노드 프리셋)과 쓰이지 않던 노드 모드 전환 창을 없앴습니다. 뷰티·색상 패널의 "노드" 표현도 정리했습니다.
- 파일 변환 화면과 관련 안내에서 "내보내기"로 표시되던 상태와 메시지를 "변환"으로 통일했습니다.
- 설정 행의 이름과 컨트롤을 행 높이의 가운데에 놓아, 행이 하나뿐인 묶음에서도 위아래 여백이 맞습니다.

### 수정

- 30fps 콘솔 게임에 2배 프레임 생성을 쓸 때, 원본 프레임이 한 칸 늦게 들어오는 순간(약 16초마다) 보간 화면 바로 뒤에 실제 화면이 붙어 끊김이 세 번 이어지던 문제를 고쳤습니다. 두 화면 사이에 원본 간격의 3분의 1을 두어 끊김이 한 번으로 줄었습니다.
- 프리셋 관리에서 현재 프리셋의 이름을 바꾸거나 지워도 창 위쪽의 프리셋 이름이 그대로 남던 문제를 고쳤습니다.
- 프리셋 관리의 내보내기 버튼이 "파일 변환"으로 표시되던 문제를 고쳤습니다.
- 색상 탭에서 색상 프리셋이 없을 때 선택 상자의 안내가 두 줄로 넘치던 것을 "프리셋 없음"으로 줄였습니다.

---

## [3.1.1] - 2026-11-29

### 새 기능

- 캡처 카드 설정에서 DirectShow 입력이 지원하는 5.1·7.1 PCM을 선택할 수 있습니다. 자동 선택이 기본이며, 지정한 다채널 오디오를 열 수 없어도 영상은 계속 표시됩니다.

### 변경

- 간단 모드에 들어가면 하단 제어바를 잠시 보여 준 뒤 부드럽게 숨깁니다. 포인터를 창 아래 가운데의 제어바 자리로 가져가면 다시 나타납니다.
- 제어바의 핀 버튼으로 항상 표시와 자동 숨김을 전환합니다. 설정 → 모양의 제어바 표시 설정과 연동됩니다.

### 수정

- 4배 프레임 생성 중 끄기로 저장한 프리셋을 불러오면 프레임 생성이 꺼집니다.
- USB WASAPI 캡처에서 샘플이 연속으로 들어오는 동안 드라이버가 시간이나 불연속을 잘못 보고해 오디오가 끊기는 문제를 줄였습니다.

---

## [3.1.0] - 2026-11-29

### 새 기능

- 설정 → 모양에서 테마 9가지(선셋, 황혼, 에일리언, 클래식, 블라썸, 루비, 모카, 네뷸라, 미드나이트)를 미리보기 타일로 고릅니다. 강조색은 테마 고유색과 화이트·핑크·레드·브라운·퍼플·블루 중에서 고릅니다.
- 설정 → 구성 요소와 라이선스에서 설치된 NVIDIA 런타임 버전을 보여 주고, 예전 런타임(DLSS 초해상도 310.7)을 최신 런타임으로 업데이트합니다. 캡처 중이면 다시 시작한 뒤 캡처보다 먼저 업데이트합니다.
- 설정 → 정보를 프로젝트와 라이선스, 업데이트와 지원 묶음으로 나눴습니다. 홈페이지·라이선스·Veyra·PushFPS·소스 코드 링크와 진단 정보 복사, 성능 보고서 복사, 내 설정 점검, 로그·사용자 데이터 폴더 열기를 제공합니다.
- 간단 모드 독을 항상 표시하는 옵션, 화면 수치(지연·프레임률) 크기 옵션, 창을 항상 위에 두는 옵션을 추가했습니다.
- 파일 변환 화면에서 캡처를 끊지 않고 파일을 미리 봅니다. 미리보기는 별도 디코더로 소리 없이 재생하며, 탐색과 구간 지정도 이 미리보기에서 합니다.
- 파일 변환 대기열의 각 파일에 코덱·해상도·프레임률·비트레이트·오디오·길이·용량을 보여 주고, 선택한 파일의 비트 깊이·색 정보·오디오와 자막 트랙을 자세히 보여 줍니다.
- 설정 → 구성 요소에서 NVIDIA 런타임 내려받기 경로를 Veyra GitHub(기본)과 FrameDoubler(백업) 중에서 고릅니다. Veyra에서 받지 못하면 FrameDoubler 릴리스에서 한 번 더 받습니다.

### 변경

- 프레임 생성 배율을 1X(끄기) · 2X · 3X · 4X 버튼으로 고릅니다. 실험 단계였던 5X 이상은 4K에서 GPU 부담에 비해 이득이 작아 없앴고, 예전에 저장한 5X~8X 설정은 4X로 불러옵니다.
- 파일 변환 화면을 다시 배치했습니다. 미리보기를 16:9로 줄이고, 변환할 영상·미리보기·출력 설정 카드와 시작 버튼, 하단 진행 막대로 나눴습니다.
- 변환을 시작해도 캡처 화면을 닫지 않습니다. 설정 카드의 `변환할 때 캡처 화면 닫기`를 켜면 예전처럼 닫습니다.
- NR 화질 개선 카드의 실험 기능 표시와 꺼짐 취소선을 없앴습니다.

### 수정

- 픽셀까지 같은 캡처 프레임이 계속 들어올 때 미리보기 GPU 작업을 줄입니다. 무신호 화면을 반복 전송하는 캡처 카드에서 유휴 부하를 줄이며, 새 화면이 들어오면 정상 속도로 처리합니다.
- 중복 프레임 제거 후 남은 원본만으로 사용자가 지정한 출력 상한을 채우는 구간에서, 표시할 수 없는 보간 프레임을 미리 계산하던 문제를 고쳤습니다.
- 자동 HUD 감지가 찾은 영역을 대화상자에서 버리고 HUD를 찾지 못했다고 표시하던 문제를 고쳤습니다.
- 중국어 화면의 일부 안내에 이전 프로그램 이름이 보이던 문제를 고쳤습니다.
- 빠른 설정의 캡처 카드 호환 목록에 사용자가 동작을 보고한 UGREEN 15389(CM629)와 Benfei 캡처 카드를 추가했습니다.

---

## [3.0.1] - 2026-11-28

### 새 기능

- F11로 화면의 지연 시간 표시를 켜고 끕니다. 설정 → 단축키에서 바꿀 수 있습니다.

### 변경

- 전체 화면 보조 키를 F11에서 F12로 옮겼습니다. 전체 화면은 F, F12, Alt+Enter로 전환합니다.
- 캡처 중 스크린샷(F7)을 다음 화면을 복사해 백그라운드에서 저장합니다. 연속으로 찍어도 프레임 생성과 화면 표시가 멈추지 않습니다.
- 캡처 카드 드라이버 호출을 별도 스레드에서 처리합니다. 드라이버가 응답하지 않아도 캡처 중지와 프로그램 종료가 막히지 않고, 장치 조회가 오래 걸리면 캡처 설정 창에 안내합니다.
- VFG를 시작한 직후의 첫 보간을 워밍업으로 처리해, 처음 몇 초 동안의 끊김을 줄였습니다.
- 화면 출력, 초해상도, NR에서 영상을 줄일 때 Lanczos-2 AA를 써서 더 정확하게 축소합니다. GPU 처리 시간은 같습니다.
- CFR 녹화가 녹화 프레임률보다 빠르게 표시되는 프레임 중 필요한 것만 변환해 GPU 작업을 줄입니다.
- 새로 설치하는 NVIDIA 런타임의 DLSS 초해상도를 310.9.16으로 갱신했습니다.
- 한국어·영어 등 앱 기본 서체를 홈페이지와 같은 Pretendard Variable로 바꾸고 글꼴 힌팅을 끕니다.

### 수정

- NVIDIA 런타임 설치가 필요할 때 캡처를 자동 재개하지 않습니다. 런타임 창을 닫으면 앱 업데이트를 확인하고, GitHub 요청 한도에 걸리면 초기화 뒤 한 번 다시 확인합니다.
- 캡처 카드 오디오(DirectShow)가 영상과 함께 시작되지 않는 환경에서 캡처가 끊기고 자동 복구가 반복되던 문제를 고쳤습니다. 영상을 유지하면서, 같은 캡처 카드의 Windows 오디오 입력이 있으면 그 입력으로 소리를 받습니다.
- 시스템 언어로 표현할 수 없는 문자(예: 한국어 Windows에서 아랍어)가 든 폴더에서 실행하면 캡처 화면이 나오지 않던 문제를 고쳤습니다.
- 설정 → 녹화의 2패스 인코딩 선택이 저장되지 않던 문제를 고쳤습니다.
- 녹화 파일의 프레임률이 58·61fps처럼 표준값에서 벗어나던 문제를 고쳤습니다.
- 콘솔이 압축 오디오를 보낼 때 AVerMedia 캡처 카드에서 잡음이 날 수 있던 문제를 고쳤습니다.
- 120Hz로 캡처할 때 30fps 게임의 정상 화면을 정지 화면으로 잘못 판단할 수 있던 문제를 고쳤습니다.

---

## [3.0.0] - 2026-11-28

### 새 기능

- 홈에서 캡처 카드를 선택하거나 자동 연결합니다. 간단 모드는 게임 화면을 중심으로 표시하고, 프로 모드는 효과 조절과 성능 지표를 함께 보여 줍니다.
- NVIDIA VFG와 DLSS 프레임 생성, 자동 중복 프레임 제거, 프레임 페이싱 보정과 적응형 배수를 지원합니다. F4, F5, F6으로 프레임 생성, 중복 제거, NR을 전환합니다.
- HUD 잠금·선명 유지, HUD 자동 감지와 게임 프리셋, 크로스헤어 유지, 캡처 진단과 빠른 설정을 추가했습니다.
- CFR 녹화와 별도 녹화 설정, 마이크 필터, 즉시 리플레이, 전후 비교, 클립 마커와 녹화 보관함을 제공합니다.
- 트레이 아이콘을 두 번 클릭하거나 메뉴에서 프로그램을 띄울 수 있습니다. 메뉴에서 프레임 생성, 중복 프레임 제거, NR의 상태를 확인하고 전환하거나 홈페이지를 열고 프로그램을 종료할 수 있습니다.
- 설정 → 시작 및 창에서 최소화할 때 트레이로 보낼 수 있습니다. 기본값은 작업 표시줄로 최소화입니다.

### 변경

- Veyra 기반의 C++·Qt Quick·Direct3D 12 구조로 바꿨습니다. Windows와 NVIDIA GPU를 기준으로 캡처 카드 콘솔 게임의 미리보기와 녹화에 맞췄습니다.
- 30→60fps 파일 변환은 VFG와 DLSS 프레임 생성을 쓰는 대기열로 구성했습니다. NVIDIA 전용으로 정리하면서 FSR, XeSS, AMD NR, AMF, RIFE를 제거했습니다. 이전 프리셋과 세션의 해당 설정값은 지원하는 값으로 바꿔 읽습니다.
- FrameDoubler 창은 하나만 열립니다. 다시 실행하면 기존 창이 복원되고, 영상 파일을 열면 기존 창의 파일 변환 대기열에 추가됩니다.
- FrameDoubler 전용 선셋 테마와 Fluent 아이콘을 적용했으며, 15개 언어를 지원합니다.
- NVIDIA 런타임은 첫 실행에서 설치합니다. GitHub 업데이트는 앱에서 다운로드하고, 교체 후 새 실행을 확인합니다. 실패하면 이전 버전을 복구합니다.

### 수정

- 캡처 카드 자동 연결에서 콘솔 출력에 맞춰 16:9 영상 형식을 먼저 고릅니다.
- DLSS 프레임 생성 중 NR을 전환할 때 NGX 코어를 재사용해 메모리 사용량 증가를 줄였습니다.

---

## [2.0.3] - 2026-11-17

### 변경

- YouTube 4K·1080p 프리셋을 없앴습니다. 출력 프리셋은 `원본 (비트레이트 유지)`와 `원본 (fps 비례 비트레이트)` 두 가지이며, 둘 다 원본 해상도와 화면 모양을 유지하고 오디오를 그대로 복사합니다. 설정에 YouTube 프리셋이 저장돼 있었다면 `원본 (비트레이트 유지)`로 바뀝니다. YouTube 프리셋에만 있던 60fps 상한도 함께 없어졌습니다.
- CLI의 `--preset`은 `source`와 `source-scaled`만 받습니다. `--height`로 크기를 바꿀 때도 오디오는 그대로 복사합니다.

### 수정

- 화소가 정사각형이 아닌 영상(예: 1920×1080으로 저장하고 화면에는 9:16 세로로 보이는 영상)을 변환하면 결과가 가로로 늘어나던 문제를 고쳤습니다. 이제 원본의 화소 비율을 결과 파일에 그대로 넣어 원본과 같은 모양으로 재생되며, 목록의 썸네일도 화면에 보이는 비율로 표시합니다.

## [2.0.2] - 2026-11-17

### 새 기능

- 파일 변환 목록에 키보드 단축키를 추가했습니다. `Delete`는 선택한 영상을 빼고 다음 영상을 고르며, `Ctrl+A`는 모두 선택, `Alt+↑`·`Alt+↓`는 선택한 영상의 순서를 한 칸씩 옮기고, `Ctrl+Enter`는 일괄 변환, `Ctrl+Shift+Enter`는 선택 변환, `Enter`(목록 안에서)는 결과 열기입니다. `Ctrl+O`(영상 추가)를 포함해 모두 설정 → 단축키의 `파일 변환`에서 바꾸거나 지울 수 있으며, 버튼 툴팁에 현재 키를 표시합니다. 글자 입력 칸과 드롭다운에서는 해당 칸의 키를 그대로 씁니다.
- 파일 변환 목록에서 변환이 끝난 영상을 두 번 클릭하면 결과 파일을 기본 플레이어로 재생합니다. 아직 변환하지 않은 영상은 두 번 클릭해도 아무 동작을 하지 않습니다.

### 변경

- 처음 실행하면 파일 변환 화면으로 시작합니다. 이후에는 마지막으로 쓴 화면(파일 변환 또는 캡처 미리보기)을 기억해 그 화면으로 시작합니다.
- 캡처 미리보기는 자동으로 시작하지 않습니다. 캡처 화면을 열면 장치와 모드만 준비하고, `미리보기 시작`을 눌러야 캡처 카드를 엽니다.
- 설정 → 단축키를 `캡처 미리보기`와 `파일 변환` 두 묶음으로 나눴습니다. 키 입력 상자에서 Backspace로 지우고 Delete는 단축키로 지정할 수 있습니다. 한 키 조합은 두 묶음을 통틀어 한 동작에만 쓰입니다.
- YouTube 프리셋의 해상도(4K·1080p)를 짧은 변 기준으로 맞춥니다. 세로 1080×1920 영상은 1080p 프리셋에서 그대로 1080×1920이며, 세로 4K는 1080×1920으로 줄입니다. RIFE의 움직임 추정 축소(0.5배)도 짧은 변이 1440을 넘을 때만 적용합니다.

### 수정

- 휴대폰으로 찍은 세로 영상처럼 회전 정보가 있는 영상을 변환하면 화면이 세 갈래 줄무늬로 깨지던 문제를 고쳤습니다. 이제 플레이어에 보이는 방향 그대로 세워서 변환하며, 결과 파일에는 회전 정보를 다시 넣지 않습니다. 목록의 해상도와 썸네일도 세운 방향으로 표시합니다.
- 회전 정보가 있는 HDR(HLG·PQ) 영상도 SDR(BT.709, 8비트)로 톤 매핑해 바른 방향으로 변환하는지 시험으로 확인했습니다.
- 무손실로 잘라 낸 MP4처럼 편집 목록 앞부분에 버리는 프레임이 있는 영상이 변환 끝에서 "Unable to read beyond the end of the stream" 오류로 실패하던 문제를 고쳤습니다.
- 설정 → 단축키에서 키 입력을 기다리는 중에 Esc를 누르면 설정 창까지 닫히던 문제를 고쳤습니다. 이제 입력만 취소합니다.

[2.0.2]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v2.0.2

---

## [2.0.1] - 2026-11-16

### 새 기능

- 실시간 안티앨리어싱 방식에 SMAA를 추가했습니다. 화질 탭에서 기존 경계 추적과 SMAA를 고르고 강도를 조절할 수 있습니다. 고유 프레임마다 원본 해상도에서 프레임 생성 전에 적용하며, SMAA를 실행할 수 없으면 경계 추적으로 대체하고 이유를 표시합니다.
- 10비트 P010 캡처와 HDR(PQ·HLG) → SDR 톤 매핑을 추가했습니다. 색 탭에서 전달 함수(자동·SDR·PQ·HLG)와 BT.2020 행렬을 고를 수 있으며, 실제 적용 상태와 자동 추정 여부를 표시합니다. 자동은 장치 정보를 따르되, 전달 함수가 없는 P010은 PQ로 보고 HDR의 자동 행렬은 BT.2020을 사용합니다. HDR은 1000니트 기준 Hable 톤 매핑으로 BT.709 SDR로 바꿔 표시·녹화합니다. 카드가 이미 SDR로 변환한 신호는 SDR을 선택하세요.

### 수정

- 전체 화면 미리보기에서 창으로 돌아올 때 약 1초 동안 멈추며 영상의 왼쪽 위만 확대되어 보이던 현상을 고쳤습니다. 이제 창이 바로 줄어들고 영상 전체가 보인 뒤 옵션 패널이 돌아옵니다.

[2.0.1]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v2.0.1

---

## [2.0.0] - 2026-11-16

### 새 기능

- 캡처 카드 실시간 미리보기를 기본 화면으로 추가했습니다. 캡처 신호에서 반복된 프레임을 걸러 내고, 프레임 생성(2×·3×·4×)과 안티앨리어싱을 GPU에서 실시간으로 적용해 보여 줍니다. 기존 파일 변환은 제목 표시줄의 `캡처 미리보기 | 파일 변환`에서 고릅니다.
- 프레임 생성은 NVIDIA DLSS 프레임 생성(드라이버가 지원하는 RTX GPU), 내려받은 NVIDIA VFX 순서로 자동 선택하며 직접 고를 수도 있습니다. 둘 다 쓸 수 없으면 원본을 표시합니다. VFX 런타임은 패키지에 들어 있지 않으며, 설정 › 캡처에서 NVIDIA 라이선스에 동의한 뒤 받을 수 있습니다.
- DLSS 전용 시험 옵션으로 광학 흐름(NVOF)과 엣지 이지스 경계 보정을 추가했습니다. 기본은 꺼짐이며 추가 GPU 시간을 사용합니다. 적용 여부와 지원 불가 상태를 표시하고 녹화 준비·녹화·저장 중에는 변경을 막습니다.
- DLSS는 원본 해상도를 유지하며 원본과 생성 프레임을 실제 콘텐츠 시각 순서로 표시합니다. 출력 시점이 어긋나 같은 생성 프레임을 반복 표시하던 문제를 수정했습니다. 캡처 카드 시계와 PC 시계의 차이를 계속 따라가 장시간 실행에서도 표시 간격을 유지하며, DLSS를 불러오는 동안에도 미리보기가 멈추지 않습니다. 장면 전환은 생성에서 제외하고 이력을 초기화하며, 드라이버가 지원하지 않는 생성 배율은 실제 대체 방식을 표시합니다.
- 반복 프레임 판정은 비압축 캡처 신호에서 작은 움직임만 있는 새 프레임도 반복으로 오인하지 않습니다. 잡음이 큰 신호는 잡음에 맞춘 기존 기준을 씁니다.
- 처리된 화면을 PNG 스크린샷과 MP4(하드웨어 H.264/HEVC, AAC)로 저장합니다. 녹화는 프레임 생성 출력과 같은 일정한 프레임률(예: 60Hz 신호의 30fps 게임을 2배로 하면 60fps)로 저장합니다. 저장 위치와 녹화 형식은 설정 → 캡처에서, 단축키는 설정 → 단축키에서 바꿉니다.
- 화면 동기화·출력 상한·화면 비율·원본과 처리 화면 비교, 캡처 카드 소리 통과(화면 지연에 자동 맞춤)를 지원합니다.
- 오디오 출력은 시스템 기본 장치를 따라가거나 특정 장치에 고정할 수 있습니다. 변경·출력 오류 때 영상 입력을 유지하며 출력만 제한적으로 재연결하고, 첫 영상/패킷 중단·형식 변경·그래프 오류를 구분해 안내합니다.
- 기본 창과 요소 크기를 줄이고 일반 창을 고정 크기로 바꿨습니다. 화면 작업 영역과 Windows 배율에 맞춰 자동으로 조정하며 전체 화면 미리보기는 유지합니다.
- 한글·영문·일본어를 함께 지원하는 Pretendard JP Variable 글꼴을 앱에 포함했습니다. 별도 폰트 설치 없이 일반 글자와 수치에 적용됩니다.
- 설정 → 고급에서 선택형 GPU 가속 추가 기능을 설치·제거할 수 있습니다. 다운로드 크기와 출처·라이선스를 확인한 뒤 공식 파일의 SHA-256, 실제 GPU 실행, 두 모델의 수치 자체 검사를 통과해야 설치됩니다.
- 호환 장치에서 TensorRT RTX로 원본 해상도·FP32 보간을 수행합니다. 자동 모드는 설치한 추가 기능을 사용하고, 실패하면 같은 요청을 ncnn으로 다시 처리합니다. RGB16은 기존 ncnn FP32 경로를 사용합니다. CLI는 `--accelerator auto|vulkan|rtx`와 `accel status|install|remove`를 지원합니다.
- 앱 업데이트와 롤백에서 설치한 추가 기능을 보존합니다.

### 변경

- 메모리와 작업 크기에 맞춰 GPU 보간 엔진을 최대 3개(큰 FP32 작업은 최대 2개) 병렬 실행하고, 보간과 인코더 전송을 겹쳐 처리합니다. 출력 프레임 순서를 유지하며, 엔진 하나가 실패하면 남은 엔진으로 재시도합니다.
- 큰 프레임의 RGB 입력·출력 변환을 여러 CPU 스레드로 나눠 처리합니다. 픽셀 계산과 보간 해상도는 그대로 유지합니다.
- 큰 FP32 Vulkan 작업은 RGB8/RGB16 변환과 시간값 채우기를 GPU에서 처리하고, 이전 프레임이 다음 입력과 같으면 GPU 버퍼를 재사용합니다. GPU 변환에 실패하면 기존 CPU 변환과 Vulkan 보간으로 다시 처리합니다.
- 예상 시간은 병렬 보간의 실제 처리량을 측정하고 디코드·보간·인코딩의 중첩을 반영합니다.
- 파일 변환의 저장 폴더 칸을 비워 두면 칸 안에 `원본 영상과 같은 폴더`를 표시합니다. 설정 창 하단에는 구분선을 넣어 스크롤되는 내용과 닫기 버튼 영역을 나눴습니다.

### 수정

- 캡처 장치 확인·시작 도중 화면을 전환하거나 종료할 때 늦게 열린 세션을 닫고, 비활성 미리보기의 상태 갱신을 멈춥니다.
- 표시 속도의 유효한 0fps를 유지하고 상태줄과 하단 카드의 지연 기준을 맞췄습니다.
- UI에서 색 설정·저장 위치·오디오 보정값을 바꿀 때 네이티브 렌더 스레드가 같은 설정 스냅샷을 사용하도록 동기화를 보완했습니다.
- 같은 이름의 캡처 카드를 장치 경로로 구분하고 저장합니다. MF/DirectShow 대응은 PnP 인스턴스를 우선하며 모호한 다른 카드로 대체하지 않습니다. MF에 없는 DirectShow 지원 모드는 선택할 수 있고, 여러 스트림을 제공하는 MF 장치에서 비디오 스트림을 찾습니다.
- 모호한 자동 오디오 연결은 수동 선택으로 남기며, 같은 카드의 MF·DirectShow 항목은 하나의 물리 장치로 판단합니다.
- 두 RIFE 모델에서 FP16 중간 텐서 저장으로 수치 오차 기준을 넘던 사례를 수정했습니다. 8비트·고비트 심도 모두 FP32 저장·연산을 사용하고, 늘어난 메모리 사용량을 장치 선택·동시 실행 수·예상 시간에 반영합니다. 자동 장치 선택에서 GPU 메모리가 부족하면 정밀도를 낮추지 않고 CPU로 대체합니다.

[2.0.0]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v2.0.0

---

## [1.0.2] - 2026-11-14

### 변경

- **업데이트 설치**: 설치 폴더 옆에 복사한 별도 설치 프로그램이 업데이트를 설치합니다. 설치 프로그램이 패키지를 다시 확인하고 준비를 마친 뒤에만 FrameDoubler가 종료되며, 프로그램이 완전히 종료되면 설치 창에서 종료 대기·현재 버전 백업·새 버전 설치·새 버전 시작 단계를 보여 줍니다. 파일이 잠시 사용 중이면 최대 30초 동안 다시 시도하고, 새 버전이 정상적으로 열려야 완료됩니다. 교체나 시작에 실패하면 이전 버전으로 되돌리고 다시 열며, 결과를 설치 창과 `work/updates/last-install.json`에 남깁니다. 설치 폴더 옆에는 가장 최근의 이전 버전 백업 하나만 남깁니다.
- **ZIP 이름**: 배포 파일 이름에 버전을 넣습니다(`FrameDoubler_v102.zip`). 업데이트는 해당 릴리스의 이름과 다운로드 주소가 정확히 맞는 파일만 설치합니다.
- **폴더 구성**: 폴더 맨 위에는 실행 파일 두 개(`FrameDoubler.exe`, `FrameDoubler.Cli.exe`)만 두고, .NET 런타임과 프로그램 DLL은 `dll` 폴더로 옮겼습니다. `dll` 폴더가 없거나 불완전하면 ZIP 전체를 다시 풀라고 안내합니다.
- **설정 파일**: 설정을 실행 파일 옆의 `settings.ini`(UTF-8)에 저장합니다. 기존 `settings.json`은 처음 실행할 때 한 번 `settings.ini`로 옮깁니다.

### 수정

- 업데이트 설치를 누르면 창만 닫히고 여러 번 다시 시도해야 설치되던 현상을 개선했습니다. 이전에는 종료 직후 파일 교체를 한 번만 시도했고, 실패하면 프로그램을 다시 열지 않은 채 숨겨진 오류 파일만 남겼습니다.

[1.0.2]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v1.0.2

---

## [1.0.1] - 2026-11-14

### 새 기능

- **HDR 영상 변환**: HDR(HLG·PQ) 영상을 SDR(BT.709, 8비트)로 톤 매핑하여 변환합니다. 영상 목록에 `HDR(HLG) → SDR`처럼 표시합니다.
- **종료 확인 창**: 제목 표시줄의 닫기 버튼이나 트레이 메뉴의 `종료`를 누르면 종료할지 확인합니다. 진행 중인 작업이 있으면 그 작업이 취소된다는 것을 제목으로 알립니다.
- **단일 실행**: 중복 실행하면 새 창을 만들지 않고 기존 창을 앞으로 가져옵니다. 최소화·트레이 상태도 복원하며, 최대화 상태를 유지합니다.
- **영상 썸네일**: 영상 목록에 대표 장면의 썸네일을 보여 줍니다. HDR 영상은 SDR로 변환한 색으로 보여 줍니다.
- **출력 프리셋**: `원본 (비트레이트 유지)`(기본값), `원본 (fps 비례 비트레이트)`, `YouTube 4K`, `YouTube 1080p` 네 가지입니다. 원본 프리셋 둘 다 해상도·가능한 원본 코덱을 유지하고 오디오는 패스스루합니다. 두 번째는 입력 파일 대비 출력 fps 비율만큼 비트레이트를 늘립니다(60fps 파일을 60fps로 변환하면 증가 없음). YouTube는 H.264 High·VBR로 4K 45Mbps·1080p 10Mbps를 쓰며, 오디오는 AAC-LC 48kHz(원본 256kbps 이상: 256kbps, 미만·정보 없음: 192kbps)로 인코딩합니다. HDR 입력은 SDR로 톤 매핑하며 같은 비트레이트를 적용합니다. VBR이므로 실제 평균 비트레이트와 파일 크기는 달라질 수 있습니다.
- **대기열 순서와 선택 변환**: 목록의 영상에 번호를 붙이고, 끌어서 순서를 바꿉니다. `일괄 변환`은 변환하지 않은 영상을 번호순으로 모두, `선택 변환`은 고른 영상만 번호순으로 변환합니다. `Ctrl`·`Shift`로 여러 영상을 고르고 한꺼번에 제거할 수도 있습니다.
- **설정 창**: 제목 표시줄의 설정 버튼으로 엽니다. 일반, 창과 트레이, 고급(추론 장치·인코더·RIFE 모델·고정 HUD), 데이터 정리, 정보 항목을 제공합니다. 닫기 동작은 확인·트레이·종료, 최소화는 작업 표시줄(기본값)·트레이 중에서 선택합니다.

### 변경

- **예상 시간**: 디코딩과 추론의 중첩 및 완료 실측을 반영해 `약 1시간 05분`처럼 하나의 예상 시간과 완료 예정 시각을 표시합니다. 추정 범위는 도움말에 남깁니다.
- **구간 검증**: 처음·중간·끝 각 1분만 검사합니다(겹침 병합, 최대 3분). 메타데이터는 전체 파일을 확인하며, 검사하지 않은 구간의 오류는 놓칠 수 있음을 표시합니다. 기본 해제는 유지합니다.
- **트레이 아이콘**: 프로그램을 실행하면 장치 확인을 기다리지 않고 바로 나타납니다.
- **업데이트 확인**: 최신 버전이면 작은 창으로 알려 줍니다. 새 버전이 있을 때만 변경 사항과 다운로드·무결성 확인·설정 보존·설치 단계를 보여 주는 창을 엽니다. 새 버전이 있으면 업데이트 버튼을 주황색으로 표시합니다.
- **최소화**: 기본 동작은 작업 표시줄 최소화이며 확인 창을 띄우지 않습니다. 사용자가 설정에서 선택했을 때만 트레이로 최소화합니다.
- **트레이 메뉴**: 메인 창의 그래파이트·오렌지 색상과 항목별 아이콘을 적용했습니다. 창 열기·설정·업데이트 확인·GitHub·종료를 제공합니다.
- **고급 설정 위치**: 메인 화면 오른쪽 아래에 접어 두었던 고급 설정을 설정 창의 `고급`으로 옮겨 메인 화면을 단순하게 했습니다.
- **고급 설정 표시**: 인코더를 `NVENC (GPU)`, `CPU`처럼 간단히 표기하고, RIFE 모델 옆의 `?`에 마우스를 올리면 4.25와 4.26의 차이를 보여 줍니다. 인코딩 값은 선택한 네 프리셋에 따라 정합니다.
- **내려받기와 소개 이미지**: 소개 페이지에서 ZIP을 바로 내려받으며, 버전 정보는 별도 링크로 표시합니다. 프로그램 UI와 기능 설명을 담은 소셜 프리뷰를 제공합니다.

### 수정

- 경로에 한글이 있는 일부 영상(예: 한글로 끝나는 폴더 안에서 `(`로 시작하는 파일)을 분석하지 못하던 문제를 수정했습니다. 컨테이너(mp4·mkv)와는 관계없는 문제였습니다.
- 프로그램을 종료하거나 비정상 종료되어도 FFmpeg와 보간 엔진 프로세스가 남지 않습니다.

[1.0.1]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v1.0.1

---

## [1.0.0] - 2026-11-14

첫 공개 버전입니다.

### 새 기능

- **중복 프레임 감지**: 30fps 게임을 59.94/60fps로 녹화한 파일에서 반복된 프레임을 찾아냅니다. 압축 때문에 조금씩 달라진 중복 프레임, 게임이 프레임을 놓쳐 3회 이상 반복된 구간, 일시 정지 메뉴 같은 정지 화면을 구분합니다.
- **실제 움직임 복원과 RIFE 보간**: 중복을 제거한 프레임의 표시 시각을 기준으로 출력 프레임마다 정확한 위치에 새 프레임을 만듭니다. 29.97/30fps 원본, 59.94/60fps 파일, VFR 입력을 같은 방식으로 처리합니다. Practical-RIFE 4.25와 4.26 모델이 들어 있어 따로 내려받을 필요가 없습니다.
- **입력 분석**: 해상도, 코덱, 비트레이트, 길이, 프레임레이트, 비트 심도, 색상 정보를 읽고 파일의 fps와 실제 움직임의 fps를 구별하여 보여 줍니다. 긴 영상도 여러 구간만 읽어 바로 분석합니다.
- **예상 소요 시간**: 변환하기 전에 선택한 장치와 설정으로 짧게 실제 처리를 해 보고 예상 시간의 범위를 알려 줍니다. 대기열 전체의 합계도 보여 주며, 같은 조건으로 끝낸 작업이 쌓이면 예상이 더 정확해집니다.
- **제조사와 관계없는 장치 선택**: NVIDIA, AMD, Intel의 Vulkan GPU를 자동 또는 수동으로 선택합니다. Vulkan을 쓸 수 없으면 CPU로 처리하고, 실제로 사용하는 장치와 느려지는 정도를 표시합니다.
- **동작이 확인된 인코더만 선택**: NVENC, AMF, QSV, 소프트웨어 인코더로 H.264·HEVC·AV1을 짧게 실제로 인코딩해 보고, 성공한 조합만 제공합니다.
- **장면 전환 보호**: 장면이 바뀌는 순간에는 보간하지 않아 두 화면이 섞인 프레임이 생기지 않습니다.
- **YouTube와 품질 우선 프리셋**: YouTube 프리셋은 해상도와 fps에 맞는 권장 비트레이트의 MP4를 만듭니다.
- **길이, 오디오 싱크, 색상 보존**: 원본 영상의 길이, 오디오 시작 시각, 색상 정보를 출력에 그대로 유지합니다.
- **선택할 수 있는 출력 검증**: 필요하면 변환 뒤에 프레임레이트, 길이, 오디오 동기, 색상, 남은 움직임 중복 비율을 검사합니다. 기본으로는 꺼져 있으며, 켜면 예상 소요 시간에도 반영됩니다.
- **Windows 데스크톱 화면**: 클릭, 끌어 놓기, `Ctrl+O`로 영상을 추가하고 대기열로 처리합니다. 고급 설정과 처리 기록은 접어 두며, 제목 표시줄의 스위치로 한국어와 영어를 바로 전환합니다.
- **포터블 실행**: 압축을 풀어 바로 실행합니다. 설정, 성능 기록, 작업 파일은 모두 실행 파일이 있는 폴더에 저장합니다.
- **트레이 아이콘**: 창을 최소화하면 트레이에서 계속 실행됩니다. 트레이 메뉴에서 창 열기, GitHub 저장소 열기, 업데이트, 종료를 선택합니다.
- **검증된 업데이트**: GitHub의 안정 릴리스를 확인하고, SHA-256과 모든 파일의 해시가 일치할 때에만 설치합니다. 설정과 성능 기록은 그대로 이어지며, 교체에 실패하면 이전 버전으로 되돌립니다.
- **고정 HUD 보호**: 미니맵이나 자막처럼 움직이지 않는 사각형 영역을 지정하면 그 영역의 화소를 원본 그대로 유지합니다.
- **고프레임레이트 출력**: 보관용으로 119.88fps와 120fps 출력을 선택할 수 있습니다.
- **명령줄 도구**: `FrameDoubler.Cli.exe`로 장치 확인(`hardware`), 분석(`analyze`), 예상 시간(`estimate`), 변환(`run`), 검증(`verify`), 폴더 일괄 변환(`batch`)을 실행합니다.

[1.0.0]: https://github.com/deuxdoom/FrameDoubler/releases/tag/v1.0.0
