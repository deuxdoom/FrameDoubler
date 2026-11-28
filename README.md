<p align="center">
  <img src="assets/brand/logo-on-dark.svg" width="300" alt="FrameDoubler">
</p>

<p align="center">
  <b>프레임 사이를, 움직임으로.</b><br>
  캡처 카드로 받은 30fps 콘솔 게임을 실시간 프레임 생성으로 60·120fps로 보여 주고, 보이는 그대로 녹화합니다.
</p>

<p align="center">
  <a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/v/release/deuxdoom/FrameDoubler?label=RELEASE&color=FF6B3D" alt="최신 릴리스"></a>
  <a href="https://github.com/deuxdoom/FrameDoubler/releases"><img src="https://img.shields.io/github/downloads/deuxdoom/FrameDoubler/total?label=DOWNLOADS&color=46535B" alt="다운로드 수"></a>
  <img src="https://img.shields.io/badge/WINDOWS%2011-x64-46535B?logo=windows" alt="Windows 11 x64">
  <img src="https://img.shields.io/badge/NVIDIA-RTX-76B900?logo=nvidia&logoColor=white" alt="NVIDIA RTX">
  <a href="LICENSE"><img src="https://img.shields.io/badge/LICENSE-GPL--3.0-46535B" alt="GPL-3.0"></a>
</p>

<p align="center">
  <a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><b>다운로드</b></a> ·
  <a href="https://deuxdoom.github.io/FrameDoubler/"><b>홈페이지</b></a> ·
  <a href="CHANGELOG.md">변경 내역</a>
</p>

![프레임 생성 패널을 연 FrameDoubler 프로 모드](assets/screenshots/pro-mode.webp)

## 30fps가 60fps가 되는 과정

콘솔은 30fps 게임도 60Hz 신호로 보내기 때문에 캡처 카드에는 같은 화면이 두 번씩 들어옵니다. FrameDoubler는 반복된 화면을 걸러 실제 프레임만 남기고, 그 사이에 새 프레임을 만들어 넣습니다. 화면에 보이는 결과가 그대로 녹화 파일이 됩니다.

```mermaid
flowchart LR
    A["콘솔<br/>30fps 게임"] -- "HDMI 60Hz" --> B["캡처 카드"]
    B --> C["중복 프레임 제거<br/>반복 화면을 건너뜀"]
    C --> D["프레임 생성<br/>NVIDIA VFG · DLSS FG"]
    D --> E["화면<br/>60 · 120fps"]
    D --> F["CFR 녹화<br/>즉시 리플레이"]
```

- **중복 프레임 제거**는 화면을 비교해 반복된 장면을 건너뜁니다. 자동 모드는 게임이 30fps인지 60fps인지 스스로 판단합니다.
- **프레임 생성**은 NVIDIA VFG(2~8배)와 DLSS 프레임 생성 중에서 고릅니다. 새 프로필은 VFG를 기본으로 고르며, 프레임 생성 자체는 꺼진 상태로 시작합니다.
- **HUD 잠금·크로스헤어 유지**는 점수판이나 조준점처럼 움직이지 않는 화면 요소가 보간되면서 흔들리지 않도록 원래 모양을 유지합니다.

## 시작하기

1. [최신 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/latest)에서 `FrameDoubler_v300.zip`을 받아 새 폴더에 풀고 `FrameDoubler.exe`를 실행합니다.
2. 처음 실행하면 NVIDIA 런타임(약 600MB)을 [FrameDoubler 런타임 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime)에서 내려받아 설치합니다. 한 번만 설치하면 되고, 앱을 업데이트해도 유지됩니다.
3. 홈에서 **캡처 카드 설정**으로 장치와 형식을 고르거나 **자동 연결**을 누릅니다. 자동 연결은 콘솔 출력에 맞는 16:9 형식을 먼저 고릅니다.
4. **프로 모드 → 프레임 생성**에서 프레임 생성을 켜고, 30fps 게임이면 중복 프레임 제거를 **자동 제거**로 둡니다. 실행 중에는 F4·F5로 바로 전환할 수 있습니다.

## 화면별로 하는 일

<details>
<summary><b>홈</b>: 캡처 카드를 연결하고 원하는 화면으로 들어갑니다</summary>
<br>

캡처 카드 설정 창에서 장치, 해상도·프레임률·픽셀 형식, 드라이버 속성, 오디오 입력을 고릅니다. 간단 모드, 프로 모드, 파일 변환으로 바로 이동할 수 있습니다.

![캡처 카드 설정과 세 가지 모드로 들어가는 FrameDoubler 홈](assets/screenshots/home.webp)
</details>

<details>
<summary><b>간단 모드</b>: 게임 화면만 크게 봅니다</summary>
<br>

앱 테두리를 숨기고 창을 영상 비율에 맞춥니다. 마우스를 화면 아래쪽 끝으로 가져가면 페이지 이동과 창 조작 막대가 나타납니다. Tab으로 프로 모드와 오갈 수 있습니다.
</details>

<details>
<summary><b>프로 모드</b>: 효과를 조절하고 성능을 확인합니다</summary>
<br>

프레임 생성, 중복 프레임 제거, NR 화질 개선, 초해상도(DLSS SR·RTX Video SR·NIS), RTX Video HDR, 색 보정, 안티에일리어싱을 한 화면에서 다룹니다. 아래쪽에는 제출 프레임률, 1% low, 단계별 GPU 처리 시간, 지연이 실시간으로 표시됩니다. 빠른 설정과 캡처 진단이 원인에 맞는 설정을 제안합니다.
</details>

<details>
<summary><b>파일 변환</b>: 저장한 30fps 영상을 60fps로 바꿉니다</summary>
<br>

여러 파일을 대기열에 넣고 VFG 또는 DLSS 프레임 생성으로 변환합니다. 원본 비트레이트 유지, 프레임률에 비례한 비트레이트, 사용자 지정 출력 중에서 고르고, 오디오·자막 트랙을 그대로 옮길 수 있습니다. 캡처 카드가 없어도 사용할 수 있습니다.

![대기열과 출력 설정을 보여 주는 파일 변환 화면](assets/screenshots/file-conversion.webp)
</details>

<details>
<summary><b>녹화와 설정</b>: 보이는 그대로 기록합니다</summary>
<br>

녹화는 고정 프레임률(CFR)이 기본이며, 코덱(H.264·HEVC), 비트레이트, 녹화 프레임률, 2패스 인코딩을 고를 수 있습니다. 즉시 리플레이, 클립 마커, 마이크 혼합, 녹화 보관함과 전후 비교를 제공합니다. 테마(선셋·클래식)와 15개 인터페이스 언어도 설정에서 바꿉니다.

![녹화 폴더, 화질, 소리 설정을 보여 주는 설정의 녹화 탭](assets/screenshots/recording.webp)
</details>

## 필요 환경

| 항목 | 기준 |
| --- | --- |
| 운영체제 | Windows 11 64비트 |
| GPU | NVIDIA GeForce RTX. VFG는 RTX 40·50(RTX 30은 실험 지원), DLSS 프레임 생성은 GPU와 드라이버가 지원할 때 사용할 수 있습니다 |
| 캡처 장치 | Windows에서 인식되는 HDMI 캡처 카드(UVC·DirectShow). AVerMedia, Magewell, Blackmagic DeckLink 장치도 지원합니다 |
| 저장 공간 | 앱 약 170MB, NVIDIA 런타임 약 600MB |

AMD와 Intel GPU는 지원하지 않습니다. 사용할 수 있는 효과와 배율은 GPU, 드라이버, 입력 해상도에 따라 앱이 직접 표시합니다.

## 단축키

| 키 | 동작 | 키 | 동작 |
| --- | --- | --- | --- |
| F4 | 프레임 생성 켜기·끄기 | F8 | 녹화 시작·정지 |
| F5 | 중복 프레임 제거 켜기·끄기 | F9 | 즉시 리플레이 저장 |
| F6 | NR 화질 개선 켜기·끄기 | F10 | 전체 화면 프레임률 표시 |
| F7 | 스크린샷 | F | 전체 화면 |
| Tab | 간단 모드·프로 모드 전환 | V | 누르는 동안 원본 보기 |

키는 **설정 → 단축키**에서 바꿀 수 있습니다.

Windows 알림 영역의 FrameDoubler 아이콘을 두 번 클릭하면 기존 창이 열립니다. 트레이 메뉴에서도 프레임 생성·중복 프레임 제거·NR을 전환할 수 있습니다. **설정 → 시작 및 창**에서 **최소화할 때 트레이로 보내기**를 켤 수 있습니다.

## 자주 묻는 질문

<details>
<summary>60fps 게임에도 쓸 수 있나요?</summary>
<br>

쓸 수 있습니다. 반복 화면이 없으므로 중복 프레임 제거는 아무것도 건너뛰지 않고, 2배 프레임 생성을 켜면 120fps로 출력됩니다. 모니터 주사율보다 높아지면 적응형 배수나 출력 프레임률 제한을 쓰면 됩니다.
</details>

<details>
<summary>입력 지연은 얼마나 늘어나나요?</summary>
<br>

개발 PC에서 4K 60Hz 입력에 VFG 2배와 자동 중복 제거를 켰을 때, 앱이 표시하는 처리 지연은 약 25~40ms였습니다. GPU와 해상도, 품질 단계에 따라 달라지며, 프로 모드 아래쪽 지표에서 실시간으로 확인할 수 있습니다.
</details>

<details>
<summary>NVIDIA 런타임은 왜 따로 받나요?</summary>
<br>

프레임 생성과 화질 개선에 쓰는 NVIDIA 구성 요소가 약 600MB라서 앱과 분리해 배포합니다. 앱은 파일 크기와 SHA-256을 확인한 뒤 프로그램 폴더의 `runtime\`에 설치합니다. 자동 설치를 쓰지 않으려면 런타임 릴리스의 `NVIDIA-runtime.zip`을 `FrameDoubler.exe`가 있는 폴더에 풀면 됩니다.
</details>

<details>
<summary>2.x와 무엇이 다른가요?</summary>
<br>

3.0은 캡처 카드 콘솔 게임에 맞춰 처음부터 다시 만든 버전입니다. C#·.NET 구조와 RIFE 파일 변환을 쓰던 2.x는 저장소의 `v2.0.3` 태그에 남아 있습니다. 3.0의 파일 변환은 NVIDIA VFG와 DLSS 프레임 생성을 사용합니다.
</details>

## 기반과 라이선스

FrameDoubler 3.0은 [Veyra](https://github.com/Likely7/Veyra-NRVideo)(Likely7) 2.2.1의 영상 엔진과 CFR 녹화 경로 위에 만들었고, [PushFPS](https://github.com/DosukaSOL/PushFPS)(DosukaSOL)의 캡처 진단, HUD 보호, 녹화 편의 기능을 가져와 FrameDoubler에 맞게 고쳤습니다.

프로젝트는 [GPL-3.0](LICENSE)을 따릅니다. 구성 요소별 고지는 `licenses\` 폴더에 있습니다.
