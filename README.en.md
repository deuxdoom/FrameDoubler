<p align="center" id="top">
  <a href="README.md"><img src="https://img.shields.io/badge/%ED%95%9C%EA%B5%AD%EC%96%B4-2f353a?style=for-the-badge" alt="한국어"></a>
  <a href="README.en.md"><img src="https://img.shields.io/badge/ENGLISH-b94622?style=for-the-badge" alt="ENGLISH"></a>
</p>

<h1 align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/brand/readme-motion-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/brand/readme-motion-light.png">
  <img src="assets/brand/readme-motion-light.png" width="484" alt="FrameDoubler">
</picture>
</h1>

<div align="center">

**Play 30 fps console games at 60 or 120 fps on your PC**<br>
HDMI capture · RTX frame generation · Recording

<a href="#requirements"><img src="docs/img/rtx-only.svg" width="306" alt="NVIDIA GeForce RTX only · View system requirements"></a><br>
**An NVIDIA GeForce RTX GPU is required.** AMD and Intel GPUs are not supported.

<a href="https://github.com/deuxdoom/FrameDoubler/releases/latest"><img src="https://img.shields.io/github/v/release/deuxdoom/FrameDoubler?sort=semver&style=for-the-badge&label=Windows%20Download&labelColor=2f353a&color=FF6B3D" alt="Download the latest release for Windows"></a>
<a href="https://deuxdoom.github.io/FrameDoubler/?lang=en"><img src="https://img.shields.io/badge/Website-2f353a?style=for-the-badge&logo=github&logoColor=white" alt="Official website"></a>
<a href="https://discord.gg/G6PteTNTqg"><img src="https://img.shields.io/badge/Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Join the FrameDoubler Discord"></a>
<a href="https://litt.ly/deuxdoom"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-b94622?style=for-the-badge&logo=buymeacoffee&logoColor=white" alt="Buy me a coffee to support FrameDoubler"></a>

<a href="docs/img/en-pro-fav.webp?raw=true"><img src="docs/img/en-pro-fav.webp" width="880" alt="Pro mode with the game preview on the left and NVIDIA VFG, multiplier and duplicate removal controls on the right"></a><br>
<sub>Pro mode with a sample GTA 6 image. The meters show capture statistics at the time of the screenshot.</sub>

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

<a href="#usage"><img src="https://img.shields.io/badge/Quick%20start-b94622?style=flat" alt="Quick start"></a>
<a href="#how-it-works"><img src="https://img.shields.io/badge/Frame%20generation-2f353a?style=flat" alt="Frame generation"></a>
<a href="#features"><img src="https://img.shields.io/badge/Features-2f353a?style=flat" alt="Features"></a>
<a href="#gta6"><img src="https://img.shields.io/badge/GTA%206%20subtitles-2f353a?style=flat" alt="GTA 6 subtitles"></a>
<a href="#benchmark"><img src="https://img.shields.io/badge/Benchmarks-2f353a?style=flat" alt="Benchmarks"></a>
<a href="#shortcuts"><img src="https://img.shields.io/badge/Shortcuts-2f353a?style=flat" alt="Shortcuts"></a>
<a href="#faq"><img src="https://img.shields.io/badge/FAQ-2f353a?style=flat" alt="FAQ"></a>

</div>

<a id="introduction"></a>

| What you want to do | Where to start |
| --- | --- |
| Connect a console | [Connect your capture card](#usage) and [choose a multiplier](#how-it-works) |
| Play with the controls hidden | Press `Tab` for [Simple mode](#features) |
| Send gameplay to OBS | [Turn on the virtual camera](#virtual-camera) and add a Video Capture Device |
| Save a moment | [Record with `F8` or save a replay with `F9`](#recording) |
| Read GTA 6 dialogue and lyrics | [Install the subtitle pack](#gta6) and click **CC** |
| Convert a recording to 60 fps | Add it to the [File conversion](#conversion) queue |

<a id="usage"></a>

## 🚀 Quick start

You'll need a 64-bit Windows 10 or 11 PC, a GeForce RTX GPU and an HDMI capture card. [Check compatibility](#requirements)

1. Download `FrameDoubler_v3211.zip` from the [latest release](https://github.com/deuxdoom/FrameDoubler/releases/latest), extract it to a new folder and run `FrameDoubler.exe`. Follow the prompts to install the NVIDIA runtime on first launch.
2. Connect your console's HDMI output to the capture card. On the PC connected to the card, go to **Home → Connect automatically**. If you get no picture or sound, open **Capture card settings** and select the video and audio inputs manually.
3. In **Pro mode → ⭐ Favorites**, turn on **Frame Gen**. For a 30 fps game, start with **NVIDIA VFG** at **2X**. Turn on **Remove duplicate frames** and choose **Automatic removal**. New profiles start with both features off.
4. Pan the camera slowly. Hold `V` to see the original picture and release it to compare. Press `F12` for full screen.

<table>
<tr>
<td width="50%"><a href="docs/img/en-capture.webp?raw=true"><img src="docs/img/en-capture.webp" alt="Capture card settings with video device, resolution, frame rate and pixel format controls"></a></td>
<td width="50%"><a href="docs/img/en-pro-fg.webp?raw=true"><img src="docs/img/en-pro-fg.webp" alt="Frame generation settings in Pro mode, including the multiplier and duplicate frame removal"></a></td>
</tr>
<tr>
<td align="center"><b>Home</b> · Choose your capture device</td>
<td align="center"><b>Pro mode</b> · Set the multiplier and remove duplicates</td>
</tr>
</table>

Upgrading from **3.1.0 through 3.2.10**? Use the in-app update prompt to keep your settings and NVIDIA runtime. If you're coming from 2.x, extract the ZIP to a new folder.

<a id="how-it-works"></a>

## 🎞️ Frame generation and multipliers

A console can send a 30 fps game over a 60 Hz signal by sending each frame twice. **Duplicate frame removal** skips the repeated frames. **Frame generation** estimates the motion between two distinct frames and creates new ones in between.

[![Three orange cars moving at the same speed. From top to bottom, the rows show 30, 60 and 120 fps.](assets/brand/frame-rates.png)](https://deuxdoom.github.io/FrameDoubler/?lang=en#fps)

All three cars travel at the same speed. Each dot marks the car's position in a previous frame. **At 120 fps, the car moves one quarter as far per frame as it does at 30 fps.** Those smaller steps make motion look smoother.

The animation plays at **half speed** so you can see the difference on a 60 Hz display. [Change the speed or pause the comparison](https://deuxdoom.github.io/FrameDoubler/?lang=en#fps)

| Game | Target output | Multiplier | Duplicate frame removal |
| --- | --- | --- | --- |
| 30 fps | 60 fps | **2X** | Automatic removal |
| 30 fps | 120 fps | **4X** | Automatic removal |
| 60 fps | 120 fps | **2X** | Off |

To let FrameDoubler choose, enable **Automatic multiplier**. It uses **Display → Output cap** or your monitor's refresh rate if you haven't set a cap. Actual output depends on your GPU and input resolution.

<details>
<summary><b>How duplicate frame removal and frame generation work together</b></summary>

![The ball stays in the same position for two frames at a time in the top row. It moves every frame in the bottom row.](assets/brand/frame-sequence.svg)

Dashed outlines mark repeats from the capture card. Orange frames show the new positions that FrameDoubler generates between the originals.

</details>

<details>
<summary><b>Compare the same drive at 30 and 60 fps</b> · 14 seconds</summary>

[![A drive through the city at 30 fps on the left and 60 fps with frame generation on the right](assets/screenshots/compare-30-60fps.webp)](assets/screenshots/compare-30-60fps.mp4)

[Open the 1080p video](assets/screenshots/compare-30-60fps.mp4) · [Drag the divider on the website](https://deuxdoom.github.io/FrameDoubler/?lang=en)

The right side shows a 60 fps recording with frame generation enabled. The left side uses every other frame from that recording to recreate 30 fps.

</details>

<a id="features"></a>

## 🎮 Features

Use **Simple mode** to play and **Pro mode** to adjust image quality or latency. The [app tour](https://deuxdoom.github.io/FrameDoubler/?lang=en#screens) lets you zoom in on each control.

<details>
<summary><b>Simple mode</b> · Play with the controls out of the way</summary>

![Simple mode with the dock visible at the bottom of the game screen](docs/img/en-min.webp)

Simple mode hides the window frame and fits the window to the video's aspect ratio. Move the pointer to the bottom center to reveal the dock. Click the pin to keep it visible.

In full screen, choose **Monitor dock** to see the input format and audio levels, or **Minimal dock** for just the essential controls. Both support screenshots, recording and replays. Open the dock options to adjust background opacity, the frame generation multiplier and super resolution.

</details>

<details>
<summary><b>Pro mode</b> · Customize Favorites and save settings for each game</summary>

- **Favorites** starts with the frame generation method and multiplier, duplicate removal, VFG quality and processing engine, NVIDIA Low Latency, NR enhancement and super resolution. Click the star next to any setting to add or remove it.
- **Processing order** lists the active effects at the top of Favorites. Click to show or hide inactive stages. Select a stage to open its settings.
- Enter a name under **Presets** or **Game presets** and press `Enter` to save. Use `F1` and `F2` to switch between saved presets.
- Under **Frame Gen**, choose NVIDIA VFG or DLSS Frame Generation. Select **1X** to turn generation off, or choose a supported multiplier from **2X**, **3X** and **4X**. VFG uses CUDA by default. Medium and High quality also support DirectML + HLSL. With DirectML at High, lower **VFG flow resolution** from the default 540p to 448p or 384p to reduce GPU load.
- **DLSS Frame Generation** starts with **Edge Aegis** off. RTX 40 Series GPUs also support 2X Performance Mode (Beta).

[View Pro mode at full size](docs/img/en-pro-fav.webp?raw=true)

</details>

<details>
<summary><b>Image quality and HUD</b> · Sharpen the picture and protect your crosshair</summary>

- Use **NR enhancement** to reduce video noise. Enable **Portrait skin refinement** on any NR layer to mask skin automatically. Lower **Skin texture strength** below the default of 1.00 for smoother skin or raise it to bring out texture.
- Under **Super resolution**, choose AI deblur, DLSS SR, RTX Video SR or NIS. You can also use RTX Video HDR, color correction and anti-aliasing.
- **AI deblur** sharpens soft edges while keeping the original resolution. Start at a low setting because it can use a lot of GPU resources and oversharpen edges.
- If a small center dot jitters when you turn the camera, open **Crosshair and HUD protection** and select **Auto · Screen center**. For scoreboards and other HUD elements, draw up to four rectangles or ellipses and save them in a game preset. Set areas to exclude from image effects separately under **Quality**.
- Under **Settings → Playback**, you can have FrameDoubler turn on Windows HDR automatically when viewing HDR footage or using RTX Video HDR in full screen.

</details>

<details>
<summary><b>Performance</b> · Find the source of stutter or delay</summary>

The graph below the preview shows the last 12 seconds of processing latency on your PC. Hover over it for the latest and peak values. Hover over the capture status badge to check the input format.

The **PC latency breakdown** chart splits that same total into GPU processing, frame pacing, queuing and handoff. The card on the right shows the frame submission rate and 1% low. Click the lightning bolt to the left of **Capture diagnostics** for **Quick setup**. In full screen, press `F10` for the frame rate or `F11` for latency.

</details>

<details>
<summary><b>Audio</b> · Set up game sound, a microphone or PS5 Dolby 5.1</summary>

Under **Home → Capture card settings**, select the resolution, frame rate, pixel format and audio input, or open the device's driver properties. Automatic connection favors 16:9 formats. Save the device, video format, input color and audio input for each console as a named **capture preset** and load it next time.

**Pro mode → Audio** shows separate meters for capture input and PC output. The input meter works even when **Local audio monitoring** is off. Adjust microphone volume and mute here. Open **Microphone settings** to choose a device, filters or a separate recording track.

- **5.1 and 7.1 PCM** — Auto selects the highest PCM channel count the DirectShow device offers. If your Windows output supports the same speaker layout, turn off stereo downmixing to listen in surround.
- **PS5 Dolby Audio** — Enable multichannel mode on a compatible capture card. For the AVerMedia GC553G2, use Assist Central Pro. For other cards, check the manufacturer's utility. On the PS5, choose **Audio Format (Priority) → Dolby Audio**, then confirm Dolby 5.1 input in Pro mode.
- **Magewell Pro Capture and Eco Capture** — Choose **Video device's own audio** under Audio in the capture card settings. FrameDoubler then receives 5.1 and 7.1 PCM and Dolby Audio through the Magewell SDK.

</details>

<a id="virtual-camera"></a>

### Send gameplay to OBS

The virtual camera sends your processed capture to OBS, including generated frames and image effects.

1. Connect your capture card in FrameDoubler, then turn on **Pro mode → Virtual camera**. The first time you enable it, FrameDoubler registers the device for your Windows account.
2. Start **64-bit OBS** under the same account with standard user permissions. Go to **Sources → + → Video Capture Device** and choose **FrameDoubler Virtual Camera**.
3. Add game audio as a separate source in OBS. The virtual camera carries video only and converts HDR to SDR.

Under **Settings → Recording → Virtual camera**, you can match the receiving app's frame rate or cap output at 30, 60 or 120 fps. The camera follows the caption setting for recordings and screenshots.

<a id="recording"></a>

### Recording and Instant Replay

Press `F7` to take a screenshot or `F8` to start or stop recording. To save a moment after it happens, enable **Settings → Recording → Instant replay** ahead of time, then press `F9`. The replay controls have moved from the top of Pro mode to Recording settings. While recording, use **Pause recording** or a key assigned in **Settings → Shortcuts** to stop for a moment and continue in the same file. Instant Replay keeps running while recording is paused.

<details>
<summary><b>Choose recording formats and audio tracks</b></summary>

![Recording settings for the virtual camera, output folder and recording quality](docs/img/en-set-rec.webp)

- **Screenshots** support PNG, JPG and WebP. FrameDoubler tone maps HDR screenshots to SDR.
- **Settings → Recording** lets you choose the output folder, codec (H.264 or HEVC), frame rate, bitrate (such as 50 or 60 Mbps) and two-pass encoding. Constant frame rate (CFR) is the default. The remaining time estimate uses the target bitrate and elapsed recording time, and adjusts to large changes in free space. You can also add clip markers, browse recordings and compare before and after.
- **5.1 audio** — With capture audio recording enabled, FrameDoubler checks the input channels when recording or Instant Replay starts. Both 5.1 PCM and Dolby Audio 5.1 produce **5.1 AAC** in the MP4 file (48 kHz, target 512 kbps). A 7.1 input is downmixed to 5.1 AAC. Stereo input produces two-channel AAC (target 192 kbps). Your PC speaker layout and local monitoring settings don't affect the recording's channel count.
- **Settings → Audio → Microphone** lets you record your voice on a separate stereo track. If you mix it with game audio, your voice goes to the front left and right channels only.
- To keep captions on screen only, turn off **Settings → Enhanced Sub → Include captions in recordings and screenshots**.

</details>

<a id="conversion"></a>

### File conversion

To convert a 30 fps recording to 60 fps, add it to the **File conversion** queue and choose NVIDIA VFG or DLSS Frame Generation. You can convert files without a capture card.

<details>
<summary><b>Preview files, choose output settings and convert while playing</b></summary>

![File conversion showing the queue, separate preview, file details and output settings](docs/img/en-exp.webp)

- **Preview** — Use `↑` and `↓` to select a file in a separate preview while capture continues. In a narrow window, press `Enter` to open the preview. Check the codec, resolution, bit depth, color information and tracks. You can flip each video horizontally or rotate it 90 degrees.
- **Output settings** — Keep the original bitrate, increase it in proportion to the new frame rate or enter a value. You can also copy the original audio and subtitle tracks.
- **Queue** — Once a job finishes, the button below the queue clears successful jobs and keeps the output files. If a source changes or disappears while waiting, only that job shows **Check source**.
- **During capture** — Choose **Both**, **Conversion first** or **Play first**. Play first pauses conversion while you play and resumes it when capture ends.

</details>

<a id="gta6"></a>

## 💬 GTA 6 subtitles

FrameDoubler matches game audio from your capture card against the GTA 6 subtitle pack to display dialogue and lyrics. You can read a podcast in Korean while following song lyrics in their original language. The GTA 6 pack works without a separate speech model.

1. Go to **Settings → Enhanced Sub → GTA 6**, select **GitHub** and choose **GTA 6 Subtitle Pack → Download and Install**.
2. While capturing in Pro mode, click **CC** in the preview or press `Shift+F7`. A green CC icon means captions are on. A slash means they're off.
3. Enable the channels you want and choose **Korean** or **Original** for each one. The channels are **Police radio**, **On demand (podcasts)**, **Song lyrics** and **Ambient dialogue**. If the app says original text is missing, choose **Go to update** and install the latest **Base subtitle update**. Some songs have no original lyrics.
4. Under **By channel → Caption position**, select a channel and click one of the **eight zones** in the preview. The bottom corners sit above the minimap on the left and the action prompts on the right. The center stays clear. Police radio goes in the top left or top right, and the zone below it stays clear so the status card can expand. **Group Together** keeps each channel's language and size.

The examples below show the Korean translation.

<table>
<tr>
<th width="50%">Police radio</th>
<th width="50%">Song lyrics</th>
</tr>
<tr>
<td><a href="docs/img/gta6/police.webp?raw=true"><img src="docs/img/gta6/police.webp" alt="A status card keeps the vehicle and gas station visible above a police dispatch after officers lose sight of the suspect"></a></td>
<td><a href="docs/img/gta6/lyrics.webp?raw=true"><img src="docs/img/gta6/lyrics.webp" alt="The current line of Mr. Cool by Kenya Grace highlighted between the previous and next lines"></a></td>
</tr>
<tr>
<td>The status card shows the vehicle and last known location. Places, vehicles and clothing appear in Korean, and suspect height is shown in centimeters. Detailed view expands the card to fit its content without shrinking the text, and each message box fits the length of its line. Set <b>Police radio display</b> to <b>Compact</b> to see only the speaker and the latest call on one line.</td>
<td>The song title appears in green and the artist in light blue. The current line stands out between the previous and next lines.</td>
</tr>
</table>

**Ambient dialogue** appears above the minimap at the bottom left by default, with a yellow speaker label. If you've already picked a location, the app keeps it. If you miss lines, press `Shift+F8` to enable **Complete ambient dialogue**. It uses earlier lines to help identify what comes next.

[![Nearby characters talking in a hotel lobby](docs/img/gta6/npc.webp)](docs/img/gta6/npc.webp?raw=true)

**On demand (podcasts)** shows dialogue from radio shows and podcasts at the bottom center by default, with speaker names when available. When no other captions use the bottom corners and no protected area is in the way, it widens to up to 60% of the screen so long lines wrap less. Enable **Song lyrics** separately to keep song details and lyrics visible even when radio and podcast dialogue is off.

[![A podcast host introducing Eddie Low](docs/img/gta6/podcast.webp)](docs/img/gta6/podcast.webp?raw=true)

<details>
<summary><b>Adjust overlapping captions or make them easier to read on a TV</b></summary>

![Enhanced Sub settings with the caption preview, font and size options](docs/img/en-set-sub.webp)

In **Settings → Enhanced Sub**, preview SUITE (default), NanumSquare Neo, Pretendard or Malgun Gothic. An update keeps your previous font choice.

**Bottom-center caption position** ranges from **−8% to 15%** and defaults to **10%**. Move the slider up to raise the captions, type a value or use `↑` and `↓` to adjust it in 1% steps. The game's own subtitles stay fixed in the preview so you can check for overlap.

For **Caption size**, choose Extra Small, Small, Medium (default), Large or TV mode. These sizes are 60%, 80%, 100%, 120% and 140% of Medium. Set a channel to **Global** to follow the shared setting, or override it for just that channel. For example, you can enlarge only the podcast captions for viewing from the couch. At the same setting, lyrics appear larger than police radio text and smaller than podcast or ambient dialogue.

In Detailed view, the police status card expands to fit its content at every size without shrinking the text, using the clear zone below it. If space runs out, the newest calls are shown first.

Try **Outline** against bright backgrounds. **Shadow** places an 80% opaque shadow below and to the right of each character.

</details>

### Update translations

If you used an alternate Korean translation, FrameDoubler 3.2.8 and later automatically switch back to the installed default subtitles at startup. No reinstall is needed. Your language choices and display settings stay the same.

To get the latest corrections, go to **Settings → Enhanced Sub → GTA 6** and select **GitHub**, even if you installed the pack from Google Drive. Next to **Translation version**, select **Check for updates** (**Base subtitle update** if your pack lacks original text). If a new version is available, select **Update translation**. This updates the Korean and original text for all four channels while keeping your recognition data and shared runtime.

Starting with 3.2.8, if the GTA 6 subtitles are installed, the app checks for a new translation once a day at startup. When one is available, a notification shows its version and Settings marks it too. Select **Update translation** to install it.

<a id="requirements"></a>

## 💻 System requirements

| Component | Requirements |
| --- | --- |
| Operating system | Windows 10 or 11, 64-bit |
| GPU | NVIDIA GeForce RTX only. VFG supports RTX 40 and 50 Series GPUs, with experimental support for RTX 30 Series. DLSS Frame Generation requires a compatible GPU and driver. |
| Capture device | An HDMI capture card recognized by Windows through UVC or DirectShow, such as an AVerMedia or Elgato card |
| Additional download | On first launch, the app downloads the NVIDIA runtime separately. The Veyra GitHub download is about 800 MB. The FrameDoubler backup is about 600 MB. |

FrameDoubler doesn't support AMD or Intel GPUs. The app shows the effects and multipliers available for your GPU, driver and input resolution.

<a id="benchmark"></a>

## 📊 4K60 capture performance

**All three apps used NVIDIA VFG DirectML + HLSL**, with the same GPU priority, NVIDIA power management, display output and capture audio settings. FrameDoubler 3.2.11 averaged **22.4 ms** of PC latency with NR off and **25.7 ms** with NR on. Average submission rates were 59.9 and 59.9 fps, respectively. Parentheses show the range of run means.

| Metric | FrameDoubler 3.2.11 | Veyra 2.2.6 | PushFPS 4.8.0 |
| --- | ---: | ---: | ---: |
| Average latency · NR off (ms) | 22.4 (22.3–22.4) | 23.0 (22.9–23.2) | 24.6 (23.8–25.1) |
| Average latency · NR on (ms) | 25.7 (25.7–25.7) | 26.9 (26.3–27.9) | 27.4 (27.1–27.9) |
| Average submission rate · NR off (fps) | 59.9 | 59.8 | 59.9 |
| Average submission rate · NR on (fps) | 59.9 | 59.8 | 59.9 |

<details>
<summary><b>Test setup and how to read the results</b></summary>

All three apps processed the GTA VI character selection screen with Lucia selected on the same PC and a 4K 144 Hz display. Each app ran three times with NR off and three times with NR on. Each run lasted 50 seconds with 4K60 NV12 input, NVIDIA VFG DirectML + HLSL High at 2× (540p flow resolution) and automatic duplicate removal.

Measurements exclude the first 10 seconds. Timing starts when the app receives a captured frame and ends when `Present` returns. It excludes latency inside the capture card and the monitor.

**Every condition that affects the result was matched.** All three apps ran at High GPU priority with the same NVIDIA power management profile (prefer maximum performance). Output was 4K fullscreen, and capture audio, start-up sounds and update checks were off. Only the frame generation and NR settings were changed from each app's defaults, to the same values. Median GPU clocks ranged from 2,595 to 2,835 MHz across all runs.

**This replaces the earlier results.** The CUDA comparison published earlier the same day used different GPU priorities (High for FrameDoubler and PushFPS, realtime for Veyra), NVIDIA power management (prefer maximum performance for Veyra only), output sizes and capture audio (FrameDoubler only), so it was not a fair comparison. With three runs per condition, small differences may fall within measurement error.

</details>

The [English report](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-en.pdf) and [Korean report](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-ko.pdf) cover confidence intervals, frame distributions and GPU state for all 18 runs. [Download the raw data and calculation scripts (ZIP, 5.3 MB)](docs/benchmark/FrameDoubler-3.2.11-4K60-benchmark-data.zip) to reproduce the results.

<a id="shortcuts"></a>

## ⌨️ Keyboard shortcuts

| Key | Action |
| --- | --- |
| `F1` · `F2` | Previous preset · Next preset |
| `F3` | Cycle through multipliers (1X → 2X → 3X → 4X) |
| `F4` · `F5` · `F6` | Toggle frame generation · Duplicate removal · NR enhancement |
| `F7` · `F8` · `F9` | Take a screenshot · Start or stop recording · Save an instant replay |
| `F10` · `F11` | Toggle the frame rate and latency displays in full screen, respectively |
| `F` · `F12` · `Alt+Enter` | Toggle full screen |
| `Tab` | Switch between Simple mode and Pro mode |
| `V` | Hold to see the original picture |
| `Shift+F7` | Toggle GTA 6 subtitles |
| `Shift+F8` | Toggle Complete ambient dialogue |

In **Settings → Shortcuts**, assign keys to **Toggle instant replay** and **Mute microphone**. The replay toggle starts unassigned and works independently of `F9`, which saves a clip.

**Mute microphone** silences your voice while recording and replay capture continue.

To change a shortcut, click its key and press a new one. Click **×** to clear just that shortcut. The alternate full-screen shortcuts `F12` and `Alt+Enter` are fixed. To find a setting, open **Help**, search with `Ctrl+F` and follow the link to the control.

<details>
<summary><b>Window, system tray and appearance</b></summary>

Enable **Settings → Startup & window → Minimize to the notification area** to use the system tray. FrameDoubler opens one window per Windows sign-in session. Double-click the tray icon or launch the app again to restore that window. Right-click the icon to toggle frame generation, duplicate removal or NR, open the website or quit.

Under **Settings → Appearance**, choose from nine standard themes and a range of accent colors. Limited-time themes are also available. With a standard theme, startup music plays only when the app opens on Home with auto-resume off. Click the music note at the bottom right of Home or enable **Settings → Startup & window → Mute startup sound** to silence it. The interface supports 15 languages.

</details>

<a id="faq"></a>

## ❓ Frequently asked questions

<details>
<summary><b>Why does the window stop responding for a few seconds after launch?</b></summary>

Update to 3.2.11 or later. You can use the window while FrameDoubler checks for app and GTA 6 subtitle updates. If it happens again, look for `[ui-stall]` entries under **Settings → About → Log** and report the time and what you clicked.

</details>

<details>
<summary><b>Why is the virtual camera missing or blank in OBS?</b></summary>

The virtual camera starts off each time you launch FrameDoubler. Check the capture preview and turn on **Pro mode → Virtual camera** again. Run 64-bit OBS under the same Windows account with standard permissions and reselect the [Video Capture Device](#virtual-camera). To remove the device registration, turn off the camera and choose **Settings → Recording → Unregister**.

</details>

<details>
<summary><b>Why do I have video but no sound?</b></summary>

Check the input meter under **Pro mode → Audio**. If it moves, turn on **Local audio monitoring** and check your PC's output device. If the meter stays still, select the audio input again under **Home → Capture card settings**. Video continues even if the audio device fails to open.

</details>

<details>
<summary><b>Why is my recording in stereo when I selected 5.1?</b></summary>

Check that **Pro mode → Audio** shows a 5.1 capture input. If the input is stereo when recording starts, or there's no signal for the first 0.5 seconds, the recording uses stereo. A 7.1 input is downmixed to 5.1. Once you see a 5.1 or 7.1 input, restart recording or Instant Replay.

</details>

<details>
<summary><b>Why does my game still look like 30 fps over a 60 Hz signal?</b></summary>

The capture card may send each frame twice. In [frame generation settings](#how-it-works), select automatic duplicate removal and **2X**. For a game already running at 60 fps, turn off duplicate removal and select **2X** to target 120 fps. If the output fluctuates, try **Adaptive multiplier**.

</details>

<details>
<summary><b>Why do dark scenes flicker in full screen?</b></summary>

This is G-SYNC (variable refresh rate) flicker on the monitor. It goes away briefly while the bottom control bar is visible or while you record, and returns when the bar hides or recording ends. In **Pro mode → Display → NVIDIA G-SYNC setup**, select **Fixed refresh** and restart FrameDoubler. G-SYNC is turned off for FrameDoubler only, so other games are unaffected, and **Restore original** undoes the change. With a fixed refresh rate, motion looks smoothest when the monitor refresh rate is a whole multiple of the output fps.

</details>

<details>
<summary><b>What does the latency graph measure?</b></summary>

It measures the time from receiving a captured frame on the PC to submitting it for display. The full delay from pressing a controller button to seeing the result on your monitor is longer. Press `F11` to watch the reading as you change VFG quality or resolution. See the [4K60 test setup and results](#benchmark).

</details>

<details>
<summary><b>Where do I put GTA 6 files downloaded from Google Drive?</b></summary>

Copy the ZIP and all split files into `runtime_local/gamesub` with their original names. Choose Install when the app prompts you. If you see **Version unknown**, switch the download source to **GitHub** and select **Translation version → Check for updates**. Recognition pauses during the update. If the update fails, FrameDoubler restores the previous translation.

</details>

<details>
<summary><b>What if captions still overlap the game's subtitles after I move them down?</b></summary>

FrameDoubler doesn't detect the game's subtitle position automatically. It limits downward movement to keep text on screen. If a caption wraps onto two or more lines, reduce **Caption size**. For GTA 6, you can also choose a different zone under **By channel → Caption position**.

</details>

<details>
<summary><b>Why do captions stop after the first few lines?</b></summary>

Update FrameDoubler to 3.2.7 or later. This release fixes caption interruptions during RTX Video HDR startup and when a capture card delivers audio in bursts or very small chunks. If speech recognition stops responding, the app restarts it automatically. If it fails again within a minute, check the error shown in the app. **Base subtitle update** only updates subtitle text.

</details>

<details>
<summary><b>Can I get speech captions in other games?</b></summary>

Yes. Go to **Settings → Enhanced Sub → All games**, install a speech model and enable speech captions. Choose the original transcript, a translation or both. The [GTA 6 pack](#gta6) has its own installation and switch.

</details>

<details>
<summary><b>Can I download the NVIDIA runtime separately?</b></summary>

On first launch, FrameDoubler verifies the files and installs them in `runtime`. Go to **Settings → Components and licenses** to check the download source and available updates. For a manual installation on version 3.0.1 or later, extract [NVIDIA-runtime-310.9.16.zip](https://github.com/deuxdoom/FrameDoubler/releases/download/nvidia-runtime/NVIDIA-runtime-310.9.16.zip) into the folder containing `FrameDoubler.exe`.

</details>

<details>
<summary><b>Why does Windows say “Windows protected your PC”?</b></summary>

Windows SmartScreen may warn you because the executable is unsigned. Check that you downloaded it from the [official GitHub releases](https://github.com/deuxdoom/FrameDoubler/releases).

</details>

<details>
<summary><b>How do I move from version 2.x?</b></summary>

Extract the 3.x ZIP to a new folder. FrameDoubler 3.0 introduced a new design for console gaming with capture cards. File conversion now uses NVIDIA VFG and DLSS Frame Generation. The previous C#/.NET and RIFE code is available at [v2.0.3](https://github.com/deuxdoom/FrameDoubler/tree/v2.0.3).

</details>

<a id="support"></a>

## 🤝 Help and support

[Discord community](https://discord.gg/G6PteTNTqg) · [Bug reports and feature requests](https://github.com/deuxdoom/FrameDoubler/issues) · [Changelog (Korean)](CHANGELOG.md) · [Website](https://deuxdoom.github.io/FrameDoubler/?lang=en)

For subtitle questions or corrections, use the **질문과-제보** forum on Discord. You can also join Discord from **Settings → About → Discord**. When reporting a problem, describe what you were doing and include the app version, GPU, capture card model and input format.

<a id="license"></a>

## 📜 License and copyright

**Copyright © 2026 SAKURA.**

| Topic | Terms |
| --- | --- |
| License | Open source · [GNU GPL v3.0 full text](LICENSE) |
| Use | You may use, copy, modify and distribute the software free of charge, including for commercial purposes. |
| Distribution | When distributing the software, including modified versions, provide the source code under the terms of GPL-3.0 and retain the copyright notices and full license text. |
| Warranty | The software is provided as is, without any warranty. |

### Upstream projects

FrameDoubler 3.0 is a modified work based on the following GPL-3.0 projects. The source code and the app's About screen retain the original copyright notices and credits.

| Project | Copyright | Contributions used in FrameDoubler |
| --- | --- | --- |
| [Veyra](https://github.com/Likely7/Veyra-NRVideo) | Likely7 and the Veyra contributors | Video engine, CFR recording and virtual camera output |
| [PushFPS](https://github.com/DosukaSOL/PushFPS) | DosukaSOL and the PushFPS contributors | Capture diagnostics, HUD protection and recording tools |

### Third-party components

Each component retains its own license. The terms above do not limit the rights those licenses grant. See the [licenses directory](licenses) in this repository or the `licenses` folder in the release ZIP for the full texts.

| Purpose | Components |
| --- | --- |
| Application and video processing | C++20 · [Qt 6](https://www.qt.io/) QML · [FFmpeg](https://ffmpeg.org/) |
| Capture | [libdshowcapture](https://github.com/obsproject/libdshowcapture) (LGPL-2.1) · Elgato NitLink (MIT) · Magewell Capture SDK |
| Virtual camera | [OBS Studio](https://github.com/obsproject/obs-studio) · [libdshowcapture](https://github.com/obsproject/libdshowcapture) · [Source and license](third_party/obs_virtualcam) |
| Icons | [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) (MIT) |
| Fonts | [SUITE Variable](licenses/SUITE-OFL.txt) · [Pretendard Variable](licenses/PRETENDARD-OFL.txt) · [NanumSquare Neo](licenses/NANUMSQUARENEO-OFL.txt) (SIL OFL 1.1) |
| Other | NVIDIA NVAPI · Anime4K · Win32CaptureSample (MIT) |

NVIDIA runtimes, including DLSS and VFG, are available in a [separate release](https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime) and follow NVIDIA's distribution terms.

### Trademarks

NVIDIA, GeForce RTX and DLSS are trademarks of NVIDIA Corporation. FrameDoubler is an independent, unofficial application with no affiliation with or endorsement by NVIDIA. All footage shown in screenshots belongs to its respective rights holders.

<p align="center"><a href="#top">↑ Back to top</a></p>
