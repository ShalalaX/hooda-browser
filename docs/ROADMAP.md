# Neo Nexus Engineering Roadmap

Neo Nexus continues **KHTML** as a standalone, independent C++17 web browser engine without Gecko, Chromium/Blink, or KDE Frameworks dependencies.

---

## Phase 1 — Standalone Qt 6 & Zero-KF5 Bringup (Complete)

**Goal:** Compile and run a standalone **Neo Nexus** desktop browser on macOS (Apple Silicon) rendering real HTML, CSS, SVG, forms, and baseline JS using pure Qt 6.

- [x] Branch KHTML (`kf5`) and vendor KJS (`kf5`) with Apple Silicon (`WTF_PLATFORM_ARM64`) support
- [x] Build `libneonexus_kjs.a` + `wtf/` standalone (zero ECM / KF5)
- [x] Create `neonexus/compat/` decoupling layer replacing KF5 modules:
  - `KIO::TransferJob` → `QNetworkAccessManager` (`neonexus/compat/kio_qt6.cpp`) with HTTPS/TLS, redirect handling, `GET`/`POST`, and clean abort lifecycle
  - `KConfig` / `KSharedConfig` → lightweight compat config (`neonexus/compat/kconfig.h`)
  - `KLocalizedString` (`i18n`, `i18nc`, `i18np`) → header-only Qt string formatting shim
  - `KParts` / `KXmlGui` / `KActionCollection` → pure Qt 6 `QObject` / `QAction`
  - `KMessageBox` / `KDialog` → `QMessageBox` / `QDialog`
  - `KCookieServer` → shared `QNetworkCookieJar` (`neonexus/compat/kcookiejar_interface.h`)
  - `KLineEdit` / `KTextEdit` / `KCompletionBox` → Qt 6 widget shims with proper popup flags
  - `KWallet` / `Sonnet` / `Phonon` / `KWindowSystem` → clean optional stubs
- [x] Port Qt 5 APIs in `src/` to Qt 6 (`Qt6::Core5Compat`, `QMatrix` → `QTransform`, `QFontMetrics::horizontalAdvance`, `QRegularExpression`, `QElapsedTimer`, `QPointer`, Qt 6 `QWheelEvent`/`QMouseEvent`, embedded user-agent stylesheets via `neonexus/resources.qrc`)
- [x] Fix Qt 6 redirected form controls (`<input>`, `<textarea>`, `<select>`, `<button>`): mouse-click focus transfer, keyboard dispatch & immediate repaint, macOS Dark Mode light web palette, null-clipboard guard, and `POST`→`GET` argument reset
- [x] Fix external stylesheet relayout scheduling (`DocumentImpl::updateStyleSelector()`) and add built-in fallback HTML error page
- [x] Build `app/Neo Nexus.app` desktop browser shell (tabs, smart URL/search bar, persistent `Settings` dialog, macOS shortcuts, page source inspector, `--self-test`, `--render-png`)
- [x] Package standalone signed macOS installer (`scripts/package_dmg.sh`)
- [x] Verify end-to-end live rendering on DuckDuckGo (Fast HTML), Wikipedia, Bing, Hacker News, and Google homepage

---

## Phase 2 — Modern JavaScript Engine (NexusJS / QuickJS-ng) & Modern UI (Complete — `v0.2.0`)

**Goal:** Execute modern ES2023+/ES2024 JavaScript natively with zero V8/SpiderMonkey/JSC and deliver a modern browser shell & Settings UI.

- [x] Integrate **QuickJS-ng** (MIT C, ES2023+/ES2024) as `libneonexus_quickjs.a`
- [x] Build **NexusJS** (`neonexus/js/NexusJSRuntime.{h,cpp}`) wired into `KJSProxy` with live toggle vs legacy KJS
- [x] Implement core Web APIs & live DOM bindings (`document`, `Element`, `querySelector`/`All`, `innerHTML`, `classList`, `style`/`dataset` Proxies, `addEventListener`, `fetch()`, `XMLHttpRequest`, `URL`/`URLSearchParams`, `TextEncoder`/`TextDecoder`, `crypto.randomUUID()`, `localStorage`/`sessionStorage`, `setTimeout`/`setInterval`/`requestAnimationFrame`, `Promise` microtask pumping, `console.*`)
- [x] Redesign Neo Nexus desktop UI (Dark/Light/System themes, pill omnibox with HTTPS lock & bookmark star, Bookmarks Bar, modern sidebar-navigated in-tab Settings page `about:settings`, and DevTools Console REPL `Cmd+Option+I`)
- [ ] Expand Web API coverage (`Canvas2D` bindings in NexusJS, `MutationObserver` live callbacks, ES Modules `<script type="module">`, `WebSocket`)

---

## Phase 3 — Modern CSS & HTML5 *(Next)*

**Goal:** Bring layout, styling, and parsing into the modern web era.

- [ ] **CSS Custom Properties** (`--var` / `var()`) and `calc()`
- [ ] **CSS Flexbox** (`display: flex` / `inline-flex`) in `src/rendering/`
- [ ] **CSS Grid** (`display: grid`)
- [ ] **HTML5 Parsing & Semantics** (`<main>`, `<section>`, `<nav>`, `<article>`, `<template>`, HTML5 tree-builder compliance)
- [ ] **Modern Image & Font Formats:** WebP (`libwebp`), AVIF, WOFF2, modern `@font-face`
- [ ] **Modern Networking & Security:** HTTP/2 & HTTP/3 tuning, modern Cookie `SameSite`, CORS, CSP, and referrer policies

---

## Phase 4 — Multi-Process Architecture & Sandboxing

**Goal:** Security isolation and tab crash resilience.

- [ ] Split Browser UI Chrome process from Web Content Renderer processes
- [ ] Shared-memory paint surface + typed IPC message channel
- [ ] Per-renderer OS sandboxing (macOS Seatbelt / App Sandbox; Linux seccomp-bpf)
- [ ] Cross-platform Linux & Windows builds alongside macOS
