# Hooda Architecture

Hooda decouples KDE's **KHTML** from KDE Frameworks 5, adapts it to **Qt 6**, adds modern CSS layout and visual rendering, pairs it with **QuickJS-ng** (ES2023+/ES2024) and a native **Chrome/Firefox WebExtensions engine**, and wraps it in a Qt 6 desktop shell.

---

## High-Level Layers

```text
┌────────────────────────────────────────────────────────────────────┐
│  Hooda Desktop Shell (app/)                                        │
│  Top Tab Strip · Omnibox · Private Windows · Extensions Popups     │
│  In-Tab Settings (about:settings) · Developer Tools Console REPL   │
├────────────────────────────────────────────────────────────────────┤
│  KHTML Rendering Engine (src/)                                     │
│  HTML/XML Parser · DOM · CSS Cascade + Compat Translator           │
│  RenderBlock · RenderFlex · RenderGrid · Visual Pack · SVG         │
├──────────────────────────────┬─────────────────────────────────────┤
│  Qt 6 Compat & Extensions    │  JavaScript Runtime                 │
│  (neonexus/compat/, ext/)    │  (neonexus/js/ + third_party/)      │
│  KIO -> QNetworkAccessMgr    │  QuickJS-ng (ES6–ES2024, default)   │
│  qrc: / data: / DNR blocking │  Legacy KJS + WTF (optional)        │
│  WebExtensions MV2/MV3 (.crx │  chrome.* / browser.* API bridge    │
│  /.xpi/.zip/unpacked)        │                                     │
└──────────────────────────────┴─────────────────────────────────────┘
```

---

## 1. Zero-KF5 Compatibility Layer (`neonexus/compat/`)

- **Networking (`kio_qt6.cpp`):** `KIO::TransferJob` over `QNetworkAccessManager`, supporting HTTP(S), redirects, `file://`, `qrc:/`, `data:`, and `ExtensionManager::shouldBlockUrl()` (`declarativeNetRequest`) filtering.
- **Cookies (`kcookiejar_interface.h`):** Unifies HTTP cookies and `document.cookie` on `QNetworkCookieJar`.
- **Embedded Resources (`neonexus/resources.qrc`):** Bundles user-agent stylesheets (`html4.css`, `quirks.css`, `presentational.css`) and official Hooda PNG brand artwork directly into the executable.

---

## 2. Modern CSS & Rendering (`src/css/`, `src/rendering/`)

- **CSS Compat Translator (`css_compat_translator.{h,cpp}`):** Pre-normalizes modern web stylesheets (`@layer`, `@supports`, logical properties, vendor prefixes, CSS Color 4, viewport units, `:where()`/`:is()`) into KHTML-compatible CSS before parsing.
- **Custom Properties & Math (`css_calc.{h,cpp}`):** Two-pass cascade resolving `--*` custom properties, nested `var()` fallbacks, `calc()`, `min()`, `max()`, and `clamp()`.
- **Flexbox & Grid (`render_flex.{h,cpp}`, `render_grid.{h,cpp}`):** Native W3C Flexbox and CSS Grid layout engines backed by `RenderBox` override sizing hooks.
- **Visual Rendering (`css_modern_values.{h,cpp}`, `render_box.cpp`, `render_block.cpp`, `render_image.cpp`):** Outset/inset `box-shadow`, `linear-gradient()`/`radial-gradient()`, `object-fit`/`object-position` with rounded image clipping, and 2D CSS `transform`.

---

## 3. Hooda WebExtensions Engine v1 (`neonexus/extensions/`)

- **`ExtensionManager.{h,cpp}`:** Parses and normalizes Chrome & Firefox MV2/MV3 manifests, extracts `.zip`/`.xpi`/`.crx` archives natively in C++17 + `zlib`, injects matching CSS/JS content scripts into `KHTMLPart`, persists per-extension `storage.local`/`sync`, and evaluates `declarativeNetRequest` block rules inside `KIO::TransferJob`.
- **`NexusJSRuntime.cpp`:** Exposes `globalThis.__nnCreateExtensionApi(extId)` providing dual callback (Chrome) and Promise (Firefox) `chrome.*` / `browser.*` APIs.

---

## 4. Packaging

- **Windows x64:** `app/hooda.rc` embeds `logo/hooda.ico` into `Hooda.exe`; `.github/workflows/windows-release.yml` + `packaging/windows/installer.nsi` builds `Hooda-0.3.0-win64-setup.exe`.
- **macOS Apple Silicon:** `scripts/package_dmg.sh` bundles Qt 6 frameworks, writes `qt.conf`, strips `libqsvg*`, ad-hoc signs `Hooda.app`, and builds `Hooda-0.3.0-arm64.dmg`.
