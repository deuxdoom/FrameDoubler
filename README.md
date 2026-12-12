<h1 align="center"><img src="assets/icons/app-icon.svg" width="32" alt="FrameDoubler 아이콘"> FrameDoubler</h1>

<p align="center">
  <a href="https://deuxdoom.github.io/FrameDoubler/"><img src="https://img.shields.io/badge/%EA%B3%B5%EC%8B%9D%20%ED%99%88%ED%8E%98%EC%9D%B4%EC%A7%80-%EB%B0%94%EB%A1%9C%EA%B0%80%EA%B8%B0-FF6B3D?style=for-the-badge&logo=github&logoColor=white&labelColor=2f353a" alt="FrameDoubler 공식 홈페이지 바로가기"></a>
  <a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/v/release/deuxdoom/FrameDoubler?sort=semver&style=for-the-badge&label=%EB%8B%A4%EC%9A%B4%EB%A1%9C%EB%93%9C&labelColor=2f353a&color=16a34a" alt="최신 버전 다운로드"></a>
</p>

<p align="center">
  <b>프레임 사이를, 움직임으로.</b><br>
  캡처 카드로 받은 30fps 콘솔 게임을 실시간 프레임 생성으로 60·120fps로 보여 주고, 보이는 그대로 녹화합니다.
</p>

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

<p align="center">
  <a href="assets/screenshots/compare-30-60fps.mp4">
    <img src="assets/screenshots/compare-30-60fps.webp" alt="한 주행 장면의 왼쪽은 30fps, 오른쪽은 프레임 생성을 적용한 60fps로 재생되는 비교 영상" width="100%">
  </a>
  <br>
  <sub>왼쪽 30fps 원본 · 오른쪽 60fps FG 적용 · 이미지를 누르면 14초 1080p 비교 영상이 열립니다. 30fps 쪽은 FG 적용 녹화본에서 두 프레임 중 하나씩 골라 재현했습니다.</sub>
</p>

---

<p align="center">
  <a href="#introduction"><img src="https://img.shields.io/badge/%EC%86%8C%EA%B0%9C-2f353a?style=for-the-badge" alt="소개"></a>
  <a href="#how-it-works"><img src="https://img.shields.io/badge/%EC%9E%91%EB%8F%99_%EB%B0%A9%EC%8B%9D-2f353a?style=for-the-badge" alt="작동 방식"></a>
  <a href="#benchmark"><img src="https://img.shields.io/badge/%EC%84%B1%EB%8A%A5_%EB%B9%84%EA%B5%90-2f353a?style=for-the-badge" alt="성능 비교"></a>
  <a href="#usage"><img src="https://img.shields.io/badge/%EB%8B%A4%EC%9A%B4%EB%A1%9C%EB%93%9C_%EB%B0%8F_%EC%8B%A4%ED%96%89-2f353a?style=for-the-badge" alt="다운로드 및 실행"></a>
  <a href="#gta6"><img src="https://img.shields.io/badge/GTA_6_%ED%95%9C%EA%B5%AD%EC%96%B4_%EC%9E%90%EB%A7%89-2f353a?style=for-the-badge" alt="GTA 6 한국어 자막"></a>
  <a href="#features"><img src="https://img.shields.io/badge/%ED%99%94%EB%A9%B4%EB%B3%84_%EA%B8%B0%EB%8A%A5-2f353a?style=for-the-badge" alt="화면별 기능"></a>
  <a href="#requirements"><img src="https://img.shields.io/badge/%EC%8B%9C%EC%8A%A4%ED%85%9C_%EC%9A%94%EA%B5%AC_%EC%82%AC%ED%95%AD-2f353a?style=for-the-badge" alt="시스템 요구 사항"></a>
  <a href="#shortcuts"><img src="https://img.shields.io/badge/%EB%8B%A8%EC%B6%95%ED%82%A4-2f353a?style=for-the-badge" alt="단축키"></a>
  <a href="#faq"><img src="https://img.shields.io/badge/%EC%9E%90%EC%A3%BC_%EB%AC%BB%EB%8A%94_%EC%A7%88%EB%AC%B8-2f353a?style=for-the-badge" alt="자주 묻는 질문"></a>
  <a href="#support"><img src="https://img.shields.io/badge/%EB%AC%B8%EC%9D%98_%EB%B0%8F_%EC%A7%80%EC%9B%90-2f353a?style=for-the-badge" alt="문의 및 지원"></a>
  <a href="#license"><img src="https://img.shields.io/badge/%EB%9D%BC%EC%9D%B4%EC%84%A0%EC%8A%A4_%EB%B0%8F_%EC%A0%80%EC%9E%91%EA%B6%8C-2f353a?style=for-the-badge" alt="라이선스 및 저작권"></a>
</p>

<a id="introduction"></a>

## 📌 소개

- **FrameDoubler**는 캡처 카드로 받은 콘솔 게임 화면에 NVIDIA 프레임 생성을 실시간으로 적용하는 Windows 프로그램입니다.
- 30fps 게임은 60fps로, 60fps 게임은 120fps로 보여 주며, 화면에 보이는 결과를 그대로 녹화합니다.
- [GTA 6 게임 자막 강화](#gta6)로 경찰 무전, 주변 인물 대사, 라디오와 팟캐스트, 노래 가사를 한국어로 볼 수 있습니다.
- 캡처 카드가 없어도 **파일 변환**으로 저장해 둔 30fps 영상을 60fps로 바꿀 수 있습니다.
- 인터페이스는 15개 언어를 지원합니다. Windows 표시 언어를 따르고, 설정에서 직접 고를 수도 있습니다.
- 새 버전이 나오면 프로그램 안에서 내려받아 검증한 뒤 교체하고 다시 시작합니다.

---

<a id="how-it-works"></a>

## ⚙️ 작동 방식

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
- **프레임 생성**은 NVIDIA VFG와 DLSS 프레임 생성 중에서 고르고, 배율은 1X·2X·3X·4X 버튼으로 정합니다. 새 프로필은 VFG를 기본으로 고르며, 프레임 생성 자체는 꺼진 상태로 시작합니다.
- **HUD 잠금·크로스헤어 유지**는 점수판이나 조준점처럼 움직이지 않는 화면 요소가 보간되면서 흔들리지 않도록 원래 모양을 유지합니다. 프로 모드에서 사각형·타원을 최대 네 개 그려 프레임 생성 중 보호할 영역을 정하고 프리셋에 저장할 수 있습니다.

---

<a id="benchmark"></a>

## 📊 4K60 캡처 성능 비교

NR 화질 개선을 끄면 FrameDoubler의 평균 지연은 25.5ms, 켜면 30.9ms였습니다. NR을 켠 상태에서 FrameDoubler는 Veyra보다 1.9ms 짧았습니다. 같은 조건의 PushFPS 평균은 32.1ms였습니다. 세 앱의 평균 제출 프레임률은 59.6–59.9fps였습니다. PushFPS는 NR을 끈 다섯 회차 모두에서 GPU 코어 클럭 중앙값이 1,275–1,320MHz였습니다. Veyra와의 NR 켬 차이는 반복 측정의 변동 폭과 비슷했습니다.

| 지표 | FrameDoubler 3.2.0 | Veyra 2.2.5 | PushFPS 4.8.0 |
| --- | ---: | ---: | ---: |
| 평균 지연 · NR 끔 (ms) | 25.5 (25.2–25.8) | 24.8 (23.9–25.4) | 37.6 (34.3–38.6) |
| 평균 지연 · NR 켬 (ms) | 30.9 (29.8–31.6) | 32.8 (30.9–34.6) | 32.1 (30.8–32.9) |
| 평균 제출 프레임률 · NR 끔 (fps) | 59.9 | 59.8 | 59.9 |
| 평균 제출 프레임률 · NR 켬 (fps) | 59.9 | 59.6 | 59.9 |

세 앱 모두 같은 RTX 4080 SUPER와 144Hz 모니터에서 GTA VI 캐릭터 선택 메뉴의 루시아 화면을 처리했습니다. 4K60 NV12 입력, VFG 높음 2배와 자동 중복 제거를 적용했습니다. FrameDoubler와 PushFPS는 CUDA, Veyra는 기본 DirectML + HLSL 엔진을 사용했습니다. 앱마다 NR 끔·켬을 각각 5회 측정했습니다. 지연은 첫 캡처 10초 이후, 캡처 콜백부터 화면 제출 완료(Present 반환)까지 걸린 시간입니다. 표는 5회 평균이며 괄호는 회차 최솟값과 최댓값입니다.

측정 방법, 오차와 GPU 클럭, Veyra CUDA 보조 측정 10회를 포함한 전체 결과는 [측정 보고서(PDF)](docs/benchmark/FrameDoubler-3.2.0-4K60-benchmark-ko.pdf)에 정리했습니다([영어판](docs/benchmark/FrameDoubler-3.2.0-4K60-benchmark-en.pdf)). [원자료와 계산 스크립트(ZIP, 11.8MB)](docs/benchmark/FrameDoubler-3.2.0-4K60-benchmark-data.zip)로 같은 숫자를 직접 다시 계산할 수 있습니다.

---

<a id="usage"></a>

## 🚀 다운로드 및 실행

[최신 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/latest)에서 Windows용 `FrameDoubler_v323.zip`을 내려받아 새 폴더에 풀고 `FrameDoubler.exe`를 실행하세요. GitHub의 `Code > Download ZIP`은 소스 코드입니다.

3.1.0~3.2.2에서는 앱의 업데이트 알림으로 설치할 수 있습니다. 기존 사용자 설정과 NVIDIA 런타임은 유지됩니다.

1. NVIDIA 런타임이 없으면 첫 실행 안내에서 [Veyra 릴리스](https://github.com/Likely7/Veyra-NRVideo/releases/tag/v2.2.5)(약 800MB, 런타임만 설치)에서 내려받습니다. 받지 못하면 [FrameDoubler 런타임 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime)(약 600MB)에서 한 번 더 받습니다. 경로는 설정 → 구성 요소와 라이선스에서 바꿀 수 있고, 한 번 설치하면 앱을 업데이트해도 유지됩니다.
2. 홈에서 **캡처 카드 설정**으로 장치와 형식을 고르거나 **자동 연결**을 누릅니다. 자동 연결은 콘솔 출력에 맞는 16:9 형식을 먼저 고릅니다.
3. **프로 모드**는 ⭐ 즐겨찾기 탭으로 열리며, 프레임 생성 방식·배율·중복 프레임 제거·VFG 품질·VFG 처리 방식·NVIDIA 저지연·NR·초해상도가 처음부터 모여 있습니다. 프레임 생성을 켜고, 30fps 게임이면 중복 프레임 제거를 **자동 제거**로 둡니다. 다른 설정도 이름 옆의 별을 눌러 즐겨찾기에 넣을 수 있습니다.
4. 실행 중에는 `F1`·`F2`로 저장한 프리셋을 바꾸고, `F3`으로 배율을 순환합니다. `F4`·`F5`는 프레임 생성과 중복 프레임 제거를 전환하고, `F8`은 녹화를 시작합니다.

---

<a id="gta6"></a>

## 💬 GTA 6 게임 자막 강화

경찰이 무전으로 전한 인상착의, 길을 지날 때 들리는 대화, 팟캐스트와 노래 가사를 한국어로 읽을 수 있습니다. FrameDoubler가 캡처 카드로 들어오는 게임 소리를 GTA 6 전용 자료와 대조해 일치하는 구절을 표시합니다.

1. **설정 → 자막 강화 → GTA 6**에서 **GTA 6 자막 자료**를 설치합니다. **모든 게임**의 음성 모델은 따로 설치할 필요가 없습니다.
2. 캡처 중에 프로 모드 프리뷰의 **CC** 버튼이나 `Shift+F7`로 자막을 켭니다. 녹색 CC는 켜짐, 사선이 있는 CC는 꺼짐입니다.
3. **채널별 → 자막 위치**에서 채널을 고르고 미리보기의 일곱 구역 중 한 곳을 누릅니다. 자막을 한곳에서 읽으려면 **한곳에 모아 보기**를 선택하세요.

**설정 → 자막 강화**에서 기본 글꼴인 **나눔스퀘어 네오**와 프리텐다드, 맑은 고딕을 미리 보고 고를 수 있습니다. 게임 자체 자막과 겹치면 **게임 자막용 하단 여백**을 조절하세요. 기본값은 화면 높이의 15%이며 0~25% 사이에서 정할 수 있습니다.

TV에서 1.5~2m 떨어져 플레이한다면 **자막 크기 → TV 모드**를 선택해 보세요. 다섯 단계 중 가장 큰 크기로, 경찰 상황 카드와 무전 대사, 곡 정보와 가사에도 적용됩니다.

### 기본 번역 업데이트하기

**설정 → 자막 강화 → GTA 6**에서 **GitHub**를 선택하고 **번역 버전 → 업데이트 확인**을 누르세요. 새 버전과 용량을 확인한 뒤 **번역 업데이트**를 누르면 네 채널의 기본 번역을 함께 갱신합니다. 공통 런타임과 음성 인식 자료는 다시 받지 않습니다.

### 송그릴 자막 마이그레이션

[송그릴(SongGrylls)](https://www.youtube.com/@SongGrylls)이 제작한 [GTA6-Veyra-Korean-Patch](https://github.com/sogngrylls/GTA6-Veyra-Korean-Patch/releases/latest)의 한국어 번역도 선택할 수 있습니다. **경찰 무전, 주변 인물 대사, 라디오와 팟캐스트**에 적용되며 노래 가사와 자막 표시 설정은 그대로 유지됩니다.

1. GTA 6 자막 자료를 설치한 뒤 **설정 → 자막 강화 → GTA 6** 또는 **설정 → 구성 요소와 라이선스**를 엽니다.
2. **송그릴 자막 마이그레이션 → 다운로드 및 적용**을 누르세요. 앱이 제작자의 GitHub에서 최신 정식판을 직접 받아 검증한 뒤 적용합니다.
3. 이후에는 **업데이트 확인 및 적용**을 누르세요. 새 정식판이 있을 때만 다운로드하고, 취소하거나 검증에 실패하면 기존 번역을 유지합니다.

[**GTA 6 번역 개선에 참여해 주세요**](https://deuxdoom.github.io/FrameDoubler/#report) · 어색한 대사, 오역, 다른 언어로 표시되는 문구를 발견하셨다면 스크린샷 한 장이나 문구 한 줄만 보내 주세요. 앞뒤 대사를 확인해 수정하겠습니다.

아래는 4K 게임 화면에서 자막 부분만 잘라 낸 예시입니다. 이미지를 누르면 원본 크기로 볼 수 있습니다.

### 경찰 무전과 상황 카드

위쪽 카드에는 경찰이 확인한 차량과 마지막 위치가 남습니다. 이 장면에서는 경찰이 용의자를 놓친 뒤에도 차량과 주유소 이름을 확인할 수 있습니다. 아래 한 줄은 **현장 경찰**이 방금 보낸 무전입니다. 자막 위치를 옮기면 카드도 함께 이동합니다.

[![용의자 놓침 카드에 표시된 차량과 위치, 그 아래 현장 경찰의 무전 한 줄](docs/img/gta6/police.webp)](docs/img/gta6/police.webp?raw=true)

### 주변 인물 대사(NPC)

호텔 로비에서 들리는 대화처럼 주변에서 오가는 말은 노란색 **주변 인물** 표시와 함께 왼쪽 중앙에 나옵니다. 대화 중 빠지는 줄이 많으면 `Shift+F8`로 **주변 인물 대사 보완**을 켜 보세요. 앞서 인식한 대화를 참고해 다음 대사를 찾습니다.

[![로비에서 나누는 대화가 노란색 주변 인물 표시와 함께 두 줄로 나온 모습](docs/img/gta6/npc.webp)](docs/img/gta6/npc.webp?raw=true)

### 라디오와 팟캐스트

라디오 진행자의 멘트와 팟캐스트 대사는 기본으로 화면 하단 중앙에 표시됩니다. 화자 정보가 있으면 이름도 나옵니다. 아래는 진행자가 에디 로우를 소개하는 장면입니다.

[![분홍색 팟캐스트 표시와 에디 로우에 대해 묻는 진행자의 대사](docs/img/gta6/podcast.webp)](docs/img/gta6/podcast.webp?raw=true)

### 곡 정보와 노래 가사

FLASH FM에서 Kenya Grace의 〈Mr. Cool〉이 나오는 장면입니다. **곡명은 녹색**, **아티스트는 하늘색**으로 표시됩니다. 앞뒤 가사는 흐리게, 지금 부르는 줄은 밝게 강조합니다. **라디오와 팟캐스트**를 꺼도 노래 가사는 계속 볼 수 있습니다.

[![Mr. Cool과 Kenya Grace 아래에 이전 가사, 강조된 현재 가사, 다음 가사가 표시된 모습](docs/img/gta6/lyrics.webp)](docs/img/gta6/lyrics.webp?raw=true)

---

<a id="features"></a>

## ✨ 화면별 기능

<details>
<summary><b>홈</b>: 캡처 카드를 연결하고 원하는 화면으로 들어갑니다</summary>
<br>

캡처 카드 설정 창에서 장치, 해상도·프레임률·픽셀 형식, 드라이버 속성, 오디오 입력을 고릅니다. 간단 모드, 프로 모드, 파일 변환으로 바로 이동할 수 있습니다.

처음 사용한다면 홈 아래쪽의 **시작 가이드 보기**를 누르세요. 기능별 설명은 왼쪽 아래 **도움말**에서 찾을 수 있습니다. 제목 표시줄 오른쪽의 버전 배지를 누르면 현재 버전의 릴리스 페이지가 열립니다.

DirectShow 입력이 5.1·7.1 PCM을 지원하면 캡처 카드 설정에서 채널 수를 선택할 수 있습니다. 해당 스피커 배치를 지원하는 Windows 출력에서 스테레오 다운믹스를 끄면 다채널로 재생합니다.

PS5에서 Dolby Audio를 쓰려면 호환 캡처 카드의 다중 채널 모드를 먼저 켭니다. AVerMedia GC553G2에서는 Assist Central Pro에서 `다중 채널`을 켜고, PS5의 `오디오 형식(우선)`에서 `Dolby Audio`를 선택합니다. 프로 모드 오른쪽 **오디오** 탭에서 돌비 5.1 수신 여부와 입력·출력 레벨을 확인할 수 있습니다.

![캡처 카드 설정과 세 가지 모드로 들어가는 FrameDoubler 홈](assets/screenshots/home.webp)
</details>

<details>
<summary><b>간단 모드</b>: 게임 화면만 크게 봅니다</summary>
<br>

앱 테두리를 숨기고 창을 영상 비율에 맞춥니다. 마우스를 화면 아래쪽 끝으로 가져가면 페이지 이동과 창 조작 막대가 나타납니다. 막대의 핀 버튼으로 항상 표시와 자동 숨김을 바꾸고, `Tab`으로 프로 모드와 오갈 수 있습니다.

전체 화면에서는 **모니터 독**이 영상 형식과 캡처 오디오의 피크를 표시합니다. 두 독 모두 스크린샷·녹화·리플레이 저장 버튼이 있습니다. 독 옵션이나 설정 → 모양에서 **미니멀 독**을 고르거나 배경 투명도를 조절할 수 있습니다.

![게임 화면만 보이고 아래쪽에 독이 뜬 간단 모드](assets/screenshots/simple-mode.webp)
</details>

<details>
<summary><b>프로 모드</b>: 효과를 조절하고 성능을 확인합니다</summary>
<br>

프레임 생성, 중복 프레임 제거, NR 화질 개선, 초해상도(AI 디블러·DLSS SR·RTX Video SR·NIS), RTX Video HDR, 색 보정, 안티에일리어싱을 한 화면에서 다룹니다. 프리뷰 아래에는 캡처 상태와 캡처 경과 시간, 최근 12초의 PC 내부 지연 그래프가 표시됩니다. 그래프에 마우스를 올리면 최근값과 최고값을 확인하고, 캡처 상태 배지에 마우스를 올리면 입력 형식을 확인합니다. 하단 카드에서 제출 프레임률, 1% low, 단계별 GPU 처리 시간을 볼 수 있습니다. 빠른 설정과 캡처 진단이 원인에 맞는 설정을 제안합니다.

프레임 생성 배율은 1X·2X·3X·4X 버튼으로 고릅니다. **자동 배율 선택**과 **자동 중복 제거**를 함께 켜면 실제 게임 FPS를 기준으로 목표에 맞는 배율을 고릅니다. NVIDIA VFG의 보통·높음 품질은 CUDA와 DirectML + HLSL 중 선택할 수 있으며, 기본값은 CUDA입니다. RTX 40에서는 DLSS 프레임 생성 2X에서 성능 모드(베타)를 쓸 수 있습니다.

DLSS 프레임 생성용 **윤곽 보호**는 기본으로 꺼져 있습니다. 기본 즐겨찾기에는 **VFG 처리 방식**과 **NVIDIA 저지연**이 추가됐습니다. 직접 정한 즐겨찾기 목록은 그대로 유지됩니다. 프리셋과 게임 프리셋은 이름을 입력하고 `Enter`를 눌러 저장할 수 있습니다.

프레임 생성 카드의 항목과 화면 탭의 동기화·가변 주사율·출력 상한에는 도움말 버튼이 있습니다. 누르면 해당 설명이 열리고, 도움말의 **기능 위치 열기**를 누르면 카드를 펼쳐 그 항목을 강조합니다.

초해상도의 기본 방식인 **AI 디블러**는 영상 크기를 유지한 채 흐려진 윤곽을 복원합니다. GPU 자원을 많이 사용하고 영상에 따라 샤프닝이 과하게 들어갈 수 있으므로, 낮은 단계에서 시작해 화면과 GPU 처리 시간을 확인하며 조절하세요.

오디오 탭에서 캡처 입력과 PC 출력의 채널별 피크를 따로 봅니다. `이 PC에서 듣기`를 꺼도 캡처 입력이 들어오는지 확인할 수 있습니다. 캡처 오디오 채널을 자동으로 두면 카드가 제공하는 입력 중 PCM 채널 수가 가장 많은 입력을 사용합니다. 녹화용 마이크의 레벨·음량·음소거를 바로 조절하고, 장치·별도 트랙·필터는 **마이크 세부 설정**에서 엽니다.

프리뷰의 **CC** 버튼이나 `Shift+F7`로 [GTA 6 한국어 자막](#gta6)을 켜고 끕니다. 전체 화면 독의 옵션에서는 프레임 생성 배율과 초해상도도 바로 바꿀 수 있습니다.

![자막 강화 설정의 글꼴 미리보기와 TV 모드를 포함한 자막 크기 옵션](assets/screenshots/game-subtitles.webp)

![프레임 생성 패널을 연 FrameDoubler 프로 모드](assets/screenshots/pro-mode.webp)

프로 모드와 간단 모드의 미리보기에는 GTA 6 예시 화면을 넣었습니다. 프로 모드의 수치는 캡처 연결 전 상태입니다.
</details>

<details>
<summary><b>파일 변환</b>: 저장한 30fps 영상을 60fps로 바꿉니다</summary>
<br>

여러 파일을 대기열에 넣고 VFG 또는 DLSS 프레임 생성으로 변환합니다. 대기열의 각 파일에 코덱·해상도·프레임률·비트레이트·오디오·용량이 보이고, 파일을 누르면 캡처를 끊지 않고 16:9 미리보기로 재생하며 비트 깊이·색 정보·트랙까지 확인합니다. 원본 비트레이트 유지, 프레임률에 비례한 비트레이트, 사용자 지정 출력 중에서 고르고, 오디오·자막 트랙을 그대로 옮길 수 있습니다. 캡처 카드가 없어도 사용할 수 있습니다.

대기열에서 위·아래 방향키로 선택을 바꾸면 미리보기와 파일 정보도 함께 갱신됩니다. 좁은 창에서는 Enter로 미리보기를 엽니다. 파일마다 좌우 반전과 왼쪽·오른쪽 90도 회전을 적용할 수 있습니다. 미리보기와 변환 결과에 같은 방향이 적용됩니다.

캡처하면서 변환할 때는 **캡처 중 변환**에서 함께 실행, 변환 우선, 플레이 우선 중 하나를 고릅니다. 플레이 우선은 캡처하는 동안 변환을 멈춰 게임 화면의 지연을 지키고, 캡처가 끝나면 변환을 이어서 완성합니다.

![대기열, 미리보기와 파일 정보, 출력 설정을 보여 주는 파일 변환 화면](assets/screenshots/file-conversion.webp)
</details>

<details>
<summary><b>녹화와 설정</b>: 보이는 그대로 기록합니다</summary>
<br>

녹화는 고정 프레임률(CFR)이 기본이며, 코덱(H.264·HEVC), 비트레이트(50·60Mbps 포함), 녹화 프레임률, 2패스 인코딩을 고를 수 있습니다. 즉시 리플레이, 클립 마커, 녹화 보관함과 전후 비교를 제공합니다. **설정 → 오디오 → 마이크**에서 레벨을 보면서 장치, 별도 트랙과 필터를 설정합니다.

**설정 → 자막 강화**에서 글꼴과 크기, 자막 스타일을 미리 보고 게임 자체 자막이 나올 하단 여백을 조절합니다. **TV 모드**는 GTA 6와 일반 게임 음성 자막 모두에 적용됩니다. 프리텐다드와 나눔스퀘어 네오는 앱에 포함되며 맑은 고딕은 Windows에 설치된 글꼴을 사용합니다.

**설정 → 재생**에서 HDR 입력이나 RTX Video HDR을 전체 화면으로 볼 때 Windows HDR을 자동으로 켜도록 설정할 수 있습니다. 테마 9가지(선셋·황혼·에일리언 등)와 강조색, 15개 인터페이스 언어, NVIDIA 런타임 업데이트와 내려받기 경로도 설정에서 바꿉니다.

![녹화 폴더, 화질, 소리 설정을 보여 주는 설정의 녹화 탭](assets/screenshots/recording.webp)
</details>

---

<a id="requirements"></a>

## 💻 시스템 요구 사항

| 항목 | 기준 |
| --- | --- |
| 운영체제 | Windows 10·11 64비트 |
| GPU | NVIDIA GeForce RTX. VFG는 RTX 40·50(RTX 30은 실험 지원), DLSS 프레임 생성은 GPU와 드라이버가 지원할 때 사용할 수 있습니다 |
| 캡처 장치 | Windows에서 인식되는 HDMI 캡처 카드(UVC·DirectShow). AVerMedia, Magewell, Blackmagic DeckLink 장치도 지원합니다 |
| 저장 공간 | 앱 약 170MB, NVIDIA 런타임 약 600MB |

- AMD와 Intel GPU는 지원하지 않습니다.
- 사용할 수 있는 효과와 배율은 GPU, 드라이버, 입력 해상도에 따라 앱이 직접 표시합니다.

---

<a id="shortcuts"></a>

## ⌨️ 단축키

| 키 | 동작 | 키 | 동작 |
| --- | --- | --- | --- |
| `F1` · `F2` | 이전·다음 저장 프리셋 | `F8` | 녹화 시작·정지 |
| `F3` | 배율 순환(1X → 2X → 3X → 4X) | `F9` | 즉시 리플레이 저장 |
| `F4` | 프레임 생성 켜기·끄기 | `F10` | 전체 화면 프레임률 표시 |
| `F5` | 중복 프레임 제거 켜기·끄기 | `F11` | 지연 시간 표시 켜기·끄기 |
| `F6` | NR 화질 개선 켜기·끄기 | `F` · `F12` | 전체 화면 |
| `F7` | 스크린샷 | `Tab` | 간단 모드·프로 모드 전환 |
| `V` | 누르는 동안 원본 보기 | `Shift+F7` | GTA 6 게임 자막 켜기·끄기 |

키는 **설정 → 단축키**에서 바꿀 수 있습니다. 전체 화면의 보조 키 `F12`와 `Alt+Enter`는 고정입니다. 사이드바에서 **도움말**을 열면 `Ctrl+F`로 기능별 설명의 제목과 본문을 검색하고 해당 설정으로 이동할 수 있습니다.

### 트레이 아이콘

FrameDoubler는 한 Windows 로그인 세션에서 창 하나만 사용합니다. 다시 실행하거나 알림 영역의 아이콘을 두 번 클릭하면 기존 창이 열립니다. **설정 → 시작 및 창**에서 **최소화할 때 트레이로 보내기**를 켤 수 있습니다.

트레이 아이콘을 **오른쪽 클릭**하면 다음 메뉴가 열립니다.

| 항목 | 하는 일 |
| --- | --- |
| `프로그램 띄우기` | 창을 다시 꺼냅니다 (아이콘 더블클릭과 같은 동작) |
| `프레임 생성` | 프레임 생성을 켜고 끕니다. 현재 상태가 항목 옆에 표시됩니다 |
| `중복 프레임 제거` | 중복 프레임 제거를 켜고 끕니다 |
| `NR 화질 개선` | NR 화질 개선을 켜고 끕니다 |
| `홈페이지` | FrameDoubler 홈페이지를 브라우저로 엽니다 |
| `종료` | 프로그램을 종료합니다 |

---

<a id="faq"></a>

## ❓ 자주 묻는 질문

<details>
<summary>게임 자체 자막과 겹치거나 글자가 흐리면 어떻게 하나요?</summary>

3.2.1부터 4K 자막을 출력 해상도에 맞춰 그립니다. **설정 → 자막 강화**에서 글꼴과 크기를 미리 보고 **게임 자막용 하단 여백**을 조절하세요. GTA 6에서는 채널별로 일곱 구역 중 다른 위치를 선택할 수도 있습니다.

</details>

<details>
<summary>GTA 6 자막과 일반 게임 음성 자막은 어떻게 켜나요?</summary>

**설정 → 자막 강화 → GTA 6**에서 자료를 설치합니다. GitHub는 앱에서 직접 설치합니다. Google Drive의 ZIP과 분할 파일은 이름을 유지한 채 모두 `runtime_local/gamesub`에 복사하고 확인 창에서 설치를 누르세요. 설치 후 GTA 6 스위치를 켭니다.

다른 게임은 **모든 게임**에서 음성 모델을 설치하고 음성 자막을 켜세요. 원문·번역·두 언어 표시를 고를 수 있습니다. 화면에 표시되는 자막은 녹화와 스크린샷에도 기본으로 포함됩니다. 화면에서만 보려면 **설정 → 자막 강화 → 녹화와 스크린샷에 자막 포함**을 끄세요. 이전에 껐다면 그 선택이 유지됩니다.
</details>

<details>
<summary>Google Drive로 설치했거나 ‘버전 정보 없음’으로 나오면 어떻게 업데이트하나요?</summary>

다운로드 경로를 **GitHub**로 바꾼 뒤 **번역 버전 → 업데이트 확인**을 누르세요. 버전 정보가 없는 기존 설치본도 같은 방법으로 업데이트할 수 있습니다. 업데이트 중에는 인식을 잠시 멈췄다가 자동으로 다시 시작합니다. 파일 교체에 실패하면 기존 번역을 복원합니다.
</details>

<details>
<summary>송그릴 번역을 써 본 뒤 기본 번역으로 돌아갈 수 있나요?</summary>

네. **송그릴 자막 마이그레이션 → 기본 번역으로 복원**을 누르세요. **송그릴 번역 사용**을 누르면 다시 내려받지 않고 전환할 수 있습니다. **번역 버전 → 업데이트 확인**은 FrameDoubler 기본 번역만 확인합니다. 송그릴 번역은 **업데이트 확인 및 적용**으로 따로 갱신하세요.
</details>

<details>
<summary>60Hz로 들어오는 30fps 게임은 배율을 어떻게 정하나요?</summary>
<br>

프로 모드의 프레임 생성에서 **자동 중복 제거**와 **자동 배율 선택**을 켜세요. 앱이 중복을 걸러 30fps를 확인하면 목표 60fps에서 2X, 목표 120fps에서 4X를 고릅니다. 목표는 화면 탭의 출력 상한이며, 상한을 끄면 모니터 주사율을 씁니다.
</details>

<details>
<summary>60fps 게임에도 쓸 수 있나요?</summary>
<br>

쓸 수 있습니다. 반복 화면이 없으므로 중복 프레임 제거는 아무것도 건너뛰지 않고, 2배 프레임 생성을 켜면 120fps로 출력됩니다. 모니터 주사율보다 높아지면 적응형 배수나 출력 프레임률 제한을 쓰면 됩니다.
</details>

<details>
<summary>입력 지연은 얼마나 늘어나나요?</summary>
<br>

개발 PC에서 4K 60Hz 입력에 VFG 2배와 자동 중복 제거를 켰을 때, 앱이 표시하는 처리 지연은 약 25~40ms였습니다. GPU와 해상도, 품질 단계에 따라 달라지며, 프로 모드 프리뷰 아래의 지연 그래프에서 실시간으로 확인할 수 있습니다.
</details>

<details>
<summary>NVIDIA 런타임은 왜 따로 받나요?</summary>
<br>

프레임 생성과 화질 개선에 쓰는 NVIDIA 구성 요소는 앱과 분리해 배포합니다. 기본 내려받기 경로인 Veyra GitHub에서는 약 800MB를 받습니다. 앱은 파일을 검증한 뒤 필요한 런타임을 프로그램 폴더의 `runtime\`에 설치합니다. 3.0.1 이상에서 수동으로 설치하려면 [NVIDIA-runtime-310.9.16.zip](https://github.com/deuxdoom/FrameDoubler/releases/download/nvidia-runtime/NVIDIA-runtime-310.9.16.zip)을 `FrameDoubler.exe`가 있는 폴더에 풀면 됩니다.
</details>

<details>
<summary>Windows에서 'PC 보호' 경고가 나옵니다.</summary>
<br>

배포 파일에 코드 서명이 없어서 Windows SmartScreen이 경고를 표시할 수 있습니다. 배포 파일은 [공식 GitHub 릴리스](https://github.com/deuxdoom/FrameDoubler/releases)에서만 내려받아 주세요.
</details>

<details>
<summary>2.x와 무엇이 다른가요?</summary>
<br>

3.0은 캡처 카드 콘솔 게임에 맞춰 처음부터 다시 만든 버전입니다. C#·.NET 구조와 RIFE 파일 변환을 쓰던 2.x는 저장소의 `v2.0.3` 태그에 남아 있습니다. 3.0의 파일 변환은 NVIDIA VFG와 DLSS 프레임 생성을 사용합니다. 2.x에서 옮기는 경우 3.0 ZIP을 새 폴더에 풀어 실행합니다.
</details>

---

<a id="support"></a>

## 🤝 문의 및 지원

- **버그 제보 및 기능 제안:** [GitHub Issues](https://github.com/deuxdoom/FrameDoubler/issues)
- **변경 내역:** [CHANGELOG.md](CHANGELOG.md)
- **홈페이지:** [deuxdoom.github.io/FrameDoubler](https://deuxdoom.github.io/FrameDoubler/)
- Star 별 ⭐️을 눌러 주시면 큰 힘이 됩니다.

---

<a id="license"></a>

## 📜 라이선스 및 저작권

**Copyright © 2026 SAKURA.**

| 항목 | 내용 |
| --- | --- |
| 배포 형태 | 오픈 소스 (GNU GPL v3.0) |
| 소스 코드 | 공개 |
| 기반 프로젝트 | Veyra, PushFPS (모두 GPL-3.0) |

- **허용:** 누구나 무료로 사용·복제·수정·배포할 수 있으며, 상업적으로 이용할 수도 있습니다.
- **조건:** 수정하거나 배포할 때는 같은 GPL-3.0으로 소스 코드를 함께 공개하고, 저작권 표시와 라이선스 전문을 유지해야 합니다. 소프트웨어는 어떠한 보증 없이 있는 그대로 제공됩니다.
- **전문:** [LICENSE](LICENSE)

### 기반 프로젝트

FrameDoubler 3.0은 아래 GPL-3.0 프로젝트를 수정한 저작물입니다. 원저작자의 저작권 표시와 크레딧은 소스 코드와 프로그램 정보 화면에 남아 있습니다.

| 프로젝트 | 저작권 | 가져온 부분 |
| --- | --- | --- |
| [Veyra](https://github.com/Likely7/Veyra-NRVideo) | Likely7 and the Veyra contributors | 영상 엔진, CFR 녹화 경로 |
| [PushFPS](https://github.com/DosukaSOL/PushFPS) | DosukaSOL and the PushFPS contributors | 캡처 진단, HUD 보호, 녹화 편의 기능 |

### 제3자 구성 요소

함께 배포하는 제3자 구성 요소는 각자의 라이선스를 따르며, 위 조건은 그 라이선스가 부여하는 권리를 제한하지 않습니다. 구성 요소별 라이선스 전문은 [`licenses`](licenses) 폴더와 배포 ZIP의 `licenses\` 폴더에 있습니다. 주요 구성 요소는 다음과 같습니다.

- 앱 프레임워크: [Qt 6](https://www.qt.io/)
- 디코딩과 인코딩: [FFmpeg](https://ffmpeg.org/)
- 캡처: [libdshowcapture](https://github.com/obsproject/libdshowcapture) (LGPL-2.1), Elgato NitLink (MIT), Magewell Capture SDK
- 아이콘: [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) (MIT)
- 글꼴: [Pretendard Variable](licenses/PRETENDARD-OFL.txt) · [나눔스퀘어 네오](licenses/NANUMSQUARENEO-OFL.txt) (SIL OFL 1.1)
- 기타: NVIDIA NVAPI (MIT), Anime4K (MIT), Win32CaptureSample (MIT)
- NVIDIA 런타임(DLSS, VFG 등)은 앱과 분리해 [런타임 릴리스](https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime)로 배포하며, NVIDIA의 배포 조건을 따릅니다.

### 상표

NVIDIA, GeForce RTX, DLSS는 NVIDIA Corporation의 상표입니다. FrameDoubler는 독립적으로 만든 비공식 프로그램이며, 해당 기업과 제휴하거나 승인을 받지 않았습니다. 스크린샷에 보이는 영상의 저작권은 해당 권리자에게 있습니다.
