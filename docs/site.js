const english = {
  "skip": "Skip to content",
  "overview": "Overview",
  "features": "Features",
  "pipeline": "How it works",
  "pipelineMenu": "Duplicate removal and frame generation",
  "featureMenu": "Motion and image quality",
  "featureMenuNote": "NVIDIA VFG, DLSS, HUD protection",
  "recTitle": "Recording and conversion",
  "recMenu": "CFR recording, replay, batch conversion",
  "screens": "App tour",
  "guide": "Setup",
  "setup": "Installation and setup",
  "setupMenu": "From extracting the ZIP to connecting a console",
  "requirements": "System requirements",
  "requirementsMenu": "Windows, GPU, and capture cards",
  "faq": "Frequently asked questions",
  "faqMenu": "Runtime, latency, and earlier versions",
  "download": "Download",
  "heroFirst": "Console play.",
  "heroSecond": "Smoother.",
  "heroLead": "Play through your capture card with real-time NVIDIA frame generation. Record the result directly in FrameDoubler.",
  "getWindows": "Download for Windows",
  "seeScreens": "See the app",
  "platform": "Windows 11 · NVIDIA GeForce RTX",
  "openSource": "Free and open source",
  "drive": "The 30 fps view is recreated by reducing the recorded frame rate.",
  "original": "Original",
  "withFg": "FG enabled",
  "play": "Play clip",
  "pause": "Pause clip",
  "factFps": "With 2× frame generation on a 30 fps game",
  "factFg": "Two real-time frame generation options",
  "factRecTitle": "Constant frame rate recording",
  "factRec": "H.264 · HEVC · Instant Replay",
  "howTitle": "New motion between frames.",
  "howLead": "A console sending a 30 fps game over a 60 Hz signal repeats each frame. Automatic deduplication filters those repeats so frame generation can fill the gaps with new motion.",
  "input": "Capture card input",
  "inputNote": "Original and repeated frames arrive together.",
  "dedup": "Duplicate frame removal",
  "dedupNote": "Repeated frames are filtered out.",
  "output": "Frame generation output",
  "outputNote": "New frames fill the gaps between originals.",
  "screensTitle": "From capture to recording.",
  "screensLead": "Connect your capture card from Home. Play in Simple mode or fine-tune video and audio in Pro mode.",
  "shotPro": "Pro mode",
  "shotHome": "Home",
  "shotConv": "File conversion",
  "shotRec": "Recording settings",
  "shotProNote": "Choose a frame generation method and quality level, and check frame rate and latency in real time.",
  "shotHomeNote": "Connect automatically or choose the capture card, video format, and audio input yourself.",
  "shotConvNote": "Queue existing videos and choose NVIDIA VFG or DLSS Frame Generation for the export.",
  "shotRecNote": "Set recording format, quality, audio, and Instant Replay in one place.",
  "featureTitle": "Tune the way you play.",
  "featureLead": "Match the output to your display, protect the HUD, and adjust the sharpness and brightness of your game.",
  "fgTitle": "Real-time frame generation",
  "fgBody": "NVIDIA VFG offers 2× to 8× generation with three quality levels. DLSS Frame Generation is also available. Use adaptive multipliers and frame pacing correction to match the output to your display.",
  "fgNote": "2× examples · 30 to 60 fps or 60 to 120 fps",
  "hudTitle": "HUD and crosshair protection",
  "hudBody": "Lock the HUD and keep overlays sharp with game presets, automatic HUD detection, and crosshair preservation.",
  "qualityTitle": "Image quality and color",
  "qualityBody": "Combine NR enhancement, DLSS SR, RTX Video SR or NIS upscaling, RTX Video HDR, and color correction.",
  "recHeadline": "Keep the moments you played.",
  "recCfr": "CFR recording and Instant Replay",
  "recBody": "Record generated frames in H.264 or HEVC, include your microphone, or save a recent moment with Instant Replay.",
  "convBody": "Queue existing 30 fps videos and convert them to 60 fps with NVIDIA VFG or DLSS Frame Generation.",
  "startTitle": "Connect your console and play.",
  "step1": "Extract the ZIP and run",
  "step1Note": "Extract the ZIP to a new folder and run FrameDoubler.exe. The app will guide you through NVIDIA runtime installation on first launch.",
  "step2": "Connect your capture card",
  "step2Note": "Choose Auto Connect on Home or select your capture card, video format, and audio input manually.",
  "step3": "Enable frame generation",
  "step3Note": "Turn frame generation on in Pro mode. For 30 fps games, set Duplicate Frame Removal to Auto.",
  "os": "Operating system",
  "osValue": "Windows 11 64-bit",
  "capture": "Capture",
  "captureValue": "Compatible HDMI capture card",
  "storage": "Disk space",
  "storageValue": "App about 170 MB · Runtime about 600 MB",
  "compat": "VFG supports RTX 40 and 50 Series cards and is experimental on RTX 30 Series. Choose DLSS Frame Generation where supported.",
  "quickTitle": "Keyboard and system tray controls",
  "quickBody": "Toggle frame generation, deduplication, and NR from the tray menu. To send the window to the tray when minimized, enable the option under Settings → Startup and window.",
  "toggleFg": "Frame generation",
  "toggleNr": "NR enhancement",
  "toggleRec": "Recording",
  "q1": "Can I use it with a 60 fps game?",
  "a1": "Yes. Applying 2× frame generation to 60 fps gameplay outputs 120 fps. Use an adaptive multiplier or limit the output frame rate to suit your display.",
  "q2": "Where can I check video processing latency?",
  "a2": "Pro mode displays video processing latency. The reading depends on the GPU, input resolution, generation quality, and enabled effects.",
  "q3": "How do I install the NVIDIA runtime?",
  "a3": "Follow the prompts on first launch. To install the runtime manually for 3.0.1, extract the downloaded ZIP next to FrameDoubler.exe.",
  "runtime": "NVIDIA runtime",
  "q4": "Do recordings include generated frames?",
  "a4": "Yes. FrameDoubler records the displayed result at a constant frame rate.",
  "q5": "Where can I find FrameDoubler 2.x?",
  "a5": "View the v2.0.3 release",
  "downloadTitle": "Ready for your next session.",
  "downloadNote": "Portable ZIP for Windows 11 · Free and open source · GPL-3.0",
  "changelog": "Changelog",
  "basedOn": "Built with contributions from",
  "top": "Back to top"
};

const labels = {
  nav: "Product menu",
  lang: "Language",
  preview: "City driving frame rate comparison",
  compare: "Divider between 30 fps and 60 fps",
  tabs: "Select an app screen"
};
const captions = {
  "pro-mode": ["프레임 생성 방식과 품질을 고르고, 프레임률과 지연을 실시간으로 확인할 수 있습니다.", "shotProNote"],
  home: ["자동 연결을 누르거나 캡처 카드, 영상 형식, 오디오 입력을 직접 선택할 수 있습니다.", "shotHomeNote"],
  "file-conversion": ["기존 영상을 대기열에 넣고 VFG나 DLSS 프레임 생성으로 내보낼 수 있습니다.", "shotConvNote"],
  recording: ["녹화 형식과 품질, 오디오, 즉시 리플레이를 한 곳에서 설정할 수 있습니다.", "shotRecNote"]
};
const strings = [...document.querySelectorAll("[data-copy]")].map(element => ({
  element, ko: element.textContent, en: english[element.dataset.copy]
}));
const accessibleNames = [...document.querySelectorAll("[data-label]")].map(element => ({
  element, ko: element.getAttribute("aria-label"), en: labels[element.dataset.label]
}));
const languageButtons = [...document.querySelectorAll("[data-lang]")];
const tabs = [...document.querySelectorAll(".tab")];
const image = document.querySelector("#shot");
const caption = document.querySelector("#shot-caption");
const panel = document.querySelector("#shot-panel");
const video = document.querySelector("#preview");
const playback = document.querySelector("#playback");
const player = video.parentElement;
const comparison = document.querySelector("#compare-position");
const picture = document.querySelector("#compare-frame");
const pictureContext = picture.getContext("2d");
const motion = matchMedia("(prefers-reduced-motion: reduce)");
let language = "ko";
let activeTab = tabs[0];

function selectShot(tab, focus = false) {
  activeTab = tab;
  for (const candidate of tabs) {
    candidate.setAttribute("aria-selected", String(candidate === tab));
    candidate.tabIndex = candidate === tab ? 0 : -1;
  }
  const name = tab.dataset.shot;
  image.src = "img/" + language + "-" + name + ".webp";
  image.alt = "FrameDoubler · " + tab.textContent;
  const [korean, key] = captions[name];
  caption.textContent = language === "en" ? english[key] : korean;
  panel.setAttribute("aria-labelledby", tab.id);
  if (focus) tab.focus();
}

for (const tab of tabs) {
  tab.addEventListener("click", () => selectShot(tab));
  tab.addEventListener("keydown", event => {
    const index = tabs.indexOf(tab);
    const destinations = {
      ArrowRight: (index + 1) % tabs.length,
      ArrowDown: (index + 1) % tabs.length,
      ArrowLeft: (index + tabs.length - 1) % tabs.length,
      ArrowUp: (index + tabs.length - 1) % tabs.length,
      Home: 0,
      End: tabs.length - 1
    };
    const destination = destinations[event.key];
    if (!Number.isInteger(destination)) return;
    event.preventDefault();
    selectShot(tabs[destination], true);
  });
}

function updatePlaybackLabel() {
  const playing = !video.paused;
  playback.textContent = language === "en"
    ? english[playing ? "pause" : "play"]
    : playing ? "영상 일시정지" : "영상 재생";
}

function setLanguage(value) {
  language = value;
  document.documentElement.lang = value;
  document.title = value === "ko"
    ? "FrameDoubler · 콘솔 게임을 위한 실시간 프레임 생성"
    : "FrameDoubler · Real-time frame generation for console play";
  for (const {element, ko, en} of strings) element.textContent = value === "en" ? en : ko;
  for (const {element, ko, en} of accessibleNames) {
    element.setAttribute("aria-label", value === "en" ? en : ko);
  }
  for (const button of languageButtons) {
    button.setAttribute("aria-pressed", String(button.dataset.lang === value));
  }
  selectShot(activeTab);
  updatePlaybackLabel();
  updateComparisonLabel();
}

let savedLanguage;
try { savedLanguage = localStorage.getItem("fd-lang"); } catch {}
setLanguage(savedLanguage === "ko" || savedLanguage === "en"
  ? savedLanguage
  : navigator.language.toLowerCase().startsWith("ko") ? "ko" : "en");

for (const button of languageButtons) {
  button.addEventListener("click", () => {
    setLanguage(button.dataset.lang);
    try { localStorage.setItem("fd-lang", language); } catch {}
  });
}

function updateComparisonLabel() {
  const left = comparison.valueAsNumber;
  const right = 100 - left;
  comparison.setAttribute("aria-valuetext", language === "ko"
    ? "30fps " + left + "% · 60fps " + right + "%"
    : left + "% at 30 fps · " + right + "% at 60 fps");
}

function drawComparison() {
  if (video.readyState < HTMLMediaElement.HAVE_CURRENT_DATA) return;
  const left = Math.round(picture.width * comparison.valueAsNumber / 100);
  const right = picture.width - left;
  const sourceWidth = video.videoWidth / 2;
  const sourceCut = sourceWidth * left / picture.width;
  if (left > 0) {
    pictureContext.drawImage(video, 0, 0, sourceCut, video.videoHeight, 0, 0, left, picture.height);
  }
  if (right > 0) {
    pictureContext.drawImage(video, sourceWidth + sourceCut, 0, sourceWidth - sourceCut, video.videoHeight, left, 0, right, picture.height);
  }
}

if (pictureContext) {
  const frameCallback = video.requestVideoFrameCallback?.bind(video) ?? requestAnimationFrame;
  let rendering = false;
  function drawWhilePlaying() {
    drawComparison();
    rendering = !video.paused && !video.ended;
    if (rendering) frameCallback(drawWhilePlaying);
  }
  video.addEventListener("playing", () => {
    if (!rendering) drawWhilePlaying();
  });
  video.addEventListener("loadeddata", drawComparison);
  video.addEventListener("seeked", drawComparison);
  comparison.addEventListener("input", () => {
    player.style.setProperty("--split", comparison.value + "%");
    updateComparisonLabel();
    drawComparison();
  });
  player.classList.add("is-interactive");
  video.setAttribute("aria-hidden", "true");
  picture.hidden = false;
  comparison.hidden = false;
  document.querySelector(".compare-divider").hidden = false;
}

playback.hidden = false;
video.controls = false;
playback.addEventListener("click", () => {
  if (video.paused) video.play().catch(() => {});
  else video.pause();
});
video.addEventListener("play", updatePlaybackLabel);
video.addEventListener("pause", updatePlaybackLabel);
video.addEventListener("error", () => { playback.hidden = true; });
motion.addEventListener("change", () => {
  if (motion.matches) video.pause();
});
if (!motion.matches) video.play().catch(() => {});

const menu = document.querySelector(".primary-nav");
const groups = [...menu.querySelectorAll(".nav-group")];
for (const group of groups) {
  group.addEventListener("toggle", () => {
    if (group.open) {
      for (const other of groups) {
        if (other !== group) other.open = false;
      }
    }
  });
}
document.addEventListener("click", event => {
  if (!event.target.closest(".nav-group") || event.target.closest(".submenu a")) {
    for (const group of groups) {
      if (!group.open) continue;
      if (group.contains(document.activeElement) && event.target.closest(".submenu a")) {
        group.querySelector("summary").focus({preventScroll: true});
      }
      group.open = false;
    }
  }
});
document.addEventListener("keydown", event => {
  if (event.key !== "Escape") return;
  const group = groups.find(candidate => candidate.open);
  if (!group) return;
  group.open = false;
  group.querySelector("summary").focus({preventScroll: true});
});

const anchors = [...menu.querySelectorAll("a[href^='#']")].map(link => ({
  link,
  section: document.querySelector(link.hash),
  group: link.closest(".nav-group")
})).sort((a, b) => a.section.compareDocumentPosition(b.section) & Node.DOCUMENT_POSITION_FOLLOWING ? -1 : 1);
const masthead = document.querySelector(".masthead");
let current;
let navFrame = 0;
function updateNavigation() {
  navFrame = 0;
  const edge = masthead.offsetHeight + 42;
  let active = anchors[0];
  for (const anchor of anchors) {
    if (anchor.section.getBoundingClientRect().top <= edge) active = anchor;
  }
  if (current === active) return;
  if (current) {
    current.link.removeAttribute("aria-current");
    current.group?.classList.remove("is-current");
  }
  active.link.setAttribute("aria-current", "location");
  active.group?.classList.add("is-current");
  current = active;
}
function scheduleNavigationUpdate() {
  if (!navFrame) navFrame = requestAnimationFrame(updateNavigation);
}
addEventListener("scroll", scheduleNavigationUpdate, {passive: true});
addEventListener("resize", scheduleNavigationUpdate);
scheduleNavigationUpdate();
