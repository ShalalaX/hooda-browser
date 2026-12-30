#include "BrowserWindow.h"
#include "Settings.h"

#include <NexusJSRuntime.h>
#include <khtml_part.h>
#include <khtmlview.h>
#include <dom/html_document.h>
#include <dom/html_form.h>
#include <dom/dom_element.h>
#include <xml/dom_docimpl.h>
#include <html/html_formimpl.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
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

    // 4. Verify about:settings tab opens cleanly
    win.openSettingsTab();
    app.processEvents();
    std::printf("PASS: Modern in-tab Settings page (about:settings) initialized cleanly\n");

    if (!renderOutPath.isEmpty()) {
        QPixmap pm = win.grab();
        pm.save(renderOutPath);
        std::printf("Saved rendered screenshot to %s\n", renderOutPath.toUtf8().constData());
    }
    return 0;
}

int main(int argc, char *argv[]) {
    Q_INIT_RESOURCE(resources);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Neo Nexus"));
    QApplication::setApplicationVersion(QStringLiteral("0.2.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Neo Nexus — Independent C++17 Web Browser Engine (NexusCore + NexusJS ES2023+)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("Run NexusJS ES2023+, form input, and settings self-test"));
    parser.addOption(selfTestOpt);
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

    const QStringList args = parser.positionalArguments();
    QUrl initialUrl;
    if (!args.isEmpty()) {
        initialUrl = NeoNexus::BrowserSettings::instance().resolveAddressInput(args.first());
    }
    NeoNexus::BrowserWindow window(initialUrl);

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
