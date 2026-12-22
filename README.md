<p align="center" id="top">
  <a href="README.md"><img src="https://img.shields.io/badge/%ED%95%9C%EA%B5%AD%EC%96%B4-b94622?style=for-the-badge" alt="한국어"></a>
  <a href="README.en.md"><img src="https://img.shields.io/badge/ENGLISH-2f353a?style=for-the-badge" alt="ENGLISH"></a>
</p>

<h1 align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/brand/readme-motion-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/brand/readme-motion-light.png">
  <img src="assets/brand/readme-motion-light.png" width="484" alt="FrameDoubler">
</picture>
</h1>

<div align="center">

**30fps 콘솔 게임을 PC에서 60·120fps로**<br>
캡처 카드 · RTX 프레임 생성 · 녹화

<a href="#requirements"><img src="docs/img/rtx-only.svg" width="306" alt="NVIDIA GeForce RTX 전용 · 시스템 요구 사항 보기"></a><br>
**NVIDIA GeForce RTX 전용입니다.** AMD·Intel GPU는 지원하지 않습니다.

<a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/v/release/deuxdoom/FrameDoubler?sort=semver&style=for-the-badge&label=Windows%20%EB%8B%A4%EC%9A%B4%EB%A1%9C%EB%93%9C&labelColor=2f353a&color=FF6B3D" alt="Windows용 최신 버전 다운로드"></a>
<a href="https://deuxdoom.github.io/FrameDoubler/"><img src="https://img.shields.io/badge/%EA%B3%B5%EC%8B%9D%20%ED%99%88%ED%8E%98%EC%9D%B4%EC%A7%80-2f353a?style=for-the-badge&logo=github&logoColor=white" alt="공식 홈페이지"></a>
<a href="https://discord.gg/G6PteTNTqg"><img src="https://img.shields.io/badge/Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="FrameDoubler 디스코드 참여"></a>
<a href="https://litt.ly/deuxdoom"><img src="https://img.shields.io/badge/%EA%B0%9C%EB%B0%9C%EC%9E%90%EC%97%90%EA%B2%8C%20%EC%BB%A4%ED%94%BC%20%ED%95%9C%20%EC%9E%94-b94622?style=for-the-badge&logo=buymeacoffee&logoColor=white" alt="개발자에게 커피 한 잔 후원하기"></a>

<a href="assets/screenshots/pro-mode.webp?raw=true"><img src="assets/screenshots/pro-mode.webp" width="880" alt="FrameDoubler 프로 모드에서 왼쪽에 게임을 띄우고 오른쪽에서 NVIDIA VFG 배율과 중복 제거를 조정하는 화면"></a><br>
<sub>프로 모드 · GTA 6 예시 이미지 · 하단 수치는 촬영 당시 캡처 상태</sub>

<p align="center">
  <a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/v/release/deuxdoom/FrameDoubler?sort=semver&style=flat&logo=github&logoColor=white&label=RELEASE&labelColor=2f353a&color=FF6B3D" alt="RELEASE"></a>
  <a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/downloads/deuxdoom/FrameDoubler/latest/total?style=flat&logo=github&logoColor=white&label=DOWNLOADS@LATEST&labelColor=2f353a" alt="Downloads Latest"></a>
  <a href="https://github.com/deuxdoom/FrameDoubler/releases"><img src="https://img.shields.io/github/downloads/deuxdoom/FrameDoubler/total?style=flat&logo=github&logoColor=white&label=DOWNLOADS&labelColor=2f353a" alt="Downloads Total"></a>
  <img src="https://img.shields.io/badge/PLATFORM-WINDOWS%2010%20%7C%2011%20X64-0078d4?style=flat&logo=windows&logoColor=white&labelColor=2f353a" alt="Platform">
  <a href="#license"><img src="https://img.shields.io/badge/LICENSE-GPL--3.0-2563eb?style=flat&labelColor=2f353a" alt="LICENSE"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599c?style=flat&logo=cplusplus&logoColor=white&labelColor=2f353a" alt="C++20">
  <a href="https://www.qt.io/"><img src="https://img.shields.io/badge/QT%206-QML-41cd52?style=flat&logo=qt&logoColor=white&labelColor=2f353a" alt="Qt 6 QML"></a>
  <img src="https://img.shields.io/badge/GPU-NVIDIA%20RTX-76b900?style=flat&logo=nvidia&logoColor=white&labelColor=2f353a" alt="NVIDIA RTX">
  <a href="https://ffmpeg.org/"><img src="https://img.shields.io/badge/MADE%20WITH-FFmpeg-007808?style=flat&logo=ffmpeg&logoColor=white&labelColor=2f353a" alt="Made with FFmpeg"></a>
  <a href="https://github.com/Likely7/Veyra-NRVideo"><img src="https://img.shields.io/badge/BASED%20ON-Veyra-f97316?style=flat&labelColor=2f353a" alt="Based on Veyra"></a>
</p>

<a href="#usage"><img src="https://img.shields.io/badge/%EB%B9%A0%EB%A5%B8%20%EC%8B%9C%EC%9E%91-b94622?style=flat" alt="빠른 시작"></a>
<a href="#how-it-works"><img src="https://img.shields.io/badge/%ED%94%84%EB%A0%88%EC%9E%84%20%EC%83%9D%EC%84%B1-2f353a?style=flat" alt="프레임 생성"></a>
<a href="#features"><img src="https://img.shields.io/badge/%ED%99%94%EB%A9%B4%EB%B3%84%20%EA%B8%B0%EB%8A%A5-2f353a?style=flat" alt="화면별 기능"></a>
<a href="#gta6"><img src="https://img.shields.io/badge/GTA%206%20%EC%9E%90%EB%A7%89-2f353a?style=flat" alt="GTA 6 자막"></a>
<a href="#benchmark"><img src="https://img.shields.io/badge/%EC%84%B1%EB%8A%A5%20%EB%B9%84%EA%B5%90-2f353a?style=flat" alt="성능 비교"></a>
<a href="#shortcuts"><img src="https://img.shields.io/badge/%EB%8B%A8%EC%B6%95%ED%82%A4-2f353a?style=flat" alt="단축키"></a>
<a href="#faq"><img src="https://img.shields.io/badge/FAQ-2f353a?style=flat" alt="FAQ"></a>

</div>

<a id="introduction"></a>

| 원하는 작업 | 바로 시작하기 |
| --- | --- |
| 콘솔 연결 | [자동 연결](#usage) → [생성 배율 선택](#how-it-works) |
| 게임만 보기 | `Tab`으로 [간단 모드](#features) 전환 |
| OBS에 화면 보내기 | [가상 카메라 켜기](#virtual-camera) → 비디오 캡처 장치 추가 |
| 장면 저장 | [`F8` 녹화 · `F9` 리플레이](#recording) |
| GTA 6 자막 | [자막 자료 설치](#gta6) → **CC** |
| 녹화본 변환 | [파일 변환](#conversion) → 60fps |

<a id="usage"></a>

## 🚀 처음 연결하기

**준비물**　Windows 10·11 64비트 PC · GeForce RTX · HDMI 캡처 카드　[지원 장치 확인](#requirements)

1. [최신 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/latest)에서 받은 `FrameDoubler_v3211.zip`을 새 폴더에 풀고 `FrameDoubler.exe`를 실행하세요. 첫 실행 때 안내에 따라 NVIDIA 런타임을 설치합니다.
2. 콘솔의 HDMI 출력을 캡처 카드에 연결하고, 카드가 연결된 PC에서 **홈 → 자동 연결**을 누르세요. 영상이나 소리가 나오지 않으면 **캡처 카드 설정**에서 장치와 오디오 입력을 직접 고르세요.
3. **프로 모드 → ⭐ 즐겨찾기**에서 프레임 생성을 켜세요. 30fps 게임은 **NVIDIA VFG · 2X**로 시작하고 **중복 프레임 제거 → 자동 제거**를 켜세요. 새 프로필에서는 두 기능 모두 꺼져 있습니다.
4. `V`를 누르고 있으면 원본이 보입니다. 카메라를 천천히 돌리며 차이를 확인하고, `F12`로 전체 화면을 여세요.

<table>
<tr>
<td width="50%"><a href="assets/screenshots/home.webp?raw=true"><img src="assets/screenshots/home.webp" alt="홈에서 캡처 카드 설정과 자동 연결을 고르는 위치"></a></td>
<td width="50%"><a href="docs/img/ko-pro-fav.webp?raw=true"><img src="docs/img/ko-pro-fav.webp" alt="프로 모드 즐겨찾기의 프레임 생성 스위치와 배율, 중복 제거"></a></td>
</tr>
<tr>
<td align="center"><b>홈</b> · 입력 장치 연결</td>
<td align="center"><b>프로 모드</b> · 배율과 중복 제거</td>
</tr>
</table>

3.1.0~3.2.10에서는 앱의 업데이트 알림으로 설치하면 기존 설정과 NVIDIA 런타임이 유지됩니다. 2.x 사용자는 새 폴더에 설치하세요.

<a id="how-it-works"></a>

## 🎞️ 프레임 생성과 배율

30fps 게임을 콘솔이 60Hz로 보내면 같은 화면이 두 번씩 들어올 수 있습니다. **중복 프레임 제거**는 반복된 화면을 건너뛰고, **프레임 생성**은 서로 다른 두 화면 사이의 움직임을 계산해 새 화면을 만듭니다.

[![같은 속도로 달리는 주황색 자동차 세 대. 위에서부터 30fps, 60fps, 120fps 순으로 프레임 간격이 좁아집니다.](assets/brand/frame-rates.png)](https://deuxdoom.github.io/FrameDoubler/#fps)

세 차는 같은 속도로 달립니다. 프레임마다 차 뒤에 점을 하나씩 찍으면 **120fps에서 점 사이의 거리는 30fps의 ¼**입니다. 그만큼 움직임이 더 부드럽게 보입니다.

60Hz 화면에서도 차이를 볼 수 있도록 **0.5배속**으로 재생합니다. [홈페이지에서 배속을 바꾸거나 일시정지하기](https://deuxdoom.github.io/FrameDoubler/#fps)

| 게임 | 목표 출력 | 배율 | 중복 제거 |
| --- | --- | --- | --- |
| 30fps | 60fps | **2X** | 자동 제거 |
| 30fps | 120fps | **4X** | 자동 제거 |
| 60fps | 120fps | **2X** | 끔 |

배율을 직접 고르기 어렵다면 **자동 배율 선택**을 켜세요. **화면 → 출력 상한**을 기준으로 배율을 정하며, 상한이 없으면 모니터 주사율을 사용합니다. 실제 출력은 GPU 성능과 입력 해상도에 따라 달라집니다.

<details>
<summary><b>중복 프레임 제거와 프레임 생성 원리 보기</b></summary>

![같은 위치에 두 번씩 보이던 공이 프레임 생성 후에는 매번 다른 위치에 보입니다.](assets/brand/frame-sequence.svg)

점선은 캡처 카드에서 반복해서 들어온 화면, 주황색은 두 장면 사이에 새로 만든 프레임입니다.

</details>

<details>
<summary><b>같은 주행 장면으로 30fps와 60fps 비교하기</b> · 14초 영상</summary>

[![왼쪽은 30fps, 오른쪽은 프레임 생성을 적용한 60fps로 재생되는 자동차 주행 장면](assets/screenshots/compare-30-60fps.webp)](assets/screenshots/compare-30-60fps.mp4)

[1080p 영상 열기](assets/screenshots/compare-30-60fps.mp4) · [홈페이지에서 경계를 좌우로 움직여 비교하기](https://deuxdoom.github.io/FrameDoubler/)

오른쪽은 프레임 생성을 적용한 60fps 녹화본입니다. 왼쪽은 같은 녹화본에서 두 프레임마다 한 장씩 골라 30fps를 재현했습니다.

</details>

<a id="features"></a>

## 🎮 화면별 기능

게임 중에는 **간단 모드**, 화질이나 지연을 조정할 때는 **프로 모드**를 쓰세요. [홈페이지의 화면 안내](https://deuxdoom.github.io/FrameDoubler/#screens)에서 기능별 위치를 확대해 볼 수 있습니다.

<details>
<summary><b>간단 모드</b>　게임만 크게 보고 필요할 때 조작하기</summary>

![게임 화면 아래에 제어 막대를 띄운 간단 모드](assets/screenshots/simple-mode.webp)

창 테두리를 숨기고 영상 비율에 맞춥니다. 마우스를 화면 아래쪽 가운데로 가져가면 제어 막대가 나타납니다. 핀 버튼을 누르면 계속 표시됩니다.

전체 화면에서 입력 형식과 오디오 레벨까지 보려면 **모니터 독**, 자주 쓰는 버튼만 남기려면 **미니멀 독**을 고르세요. 둘 다 스크린샷·녹화·리플레이를 지원합니다. 독 옵션에서 배경 투명도, 프레임 생성 배율과 초해상도를 바꿀 수 있습니다.

</details>

<details>
<summary><b>프로 모드</b>　즐겨찾기와 게임별 프리셋 만들기</summary>

- **즐겨찾기**에 프레임 생성 방식·배율, 중복 제거, VFG 품질·처리 방식, NVIDIA 저지연, NR, 초해상도가 모여 있습니다. 항목 옆의 별을 눌러 자신에게 맞게 구성하세요.
- 즐겨찾기 상단의 **처리 순서**에 켜진 효과가 한 줄로 표시됩니다. 누르면 꺼진 단계까지 펼쳐지고 다시 누르면 닫힙니다. 단계를 선택하면 해당 설정으로 이동합니다.
- **프리셋**이나 **게임 프리셋**에 이름을 입력하고 `Enter`를 누르면 저장됩니다. `F1`·`F2`로 저장한 설정을 바꿀 수 있습니다.
- **프레임 생성**에서 NVIDIA VFG와 DLSS 프레임 생성을 선택합니다. 1X는 끄기이며 2X·3X·4X는 지원되는 배율만 선택할 수 있습니다. VFG의 기본 처리 방식은 CUDA입니다. 보통·높음 품질에서는 DirectML + HLSL도 고를 수 있습니다. DirectML 높음에서는 **VFG 흐름 해상도**를 기본 540p에서 448p나 384p로 낮춰 GPU 부하를 줄일 수 있습니다.
- **DLSS 프레임 생성**의 윤곽 보호는 기본으로 꺼져 있습니다. RTX 40에서는 2X 성능 모드(베타)도 사용할 수 있습니다.

[프로 모드 전체 화면 보기](assets/screenshots/pro-mode.webp?raw=true)

</details>

<details>
<summary><b>화질과 HUD</b>　흐릿한 장면을 선명하게 하고 조준점 보호하기</summary>

- **NR 화질 개선**으로 영상 노이즈를 줄입니다. 레이어별로 **인물 피부 보정**을 켜면 자동 마스크가 피부 영역을 찾습니다. **피부 질감 강도**를 기본값 1.00보다 낮추면 더 부드러워지고, 높이면 피부결이 살아납니다.
- **초해상도**에서 AI 디블러·DLSS SR·RTX Video SR·NIS를 고릅니다. RTX Video HDR, 색 보정과 안티에일리어싱도 지원합니다.
- **AI 디블러**는 영상 크기를 유지하며 흐린 윤곽을 복원합니다. GPU 사용량이 높고 윤곽이 지나치게 강조될 수 있으므로 낮은 단계에서 시작하세요.
- 화면을 돌릴 때 작은 점이 흔들리면 **조준점 및 HUD 보호 → 자동 · 화면 중앙**을 선택하세요. 점수판 등은 사각형과 타원으로 최대 네 곳을 지정해 게임별 프리셋에 저장할 수 있습니다. 화질 효과를 제외할 영역은 **화질** 탭에서 따로 지정합니다.
- HDR 영상이나 RTX Video HDR을 전체 화면으로 볼 때 Windows HDR을 자동으로 켜려면 **설정 → 재생**에서 지정하세요.

</details>

<details>
<summary><b>성능 진단</b>　화면이 끊기거나 조작이 늦게 느껴질 때</summary>

프리뷰 하단의 그래프는 최근 12초간 PC에서 영상을 처리한 시간을 보여 줍니다. 마우스를 올리면 최근값과 최고값이 표시됩니다. 캡처 상태 배지에서는 입력 형식을 확인할 수 있습니다.

프리뷰 아래 그래프에서 최근 12초의 지연을 확인하세요. 하단 **PC 내부 지연 구성** 원형 그래프는 같은 지연 시간을 GPU 처리, 프레임 간격 조정, 대기열과 전달 등으로 나눠 보여 줍니다. 오른쪽 카드에서는 화면 제출 프레임률과 1% low를 확인할 수 있습니다. **캡처 진단** 왼쪽의 번개 아이콘을 누르면 **빠른 설정**이 열립니다. 전체 화면에서도 `F10`과 `F11`로 프레임률과 지연을 볼 수 있습니다.

</details>

<details>
<summary><b>오디오</b>　캡처 카드 소리, 마이크와 PS5 돌비 5.1 설정하기</summary>

**홈 → 캡처 카드 설정**에서 해상도·프레임률·픽셀 형식, 드라이버 속성과 오디오 입력을 고릅니다. 자동 연결은 16:9 형식을 우선합니다. 콘솔마다 장치·영상 형식·입력 색상·오디오 입력을 **캡처 프리셋**에 이름으로 저장해 두면 다음에 바로 불러올 수 있습니다.

**프로 모드 → 오디오**에는 캡처 입력과 PC 출력 레벨이 따로 나옵니다. **이 PC에서 듣기**를 꺼도 입력 레벨을 확인할 수 있습니다. 마이크의 음량·음소거를 조절하고 **마이크 세부 설정**에서 장치·필터·별도 트랙을 지정하세요.

- **5.1·7.1 PCM**　자동 설정은 DirectShow 장치가 제공하는 가장 많은 PCM 채널을 선택합니다. Windows 출력 장치도 같은 스피커 배치를 지원하면 스테레오 다운믹스를 끄고 다채널로 들을 수 있습니다.
- **PS5 Dolby Audio**　호환 캡처 카드의 다중 채널 모드를 켜세요. AVerMedia GC553G2는 Assist Central Pro의 **다중 채널**을 켜고, 다른 제품은 제조사 프로그램을 확인하세요. PS5에서 **오디오 형식(우선) → Dolby Audio**를 고른 뒤 프로 모드에서 돌비 5.1 수신을 확인합니다.
- **Magewell Pro Capture·Eco Capture**　캡처 카드 설정의 오디오에서 **영상 장치의 오디오**를 고르면 Magewell SDK로 5.1·7.1 PCM과 Dolby Audio를 받습니다.

</details>

<a id="virtual-camera"></a>

### OBS에 게임 화면 보내기

FrameDoubler에 캡처 카드를 연결한 뒤 OBS에서 가상 카메라를 선택하면 프레임 생성과 화질 효과가 적용된 화면을 받을 수 있습니다.

1. **프로 모드 → 가상 카메라**를 켜세요. 처음 켤 때 현재 Windows 계정에 장치가 등록됩니다.
2. 같은 계정에서 **64비트 OBS**를 일반 권한으로 실행하세요. **소스 목록 → + → 비디오 캡처 장치**를 추가하고 장치에서 **FrameDoubler Virtual Camera**를 선택합니다.
3. 게임 소리는 OBS에 별도 오디오 소스로 추가하세요. 가상 카메라는 영상만 보내며 HDR 화면은 SDR로 변환합니다.

**설정 → 녹화 → 가상 카메라**에서 출력 프레임률을 수신 앱에 맞추거나 상한을 30·60·120fps로 정할 수 있습니다. 자막 포함 여부는 녹화·스크린샷 설정을 따릅니다.

<a id="recording"></a>

### 녹화와 즉시 리플레이

`F7`로 지금 보이는 장면을 찍고, `F8`로 녹화를 시작하거나 끝냅니다. 방금 지나간 장면을 남기려면 **설정 → 녹화 → 즉시 리플레이**를 미리 켜고 `F9`를 누르세요. 프로 모드 상단에 있던 켜기와 저장 버튼은 녹화 설정으로 옮겼습니다. 녹화 중 **녹화 일시정지** 버튼이나 **설정 → 단축키**에서 지정한 키로 잠시 멈췄다가 같은 파일에 이어서 저장할 수 있습니다. 멈춘 동안에도 즉시 리플레이는 계속 동작합니다.

<details>
<summary><b>저장 형식과 소리 설정하기</b></summary>

![가상 카메라, 저장 폴더와 화질을 고르는 설정의 녹화 탭](assets/screenshots/recording.webp)

- **스크린샷**은 PNG·JPG·WebP로 저장합니다. HDR 화면은 SDR로 톤 매핑합니다.
- **설정 → 녹화**에서 저장 폴더와 코덱(H.264·HEVC), 프레임률, 비트레이트(50·60Mbps 등), 2패스 인코딩을 고릅니다. 기본은 고정 프레임률(CFR)입니다. 남은 시간은 목표 비트레이트와 녹화 경과 시간을 기준으로 표시하며, 저장 공간이 크게 변하면 다시 계산합니다. 클립 마커, 녹화 보관함과 전후 비교도 지원합니다.
- **5.1 녹화**　캡처 소리 녹화를 켜면 녹화와 즉시 리플레이를 시작할 때 입력 채널을 자동으로 확인합니다. 5.1 PCM과 Dolby Audio 5.1은 MP4에 **AAC 5.1**(48kHz, 목표 512kbps)로 저장합니다. 7.1 입력은 5.1로 합쳐 AAC 5.1로 저장하고, 스테레오 입력은 AAC 2채널(목표 192kbps)로 저장합니다. PC의 스피커 수나 ‘이 PC에서 듣기’ 설정은 녹화 채널 수에 영향을 주지 않습니다.
- **설정 → 오디오 → 마이크**에서 목소리를 별도 스테레오 트랙에 녹음할 수 있습니다. 게임 소리와 섞으면 앞쪽 좌우 채널에만 목소리가 들어갑니다.
- 화면에서만 자막을 보려면 **설정 → 자막 강화 → 녹화와 스크린샷에 자막 포함**을 끄세요.

</details>

<a id="conversion"></a>

### 파일 변환

이미 녹화해 둔 30fps 영상을 60fps로 바꾸려면 **파일 변환**에서 영상을 대기열에 넣고 NVIDIA VFG 또는 DLSS 프레임 생성을 선택하세요. 캡처 카드 없이도 쓸 수 있습니다.

<details>
<summary><b>미리보기, 출력 설정과 캡처 중 변환</b></summary>

![영상 대기열과 별도 미리보기, 파일 정보, 출력 설정을 보여 주는 파일 변환 화면](assets/screenshots/file-conversion.webp)

- **미리보기**　`↑`·`↓`로 파일을 고르면 캡처를 유지하면서 별도 화면에서 영상을 볼 수 있습니다. 좁은 창에서는 `Enter`로 엽니다. 코덱, 해상도, 비트 깊이, 색 정보와 트랙을 확인하고 파일별로 좌우 반전이나 90도 회전을 적용할 수 있습니다.
- **출력 설정**　비트레이트를 유지하거나 새 프레임률에 비례해 높일 수 있습니다. 직접 값을 지정하거나 원본 오디오·자막 트랙을 그대로 옮길 수도 있습니다.
- **대기열 정리**　작업이 끝나면 목록 아래에 완료한 항목만 지우는 버튼이 나타납니다. 누르면 저장된 영상은 그대로 두고 성공한 작업만 목록에서 지웁니다. 대기 중에 원본 파일이 바뀌거나 사라지면 해당 작업에만 **원본 확인**이 표시됩니다.
- **캡처 중 변환**　함께 실행, 변환 우선, 플레이 우선 중에서 선택하세요. 플레이 우선은 캡처하는 동안 변환을 멈추고 캡처가 끝나면 이어서 처리합니다.

</details>

<a id="gta6"></a>

## 💬 GTA 6 자막

캡처 카드로 들어오는 게임 소리를 GTA 6 전용 자료와 대조해 대사와 가사를 띄웁니다. 예를 들어 팟캐스트는 한국어로 읽고, 노래는 원어 가사를 보며 따라 부를 수 있습니다. 별도의 범용 음성 모델은 필요 없습니다.

1. **설정 → 자막 강화 → GTA 6**에서 **GitHub**를 선택하고 **GTA 6 자막 자료 → 다운로드 및 설치**를 누르세요.
2. 캡처 중 프로 모드에서 **CC**를 누르거나 `Shift+F7`을 누르세요. CC가 녹색이면 켜진 상태, 사선이 있으면 꺼진 상태입니다.
3. **경찰 무전 · 온디맨드(팟캐스트) · 노래 가사 · 주변 인물 대사**에서 각 채널을 켜고 **한국어** 또는 **원어**를 고르세요. 원어 자료가 없다는 안내가 나오면 **업데이트로 이동**을 누르고 아래 **기본 자막 업데이트**에서 새 자료를 적용하세요. 일부 곡은 원어 가사가 없습니다.
4. **채널별 → 자막 위치**에서 채널을 고르고 미리보기의 **여덟 구역** 중 한 곳을 누르세요. 왼쪽 하단은 미니맵 위, 오른쪽 하단은 조작 안내 위입니다. 가운데 시야는 비워 뒀습니다. 경찰 무전은 왼쪽·오른쪽 상단에만 놓을 수 있고, 그 바로 아래 구역은 상황 카드가 펼쳐질 공간으로 비워 둡니다. **한곳에 모아 보기**를 사용해도 채널별 언어와 크기는 유지됩니다.

<table>
<tr>
<th width="50%">경찰 무전</th>
<th width="50%">노래 가사</th>
</tr>
<tr>
<td><a href="docs/img/gta6/police.webp?raw=true"><img src="docs/img/gta6/police.webp" alt="용의자를 놓친 뒤에도 차량과 주유소 이름이 남아 있는 상황 카드와 현장 경찰의 무전"></a></td>
<td><a href="docs/img/gta6/lyrics.webp?raw=true"><img src="docs/img/gta6/lyrics.webp" alt="Kenya Grace의 Mr. Cool에서 지금 부르는 가사를 밝게 강조한 화면"></a></td>
</tr>
<tr>
<td>상황 카드에는 차량과 마지막 위치가 남습니다. 장소·차량·복장 이름은 한국어로, 용의자 키는 cm로 표시합니다. 상세 보기는 글자 크기를 유지한 채 카드를 내용만큼 펼치고, 무전 대사 상자는 문장 길이에 맞춰 늘어납니다. <b>경찰 무전 표시</b>를 <b>간편</b>으로 바꾸면 화자와 최신 무전만 한 줄로 봅니다.</td>
<td>곡명은 녹색, 가수는 하늘색입니다. 앞뒤 가사 사이에서 지금 부르는 줄이 밝게 보입니다.</td>
</tr>
</table>

**주변 인물 대사**는 기본으로 왼쪽 하단 미니맵 위에 노란색 ‘주변 인물’ 표시와 함께 뜹니다. 직접 지정한 위치는 유지됩니다. 대화가 자꾸 끊기면 `Shift+F8`로 **주변 인물 대사 보완**을 켜세요. 앞서 들은 대화를 참고해 다음 대사를 찾습니다.

[![호텔 로비에서 오가는 주변 인물의 대화](docs/img/gta6/npc.webp)](docs/img/gta6/npc.webp?raw=true)

<strong>온디맨드(팟캐스트)</strong>는 라디오 진행 멘트와 팟캐스트 대사를 기본으로 화면 하단 중앙에 표시합니다. 화자 정보가 있으면 이름도 보여 줍니다. 하단 양옆에 다른 자막이 없고 보호 영역과 겹치지 않으면 화면 너비의 60%까지 넓혀 긴 멘트를 더 적은 줄로 보여 줍니다. **노래 가사**를 따로 켜면 방송 대사를 끈 상태에서도 곡 정보와 가사를 볼 수 있습니다.

[![팟캐스트 진행자가 에디 로우를 소개하는 대목](docs/img/gta6/podcast.webp)](docs/img/gta6/podcast.webp?raw=true)

<details>
<summary><b>자막이 겹치거나 TV에서 글자가 작을 때</b></summary>

![자막 글꼴과 크기를 미리 보고 TV 모드를 고르는 자막 강화 화면](assets/screenshots/game-subtitles.webp)

**설정 → 자막 강화**에서 SUITE(기본)·나눔스퀘어 네오·프리텐다드·맑은 고딕을 미리 보고 선택할 수 있습니다. 업데이트 전에 직접 고른 글꼴은 유지됩니다.

**하단 중앙 자막 위치**는 **−8%~15%** 범위이며 기본값은 <strong>10%</strong>입니다. 세로 막대를 올리면 자막이 위로 움직입니다. 숫자 칸에 직접 입력하거나 ↑·↓ 키로 1%씩 조절하세요. 미리보기의 게임 자체 자막은 고정돼 있어 겹치는지 확인할 수 있습니다.

**자막 크기**는 아주 작게·작게·보통·크게·TV 모드 중에서 고릅니다. 기본값은 **보통**이며, 보통을 기준으로 60%·80%·100%·120%·140% 크기로 표시합니다. 채널별 크기를 **공통**으로 두면 공통 설정을 따릅니다. TV에서 멀리 앉아 있다면 팟캐스트만 TV 모드로 키워 보세요. 같은 단계에서는 노래 가사가 경찰 무전보다 크고 팟캐스트와 주변 인물 대사보다 작습니다.

경찰 무전의 상세 보기는 모든 크기에서 글자 크기를 유지한 채 상황 카드를 내용만큼 펼치고, 비워 둔 아래 구역까지 사용합니다. 공간이 모자라면 최신 무전부터 들어갈 만큼 표시합니다.

밝은 장면에서는 더 두꺼워진 **외곽선**을 사용해 보세요. **그림자**는 불투명도 80%로 글자 오른쪽 아래에 드리웁니다.

</details>

### 번역 업데이트

이전에 다른 한국어 번역을 사용했다면 3.2.8부터 앱을 열 때 설치된 FrameDoubler 기본 자막으로 자동 전환됩니다. 재설치할 필요가 없으며 채널별 언어와 표시 설정은 유지됩니다.

최신 교정본을 받으려면 **설정 → 자막 강화 → GTA 6**에서 **GitHub**를 선택하세요. Google Drive로 설치한 경우에도 같습니다. **번역 버전** 옆의 **업데이트 확인**을 누르고 새 버전이 있으면 **번역 업데이트**를 선택하세요. 원어가 없는 설치본에서는 **기본 자막 업데이트**를 눌러 확인합니다. 음성 인식 자료와 공통 런타임은 그대로 두고 네 채널의 한국어와 원어 자막만 갱신합니다.

3.2.8부터는 GTA 6 자막이 설치되어 있으면 앱을 시작할 때 하루 한 번 새 번역을 확인합니다. 새 번역이 있으면 알림으로 버전을 안내하고 설정에도 표시하므로, 위의 **번역 업데이트**를 눌러 설치하세요.

<a id="requirements"></a>

## 💻 시스템 요구 사항

| 항목 | 지원 범위 |
| --- | --- |
| 운영체제 | Windows 10·11 64비트 |
| 그래픽 카드 | NVIDIA GeForce RTX 전용. VFG는 RTX 40·50에서 지원하며 RTX 30은 실험 단계입니다. DLSS 프레임 생성은 GPU와 드라이버가 지원할 때 사용할 수 있습니다. |
| 캡처 장치 | AVerMedia(에버미디어)·Elgato(엘가토) 등 Windows에서 인식하는 HDMI 캡처 카드(UVC·DirectShow) |
| 다운로드 용량 | 첫 실행 시 앱 ZIP과 별도로 NVIDIA 런타임을 받습니다. Veyra GitHub는 약 800MB, FrameDoubler 백업은 약 600MB입니다. |

AMD·Intel GPU는 지원하지 않습니다. 사용할 수 있는 효과와 배율은 GPU, 드라이버, 입력 해상도에 맞춰 앱에 표시됩니다.

<a id="benchmark"></a>

## 📊 4K60 캡처 성능 비교

**세 앱 모두 NVIDIA VFG DirectML + HLSL**로 측정했습니다. GPU 우선순위, NVIDIA 전원 관리, 화면 출력, 캡처 오디오 조건도 세 앱에 똑같이 맞췄습니다. FrameDoubler 3.2.11의 평균 PC 내부 지연은 NR을 끄면 **22.4ms**, 켜면 **25.7ms**였습니다. 같은 순서로 평균 제출 프레임률은 59.9fps와 59.9fps였습니다. 표에서 괄호 안은 각 조건의 최솟값과 최댓값입니다.

| 지표 | FrameDoubler 3.2.11 | Veyra 2.2.6 | PushFPS 4.8.0 |
| --- | ---: | ---: | ---: |
| 평균 지연 · NR 끔 (ms) | 22.4 (22.3–22.4) | 23.0 (22.9–23.2) | 24.6 (23.8–25.1) |
| 평균 지연 · NR 켬 (ms) | 25.7 (25.7–25.7) | 26.9 (26.3–27.9) | 27.4 (27.1–27.9) |
| 평균 제출 프레임률 · NR 끔 (fps) | 59.9 | 59.8 | 59.9 |
| 평균 제출 프레임률 · NR 켬 (fps) | 59.9 | 59.8 | 59.9 |

<details>
<summary><b>측정 환경과 결과를 읽는 법</b></summary>

세 앱 모두 같은 PC와 4K 144Hz 모니터에서 GTA VI 캐릭터 선택 메뉴의 루시아 화면을 처리했습니다. 4K60 NV12 입력에 NVIDIA VFG DirectML + HLSL 높음 2배(흐름 해상도 540p)와 자동 중복 제거를 적용했습니다. 앱마다 NR 끔·켬을 각각 3회씩, 회차당 50초 동안 측정했습니다.

처음 10초를 제외하고 앱이 캡처 프레임을 받은 시점부터 화면 제출이 끝난 시점(Present 반환)까지 쟀습니다. 캡처 카드와 모니터 자체 지연은 포함하지 않습니다.

**결과에 영향을 주는 조건을 모두 맞췄습니다.** 세 앱 모두 GPU 우선순위를 높음으로 지정하고 같은 NVIDIA 전원 관리 프로필(최대 성능 선호)을 적용했습니다. 화면은 4K 전체 화면으로 출력하고 캡처 오디오, 시작음, 업데이트 확인은 껐습니다. 각 앱의 기본값에서 프레임 생성과 NR 항목만 같은 값으로 바꿨습니다. 모든 회차의 GPU 클럭 중앙값은 2,595~2,835MHz였습니다.

**이전 결과를 대체합니다.** 같은 날 먼저 공개한 CUDA 비교는 GPU 우선순위(FrameDoubler·PushFPS 높음, Veyra 실시간), NVIDIA 전원 관리(Veyra만 최대 성능 선호), 출력 크기, 캡처 오디오(FrameDoubler만 사용)가 앱마다 달라 공정한 비교가 아니었습니다. 조건당 3회만 측정했으므로 작은 차이는 측정 오차 안에 있을 수 있습니다.

</details>

[한국어 보고서](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-ko.pdf)와 [영어 보고서](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-en.pdf)에 18회 측정의 신뢰구간, 프레임 분포, GPU 상태를 정리했습니다. [원자료와 계산 스크립트(ZIP, 5.3MB)](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-data.zip)로 결과를 재현할 수 있습니다.

<a id="shortcuts"></a>

## ⌨️ 단축키

| 키 | 동작 |
| --- | --- |
| `F1` · `F2` | 이전·다음 프리셋 |
| `F3` | 배율 순환(1X → 2X → 3X → 4X) |
| `F4` · `F5` · `F6` | 프레임 생성 · 중복 제거 · NR 화질 개선 전환 |
| `F7` · `F8` · `F9` | 스크린샷 · 녹화 시작과 정지 · 즉시 리플레이 저장 |
| `F10` · `F11` | 전체 화면 프레임률 · 지연 시간 표시 |
| `F` · `F12` · `Alt+Enter` | 전체 화면 전환 |
| `Tab` | 간단 모드와 프로 모드 전환 |
| `V` | 누르는 동안 원본 보기 |
| `Shift+F7` | GTA 6 자막 켜기·끄기 |
| `Shift+F8` | 주변 인물 대사 보완 켜기·끄기 |

**설정 → 단축키**에서 **즉시 리플레이 켜기 / 끄기**와 **마이크 음소거**에 각각 원하는 키를 지정하세요. 리플레이 전환 키는 처음에는 비어 있으며 `F9` 저장과 따로 동작합니다.

**마이크 음소거**는 녹음할 목소리만 끄고 켭니다. 녹화와 리플레이는 계속됩니다.

기존 단축키를 바꾸려면 해당 키를 클릭하고 새 키를 누르세요. 옆의 <strong>×</strong>를 누르면 그 단축키만 해제됩니다. 전체 화면 보조 키 `F12`와 `Alt+Enter`는 고정입니다. 기능을 찾기 어려우면 **도움말**에서 `Ctrl+F`로 검색한 뒤 해당 설정으로 이동하세요.

<details>
<summary><b>창과 트레이, 테마 설정하기</b></summary>

**설정 → 시작 및 창 → 최소화할 때 트레이로 보내기**를 켜세요. Windows 로그인 세션당 창 하나만 열립니다. 트레이 아이콘을 더블클릭하거나 앱을 다시 실행하면 기존 창이 나타납니다. 오른쪽 클릭으로 프레임 생성·중복 제거·NR을 전환하거나 홈페이지를 열고 앱을 종료할 수 있습니다.

**설정 → 모양**에서 기본 테마 9가지와 강조색을 고를 수 있습니다. 기간 한정 테마도 제공됩니다. 일반 테마의 시작 음악은 홈에서 시작할 때만 재생합니다. 자동으로 재개를 켠 경우에는 재생하지 않습니다. 시작음을 끄려면 홈 오른쪽 아래의 음표를 누르거나 **설정 → 시작 및 창 → 시작시 소리 끄기**를 켜세요. 인터페이스는 한국어를 포함해 15개 언어를 지원합니다.

</details>

<a id="faq"></a>

## ❓ 자주 묻는 질문

<details>
<summary><b>앱을 처음 실행하면 몇 초 동안 클릭이 안 돼요.</b></summary>

3.2.11 이상으로 업데이트하세요. 시작 직후 앱과 GTA 6 자막의 업데이트를 확인하는 동안에도 창을 조작할 수 있습니다. 같은 증상이 반복되면 **설정 → 정보 → 로그**에서 `[ui-stall]` 항목을 확인하고, 발생 시각과 당시 누른 버튼을 함께 알려 주세요.

</details>

<details>
<summary><b>OBS에서 가상 카메라가 보이지 않거나 영상이 나오지 않아요.</b></summary>

FrameDoubler를 다시 시작하면 가상 카메라는 꺼집니다. 캡처 화면을 확인하고 **프로 모드 → 가상 카메라**를 다시 켜세요. 같은 Windows 계정에서 64비트 OBS를 일반 권한으로 실행한 뒤 [비디오 캡처 장치](#virtual-camera)를 다시 선택하세요. 장치 등록을 지우려면 가상 카메라를 끄고 **설정 → 녹화 → 등록 해제**를 누르세요.

</details>

<details>
<summary><b>게임 화면은 나오는데 소리가 안 들려요.</b></summary>

**프로 모드 → 오디오**에서 캡처 입력 레벨을 확인하세요. 레벨이 움직이면 **이 PC에서 듣기**를 켜고 PC 출력 장치를 확인하세요. 움직이지 않으면 **홈 → 캡처 카드 설정**에서 오디오 입력 장치를 다시 고르세요. 오디오를 열지 못해도 영상은 계속 표시됩니다.

</details>

<details>
<summary><b>5.1로 설정했는데 녹화 파일이 스테레오예요.</b></summary>

**프로 모드 → 오디오**에서 캡처 입력이 5.1로 잡혔는지 먼저 확인하세요. 녹화 시작 시 스테레오만 들어오거나 처음 0.5초 동안 신호가 없으면 스테레오로 저장합니다. 7.1 입력은 5.1로 합쳐 저장합니다. 5.1·7.1 입력을 확인한 뒤 녹화나 즉시 리플레이를 껐다 다시 켜세요.

</details>

<details>
<summary><b>60Hz 신호인데 게임이 여전히 30fps처럼 보여요.</b></summary>

캡처 카드가 같은 화면을 두 번씩 보낼 수 있습니다. [프레임 생성 설정](#how-it-works)에서 중복 프레임 제거를 자동으로 두고 배율을 2X로 맞추세요. 이미 60fps로 구동되는 게임은 중복 제거를 끄고 2X를 선택하면 120fps를 목표로 합니다. 출력이 불안정하면 적응형 배율을 켜 보세요.

</details>

<details>
<summary><b>전체 화면에서 어두운 장면이 깜빡여요.</b></summary>

모니터의 G-SYNC(가변 주사율) 깜빡임입니다. 아래쪽 제어바를 띄우거나 녹화하는 동안에는 잠시 사라지지만, 제어바를 숨기거나 녹화를 마치면 다시 나타납니다. **프로 모드 → 화면 → NVIDIA G-SYNC 설정**에서 **고정 주사율**을 누르고 FrameDoubler를 다시 시작하세요. FrameDoubler에서만 G-SYNC를 끄므로 다른 게임은 그대로이며, **원래 설정 복원**으로 되돌릴 수 있습니다. 고정 주사율에서는 모니터 주사율이 출력 FPS의 정수배일 때 화면이 고르게 움직입니다.

</details>

<details>
<summary><b>지연 그래프에 표시되는 시간은 어디까지인가요?</b></summary>

앱이 캡처 영상을 받아 화면에 제출할 때까지의 시간입니다. 컨트롤러를 누른 순간부터 모니터에 보일 때까지의 전체 지연은 이보다 깁니다. `F11`을 눌러 표시한 뒤 VFG 품질과 해상도를 바꿔 보세요. [4K60 측정 조건과 결과](#benchmark)도 참고할 수 있습니다.

</details>

<details>
<summary><b>Google Drive에서 받은 GTA 6 자료는 어디에 넣나요?</b></summary>

ZIP과 분할 파일을 모두 원래 이름 그대로 `runtime_local/gamesub`에 복사하고 앱의 확인 창에서 설치를 누르세요. **버전 정보 없음**이 표시돼도 다운로드 경로를 **GitHub**로 바꾸면 **번역 버전 → 업데이트 확인**을 사용할 수 있습니다. 업데이트 중에는 자막 인식을 잠시 멈추며, 교체에 실패하면 기존 번역을 복원합니다.

</details>

<details>
<summary><b>하단 중앙 자막을 내려도 게임 자체 자막과 겹치면 어떻게 하나요?</b></summary>

게임 자체 자막 위치는 자동으로 감지하지 않습니다. 화면 아래로 글자가 잘리지 않도록 이동 거리가 제한되므로 두 줄 이상이면 **자막 크기**를 줄여 보세요. GTA 6에서는 **채널별 → 자막 위치**에서 다른 구역으로 옮길 수도 있습니다.

</details>

<details>
<summary><b>자막이 처음 몇 줄만 나오고 끊기면 어떻게 하나요?</b></summary>

FrameDoubler 앱을 3.2.7 이상으로 업데이트하세요. RTX Video HDR로 전환할 때나 캡처 카드가 오디오를 몰아서 보내거나 짧게 나눠 보낼 때 자막이 끊기던 문제를 고쳤습니다. 인식 프로그램이 멈추면 자동으로 다시 시작합니다. 1분 안에 같은 문제가 반복되면 앱에 표시되는 오류를 확인하세요. **기본 자막 업데이트**는 자막 문구만 갱신합니다.

</details>

<details>
<summary><b>다른 게임에서도 음성 자막을 볼 수 있나요?</b></summary>

**설정 → 자막 강화 → 모든 게임**에서 음성 모델을 설치하고 음성 자막을 켜세요. 원문, 번역 또는 두 언어를 함께 표시할 수 있습니다. [GTA 6 전용 자막](#gta6)은 별도로 설치하고 켭니다.

</details>

<details>
<summary><b>NVIDIA 런타임을 따로 받을 수 있나요?</b></summary>

첫 실행 때 앱이 파일을 검증한 뒤 `runtime`에 설치합니다. **설정 → 구성 요소와 라이선스**에서 내려받기 경로와 업데이트를 확인할 수 있습니다. 3.0.1 이상에서 수동으로 설치하려면 [NVIDIA-runtime-310.9.16.zip](https://github.com/deuxdoom/FrameDoubler/releases/download/nvidia-runtime/NVIDIA-runtime-310.9.16.zip)을 `FrameDoubler.exe`가 있는 폴더에 푸세요.

</details>

<details>
<summary><b>Windows에서 ‘PC 보호’ 경고가 나옵니다.</b></summary>

실행 파일에 코드 서명이 없어 Windows SmartScreen이 경고를 표시할 수 있습니다. [공식 GitHub 릴리스](https://github.com/deuxdoom/FrameDoubler/releases)에서 받은 파일인지 확인하세요.

</details>

<details>
<summary><b>2.x를 사용 중인데 어떻게 옮기나요?</b></summary>

3.x ZIP을 새 폴더에 푸세요. 3.0부터는 캡처 카드로 콘솔 게임을 즐기는 환경에 맞게 새로 설계했고, 파일 변환에는 NVIDIA VFG와 DLSS 프레임 생성을 사용합니다. C#·.NET과 RIFE를 사용한 이전 코드는 [v2.0.3](https://github.com/deuxdoom/FrameDoubler/tree/v2.0.3)에 남아 있습니다.

</details>

<a id="support"></a>

## 🤝 문의 및 지원

[디스코드 커뮤니티](https://discord.gg/G6PteTNTqg) · [버그 제보와 기능 제안](https://github.com/deuxdoom/FrameDoubler/issues) · [변경 내역](CHANGELOG.md) · [공식 홈페이지](https://deuxdoom.github.io/FrameDoubler/)

자막 관련 문의와 제보는 디스코드의 **질문과-제보** 포럼에서 받습니다. 앱에서도 **설정 → 정보 → Discord**를 눌러 커뮤니티에 참여할 수 있습니다. 증상이 나타난 상황과 함께 앱 버전, GPU, 캡처 카드 모델과 입력 형식을 알려 주시면 원인을 찾는 데 도움이 됩니다.

<a id="license"></a>

## 📜 라이선스 및 저작권

**Copyright © 2026 SAKURA.**

| 항목 | 내용 |
| --- | --- |
| 라이선스 | 오픈 소스 · [GNU GPL v3.0 전문](LICENSE) |
| 이용 | 무료 사용·복제·수정·배포와 상업적 이용이 가능합니다. |
| 배포 | 수정본을 포함해 배포할 때는 GPL-3.0 조건에 따라 소스 코드를 제공하고 저작권 표시와 라이선스 전문을 유지해야 합니다. |
| 보증 | 소프트웨어는 어떠한 보증 없이 있는 그대로 제공됩니다. |

### 기반 프로젝트

FrameDoubler 3.0은 아래 GPL-3.0 프로젝트를 수정한 저작물입니다. 원저작자의 저작권 표시와 크레딧은 소스 코드와 프로그램 정보 화면에 남아 있습니다.

| 프로젝트 | 저작권 | 가져온 부분 |
| --- | --- | --- |
| [Veyra](https://github.com/Likely7/Veyra-NRVideo) | Likely7 and the Veyra contributors | 영상 엔진, CFR 녹화 경로, 가상 카메라 출력 |
| [PushFPS](https://github.com/DosukaSOL/PushFPS) | DosukaSOL and the PushFPS contributors | 캡처 진단, HUD 보호, 녹화 편의 기능 |

### 제3자 구성 요소

각 구성 요소는 고유의 라이선스를 따르며, 위 조건은 해당 라이선스가 부여한 권리를 제한하지 않습니다. 전문은 저장소의 [`licenses`](licenses)와 배포 ZIP의 `licenses` 폴더에 있습니다.

| 용도 | 구성 요소 |
| --- | --- |
| 앱과 영상 처리 | C++20 · [Qt 6](https://www.qt.io/) QML · [FFmpeg](https://ffmpeg.org/) |
| 캡처 | [libdshowcapture](https://github.com/obsproject/libdshowcapture) (LGPL-2.1) · Elgato NitLink (MIT) · Magewell Capture SDK |
| 가상 카메라 | [OBS Studio](https://github.com/obsproject/obs-studio) · [libdshowcapture](https://github.com/obsproject/libdshowcapture) · [출처와 라이선스](third_party/obs_virtualcam) |
| 아이콘 | [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) (MIT) |
| 글꼴 | [SUITE Variable](licenses/SUITE-OFL.txt) · [Pretendard Variable](licenses/PRETENDARD-OFL.txt) · [나눔스퀘어 네오](licenses/NANUMSQUARENEO-OFL.txt) (SIL OFL 1.1) |
| 기타 | NVIDIA NVAPI · Anime4K · Win32CaptureSample (MIT) |

DLSS, VFG 등 NVIDIA 런타임은 [별도 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime)로 제공하며 NVIDIA의 배포 조건을 따릅니다.

### 상표

NVIDIA, GeForce RTX, DLSS는 NVIDIA Corporation의 상표입니다. FrameDoubler는 독립적으로 만든 비공식 프로그램이며, 해당 기업과 제휴하거나 승인을 받지 않았습니다. 스크린샷에 보이는 영상의 저작권은 해당 권리자에게 있습니다.

<p align="center"><a href="#top">↑ 맨 위로</a></p>
