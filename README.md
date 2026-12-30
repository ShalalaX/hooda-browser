# Neo Nexus

**Neo Nexus** is an independent, open-source C++17 web browser engine and native macOS desktop browser continuing the legacy of KDE's **KHTML** and **KJS**—running natively on **Qt 6** with **zero Gecko, zero Chromium/Blink, and zero KDE Frameworks**.

> **Status:** Active early prototype (`v0.1.0`) — builds and runs natively on macOS (Apple Silicon `arm64`), renders real-world websites, supports interactive web forms, tabbed browsing, and a persistent Settings dialog, and packages into a standalone signed `.dmg`.

---

## Why Neo Nexus?

Nearly every mainstream browser today relies on Chromium/Blink or Gecko (or WebKit, which itself originally forked from KHTML in 2001). Neo Nexus explores picking up the original **KHTML** (`kf5`) and **KJS** (`kf5`) C++ codebases directly, stripping out KDE Frameworks 5 dependencies, porting to Qt 6, and incrementally modernizing the engine from the ground up.

---

## What Works Today (`v0.1.0`)

- **Independent Rendering Engine (`libneonexus_engine.a`)**: All 345 KHTML HTML, DOM, CSS, SVG, and image-decoding translation units compiled natively in C++17 on Qt 6 (Apple Silicon `arm64`), with embedded user-agent stylesheets (`html4.css`, `quirks.css`, `presentational.css`).
- **Standalone JavaScript Engine (`libneonexus_kjs.a`)**: Vendored KJS + WTF (`third_party/kjs/`) patched for Apple Silicon (`WTF_PLATFORM_ARM64`), supporting baseline DOM scripting.
- **Zero-KF5 Qt 6 Platform Layer (`neonexus/compat/`)**:
  - `KIO::TransferJob` implemented over `QNetworkAccessManager` (HTTPS/TLS, redirects, `GET`/`POST`, `Accept`/`Accept-Language` headers, and built-in error pages).
  - `KCookieServer` backed by a shared `QNetworkCookieJar`.
  - Pure Qt 6 replacements/shims for `KParts`, `KConfig`, `KLocalizedString`, `KMessageBox`, `KLineEdit`/`KTextEdit`, `KCompletionBox`, and optional stubs for `KWallet`/`Sonnet`/`Phonon`.
- **Desktop Browser Shell (`app/Neo Nexus.app`)**:
  - Multi-tab browsing, back/forward history, reload/stop, progress bar, hover URL status bar, and a toggleable **Page Source / DOM** inspector dock.
  - **Smart Address & Search Bar**: Automatically distinguishes URLs, `about:` pages, local files, and search queries.
  - **Persistent Settings Dialog (`⚙ Settings` / `Cmd+,`)**: Configure Startup/Home page, New Tab behavior (Welcome / Blank / Custom URL), Default Search Engine (*DuckDuckGo Fast HTML*, *Bing*, *Wikipedia*, *Google*, *DuckDuckGo JS*, *Brave Search*, or *Custom `%s`*), JavaScript toggle, auto-load images, default page zoom, and one-click cookie clearing.
  - **Interactive Form Inputs & macOS Dark Mode Support**: Redirected `<input>`, `<textarea>`, `<select>`, and `<button>` controls handle mouse-click focus, typing, Backspace, and form submission with a standard light web palette so inputs never render black-on-black in macOS Dark Mode.
  - **Headless Testing & Rendering**: Built-in `--self-test` and `--render-png <file> [url]` CLI flags for automated verification.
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

1. **Phase 1 — Standalone Qt 6 & Zero-KF5 Bringup** *(Complete)*
2. **Phase 2 — Modern JavaScript Engine (`QuickJS-ng`)** *(Next)*
3. **Phase 3 — Modern CSS (`var()`, Flexbox, Grid) & HTML5**
4. **Phase 4 — Multi-Process Architecture & OS Sandboxing**

Read the full plan in [docs/ROADMAP.md](docs/ROADMAP.md).

---

## License

Neo Nexus inherits the **GNU LGPL v2+** license from KDE's KHTML and KJS (see [COPYING.LIB](COPYING.LIB) and [COPYING.LGPL-2](COPYING.LGPL-2)). Original Neo Nexus additions follow **LGPL-2.0-or-later** unless otherwise noted.
