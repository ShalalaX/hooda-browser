<p align="center">
  <img src="logo/png/hooda-logo-on-light.png" alt="Hooda" height="84" />
</p>

# Hooda

**Hooda** is an independent, open-source C++17 web browser and rendering engine continuing KDE's **KHTML** on **Qt 6** with **QuickJS-ng** — built with **zero Gecko, zero WebKit, zero Chromium/Blink, and zero KDE Frameworks**.

Named after Shannon, a dog better known at home as Hooda. Her silhouette is the icon, and her markings set the colours.

> **Current Release:** `v0.3.0` — native Windows x64 (`Hooda.exe` + NSIS setup installer) and macOS Apple Silicon (`Hooda.app` + `.dmg`), featuring native CSS Grid, Flexbox, Custom Properties (`var()`), `calc()`, shadows/gradients/transforms/`object-fit`, a CSS Compat Translator, Chrome & Firefox WebExtensions (MV2/MV3), Private Windows, and ES2023+/ES2024 JavaScript.

---

## Highlights in `v0.3.0`

- **Hooda Brand & Interface (`app/`)**:
  - Top **Bandana teal (`#12A5A1`)** tab strip, **Blaze white (`#FFFFFF`)** active tab & toolbar, **Sand (`#F4EDE4`)** omnibox, and **Mask (`#1B1513`)** dark theme.
  - **New tab page (`about:hooda`)** with drawn wordmark, search bar, and Shannon's silhouette rising from the bottom-right edge.
  - **Private windows (`File → New private window` / `--private` / `about:private`)** in warm black (`#1B1513`) with Shannon's fawn-coat icon, an isolated ephemeral network manager & in-memory cookie jar, in-memory `localStorage`, and private tabs hidden from extensions.
  - **GPU hardware acceleration (`app/GpuAccel.*`)** supporting **AMD**, **Intel**, **NVIDIA**, and **Apple** GPUs via Qt 6 OpenGL viewports with automatic fallback to Qt's native CPU rasterizer when unavailable.
  - **In-tab Settings (`about:settings`)** with Appearance, Home and new tabs, Search engine, Engine and JavaScript (including GPU hardware acceleration), Privacy and data, Bookmarks, **Extensions**, **Developer**, and **About Hooda** (with GitHub Releases update checking).
  - **Security hardening**: Same-Origin Policy & CORS enforcement for `fetch()`/`XMLHttpRequest`, forbidden request header filtering, `Set-Cookie` stripping, HSTS (`setStrictTransportSecurityEnabled`), `KUrlAuthorized` remote-to-local blocking, isolated QuickJS contexts for extension content scripts, HTTPS-only trusted store extension installs with pre-install permission review, and ZIP bomb extraction limits.
  - **Developer tools** drawer (`Ctrl+Alt+I` / `Cmd+Option+I`) with live ES2023+ Console REPL and Page source viewer.
- **Modern CSS Layout & Visual Rendering (`src/css/`, `src/rendering/`)**:
  - **CSS Custom Properties** (`--var`, nested `var(--name, fallback)`, cycle guards, `getComputedStyle`).
  - **CSS Math Functions** (`calc()`, `min()`, `max()`, `clamp()` including mixed `% + px`).
  - **CSS Flexbox (`RenderFlex`)**: `flex-direction`, `flex-wrap`, `justify-content`, `align-items`/`self`/`content`, `flex-grow`/`shrink`/`basis`, `order`, `gap`, auto margins, and inline blockification.
  - **CSS Grid (`RenderGrid`)**: `grid-template-columns`/`rows`, `fr` units, `repeat(N / auto-fill / auto-fit, ...)`, `minmax()`, `grid-column`/`row` spans, `grid-auto-flow`, `gap`, `justify-items`/`self`, `place-items`/`content`.
  - **Modern Visual Pack**: multi-layer outset & inset `box-shadow` with `border-radius`, `linear-gradient()` & `radial-gradient()`, `object-fit` (`fill`, `contain`, `cover`, `none`, `scale-down`) & `object-position` with rounded image clipping, and 2D `transform` (`translate`, `scale`, `rotate`, `transform-origin`).
  - **Hooda CSS Compat Translator (`src/css/css_compat_translator.*`)**: translates `@layer`, `@supports`, logical properties (`inset`, `margin-inline`, `padding-inline`, `inline-size`, `block-size`), vendor prefixes, CSS Color 4 (`#rrggbbaa`, `rgb(r g b / a)`), viewport units, and `:where()`/`:is()`.
- **Hooda WebExtensions Engine v1 (`neonexus/extensions/`)**:
  - Runs Chrome & Firefox **MV2 and MV3** extensions natively from unpacked folders or `.zip`, `.xpi`, and `.crx` packages (pure C++17 + `zlib` extractor).
  - Injects matching `content_scripts` CSS and JavaScript with dual **Chrome (callback) + Firefox (Promise)** `chrome.*` / `browser.*` APIs (`storage.local`/`sync`, `runtime`, `tabs`, `i18n`, `action`/`browserAction`).
  - Hooks `declarative_net_request` ad/tracker blocking directly into `KIO::TransferJob`.
  - Toolbar extension action buttons with floating `KHTMLPart` HTML popups and full management in `about:settings` → **Extensions**.
- **Modern JavaScript (`neonexus/js/` + `third_party/quickjs-ng/`)**:
  - ES6–ES2024 via MIT-licensed **QuickJS-ng** (zero V8, SpiderMonkey, or JSC): classes, private fields, `Promise`/`async`/`await`, `fetch()`, `XMLHttpRequest`, `URL`/`URLSearchParams`, `TextEncoder`/`TextDecoder`, `crypto.randomUUID()`, `localStorage`/`sessionStorage`, live DOM bindings, and `ConsoleHub`.

---

## Repository Layout

```text
.
├── app/                # Qt 6 desktop browser shell (BrowserWindow, SettingsPage, hooda.rc)
├── cmake/              # CMake engine, QuickJS-ng, and legacy KJS modules
├── docs/               # Architecture & roadmap documentation
├── logo/               # Official Hooda SVG/PNG icons, wordmarks, portraits, and hooda.ico
├── neonexus/
│   ├── compat/         # Zero-KF5 Qt 6 compatibility layer (KIO, KParts, KCookieServer, etc.)
│   ├── extensions/     # Hooda WebExtensions Engine v1 (MV2/MV3, .zip/.xpi/.crx)
│   ├── js/             # NexusJS (QuickJS-ng ES2023+ runtime & DOM/WebExtension bindings)
│   └── resources.qrc   # Embedded user-agent stylesheets & Hooda brand PNG assets
├── packaging/windows/  # NSIS Windows x64 installer script (Hooda-0.3.0-win64-setup.exe)
├── scripts/            # macOS .dmg packaging script (package_dmg.sh)
├── src/                # KHTML HTML/DOM/CSS/Flex/Grid/SVG/image rendering engine
└── third_party/        # QuickJS-ng (MIT) and legacy KJS fallback
```

---

## Building on Windows (MSYS2 UCRT64)

```bash
pacman -S --needed perl gperf \
  mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-5compat \
  mingw-w64-ucrt-x86_64-libpng mingw-w64-ucrt-x86_64-libjpeg-turbo \
  mingw-w64-ucrt-x86_64-giflib mingw-w64-ucrt-x86_64-zlib \
  mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-libsystre

cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=/ucrt64
cmake --build build --target neo-nexus

# Run all 12 automated engine, layout, visual, and WebExtensions self-tests
QT_PLUGIN_PATH=/ucrt64/share/qt6/plugins QT_QPA_PLATFORM=offscreen ./build/app/Hooda.exe --self-test
```

## Building on macOS (Apple Silicon)

Install only the minimal Qt 6 base modules (**never** install `qt` / `qtwebengine`):

```bash
brew install cmake ninja qtbase qt5compat libpng jpeg-turbo giflib openssl gperf

cmake -B build -G Ninja \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase);$(brew --prefix qt5compat)"
ninja -C build neo-nexus

# Run automated self-test
QT_QPA_PLATFORM=offscreen "./build/app/Hooda.app/Contents/MacOS/Hooda" --self-test

# Build standalone ad-hoc signed Hooda-0.3.0-arm64.dmg (not Apple-notarized)
./scripts/package_dmg.sh
```

## Release Signing & Checksums

- **Windows (`Hooda-0.3.0-win64-setup.exe`)**: currently **unsigned** (Windows SmartScreen may display an unknown-publisher warning until a code-signing certificate is added).
- **macOS (`Hooda-0.3.0-arm64.dmg`)**: **ad-hoc signed only** (not notarized with an Apple Developer ID; right-click → Open on first launch if Gatekeeper prompts).
- **SHA-256 verification**: each release publishes `SHA256SUMS-win64.txt` and `SHA256SUMS-macos-arm64.txt` alongside the installers so downloads can be verified before running (`certutil -hashfile Hooda-0.3.0-win64-setup.exe SHA256` on Windows or `shasum -a 256 -c SHA256SUMS-macos-arm64.txt` on macOS).

---

## Roadmap

1. **Phase 1 — Standalone Qt 6 & Zero-KF5 Bringup** *(Complete — `v0.1.0`)*
2. **Phase 2 — QuickJS-ng ES2023+ Runtime & In-Tab Settings** *(Complete — `v0.2.0`)*
3. **Phase 3 — Modern CSS (`var()`, `calc()`, Flexbox, Grid, Visual Pack), WebExtensions v1 & Hooda Brand v2.0** *(Complete — `v0.3.0`)*
4. **Phase 4 — Multi-Process Renderer Isolation, Sandboxing & Expanded Web APIs** *(Next — `v0.4.0`)*

See [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for full details.

---

## License

Hooda inherits the **GNU LGPL v2+** license from KDE's KHTML and KJS (see [COPYING.LIB](COPYING.LIB) and [COPYING.LGPL-2](COPYING.LGPL-2)). Original Hooda additions follow **LGPL-2.0-or-later** unless otherwise noted.
