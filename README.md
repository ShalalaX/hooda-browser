# Neo Nexus

**Neo Nexus** is an independent, open-source C++17 web browser engine and native macOS desktop browser continuing the legacy of KDE's **KHTML** and **KJS**—running natively on **Qt 6** with **zero Gecko, zero Chromium/Blink, and zero KDE Frameworks**.

> **Status:** Active prototype (`v0.2.0`) — builds and runs natively on macOS (Apple Silicon `arm64`), runs modern **ES2023+/ES2024 JavaScript (NexusJS / QuickJS-ng)**, features a redesigned modern browser UI with an in-tab Settings page (`about:settings`), Bookmarks Bar, and DevTools Console REPL, renders real websites, and packages into a standalone signed `.dmg`.

---

## Why Neo Nexus?

Nearly every mainstream browser today relies on Chromium/Blink or Gecko (or WebKit, which itself originally forked from KHTML in 2001). Neo Nexus explores picking up the original **KHTML** (`kf5`) and **KJS** (`kf5`) C++ codebases directly, stripping out KDE Frameworks 5 dependencies, porting to Qt 6, and incrementally modernizing the engine from the ground up.

---

## What Works Today (`v0.2.0`)

- **NexusCore Rendering Engine (`libneonexus_engine.a`)**: All 345 KHTML HTML, DOM, CSS, SVG, and image-decoding translation units compiled natively in C++17 on Qt 6 (Apple Silicon `arm64`), with embedded user-agent stylesheets (`html4.css`, `quirks.css`, `presentational.css`).
- **NexusJS Modern JavaScript Runtime (`neonexus/js/` + `third_party/quickjs-ng/`)**: Full **ES6–ES2024** support powered by MIT-licensed **QuickJS-ng** (zero V8, SpiderMonkey, or JavaScriptCore):
  - `let`/`const`, arrow functions, classes & private fields, destructuring, template literals, `Promise`, `async`/`await` microtask pumping, `Map`/`Set`, `Proxy`, `BigInt`.
  - Web APIs: `fetch()` & `XMLHttpRequest` over Qt 6 `QNetworkAccessManager`, `URL`/`URLSearchParams`, `TextEncoder`/`TextDecoder`, `atob`/`btoa`, `crypto.getRandomValues` & `crypto.randomUUID()`, `performance.now()`, `setTimeout`/`setInterval`/`requestAnimationFrame`, `localStorage`/`sessionStorage`, `console.*`, `location`, `navigator`, `Event`/`CustomEvent`.
  - Live DOM bindings: `document.getElementById`/`querySelector`/`querySelectorAll`/`createElement`, `innerHTML`/`textContent`, `classList`, live `style` & `dataset` Proxies, `addEventListener`/`removeEventListener`, inline event handlers, and form `.value`/`.checked`/`.click()`/`.submit()`.
  - Legacy KJS (`third_party/kjs/`) remains selectable in Settings for comparison.
- **Redesigned Modern Browser UI (`app/Neo Nexus.app`)**:
  - Sleek **Neo Nexus Dark**, **Crisp Light**, and **System** themes, rounded pill omnibox with HTTPS lock indicator & one-click Bookmark star (`☆`/`★`), toggleable **Bookmarks Bar**, and rounded tab strip.
  - **Modern In-Tab Settings Page (`about:settings` / `Cmd+,`)**: Sidebar-navigated preferences (*Appearance*, *Home & New Tabs*, *Search Engine*, *NexusJS & Engine*, *Privacy & Data*, *Bookmarks*, *About Neo Nexus*) with instant live auto-save.
  - **DevTools Drawer (`>_ DevTools` / `Cmd+Option+I`)**: Live color-coded JS Console + interactive **NexusJS ES2023+ REPL**, plus DOM/Source inspector.
  - **Interactive Form Inputs & macOS Dark Mode Support**: Redirected `<input>`, `<textarea>`, `<select>`, and `<button>` controls handle mouse-click focus, typing, Backspace, and form submission cleanly.
  - **Headless Testing & Rendering**: Built-in `--self-test`, `--render-png`, and `--render-window-png` CLI flags.
- **Verified Live Sites**: Tested end-to-end with rendered screenshots on **DuckDuckGo (Fast HTML)**, **Wikipedia** (articles, images, and search redirects), **Bing Search**, **Hacker News**, **Example.com**, and **Google's homepage**.

---

## Known Limitations (Work in Progress)

- **Modern JavaScript (ES6–ES2024):** KJS is a legacy ES3/ES5 engine. Sites that require modern JS challenges or SPA hydration (such as Google Search results `/search`, modern React/Svelte apps, or JS-gated pages) will not fully execute until **Phase 2 (QuickJS-ng)** lands. Use **DuckDuckGo (Fast HTML)**, **Bing**, or **Wikipedia** in **Settings → Search** for full web search today.
- **Modern CSS Layout:** KHTML predates CSS Flexbox, CSS Grid, and CSS Custom Properties (`var(--...)`), which are scheduled for **Phase 3**.
- **Single-Process Architecture:** Tabs currently share a single browser process; multi-process isolation is planned for **Phase 4**.

---

## Repository Layout

```text
.
├── app/                # Qt 6 desktop browser shell (BrowserWindow, Settings, SettingsDialog, macOS bundle)
├── cmake/              # CMake helper modules
├── docs/               # Engineering roadmap & architecture notes
├── neonexus/           # Zero-KF5 Qt 6 compatibility/platform layer + embedded CSS resources
├── scripts/            # macOS .dmg packaging script (package_dmg.sh)
├── src/                # KHTML rendering, DOM, CSS, HTML, SVG, and image-loading engine
├── tests/              # Local HTML/CSS/JS smoke test pages
└── third_party/kjs/    # Vendored KJS + WTF JavaScript engine (patched for arm64)
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [docs/ROADMAP.md](docs/ROADMAP.md) for deeper technical details and upcoming phases.

---

## Building on macOS (Apple Silicon)

### Prerequisites

Install only the minimal Qt 6 base modules (**do not** install `qt` / `qtwebengine`):

```bash
brew install cmake ninja qtbase qt5compat libpng jpeg-turbo giflib openssl gperf
```

### Configure & Build

```bash
cmake -B build -G Ninja \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase);$(brew --prefix qt5compat)"
ninja -C build neo-nexus
```

### Run & Test

```bash
# Launch the desktop browser
open "build/app/Neo Nexus.app"

# Run automated input focus, typing, and settings self-test
QT_QPA_PLATFORM=offscreen "./build/app/Neo Nexus.app/Contents/MacOS/Neo Nexus" --self-test

# Render a page headlessly to PNG
QT_QPA_PLATFORM=offscreen "./build/app/Neo Nexus.app/Contents/MacOS/Neo Nexus" \
  --render-png /tmp/preview.png "https://news.ycombinator.com"
```

### Build a Standalone `.dmg` Installer

```bash
./scripts/package_dmg.sh
```

Produces a self-contained, ad-hoc signed `NeoNexus-0.1.0-arm64.dmg` bundling all required Qt 6 frameworks and plugins.

---

## Roadmap Snapshot

1. **Phase 1 — Standalone Qt 6 & Zero-KF5 Bringup** *(Complete — `v0.1.0`)*
2. **Phase 2 — NexusJS Modern JavaScript (`QuickJS-ng` ES2023+) & Modern UI/Settings** *(Complete — `v0.2.0`)*
3. **Phase 3 — Modern CSS (`var()`, `calc()`, Flexbox, Grid) & HTML5** *(Next)*
4. **Phase 4 — Multi-Process Tabs & OS Sandboxing over IPC**

Read the full plan in [docs/ROADMAP.md](docs/ROADMAP.md).

---

## License

Neo Nexus inherits the **GNU LGPL v2+** license from KDE's KHTML and KJS (see [COPYING.LIB](COPYING.LIB) and [COPYING.LGPL-2](COPYING.LGPL-2)). Original Neo Nexus additions follow **LGPL-2.0-or-later** unless otherwise noted.
