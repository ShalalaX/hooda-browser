# Hooda Engineering Roadmap

Hooda continues **KHTML** as a standalone, independent C++17 web browser and rendering engine on **Qt 6** with **QuickJS-ng**, without Gecko, WebKit, Chromium/Blink, or KDE Frameworks dependencies.

---

## Phase 1 — Standalone Qt 6 & Zero-KF5 Bringup (Complete — `v0.1.0`)

- [x] Decouple KHTML (`kf5`) and KJS (`kf5`) from KDE Frameworks 5 with Qt 6 compat layer (`neonexus/compat/`)
- [x] Pure Qt 6 networking (`KIO::TransferJob` → `QNetworkAccessManager`), cookies (`QNetworkCookieJar`), embedded user-agent stylesheets (`resources.qrc`), and redirected form controls
- [x] Standalone desktop browser shell (`app/`) and signed macOS `.dmg` packaging (`scripts/package_dmg.sh`)

---

## Phase 2 — Modern JavaScript Engine (QuickJS-ng) & In-Tab Settings (Complete — `v0.2.0`)

- [x] Integrate MIT-licensed **QuickJS-ng** (ES6–ES2024) as `libneonexus_quickjs.a`
- [x] Implement `NexusJSRuntime` with live DOM bindings, `Promise`/`async`/`await`, `fetch()`, `XMLHttpRequest`, `URL`/`URLSearchParams`, `TextEncoder`/`TextDecoder`, `crypto.randomUUID()`, `localStorage`/`sessionStorage`, timers, and `ConsoleHub`
- [x] Build in-tab Settings (`about:settings`), Bookmarks Bar, Developer tools console REPL, and Windows x64 NSIS installer workflow

---

## Phase 3 — Modern CSS, Visual Rendering, WebExtensions v1 & Hooda Brand (Complete — `v0.3.0`)

- [x] **CSS Custom Properties** (`--var` declarations, nested `var(--name, fallback)`, cycle detection, `getComputedStyle`)
- [x] **CSS Math** (`calc()`, `min()`, `max()`, `clamp()`, mixed `% + px` `LengthType::Calculated`)
- [x] **CSS Flexbox** (`RenderFlex`: grow/shrink/basis, wrap, gap, justify-content, align-items/self/content, order, reverse, auto margins, inline blockification)
- [x] **CSS Grid** (`RenderGrid`: `grid-template-columns`/`rows`, `fr`, `repeat()`, `auto-fill`/`auto-fit`, `minmax()`, col/row spans, `gap`, `justify-items`/`self`, `place-items`/`content`)
- [x] **Modern Visual Rendering Pack**: outset & inset `box-shadow`, `linear-gradient()` & `radial-gradient()`, `object-fit` & `object-position` with `border-radius` image clipping, and 2D `transform` & `transform-origin`
- [x] **Hooda CSS Compat Translator** (`@layer`, `@supports`, logical properties, vendor prefixes, CSS Color 4, viewport units, `:where()`/`:is()`)
- [x] **Hooda WebExtensions Engine v1** (`neonexus/extensions/`): Chrome & Firefox MV2/MV3 manifest parser, pure C++17+zlib `.zip`/`.xpi`/`.crx` extractor, CSS+JS content script injection, dual `chrome.*`/`browser.*` APIs, `declarativeNetRequest` KIO URL blocking, toolbar HTML popups, and `about:settings` Extensions Manager
- [x] **Hooda Brand Guidelines v2.0**: official `logo/` SVG/PNG/`hooda.ico` assets, Bandana teal tab strip & new tab page, Private window mode (`about:private`), redesigned error page, and About Hooda with Shannon's portrait

---

## Phase 4 — Multi-Process Architecture, Sandboxing & Expanded Web APIs (Next — `v0.4.0`)

- [ ] Expand JS Web APIs (`<script type="module">`, live `MutationObserver` callbacks, `Canvas2D` bindings, `WebSocket`, `FormData`)
- [ ] Split Browser Chrome UI process from isolated per-tab Renderer worker processes over typed IPC + shared-memory framebuffer
- [ ] Per-renderer OS sandboxing (Windows AppContainer / Restricted Token, macOS Seatbelt, Linux seccomp-bpf)
- [ ] Modern image & font codecs (WebP, AVIF, WOFF2) and HTML5 tree-builder modernization
