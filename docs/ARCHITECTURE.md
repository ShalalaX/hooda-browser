# Neo Nexus Architecture

This document explains how Neo Nexus decouples KDE's **KHTML** and **KJS** from KDE Frameworks 5, adapts them to **Qt 6**, and structures the browser shell for future engine upgrades.

---

## High-Level Layers

```text
┌────────────────────────────────────────────────────────────────┐
│  Desktop Browser Shell (app/)                                  │
│  BrowserWindow · Tabs · Smart URL/Search Bar · SettingsDialog  │
├────────────────────────────────────────────────────────────────┤
│  KHTML Rendering Engine (src/)                                 │
│  HTML/XML Parser · DOM · CSS Cascade · Layout/RenderTree · SVG │
├──────────────────────────────┬─────────────────────────────────┤
│  Qt 6 Compat Layer           │  JavaScript Engine              │
│  (neonexus/compat/)          │  (third_party/kjs/ -> Phase 2)  │
│  KIO -> QNetworkAccessMgr    │  KJS + WTF (ES3/ES5 baseline)   │
│  KCookieServer -> CookieJar  │  Next: QuickJS-ng (ES2023+)     │
│  KParts / KConfig / Widgets  │                                 │
└──────────────────────────────┴─────────────────────────────────┘
```

---

## 1. Zero-KF5 Compatibility Layer (`neonexus/compat/`)

Original KHTML depended on over a dozen KDE Frameworks 5 libraries (`KIO`, `KParts`, `KConfig`, `KXmlGui`, `KIconThemes`, `KI18n`, `KWidgetsAddons`, `KCompletion`, `KWallet`, `Sonnet`, `Phonon`, `KGlobalAccel`, `KWindowSystem`).

Rather than rewriting thousands of call sites across KHTML's internals all at once, Neo Nexus introduces a thin header/source shim layer under `neonexus/compat/` wired directly to Qt 6:

- **Networking (`neonexus/compat/kio_qt6.cpp`, `kio/job.h`, `kio/jobclasses.h`):**
  - Implements `KIO::TransferJob` and `KIO::StoredTransferJob` over a shared `QNetworkAccessManager`.
  - Handles local `file://` reads, HTTPS `GET`/`POST`, `3xx` redirects (suppressing intermediate redirect headers/bodies while emitting `redirection()`), MIME/charset parsing, custom headers, and clean abort/disconnect teardown.
- **Cookies (`neonexus/compat/kcookiejar_interface.h`):**
  - Maps `org::kde::KCookieServer` (`findDOMCookies`, `addCookies`) directly onto `QNetworkAccessManager::cookieJar()`, unifying HTTP cookies and `document.cookie` without D-Bus.
- **Embedded User-Agent Stylesheets (`neonexus/resources.qrc`):**
  - Bundles KHTML's default stylesheets (`html4.css`, `quirks.css`, `presentational.css`) into the binary via Qt resources (`Q_INIT_RESOURCE(resources)`), removing any runtime dependency on installed KDE data files.
- **UI & Utility Shims:**
  - `KParts::ReadOnlyPart` / `BrowserExtension` → lightweight Qt 6 `QObject` classes preserving KHTML's navigation, progress, and `openUrlRequest` signals.
  - `KLineEdit`, `KTextEdit`, `KComboBox`, `KCompletionBox` → thin wrappers around Qt 6 widgets (`KCompletionBox` explicitly uses `Qt::Popup | Qt::FramelessWindowHint` and starts hidden so it never obscures redirected `<input>` fields).

---

## 2. Qt 6 Engine Adaptations (`src/`)

Key fixes made to run KHTML smoothly on Qt 6 / macOS Apple Silicon:

- **Redirected Form Controls (`src/khtmlview.cpp`, `src/xml/dom_docimpl.cpp`, `src/rendering/render_replaced.cpp`):**
  - KHTML paints `<input>` and `<textarea>` as offscreen "redirected" Qt widgets (`m_kwp->setIsRedirected(true)`).
  - Clicking inside `KHTMLView` transfers Qt keyboard focus out of the browser's URL bar to `KHTMLView`.
  - Focusing a redirected widget keeps Qt focus on `KHTMLView` (since Qt 6 ignores `setFocus()` on hidden widgets) and routes `KEYPRESS_EVENT`/`KEYUP_EVENT` directly to `m_widget`, repainting immediately on focus, mouse, and key events.
- **macOS Dark Mode Web Palette (`src/misc/helper.cpp`, `src/rendering/render_replaced.cpp`):**
  - Resolves CSS system colors (`window`, `windowtext`, `buttonface`, `buttontext`) and default form-control `QPalette`s from a standard light web palette rather than `QApplication::palette()`, preventing black-on-black inputs when macOS Dark Mode is active.
- **Stylesheet Relayout & Error Pages (`src/xml/dom_docimpl.cpp`, `src/khtml_part.cpp`, `src/khtml_ext.cpp`):**
  - `DocumentImpl::updateStyleSelector()` explicitly calls `view()->scheduleRelayout()` once pending external stylesheets finish loading.
  - `KHTMLPart::htmlError()` falls back to a built-in styled HTML error page when KDE's external `error.html` template is absent.
  - `KHTMLPartBrowserExtension::updateEditActions()` guards against null `QApplication::clipboard()->mimeData()`.

---

## 3. Desktop Browser Shell (`app/`)

- **`app/BrowserWindow.{h,cpp}`:** Multi-tab `QMainWindow` managing per-tab `KHTMLPart` instances, per-tab history stacks, `POST`→`GET` argument resets, keyboard shortcuts, and a toggleable DOM/Source dock.
- **`app/Settings.{h,cpp}` & `app/SettingsDialog.{h,cpp}`:** `QSettings`-backed preferences store (startup page, new tab behavior, search engine presets + custom `%s` template, JS/image/zoom controls, cookie clearing) and smart address-bar resolver (`resolveAddressInput()`).
- **`app/main.cpp`:** Entry point supporting interactive GUI mode, `--self-test` (automated URL/search resolution + mouse-click & keyboard form input test), and `--render-png` (headless offscreen page screenshot).

---

## 4. macOS Packaging (`scripts/package_dmg.sh`)

- Copies `build/app/Neo Nexus.app` to a clean `/tmp` staging directory with `ditto --norsrc --noextattr` (avoiding FileProvider/iCloud extended attributes that break `codesign`).
- Runs `macdeployqt6` to bundle Qt 6 frameworks and plugins, writes `Contents/Resources/qt.conf` (`Prefix = ..`, `Plugins = PlugIns`), removes unneeded `qsvg` plugins (KHTML has its own SVG engine), ad-hoc signs with `codesign --force --deep --sign -`, verifies strict signatures, and builds a compressed `UDZO` `.dmg`.
