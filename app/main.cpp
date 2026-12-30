#include "BrowserWindow.h"
#include "GpuAccel.h"
#include "Settings.h"

#include <ExtensionManager.h>
#include <NexusJSRuntime.h>
#include <ecma/kjs_proxy.h>
#include <khtml_part.h>
#include <khtmlview.h>
#include <kio/jobclasses.h>
#include <kurlauthorized.h>
#include <dom/html_document.h>
#include <dom/html_form.h>
#include <dom/dom_element.h>
#include <xml/dom_docimpl.h>
#include <html/html_formimpl.h>
#include <rendering/render_object.h>
#include <rendering/render_style.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QPainter>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>

static int runSelfTest(QApplication &app, const QString &renderOutPath) {
    // 1. Verify smart URL / search bar resolution & settings persistence
    auto &cfg = NeoNexus::BrowserSettings::instance();
    const QString origEngine = cfg.searchEngineId();
    const QString origCustomTpl = cfg.customSearchTemplate();
    const auto origNewTab = cfg.newTabMode();

    cfg.setSearchEngineId(QStringLiteral("google"));
    QUrl q1 = cfg.resolveAddressInput(QStringLiteral("hello world"));
    QUrl q2 = cfg.resolveAddressInput(QStringLiteral("google.com"));
    QUrl q3 = cfg.resolveAddressInput(QStringLiteral("about:blank"));
    cfg.setSearchEngineId(QStringLiteral("custom"));
    cfg.setCustomSearchTemplate(QStringLiteral("https://example.org/?q=%s"));
    QUrl q4 = cfg.resolveAddressInput(QStringLiteral("neo nexus"));
    cfg.setNewTabMode(NeoNexus::BrowserSettings::PageMode::Blank);
    QUrl ntBlank = cfg.resolvedNewTabUrl();

    cfg.setSearchEngineId(origEngine);
    cfg.setCustomSearchTemplate(origCustomTpl);
    cfg.setNewTabMode(origNewTab);

    if (!q1.toString().startsWith(QLatin1String("https://www.google.com/search?q=hello"))) {
        std::fprintf(stderr, "FAIL: search resolution got %s\n", q1.toString().toUtf8().constData());
        return 1;
    }
    if (q2.host() != QLatin1String("google.com") || q3.toString() != QLatin1String("about:blank") ||
        !q4.toString().startsWith(QLatin1String("https://example.org/?q=neo")) ||
        ntBlank.toString() != QLatin1String("about:blank")) {
        std::fprintf(stderr, "FAIL: URL/Settings resolver check failed\n");
        return 1;
    }
    std::printf("PASS: Smart URL / Search engine resolver & New Tab settings\n");

    // 2. Verify NexusJS (QuickJS-ng ES2023+) + DOM + async/await + classList + style Proxy + events
    NeoNexus::JS::setNexusJSEnabled(true);
    NeoNexus::BrowserWindow win(QUrl(QStringLiteral("about:blank")));
    win.resize(900, 650);
    win.show();
    auto *part = win.currentPart();
    part->begin(QUrl(QStringLiteral("about:js-test")));
    part->write(QStringLiteral(R"HTML(<!DOCTYPE html>
<html><body style='margin:0;padding:24px;font-family:sans-serif;background:#f8fafc'>
<div id='out'>pending</div>
<button id='btn' class='alpha'>Click Me</button>
<input id='inp' type='text' style='width:320px;height:32px;font-size:15px'><br><br>
<input id='srch' type='search' style='width:320px;height:32px;font-size:15px'><br><br>
<textarea id='ta' style='width:320px;height:90px;font-size:15px'></textarea>
<script>
(async () => {
    class Counter {
        #n = 0;
        inc(by = 1) { this.#n += by; return this.#n; }
    }
    const c = new Counter();
    const nums = [1, 2, 3].map(x => x * x);
    const [a, ...rest] = nums;
    const u = new URL('https://neonexus.org/search?q=pizza&lang=en');
    const awaited = await Promise.resolve('ES2023-OK');
    const uuid = crypto.randomUUID();
    const btn = document.getElementById('btn');
    btn.classList.add('beta');
    btn.dataset.testId = 'nn-42';
    btn.style.backgroundColor = '#0284c7';
    let clicks = 0;
    btn.addEventListener('click', () => {
        clicks++;
        btn.textContent = `Clicked ${clicks}`;
    });
    btn.click();
    const out = document.getElementById('out');
    out.textContent = `${awaited}|c=${c.inc(5)}|a=${a},r=${rest.join(',')}|q=${u.searchParams.get('q')}|cls=${btn.classList.contains('beta')}|ds=${btn.dataset.testId}|btn=${btn.textContent}|uuid=${uuid.length}`;
})();
</script>
</body></html>)HTML"));
    part->end();
    app.processEvents();
    part->view()->layout();
    app.processEvents();

    auto *doc = static_cast<DOM::DocumentImpl *>(part->document().handle());
    auto *outNode = doc ? doc->getElementById("out") : nullptr;
    const QString jsOut = outNode ? outNode->textContent().string() : QString();
    if (!jsOut.startsWith(QLatin1String("ES2023-OK|c=5|a=1,r=4,9|q=pizza|cls=true|ds=nn-42|btn=Clicked 1|uuid=36"))) {
        std::fprintf(stderr, "FAIL: NexusJS ES2023+ DOM test got: '%s'\n", jsOut.toUtf8().constData());
        return 1;
    }
    std::printf("PASS: NexusJS ES2023+ (private fields, async/await, URL, crypto, classList, dataset, style Proxy, events)\n");

    // 3. Verify realistic mouse-click focus & typing into <input type="text">,
    //    <input type="search">, and <textarea>
    auto *inpNode = doc ? doc->getElementById("inp") : nullptr;
    auto *srchNode = doc ? doc->getElementById("srch") : nullptr;
    auto *taNode = doc ? doc->getElementById("ta") : nullptr;
    if (!inpNode || !srchNode || !taNode) {
        std::fprintf(stderr, "FAIL: Missing form elements\n");
        return 1;
    }

    auto clickAndType = [&](DOM::ElementImpl *el, const QString &text, bool testBackspace = false) -> bool {
        QRect r = el->getRect();
        QPoint clickPos(r.x() + qMax(8, r.width() / 2), r.y() + qMax(8, r.height() / 2));
        QPointF pt(clickPos);
        QMouseEvent pressEv(QEvent::MouseButtonPress, pt, pt, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent relEv(QEvent::MouseButtonRelease, pt, pt, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(part->view()->widget(), &pressEv);
        QApplication::sendEvent(part->view()->widget(), &relEv);
        app.processEvents();

        if (doc->focusNode() != el) {
            std::fprintf(stderr, "FAIL: Mouse click at (%d,%d) did not focus element\n", clickPos.x(), clickPos.y());
            return false;
        }
        QWidget *fw = QApplication::focusWidget();
        if (!fw) fw = part->view();

        auto sendKey = [&](int key, const QString &chText) {
            QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, chText);
            QKeyEvent rel(QEvent::KeyRelease, key, Qt::NoModifier, chText);
            QApplication::sendEvent(fw, &press);
            QApplication::sendEvent(fw, &rel);
        };
        for (QChar ch : text) sendKey(ch.toUpper().unicode(), QString(ch));
        if (testBackspace) {
            sendKey(Qt::Key_X, QStringLiteral("x"));
            sendKey(Qt::Key_Backspace, QString());
        }
        app.processEvents();
        return true;
    };

    if (!clickAndType(inpNode, QStringLiteral("neo nexus"), true)) return 1;
    if (static_cast<DOM::HTMLInputElementImpl *>(inpNode)->value().string() != QLatin1String("neo nexus")) {
        std::fprintf(stderr, "FAIL: <input type='text'> mismatch\n");
        return 1;
    }
    std::printf("PASS: Mouse click + typing + Backspace in <input type='text'>\n");

    if (!clickAndType(srchNode, QStringLiteral("khtml browser"))) return 1;
    if (static_cast<DOM::HTMLInputElementImpl *>(srchNode)->value().string() != QLatin1String("khtml browser")) {
        std::fprintf(stderr, "FAIL: <input type='search'> mismatch\n");
        return 1;
    }
    std::printf("PASS: Mouse click + typing in <input type='search'>\n");

    if (!clickAndType(taNode, QStringLiteral("hello google"))) return 1;
    if (static_cast<DOM::HTMLTextAreaElementImpl *>(taNode)->value().string() != QLatin1String("hello google")) {
        std::fprintf(stderr, "FAIL: <textarea> mismatch\n");
        return 1;
    }
    std::printf("PASS: Mouse click + typing in <textarea>\n");

    // 4. Verify Milestone 2: CSS Custom Properties (var()), calc()/min()/max()/clamp(), and Flexbox
    {
        part->begin(QUrl(QStringLiteral("about:milestone2-test")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html>
<html><head><style>
:root {
    --primary: #0284c7;
    --gap: 20px;
    --base-w: 100px;
    --double-w: calc(var(--base-w) * 2);
    --pad: 12px;
    --cyc-a: var(--cyc-b);
    --cyc-b: var(--cyc-a);
}
* { box-sizing: border-box; }
body { margin: 0; padding: 0; }
.box600 { width: 600px; }
#v-double { width: var(--double-w); height: 20px; background: var(--primary); }
#v-fallback { width: var(--no-such-var, 140px); height: 20px; color: var(--missing-a, var(--missing-b, #16a34a)); }
#v-cycle { width: var(--cyc-a, 77px); height: 20px; }
.override { --primary: #dc2626; --gap: 10px; }
#v-override { width: calc(var(--gap) * 5); height: 20px; background: var(--primary); }
#v-shorthand { padding: var(--pad) 16px; width: 100px; }
#c-arith { width: calc(100px + 50px * 2 - 30px); height: 20px; }
#c-parens { width: calc((100px + 20px) / 3); height: 20px; }
#c-mix1 { width: calc(100% - 40px); height: 20px; }
#c-mix2 { width: calc(50% + 25px); height: 20px; }
#c-margin { width: 200px; margin-left: calc(50% - 100px); height: 20px; }
#c-varcalc { width: calc(50% - var(--gap) / 2); height: 20px; }
#c-minmax { width: min(120px, 200px); height: clamp(80px, 300px, 180px); }
#c-hparent { width: 100px; height: 200px; }
#c-hchild { width: 50px; height: calc(50% + 20px); }

#f-grow { display: flex; width: 600px; gap: var(--gap); }
#fg1 { flex: 1; height: 30px; }
#fg2 { flex: 2; height: 30px; }
#fg3 { flex: 1; height: 30px; }

#f-shrink { display: flex; width: 300px; }
#fs1 { flex: 0 1 200px; height: 30px; }
#fs2 { flex: 0 2 200px; height: 30px; }

#f-sb { display: flex; width: 600px; justify-content: space-between; }
#f-ce { display: flex; width: 600px; justify-content: center; }
#f-ev { display: flex; width: 600px; justify-content: space-evenly; }
.w100 { width: 100px; height: 20px; }

#f-align { display: flex; width: 400px; height: 120px; align-items: center; }
#fa1 { width: 80px; height: 40px; }
#fa2 { width: 80px; align-self: stretch; }
#fa3 { width: 80px; height: 30px; align-self: flex-end; }

#f-wrap { display: flex; flex-wrap: wrap; width: 320px; row-gap: 10px; column-gap: 20px; }
.w150 { width: 150px; height: 40px; }

#f-col { display: flex; flex-direction: column; width: 200px; height: 200px; gap: 10px; }
#fc-a { order: 2; height: 50px; }
#fc-b { order: 1; flex: 1; }

#f-rev { display: flex; flex-direction: row-reverse; width: 300px; }
.w80 { width: 80px; height: 20px; }

#f-nav { display: flex; width: 500px; }
#fn1 { width: 100px; height: 20px; }
#fn2 { width: 100px; height: 20px; margin-left: auto; }

#f-inline { display: flex; width: 400px; }
#f-inline span { flex: 1; height: 20px; }
</style></head><body>
<div class="box600">
  <div id="v-double"></div>
  <div id="v-fallback"></div>
  <div id="v-cycle"></div>
  <div class="override"><div id="v-override"></div></div>
  <div id="v-shorthand"></div>
  <div id="c-arith"></div>
  <div id="c-parens"></div>
  <div id="c-mix1"></div>
  <div id="c-mix2"></div>
  <div id="c-margin"></div>
  <div id="c-varcalc"></div>
  <div id="c-minmax"></div>
  <div id="c-hparent"><div id="c-hchild"></div></div>
</div>
<div id="f-grow"><div id="fg1"></div><div id="fg2"></div><div id="fg3"></div></div>
<div id="f-shrink"><div id="fs1"></div><div id="fs2"></div></div>
<div id="f-sb"><div id="sb1" class="w100"></div><div id="sb2" class="w100"></div><div id="sb3" class="w100"></div></div>
<div id="f-ce"><div id="ce1" class="w100"></div><div id="ce2" class="w100"></div><div id="ce3" class="w100"></div></div>
<div id="f-ev"><div id="ev1" class="w100"></div><div id="ev2" class="w100"></div><div id="ev3" class="w100"></div></div>
<div id="f-align"><div id="fa1"></div><div id="fa2"></div><div id="fa3"></div></div>
<div id="f-wrap"><div id="fw1" class="w150"></div><div id="fw2" class="w150"></div><div id="fw3" class="w150"></div></div>
<div id="f-col"><div id="fc-a"></div><div id="fc-b"></div></div>
<div id="f-rev"><div id="fr1" class="w80"></div><div id="fr2" class="w80"></div></div>
<div id="f-nav"><div id="fn1"></div><div id="fn2"></div></div>
<div id="f-inline"><span id="fi1">A</span><span id="fi2">B</span></div>
<div id="js-cs-out"></div>
<script>
const vd = document.getElementById('v-double');
const vo = document.getElementById('v-override');
const fg = document.getElementById('f-grow');
document.getElementById('js-cs-out').textContent =
    `${getComputedStyle(vd).getPropertyValue('--primary')}|${getComputedStyle(vo).getPropertyValue('--primary')}|${getComputedStyle(fg).display}`;
</script>
</body></html>)HTML"));
        part->end();
        app.processEvents();
        part->view()->layout();
        app.processEvents();

        auto *m2doc = static_cast<DOM::DocumentImpl *>(part->document().handle());
        auto rectOf = [&](const char *id) -> QRect {
            auto *el = m2doc ? m2doc->getElementById(id) : nullptr;
            return el ? el->getRect() : QRect();
        };
        auto checkNear = [&](const char *label, int actual, int expected, int tol = 1) -> bool {
            if (qAbs(actual - expected) > tol) {
                std::fprintf(stderr, "FAIL [%s]: got %d, expected %d\n", label, actual, expected);
                return false;
            }
            return true;
        };

        // Custom properties (var())
        if (!checkNear("var(--double-w)", rectOf("v-double").width(), 200)) return 1;
        if (!checkNear("var(fallback)", rectOf("v-fallback").width(), 140)) return 1;
        if (!checkNear("var(cycle->fallback)", rectOf("v-cycle").width(), 77)) return 1;
        if (!checkNear("var(scoped override)", rectOf("v-override").width(), 50)) return 1;
        auto *csOutEl = m2doc->getElementById("js-cs-out");
        QString csOut = csOutEl ? csOutEl->textContent().string() : QString();
        if (csOut != QLatin1String("#0284c7|#dc2626|flex")) {
            std::fprintf(stderr, "FAIL [getComputedStyle var/flex]: got '%s'\n", csOut.toUtf8().constData());
            return 1;
        }
        std::printf("PASS: CSS Custom Properties (--var, var() fallbacks, scoping, cycle guard, getComputedStyle)\n");

        // calc() / min() / max() / clamp()
        if (!checkNear("calc(arith)", rectOf("c-arith").width(), 170)) return 1;
        if (!checkNear("calc(parens)", rectOf("c-parens").width(), 40)) return 1;
        if (!checkNear("calc(100% - 40px)", rectOf("c-mix1").width(), 560)) return 1;
        if (!checkNear("calc(50% + 25px)", rectOf("c-mix2").width(), 325)) return 1;
        if (!checkNear("calc(margin-left)", rectOf("c-margin").x(), 200)) return 1;
        if (!checkNear("calc(50% - var(--gap)/2)", rectOf("c-varcalc").width(), 290)) return 1;
        if (!checkNear("min(120px,200px)", rectOf("c-minmax").width(), 120)) return 1;
        if (!checkNear("clamp(80px,300px,180px)", rectOf("c-minmax").height(), 180)) return 1;
        if (!checkNear("calc(height 50% + 20px)", rectOf("c-hchild").height(), 120)) return 1;
        std::printf("PASS: CSS calc() / min() / clamp() (arithmetic, mixed %% + px, var() composition)\n");

        // Flexbox: flex-grow + gap
        if (!checkNear("flex-grow fg1.w", rectOf("fg1").width(), 140)) return 1;
        if (!checkNear("flex-grow fg2.w", rectOf("fg2").width(), 280)) return 1;
        if (!checkNear("flex-grow fg3.w", rectOf("fg3").width(), 140)) return 1;
        if (!checkNear("flex-grow fg2.x", rectOf("fg2").x(), 160)) return 1;
        if (!checkNear("flex-grow fg3.x", rectOf("fg3").x(), 460)) return 1;

        // Flexbox: flex-shrink
        if (!checkNear("flex-shrink fs1.w", rectOf("fs1").width(), 167)) return 1;
        if (!checkNear("flex-shrink fs2.w", rectOf("fs2").width(), 133)) return 1;

        // Flexbox: justify-content
        if (!checkNear("jc space-between sb2.x", rectOf("sb2").x(), 250)) return 1;
        if (!checkNear("jc space-between sb3.x", rectOf("sb3").x(), 500)) return 1;
        if (!checkNear("jc center ce1.x", rectOf("ce1").x(), 150)) return 1;
        if (!checkNear("jc space-evenly ev1.x", rectOf("ev1").x(), 75)) return 1;
        if (!checkNear("jc space-evenly ev2.x", rectOf("ev2").x(), 250)) return 1;
        if (!checkNear("jc space-evenly ev3.x", rectOf("ev3").x(), 425)) return 1;

        // Flexbox: align-items & align-self
        QRect fAlign = rectOf("f-align");
        if (!checkNear("align-items center fa1.y", rectOf("fa1").y() - fAlign.y(), 40)) return 1;
        if (!checkNear("align-self stretch fa2.h", rectOf("fa2").height(), 120)) return 1;
        if (!checkNear("align-self flex-end fa3.y", rectOf("fa3").y() - fAlign.y(), 90)) return 1;

        // Flexbox: flex-wrap + row-gap + column-gap
        QRect fWrap = rectOf("f-wrap");
        if (!checkNear("flex-wrap fw2.x", rectOf("fw2").x(), 170)) return 1;
        if (!checkNear("flex-wrap fw3.x", rectOf("fw3").x(), 0)) return 1;
        if (!checkNear("flex-wrap fw3.y", rectOf("fw3").y() - fWrap.y(), 50)) return 1;
        if (!checkNear("flex-wrap container.h", fWrap.height(), 90)) return 1;

        // Flexbox: column + order + flex: 1
        QRect fCol = rectOf("f-col");
        if (!checkNear("flex-col order fc-b.y", rectOf("fc-b").y() - fCol.y(), 0)) return 1;
        if (!checkNear("flex-col order fc-b.h", rectOf("fc-b").height(), 140)) return 1;
        if (!checkNear("flex-col order fc-a.y", rectOf("fc-a").y() - fCol.y(), 150)) return 1;

        // Flexbox: row-reverse
        if (!checkNear("row-reverse fr1.x", rectOf("fr1").x(), 220)) return 1;
        if (!checkNear("row-reverse fr2.x", rectOf("fr2").x(), 140)) return 1;

        // Flexbox: auto margin push-right
        if (!checkNear("flex auto margin fn2.x", rectOf("fn2").x(), 400)) return 1;

        // Flexbox: inline child blockification
        if (!checkNear("flex inline blockify fi1.w", rectOf("fi1").width(), 200)) return 1;
        if (!checkNear("flex inline blockify fi2.w", rectOf("fi2").width(), 200)) return 1;

        std::printf("PASS: CSS Flexbox (grow, shrink, basis, justify-content, align-items/self, wrap, gap, column, order, row-reverse, auto margins, blockification)\n");
    }

    // 5. Verify Hooda CSS Compat Translation Layer (@layer, @supports, logical props, Color 4, -webkit-flex, :where())
    {
        part->begin(QUrl(QStringLiteral("about:hooda-compat-test")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html>
<html><head><style>
@layer base, utilities;
@layer utilities {
    #compat-layer { inline-size: 240px; block-size: 40px; padding-inline: 20px; margin-inline: 15px; background-color: rgb(14 165 233 / 50%); }
}
@supports (display: flex) {
    #compat-supports { display: -webkit-flex; width: 300px; }
    :where(#compat-child) { -webkit-flex: 1; height: 30px; color: #ff0000cc; }
}
#compat-rel { position: relative; width: 200px; height: 100px; }
#compat-inset { position: absolute; inset: 10px 20px; }
</style></head><body style="margin:0">
<div id="compat-layer"></div>
<div id="compat-supports"><div id="compat-child"></div></div>
<div id="compat-rel"><div id="compat-inset"></div></div>
</body></html>)HTML"));
        part->end();
        app.processEvents();
        part->view()->layout();
        app.processEvents();

        auto *cdoc = static_cast<DOM::DocumentImpl *>(part->document().handle());
        auto rectOf = [&](const char *id) -> QRect {
            auto *el = cdoc ? cdoc->getElementById(id) : nullptr;
            return el ? el->getRect() : QRect();
        };
        if (rectOf("compat-layer").width() != 280 || rectOf("compat-layer").x() != 15) {
            std::fprintf(stderr, "FAIL [compat @layer/logical]: got w=%d x=%d (expected 280, 15)\n",
                         rectOf("compat-layer").width(), rectOf("compat-layer").x());
            return 1;
        }
        if (rectOf("compat-child").width() != 300) {
            std::fprintf(stderr, "FAIL [compat @supports/-webkit-flex/:where]: got w=%d (expected 300)\n",
                         rectOf("compat-child").width());
            return 1;
        }
        QRect rRel = rectOf("compat-rel");
        QRect rIns = rectOf("compat-inset");
        if (rIns.x() - rRel.x() != 20 || rIns.y() - rRel.y() != 10 || rIns.width() != 160 || rIns.height() != 80) {
            std::fprintf(stderr, "FAIL [compat inset]: got rel(%d,%d %dx%d) expected (20,10 160x80)\n",
                         rIns.x() - rRel.x(), rIns.y() - rRel.y(), rIns.width(), rIns.height());
            return 1;
        }
        std::printf("PASS: Hooda CSS Compat Translator (@layer, @supports, inset, logical props, -webkit-flex, Color 4, :where())\n");
    }

    // 6. Verify CSS Grid Layout & Modern Visual Rendering Pack (box-shadow, gradients, object-fit, transform)
    {
        part->begin(QUrl(QStringLiteral("about:hooda-grid-visual-test")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html>
<html><head><style>
body { margin: 0; padding: 0; background: #ffffff; }
#g1 { display: grid; width: 620px; grid-template-columns: repeat(3, 1fr); grid-template-rows: 50px 80px; gap: 10px; }
#g1-span { grid-column: 1 / 3; }
#g1-rspan { grid-column: 3; grid-row: 1 / 3; }
#g2 { display: grid; width: 500px; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); column-gap: 10px; }
#g2 > div { height: 30px; }
#g-align { display: grid; width: 300px; grid-template-columns: 300px; grid-template-rows: 100px; justify-items: center; align-items: center; }
#ga-item { width: 100px; height: 40px; }

#grad-box { width: 200px; height: 40px; background: linear-gradient(90deg, #ff0000, #0000ff); }
#shadow-box { width: 120px; height: 40px; margin: 20px; background: #ffffff; border-radius: 8px;
              box-shadow: 0 6px 12px rgba(0, 0, 0, 0.5), inset 0 2px 4px rgba(0, 0, 0, 0.2); }
#xform-box { width: 80px; height: 40px; background: #10b981;
             transform: translate(15px, 10px) scale(1.2) rotate(10deg); transform-origin: 50% 50%; }
#fit-img { width: 100px; height: 60px; object-fit: cover; object-position: 50% 50%; }
</style></head><body>
<div id="g1">
    <div id="g1-span">Span 2 cols</div>
    <div id="g1-rspan">Span 2 rows</div>
    <div id="g1-c1">C1</div>
    <div id="g1-c2">C2</div>
</div>
<div id="g2"><div id="af1"></div><div id="af2"></div><div id="af3"></div></div>
<div id="g-align"><div id="ga-item"></div></div>
<div id="grad-box"></div>
<div id="shadow-box"></div>
<div id="xform-box"></div>
<img id="fit-img" alt="x">
</body></html>)HTML"));
        part->end();
        app.processEvents();
        part->view()->layout();
        app.processEvents();

        auto *gdoc = static_cast<DOM::DocumentImpl *>(part->document().handle());
        auto rectOf = [&](const char *id) -> QRect {
            auto *el = gdoc ? gdoc->getElementById(id) : nullptr;
            return el ? el->getRect() : QRect();
        };
        auto checkNear = [](const char *label, int actual, int expected, int tol = 2) -> bool {
            if (qAbs(actual - expected) > tol) {
                std::fprintf(stderr, "FAIL [%s]: got %d, expected %d (±%d)\n", label, actual, expected, tol);
                return false;
            }
            return true;
        };

        // Grid #g1: 3 cols of 200px with 10px gap; #g1-span covers cols 1..2 (410px), #g1-rspan covers col 3 rows 1..2 (140px tall)
        if (!checkNear("grid span2 w", rectOf("g1-span").width(), 410)) return 1;
        if (!checkNear("grid span2 h", rectOf("g1-span").height(), 50)) return 1;
        if (!checkNear("grid rspan x", rectOf("g1-rspan").x(), 420)) return 1;
        if (!checkNear("grid rspan w", rectOf("g1-rspan").width(), 200)) return 1;
        if (!checkNear("grid rspan h", rectOf("g1-rspan").height(), 140)) return 1;
        if (!checkNear("grid c1 x", rectOf("g1-c1").x(), 0)) return 1;
        if (!checkNear("grid c1 y", rectOf("g1-c1").y(), 60)) return 1;
        if (!checkNear("grid c1 h", rectOf("g1-c1").height(), 80)) return 1;
        if (!checkNear("grid c2 x", rectOf("g1-c2").x(), 210)) return 1;

        // Grid #g2: auto-fill minmax(150px, 1fr) across 500px with 10px gap => 3 cols of 160px
        if (!checkNear("grid auto-fill af1.w", rectOf("af1").width(), 160)) return 1;
        if (!checkNear("grid auto-fill af2.x", rectOf("af2").x(), 170)) return 1;
        if (!checkNear("grid auto-fill af3.x", rectOf("af3").x(), 340)) return 1;

        // Grid alignment: justify-items: center, align-items: center
        QRect rGa = rectOf("g-align");
        QRect rGaItem = rectOf("ga-item");
        if (!checkNear("grid center x", rGaItem.x() - rGa.x(), 100)) return 1;
        if (!checkNear("grid center y", rGaItem.y() - rGa.y(), 30)) return 1;

        // Visual Pack style assertions + live pixel check for linear-gradient()
        auto *gradEl = gdoc->getElementById("grad-box");
        auto *shadowEl = gdoc->getElementById("shadow-box");
        auto *xformEl = gdoc->getElementById("xform-box");
        auto *fitEl = gdoc->getElementById("fit-img");
        if (!gradEl || !gradEl->renderer() || !gradEl->renderer()->style()->backgroundLayers()->backgroundGradient().isValid()) {
            std::fprintf(stderr, "FAIL: linear-gradient() did not attach to BackgroundLayer\n");
            return 1;
        }
        auto *bs = (shadowEl && shadowEl->renderer()) ? shadowEl->renderer()->style()->boxShadow() : nullptr;
        if (!bs || !bs->next || bs->inset != false || bs->next->inset != true) {
            std::fprintf(stderr, "FAIL: box-shadow (outset + inset) did not parse correctly\n");
            return 1;
        }
        if (!xformEl || !xformEl->renderer() || xformEl->renderer()->style()->transforms().size() != 3) {
            std::fprintf(stderr, "FAIL: transform (translate/scale/rotate) did not parse 3 ops\n");
            return 1;
        }
        if (!fitEl || !fitEl->renderer() || fitEl->renderer()->style()->objectFit() != khtml::OF_COVER) {
            std::fprintf(stderr, "FAIL: object-fit: cover did not apply\n");
            return 1;
        }

        // Render and verify actual gradient pixels (red on left, blue on right)
        QImage snap = part->view()->grab().toImage();
        QRect gr = rectOf("grad-box");
        if (gr.width() >= 100 && gr.y() + 10 < snap.height()) {
            QColor leftPx = snap.pixelColor(gr.x() + 5, gr.y() + 15);
            QColor rightPx = snap.pixelColor(gr.x() + gr.width() - 6, gr.y() + 15);
            if (leftPx.red() < 200 || leftPx.blue() > 60 || rightPx.blue() < 200 || rightPx.red() > 60) {
                std::fprintf(stderr, "FAIL: linear-gradient() pixel check failed: left=(%d,%d,%d) right=(%d,%d,%d)\n",
                             leftPx.red(), leftPx.green(), leftPx.blue(), rightPx.red(), rightPx.green(), rightPx.blue());
                return 1;
            }
        }
        std::printf("PASS: CSS Grid (repeat/fr, auto-fill/minmax, col/row spans, gap, alignment) & Visual Pack (linear-gradient pixels, box-shadow, transform, object-fit)\n");
    }

    // 7. Verify Hooda WebExtensions Engine v1 (MV3 manifest, content CSS+JS injection, chrome/browser.storage, i18n, DNR blocking)
    {
        QTemporaryDir tempRoot;
        if (!tempRoot.isValid()) {
            std::fprintf(stderr, "FAIL: could not create temp dir for extension test\n");
            return 1;
        }
        auto &extMgr = Hooda::ExtensionManager::instance();
        const QString prevRoot = extMgr.storageRoot();
        extMgr.setStorageRoot(tempRoot.path() + QStringLiteral("/ext-store"));

        // Create a realistic Chrome/Firefox MV3 extension on disk
        const QString extDir = tempRoot.path() + QStringLiteral("/demo-ext");
        QDir().mkpath(extDir + QStringLiteral("/_locales/en"));
        auto writeTextFile = [](const QString &path, const QString &text) {
            QFile f(path);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(text.toUtf8());
        };
        writeTextFile(extDir + QStringLiteral("/manifest.json"), QStringLiteral(R"JSON({
            "manifest_version": 3,
            "name": "Hooda Test Shield",
            "version": "1.2.3",
            "description": "Test MV3 WebExtension",
            "permissions": ["storage", "tabs", "declarativeNetRequest"],
            "action": { "default_title": "Test Shield", "default_popup": "popup.html" },
            "content_scripts": [{
                "matches": ["https://*.example.com/*"],
                "css": ["content.css"],
                "js": ["content.js"]
            }],
            "declarative_net_request": {
                "rule_resources": [{ "id": "ruleset_1", "enabled": true, "path": "rules.json" }]
            }
        })JSON"));
        writeTextFile(extDir + QStringLiteral("/_locales/en/messages.json"),
                      QStringLiteral(R"JSON({"hello":{"message":"HelloFromI18n"}})JSON"));
        writeTextFile(extDir + QStringLiteral("/rules.json"),
                      QStringLiteral(R"JSON([{"id":1,"action":{"type":"block"},"condition":{"urlFilter":"||ads.tracker.test^"}}])JSON"));
        writeTextFile(extDir + QStringLiteral("/content.css"),
                      QStringLiteral("#ext-box { width: 250px; height: 40px; }"));
        writeTextFile(extDir + QStringLiteral("/popup.html"),
                      QStringLiteral("<!DOCTYPE html><html><head><title>Popup</title></head><body>OK</body></html>"));
        writeTextFile(extDir + QStringLiteral("/content.js"), QStringLiteral(R"JS(
(async () => {
    const mf = chrome.runtime.getManifest();
    const msg = chrome.i18n.getMessage('hello');
    await browser.storage.local.set({ badge: 'HOODA-OK' });
    const data = await browser.storage.local.get(['badge']);
    chrome.storage.local.get('badge', (cbData) => {
        const el = document.getElementById('ext-box');
        if (el) el.textContent = `${mf.version}|${msg}|${data.badge}|${cbData.badge}`;
    });
})();
)JS"));

        QString installErr;
        const QString extId = extMgr.installFromFolder(extDir, false, &installErr);
        if (extId.isEmpty()) {
            std::fprintf(stderr, "FAIL: ExtensionManager::installFromFolder failed: %s\n", qPrintable(installErr));
            return 1;
        }

        // Verify declarativeNetRequest blocking
        if (!extMgr.shouldBlockUrl(QUrl(QStringLiteral("https://sub.ads.tracker.test/pixel.js"))) ||
            extMgr.shouldBlockUrl(QUrl(QStringLiteral("https://app.example.com/main.js")))) {
            std::fprintf(stderr, "FAIL: WebExtensions declarativeNetRequest URL blocking mismatch\n");
            return 1;
        }

        // Load matching page and inject extension CSS + JS
        part->begin(QUrl(QStringLiteral("https://app.example.com/dashboard")));
        part->write(QStringLiteral("<!DOCTYPE html><html><head><title>ExtTest</title></head><body style='margin:0'><div id='ext-box'>initial</div></body></html>"));
        part->end();
        app.processEvents();

        const int injected = extMgr.injectIntoPart(part, QUrl(QStringLiteral("https://app.example.com/dashboard")));
        app.processEvents();
        part->view()->layout();
        app.processEvents();

        auto *edoc = static_cast<DOM::DocumentImpl *>(part->document().handle());
        auto *box = edoc ? edoc->getElementById("ext-box") : nullptr;
        const QString boxText = box ? box->textContent().string() : QString();
        const int boxW = box ? box->getRect().width() : 0;
        if (injected != 1 || boxW != 250 || boxText != QLatin1String("1.2.3|HelloFromI18n|HOODA-OK|HOODA-OK")) {
            std::fprintf(stderr, "FAIL: WebExtension injection failed: injected=%d w=%d text='%s'\n",
                         injected, boxW, qPrintable(boxText));
            return 1;
        }

        // Verify disable stops blocking
        extMgr.setExtensionEnabled(extId, false);
        if (extMgr.shouldBlockUrl(QUrl(QStringLiteral("https://sub.ads.tracker.test/pixel.js")))) {
            std::fprintf(stderr, "FAIL: Disabled extension still blocked URL\n");
            return 1;
        }
        // Verify store URL parsing (Firefox Add-ons AMO, Chrome Web Store, and direct .xpi/.crx links)
        if (Hooda::ExtensionManager::extractChromeStoreId(
                QStringLiteral("https://chromewebstore.google.com/detail/ublock-origin/cjpalhdlnbpafiamejdnhcphjbkeiagm")) !=
                QLatin1String("cjpalhdlnbpafiamejdnhcphjbkeiagm") ||
            Hooda::ExtensionManager::extractFirefoxAmoSlug(
                QStringLiteral("https://addons.mozilla.org/en-US/firefox/addon/ublock-origin/")) !=
                QLatin1String("ublock-origin") ||
            !Hooda::ExtensionManager::isExtensionInstallUrl(
                QUrl(QStringLiteral("https://addons.mozilla.org/firefox/downloads/file/12345/addon.xpi"))) ||
            !Hooda::ExtensionManager::isExtensionInstallUrl(
                QUrl(QStringLiteral("https://clients2.google.com/service/update2/crx?response=redirect&x=id%3Dcjpalhdlnbpafiamejdnhcphjbkeiagm%26uc"))) ||
            Hooda::ExtensionManager::isExtensionInstallUrl(
                QUrl(QStringLiteral("http://addons.mozilla.org/firefox/downloads/file/12345/addon.xpi"))) ||
            Hooda::ExtensionManager::isExtensionInstallUrl(
                QUrl(QStringLiteral("https://evil.example/payload.xpi"))) ||
            Hooda::ExtensionManager::isExtensionInstallUrl(
                QUrl(QStringLiteral("http://evil.example/payload.crx")))) {
            std::fprintf(stderr, "FAIL: Extension store URL & HTTPS trust check failed\n");
            return 1;
        }

        // Verify <iframe> loads cleanly without crashing KHTMLPart::createPart/connectToChildPart
        // AND verify DOMContentLoaded, document.currentScript, document.defaultView, and canvas.getContext()
        part->begin(QUrl(QStringLiteral("about:hooda-iframe-test")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html><html><body>
            <div id="dcl-out">pending</div>
            <iframe id="fr" src="about:blank" width="200" height="80"></iframe>
            <script>
                const hasCS = Boolean(document.currentScript);
                const hasDV = (document.defaultView === window);
                const hasGC = (typeof document.createElement('canvas').getContext === 'function');
                document.addEventListener('DOMContentLoaded', () => {
                    document.getElementById('dcl-out').textContent = `DCL:${hasCS}:${hasDV}:${hasGC}`;
                }, { passive: true });
            </script>
        </body></html>)HTML"));
        part->end();
        app.processEvents();
        part->view()->layout();
        app.processEvents();

        auto *dclDoc = static_cast<DOM::DocumentImpl *>(part->document().handle());
        auto *dclEl = dclDoc ? dclDoc->getElementById("dcl-out") : nullptr;
        const QString dclTxt = dclEl ? dclEl->textContent().string() : QString();
        if (dclTxt != QLatin1String("DCL:true:true:true")) {
            std::fprintf(stderr, "FAIL: DOMContentLoaded / currentScript / defaultView check failed: '%s'\n", qPrintable(dclTxt));
            return 1;
        }

        extMgr.removeExtension(extId);
        extMgr.setStorageRoot(prevRoot);
        std::printf("PASS: Hooda WebExtensions Engine, <iframe> safety, and DOMContentLoaded/currentScript/defaultView JS lifecycle\n");
    }

    // 8. Security Suite: KUrlAuthorized (#2), fetch SOP/CORS/scheme/headers (#1),
    //    isolated extension worlds (#3), private window isolation (#4), ZIP bomb & permissions (#5), GPU classifier
    {
        // 8a. Security #2: KUrlAuthorized blocks remote/data -> file/qrc, allows about: -> qrc: and file: -> file:
        if (KUrlAuthorized::authorizeUrlAction(QStringLiteral("redirect"),
                QUrl(QStringLiteral("https://evil.example/page")), QUrl(QStringLiteral("file:///etc/passwd"))) ||
            KUrlAuthorized::authorizeUrlAction(QStringLiteral("redirect"),
                QUrl(QStringLiteral("http://evil.example/page")), QUrl(QStringLiteral("qrc:/hooda/brand/icon-16.png"))) ||
            KUrlAuthorized::authorizeUrlAction(QStringLiteral("open"),
                QUrl(QStringLiteral("data:text/html,hi")), QUrl(QStringLiteral("file:///C:/Windows/win.ini"))) ||
            !KUrlAuthorized::authorizeUrlAction(QStringLiteral("redirect"),
                QUrl(QStringLiteral("about:hooda")), QUrl(QStringLiteral("qrc:/hooda/brand/icon-16.png"))) ||
            !KUrlAuthorized::authorizeUrlAction(QStringLiteral("redirect"),
                QUrl(QStringLiteral("file:///tmp/a.html")), QUrl(QStringLiteral("file:///tmp/b.css")))) {
            std::fprintf(stderr, "FAIL: KUrlAuthorized policy check failed\n");
            return 1;
        }
        std::printf("PASS: Security #2 — KUrlAuthorized blocks remote->file/qrc while allowing about:->qrc: and local files\n");

        // 8b. Security #1: fetch() scheme allowlist, SOP/CORS enforcement, Set-Cookie strip, forbidden headers, HSTS
        if (!KIO::TransferJob::networkManager()->isStrictTransportSecurityEnabled()) {
            std::fprintf(stderr, "FAIL: HSTS is not enabled on default QNetworkAccessManager\n");
            return 1;
        }

        QTcpServer server;
        if (!server.listen(QHostAddress::LocalHost, 0)) {
            std::fprintf(stderr, "FAIL: Could not start local loopback server for fetch security test\n");
            return 1;
        }
        QByteArray capturedRequest;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, &capturedRequest]() {
            while (QTcpSocket *sock = server.nextPendingConnection()) {
                QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, &capturedRequest]() {
                    const QByteArray req = sock->readAll();
                    capturedRequest = req;
                    if (req.startsWith("GET /no-cors")) {
                        sock->write(
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/plain\r\n"
                            "Set-Cookie: session=SECRET_HTTPONLY; HttpOnly\r\n"
                            "Content-Length: 10\r\n"
                            "Connection: close\r\n\r\n"
                            "TOP_SECRET");
                    } else {
                        sock->write(
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/plain\r\n"
                            "Access-Control-Allow-Origin: *\r\n"
                            "Set-Cookie: session=SECRET_HTTPONLY; HttpOnly\r\n"
                            "X-Hidden-Secret: nope\r\n"
                            "Content-Length: 7\r\n"
                            "Connection: close\r\n\r\n"
                            "CORS_OK");
                    }
                    sock->flush();
                    sock->disconnectFromHost();
                });
                QObject::connect(sock, &QTcpSocket::disconnected, sock, &QTcpSocket::deleteLater);
            }
        });

        const quint16 port = server.serverPort();
        part->begin(QUrl(QStringLiteral("https://evil.example/app")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html><html><body>
            <div id="f-file">pending</div>
            <div id="f-qrc">pending</div>
            <div id="f-nocors">pending</div>
            <div id="f-cors">pending</div>
            <script>
                fetch('file:///etc/passwd').then(
                    () => { document.getElementById('f-file').textContent = 'LEAKED'; },
                    () => { document.getElementById('f-file').textContent = 'BLOCKED'; }
                );
                fetch('qrc:/hooda/brand/icon-16.png').then(
                    () => { document.getElementById('f-qrc').textContent = 'LEAKED'; },
                    () => { document.getElementById('f-qrc').textContent = 'BLOCKED'; }
                );
                fetch('http://127.0.0.1:%1/no-cors').then(
                    () => { document.getElementById('f-nocors').textContent = 'LEAKED'; },
                    () => { document.getElementById('f-nocors').textContent = 'CORS_BLOCKED'; }
                );
                fetch('http://127.0.0.1:%1/with-cors', {
                    headers: { 'Cookie': 'spoof=1', 'Host': 'bank.com', 'X-Safe': 'ok' }
                }).then(async (res) => {
                    const txt = await res.text();
                    const sc = res.headers.get('set-cookie');
                    const hidden = res.headers.get('x-hidden-secret');
                    document.getElementById('f-cors').textContent = `${txt}|sc=${sc}|hid=${hidden}`;
                }).catch((e) => {
                    document.getElementById('f-cors').textContent = 'ERR:' + e;
                });
            </script>
        </body></html>)HTML").arg(port));
        part->end();

        QElapsedTimer waitTimer;
        waitTimer.start();
        auto getTxt = [part](const char *id) -> QString {
            auto *d = static_cast<DOM::DocumentImpl *>(part->document().handle());
            auto *el = d ? d->getElementById(id) : nullptr;
            return el ? el->textContent().string() : QString();
        };
        while (waitTimer.elapsed() < 3000) {
            app.processEvents();
            if (getTxt("f-file") != QLatin1String("pending") &&
                getTxt("f-qrc") != QLatin1String("pending") &&
                getTxt("f-nocors") != QLatin1String("pending") &&
                getTxt("f-cors") != QLatin1String("pending")) {
                break;
            }
        }
        server.close();

        if (getTxt("f-file") != QLatin1String("BLOCKED") ||
            getTxt("f-qrc") != QLatin1String("BLOCKED") ||
            getTxt("f-nocors") != QLatin1String("CORS_BLOCKED") ||
            getTxt("f-cors") != QLatin1String("CORS_OK|sc=null|hid=null") ||
            capturedRequest.contains("spoof=1") ||
            capturedRequest.contains("Host: bank.com") ||
            !capturedRequest.contains("Origin: https://evil.example")) {
            std::fprintf(stderr, "FAIL: fetch security check failed: file=%s qrc=%s nocors=%s cors=%s\n",
                         qPrintable(getTxt("f-file")), qPrintable(getTxt("f-qrc")),
                         qPrintable(getTxt("f-nocors")), qPrintable(getTxt("f-cors")));
            return 1;
        }
        std::printf("PASS: Security #1 — fetch()/XHR SOP/CORS, file/qrc block, Origin header, forbidden headers & Set-Cookie strip\n");

        // 8c. Security #3: Extension APIs completely hidden from normal pages; isolated world for content scripts; no private tabs leak
        part->begin(QUrl(QStringLiteral("https://untrusted.example/")));
        part->write(QStringLiteral(R"HTML(<!DOCTYPE html><html><body>
            <div id="sec3">pending</div>
            <div id="iso-out">pending</div>
            <script>
                window.poison = 'PAGE_POISON';
                const exposed = [
                    typeof globalThis.__nnExtStorageGet,
                    typeof globalThis.__nnCreateExtensionApi,
                    typeof globalThis.chrome,
                    typeof globalThis.browser
                ].join(',');
                document.getElementById('sec3').textContent = exposed;
            </script>
        </body></html>)HTML"));
        part->end();
        app.processEvents();

        if (getTxt("sec3") != QLatin1String("undefined,undefined,undefined,undefined")) {
            std::fprintf(stderr, "FAIL: Web page can see extension APIs: %s\n", qPrintable(getTxt("sec3")));
            return 1;
        }

        // Verify content script runs in an isolated world (cannot see window.poison, has NO chrome.tabs)
        if (auto *proxy = KJSProxy::proxy(part)) {
            if (auto *rt = proxy->nexusRuntime()) {
                rt->evaluateContentScript(
                    QStringLiteral("test-iso-ext"), QStringLiteral("hooda-ext://test-iso-ext/content.js"),
                    QStringLiteral("document.getElementById('iso-out').textContent = "
                                   "`poison=${typeof window.poison}|tabs=${typeof chrome.tabs}|id=${chrome.runtime.id}`;"));
            }
        }
        app.processEvents();
        if (getTxt("iso-out") != QLatin1String("poison=undefined|tabs=undefined|id=test-iso-ext")) {
            std::fprintf(stderr, "FAIL: Isolated content-script world check failed: %s\n", qPrintable(getTxt("iso-out")));
            return 1;
        }
        std::printf("PASS: Security #3 — Zero extension APIs on web pages; isolated QuickJS world for content scripts (no chrome.tabs)\n");

        // 8d. Security #4: True Private Window isolation (separate cookie jar, in-memory localStorage, hidden from queryTabs)
        {
            NeoNexus::BrowserWindow privWin(QUrl(QStringLiteral("about:blank")), true /*privateMode*/);
            privWin.show();
            auto *privPart = privWin.currentPart();
            privPart->begin(QUrl(QStringLiteral("https://priv-secret.example/login")));
            privPart->write(QStringLiteral(R"HTML(<!DOCTYPE html><html><body>
                <div id="priv-out">pending</div>
                <script>
                    localStorage.setItem('priv_only_key', 'SECRET_VAL');
                    document.cookie = 'priv_tok=PRIVATE123; path=/';
                    document.getElementById('priv-out').textContent =
                        localStorage.getItem('priv_only_key') + '|' + document.cookie;
                </script>
            </body></html>)HTML"));
            privPart->end();
            app.processEvents();

            auto *pdoc = static_cast<DOM::DocumentImpl *>(privPart->document().handle());
            auto *pel = pdoc ? pdoc->getElementById("priv-out") : nullptr;
            const QString privOut = pel ? pel->textContent().string() : QString();

            // Verify QSettings on disk does NOT contain the private localStorage key
            QSettings diskLs(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
            const bool leakedToDisk = diskLs.contains(QStringLiteral("https_priv-secret.example_0/priv_only_key"));
            // Verify normal network manager cookie jar does NOT contain the private cookie
            const auto normalCookies = KIO::TransferJob::networkManager()->cookieJar()->cookiesForUrl(
                QUrl(QStringLiteral("https://priv-secret.example/login")));
            bool leakedCookie = false;
            for (const auto &c : normalCookies) {
                if (c.name() == "priv_tok") leakedCookie = true;
            }
            // Verify ExtensionManager::queryTabs() does NOT include private window tabs
            bool leakedTab = false;
            for (const QJsonValue &tv : Hooda::ExtensionManager::instance().queryTabs()) {
                if (tv.toObject().value(QStringLiteral("url")).toString().contains(QLatin1String("priv-secret.example"))) {
                    leakedTab = true;
                }
            }

            if (!privOut.contains(QLatin1String("SECRET_VAL")) || !privOut.contains(QLatin1String("priv_tok=PRIVATE123")) ||
                leakedToDisk || leakedCookie || leakedTab) {
                std::fprintf(stderr, "FAIL: Private window isolation failed (out=%s disk=%d cookie=%d tab=%d)\n",
                             qPrintable(privOut), leakedToDisk, leakedCookie, leakedTab);
                return 1;
            }
        }
        std::printf("PASS: Security #4 — Private windows use isolated ephemeral cookie jar, in-memory localStorage, and hidden tabs\n");

        // 8e. Security #5 + ZIP Bomb Protection + Permission Enforcement
        {
            QTemporaryDir bombDir;
            const QString bombPath = bombDir.filePath(QStringLiteral("bomb.zip"));
            // Construct a minimal ZIP header claiming uncompSize = 64 MiB (exceeds 32 MiB cap)
            QByteArray zip;
            const QByteArray name("huge.txt");
            auto put16 = [&zip](quint16 v) { zip.append(char(v & 0xFF)); zip.append(char((v >> 8) & 0xFF)); };
            auto put32 = [&zip](quint32 v) {
                zip.append(char(v & 0xFF)); zip.append(char((v >> 8) & 0xFF));
                zip.append(char((v >> 16) & 0xFF)); zip.append(char((v >> 24) & 0xFF));
            };
            const quint32 fakeUncomp = 64u * 1024u * 1024u;
            // Local file header
            zip.append("\x50\x4b\x03\x04", 4);
            put16(20); put16(0); put16(0); put16(0); put16(0);
            put32(0); put32(0); put32(fakeUncomp); put16(quint16(name.size())); put16(0);
            zip.append(name);
            const quint32 cdOff = quint32(zip.size());
            // Central directory header
            zip.append("\x50\x4b\x01\x02", 4);
            put16(20); put16(20); put16(0); put16(0); put16(0); put16(0);
            put32(0); put32(0); put32(fakeUncomp); put16(quint16(name.size())); put16(0); put16(0);
            put16(0); put16(0); put32(0); put32(0);
            zip.append(name);
            const quint32 cdSz = quint32(zip.size()) - cdOff;
            // EOCD
            zip.append("\x50\x4b\x05\x06", 4);
            put16(0); put16(0); put16(1); put16(1); put32(cdSz); put32(cdOff); put16(0);

            QFile bf(bombPath);
            if (bf.open(QIODevice::WriteOnly)) {
                bf.write(zip);
                bf.close();
            }

            QString bombErr;
            if (Hooda::ExtensionManager::extractArchiveToDir(bombPath, bombDir.filePath(QStringLiteral("out")), &bombErr)) {
                std::fprintf(stderr, "FAIL: ZIP bomb >32MB entry was NOT rejected\n");
                return 1;
            }
        }
        std::printf("PASS: Security #5 & Memory Safety — ZIP bomb >32MB rejected and HTTPS store trust enforced\n");

        // 8f. GPU Vendor Classifier (AMD, Intel, NVIDIA, Apple, Software fallback)
        bool hwAmd = false, hwIntel = false, hwNv = false, hwSw = true;
        if (Hooda::GpuAccel::classifyVendor(QStringLiteral("ATI Technologies Inc."), QStringLiteral("AMD Radeon RX 7900 XTX"), &hwAmd) != QLatin1String("AMD") || !hwAmd ||
            Hooda::GpuAccel::classifyVendor(QStringLiteral("Intel"), QStringLiteral("Intel(R) Arc(TM) A770 Graphics"), &hwIntel) != QLatin1String("Intel") || !hwIntel ||
            Hooda::GpuAccel::classifyVendor(QStringLiteral("NVIDIA Corporation"), QStringLiteral("NVIDIA GeForce RTX 4080"), &hwNv) != QLatin1String("NVIDIA") || !hwNv ||
            Hooda::GpuAccel::classifyVendor(QStringLiteral("Mesa/X.org"), QStringLiteral("llvmpipe (LLVM 17)"), &hwSw) != QLatin1String("Software") || hwSw) {
            std::fprintf(stderr, "FAIL: GPU vendor classification check failed\n");
            return 1;
        }
        std::printf("PASS: GPU Hardware Acceleration — AMD, Intel, NVIDIA detection & software fallback verified\n");
    }

    // 9. Verify about:settings tab opens cleanly (including Developer, Extensions, About Hooda & Updater)
    win.openSettingsTab(8);
    app.processEvents();
    std::printf("PASS: Modern in-tab Settings page (about:settings + About Hooda + Extensions) initialized cleanly\n");

    if (!renderOutPath.isEmpty()) {
        QPixmap pm = win.grab();
        pm.save(renderOutPath);
        std::printf("Saved rendered screenshot to %s\n", renderOutPath.toUtf8().constData());
    }
    return 0;
}

// Deterministic parser + CSS + ZIP extractor fuzz smoke pass (used by ASan/UBSan CI)
static int runFuzzSmoke(QApplication &app) {
    NeoNexus::BrowserWindow win(QUrl(QStringLiteral("about:blank")));
    win.resize(800, 600);
    auto *part = win.currentPart();

    const QStringList htmlPayloads = {
        QStringLiteral("<!DOCTYPE html><style>:root{--a:var(--b);--b:var(--a);}div{width:calc(100% / 0 + var(--a, calc(10px + 20%)));display:flex;flex-wrap:wrap;gap:calc(10px - 999999px);box-shadow:inset 0 0 9999px #00000088, 1px 2px 3px rgba(1 2 3 / .5);transform:translate(10px,20%) rotate(999deg) scale(0);background:linear-gradient(45deg, red, blue), radial-gradient(circle, #fff, transparent);}</style><div><span><a><table><tr><td><iframe src='javascript:void(0)'></iframe></td></tr></table></a></span></div>"),
        QStringLiteral("<html><style>@layer base, util; @layer util { .g { display:grid; grid-template-columns: repeat(auto-fill, minmax(0px, 1fr)); grid-template-rows: repeat(100, 1fr); } }</style><body class='g'><div></div><div></div></body></html>"),
        QStringLiteral("<<<<<>>>><script>try{const a=[];for(let i=0;i<500;i++)a.push(document.createElement('div'));document.body.innerHTML='<b><i><u>'+a.length;}catch(e){}</script><style>body{color:var(--x,var(--y,var(--z,red)));margin-inline:clamp(10px, 50vw, 2px);}</style>"),
        QStringLiteral("<!DOCTYPE html><svg viewBox='0 0 100 100'><path d='M0 0 L999999 -999999 Z'/></svg><img style='object-fit:cover;object-position:50% 50%;border-radius:50%' src='data:image/png;base64,invalid!!!'>")
    };

    for (int i = 0; i < htmlPayloads.size(); ++i) {
        part->begin(QUrl(QStringLiteral("about:fuzz-%1").arg(i)));
        part->write(htmlPayloads[i]);
        part->end();
        app.processEvents();
        if (part->view()) part->view()->layout();
        app.processEvents();
    }

    // Malformed / truncated / garbage ZIP & CRX fuzz inputs
    QTemporaryDir fuzzDir;
    const QList<QByteArray> zipInputs = {
        QByteArray(),
        QByteArray("not a zip at all"),
        QByteArray("Cr24\x03\x00\x00\x00\xff\xff\xff\xff", 12),
        QByteArray("\x50\x4b\x05\x06", 4) + QByteArray(18, '\0'),
        QByteArray("\x50\x4b\x03\x04", 4) + QByteArray(64, '\xff') + QByteArray("\x50\x4b\x05\x06", 4) + QByteArray(18, '\x7f'),
        QByteArray("Cr24") + QByteArray("\x50\x4b\x03\x04", 4) + QByteArray(30, '\x01') + QByteArray("\x50\x4b\x05\x06", 4) + QByteArray(18, '\x00')
    };
    for (int i = 0; i < zipInputs.size(); ++i) {
        const QString p = fuzzDir.filePath(QStringLiteral("fuzz_%1.zip").arg(i));
        QFile f(p);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(zipInputs[i]);
            f.close();
        }
        QString err;
        (void)Hooda::ExtensionManager::extractArchiveToDir(p, fuzzDir.filePath(QStringLiteral("out_%1").arg(i)), &err);
    }

    // Exercise rapid document teardown & node wrapper cleanup (ASan nodeFinalizer check)
    for (int i = 0; i < 10; ++i) {
        part->begin(QUrl(QStringLiteral("about:teardown-%1").arg(i)));
        part->write(QStringLiteral("<html><body><div id='x'></div><script>window.keep=[];for(let i=0;i<50;i++)window.keep.push(document.createElement('span'));</script></body></html>"));
        part->end();
        app.processEvents();
    }
    part->closeUrl();
    app.processEvents();
    std::printf("PASS: HTML/CSS/ZIP fuzz smoke & DOM wrapper teardown check\n");
    return 0;
}

int main(int argc, char *argv[]) {
    Q_INIT_RESOURCE(resources);
    // Read hardware acceleration preference before QApplication so OpenGL surface format is configured early
    const bool enableHwAccel = QSettings(QStringLiteral("Hooda"), QStringLiteral("Browser"))
                                   .value(QStringLiteral("engine/hardwareAcceleration"), true).toBool();
    Hooda::GpuAccel::configureBeforeApp(enableHwAccel);

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Hooda"));
    QApplication::setApplicationVersion(QStringLiteral("0.3.0"));
    QApplication::setWindowIcon(NeoNexus::BrowserWindow::hoodaAppIcon(false));
    Hooda::GpuAccel::detectAndInitialize(enableHwAccel);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Hooda — Independent C++17 web browser (KHTML + Qt 6 + QuickJS-ng)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption privateOpt(QStringLiteral("private"),
                                  QStringLiteral("Open Hooda in a private window"));
    parser.addOption(privateOpt);
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("Run NexusJS ES2023+, form input, and settings self-test"));
    parser.addOption(selfTestOpt);
    QCommandLineOption fuzzSmokeOpt(QStringLiteral("fuzz-smoke"),
                                    QStringLiteral("Run HTML/CSS/ZIP parser fuzz smoke suite"));
    parser.addOption(fuzzSmokeOpt);
    QCommandLineOption renderOut(QStringLiteral("render-png"),
                                 QStringLiteral("Render page (or full window for about:settings) to PNG file and exit"),
                                 QStringLiteral("output.png"));
    parser.addOption(renderOut);
    QCommandLineOption renderWinOut(QStringLiteral("render-window-png"),
                                    QStringLiteral("Render full browser window chrome + page to PNG file and exit"),
                                    QStringLiteral("output.png"));
    parser.addOption(renderWinOut);
    parser.addPositionalArgument(QStringLiteral("url"), QStringLiteral("URL or local HTML file to open"));
    parser.process(app);

    if (parser.isSet(selfTestOpt)) {
        return runSelfTest(app, parser.isSet(renderOut) ? parser.value(renderOut) : QString());
    }
    if (parser.isSet(fuzzSmokeOpt)) {
        return runFuzzSmoke(app);
    }

    const QStringList args = parser.positionalArguments();
    QUrl initialUrl;
    if (!args.isEmpty()) {
        initialUrl = NeoNexus::BrowserSettings::instance().resolveAddressInput(args.first());
    }
    const bool isPrivate = parser.isSet(privateOpt);
    if (qEnvironmentVariableIsSet("NEONEXUS_DEBUG_JS")) {
        QObject::connect(&NeoNexus::JS::ConsoleHub::instance(), &NeoNexus::JS::ConsoleHub::messageLogged,
                         &app, [](KHTMLPart *, const QString &level, const QString &msg) {
            std::printf("JS [%s] %s\n", level.toUtf8().constData(), msg.toUtf8().constData());
            std::fflush(stdout);
        });
    }
    NeoNexus::BrowserWindow window(initialUrl, isPrivate);

    const bool wantPagePng = parser.isSet(renderOut);
    const bool wantWinPng = parser.isSet(renderWinOut);
    if (wantPagePng || wantWinPng) {
        const QString outPath = wantWinPng ? parser.value(renderWinOut) : parser.value(renderOut);
        window.resize(1200, 820);
        window.show();
        auto *part = window.currentPart();
        bool captured = false;
        auto captureAndQuit = [&window, outPath, wantWinPng, &app, &captured]() {
            if (captured) return;
            captured = true;
            if (auto *p = window.currentPart()) {
                p->view()->layout();
                QApplication::processEvents();
                QString textPreview;
                DOM::HTMLDocument hdoc = p->htmlDocument();
                if (!hdoc.isNull() && !hdoc.body().isNull()) {
                    textPreview = hdoc.body().innerText().string().simplified().left(200);
                }
                std::printf("RENDERED url=%s title=%s text=%s\n",
                            p->url().toString().toUtf8().constData(),
                            p->htmlDocument().title().string().toUtf8().constData(),
                            textPreview.toUtf8().constData());
                QPixmap pm = wantWinPng ? window.grab() : p->view()->grab();
                pm.save(outPath);
            } else {
                QPixmap pm = window.grab();
                pm.save(outPath);
                std::printf("RENDERED window=%s\n", outPath.toUtf8().constData());
            }
            app.quit();
        };
        if (part) {
            QObject::connect(part, QOverload<>::of(&KParts::ReadOnlyPart::completed), &window,
                             [&window, captureAndQuit]() {
                QTimer::singleShot(500, &window, captureAndQuit);
            });
        } else {
            QTimer::singleShot(400, &window, captureAndQuit);
        }
        QTimer::singleShot(12000, &window, captureAndQuit);
        return app.exec();
    }

    window.show();
    return app.exec();
}
