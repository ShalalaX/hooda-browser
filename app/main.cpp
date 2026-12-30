#include "BrowserWindow.h"
#include "Settings.h"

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

    // Restore original settings
    cfg.setSearchEngineId(origEngine);
    cfg.setCustomSearchTemplate(origCustomTpl);
    cfg.setNewTabMode(origNewTab);

    if (!q1.toString().startsWith(QLatin1String("https://www.google.com/search?q=hello"))) {
        std::fprintf(stderr, "FAIL: search resolution got %s\n", q1.toString().toUtf8().constData());
        return 1;
    }
    if (q2.host() != QLatin1String("google.com")) {
        std::fprintf(stderr, "FAIL: host resolution got %s\n", q2.toString().toUtf8().constData());
        return 1;
    }
    if (q3.toString() != QLatin1String("about:blank")) {
        std::fprintf(stderr, "FAIL: about:blank got %s\n", q3.toString().toUtf8().constData());
        return 1;
    }
    if (!q4.toString().startsWith(QLatin1String("https://example.org/?q=neo"))) {
        std::fprintf(stderr, "FAIL: custom search got %s\n", q4.toString().toUtf8().constData());
        return 1;
    }
    if (ntBlank.toString() != QLatin1String("about:blank")) {
        std::fprintf(stderr, "FAIL: blank new tab got %s\n", ntBlank.toString().toUtf8().constData());
        return 1;
    }
    std::printf("PASS: Smart URL / Search engine resolver & New Tab settings\n");

    // 2. Verify realistic mouse-click focus & typing into <input type="text">,
    //    <input type="search">, and <textarea>
    NeoNexus::BrowserWindow win;
    win.resize(800, 600);
    win.show();
    auto *part = win.currentPart();
    part->begin(QUrl(QStringLiteral("about:test")));
    part->write(QStringLiteral(
        "<!DOCTYPE html><html><body style='margin:0;padding:24px;font-family:sans-serif;background:#f8fafc'>"
        "<h3>Neo Nexus Form Input Test</h3>"
        "<input id='inp' type='text' style='width:320px;height:32px;font-size:15px'><br><br>"
        "<input id='srch' type='search' style='width:320px;height:32px;font-size:15px'><br><br>"
        "<textarea id='ta' style='width:320px;height:90px;font-size:15px'></textarea>"
        "</body></html>"));
    part->end();
    app.processEvents();
    part->view()->layout();
    app.processEvents();

    auto *doc = static_cast<DOM::DocumentImpl *>(part->document().handle());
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
            std::fprintf(stderr, "FAIL: Mouse click at (%d,%d) did not focus element (focusNode=%p expected=%p)\n",
                         clickPos.x(), clickPos.y(), (void *)doc->focusNode(), (void *)el);
            return false;
        }
        QWidget *fw = QApplication::focusWidget();
        if (!fw) {
            fw = part->view();
        }

        auto sendKey = [&](int key, const QString &chText) {
            QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, chText);
            QKeyEvent rel(QEvent::KeyRelease, key, Qt::NoModifier, chText);
            QApplication::sendEvent(fw, &press);
            QApplication::sendEvent(fw, &rel);
        };

        for (QChar ch : text) {
            sendKey(ch.toUpper().unicode(), QString(ch));
        }
        if (testBackspace) {
            sendKey(Qt::Key_X, QStringLiteral("x"));
            sendKey(Qt::Key_Backspace, QString());
        }
        app.processEvents();
        return true;
    };

    if (!clickAndType(inpNode, QStringLiteral("neo nexus"), true)) return 1;
    const QString inpVal = static_cast<DOM::HTMLInputElementImpl *>(inpNode)->value().string();
    if (inpVal != QLatin1String("neo nexus")) {
        std::fprintf(stderr, "FAIL: Expected 'neo nexus' in <input>, got '%s'\n", inpVal.toUtf8().constData());
        return 1;
    }
    std::printf("PASS: Mouse click + typing + Backspace in <input type='text'> ('%s')\n", inpVal.toUtf8().constData());

    if (!clickAndType(srchNode, QStringLiteral("khtml browser"))) return 1;
    const QString srchVal = static_cast<DOM::HTMLInputElementImpl *>(srchNode)->value().string();
    if (srchVal != QLatin1String("khtml browser")) {
        std::fprintf(stderr, "FAIL: Expected 'khtml browser' in <input type='search'>, got '%s'\n", srchVal.toUtf8().constData());
        return 1;
    }
    std::printf("PASS: Mouse click + typing in <input type='search'> ('%s')\n", srchVal.toUtf8().constData());

    if (!clickAndType(taNode, QStringLiteral("hello google"))) return 1;
    const QString taVal = static_cast<DOM::HTMLTextAreaElementImpl *>(taNode)->value().string();
    if (taVal != QLatin1String("hello google")) {
        std::fprintf(stderr, "FAIL: Expected 'hello google' in <textarea>, got '%s'\n", taVal.toUtf8().constData());
        return 1;
    }
    std::printf("PASS: Mouse click + typing in <textarea> ('%s')\n", taVal.toUtf8().constData());

    if (!renderOutPath.isEmpty()) {
        QPixmap pm = part->view()->grab();
        pm.save(renderOutPath);
        std::printf("Saved rendered self-test screenshot to %s\n", renderOutPath.toUtf8().constData());
    }
    return 0;
}

int main(int argc, char *argv[]) {
    Q_INIT_RESOURCE(resources);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Neo Nexus"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Neo Nexus — Independent C++ Web Browser Engine (KHTML/Qt 6)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("Run input focus/typing and settings self-test"));
    parser.addOption(selfTestOpt);
    QCommandLineOption renderOut(QStringLiteral("render-png"),
                                 QStringLiteral("Render page to PNG file and exit"),
                                 QStringLiteral("output.png"));
    parser.addOption(renderOut);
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

    if (parser.isSet(renderOut)) {
        const QString outPath = parser.value(renderOut);
        window.resize(1100, 800);
        window.show();
        auto *part = window.currentPart();
        bool captured = false;
        auto captureAndQuit = [&window, outPath, &app, &captured]() {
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
                auto *docImpl = static_cast<DOM::DocumentImpl *>(p->document().handle());
                int cw = p->view()->contentsWidth();
                int ch = p->view()->contentsHeight();
                int cy = p->view()->contentsY();
                bool sheetsLoaded = docImpl ? docImpl->haveStylesheetsLoaded() : false;
                QRect bodyRect;
                if (docImpl && docImpl->body()) {
                    bodyRect = docImpl->body()->getRect();
                }
                auto *rootR = docImpl ? docImpl->renderer() : nullptr;
                auto *htmlR = (docImpl && docImpl->documentElement()) ? docImpl->documentElement()->renderer() : nullptr;
                auto *bodyR = (docImpl && docImpl->body()) ? docImpl->body()->renderer() : nullptr;
                std::printf("RENDERED url=%s title=%s cw=%d ch=%d cy=%d sheets=%d canvas=%p(nl=%d) htmlR=%p(nl=%d) bodyR=%p(nl=%d) bodyRect=(%d,%d %dx%d) text=%s\n",
                            p->url().toString().toUtf8().constData(),
                            p->htmlDocument().title().string().toUtf8().constData(),
                            cw, ch, cy, sheetsLoaded ? 1 : 0,
                            (void *)rootR, rootR ? rootR->needsLayout() : -1,
                            (void *)htmlR, htmlR ? htmlR->needsLayout() : -1,
                            (void *)bodyR, bodyR ? bodyR->needsLayout() : -1,
                            bodyRect.x(), bodyRect.y(), bodyRect.width(), bodyRect.height(),
                            textPreview.toUtf8().constData());
                QPixmap pm = p->view()->grab();
                pm.save(outPath);
            }
            app.quit();
        };
        if (part) {
            QObject::connect(part, QOverload<>::of(&KParts::ReadOnlyPart::completed), &window,
                             [&window, captureAndQuit]() {
                QTimer::singleShot(500, &window, captureAndQuit);
            });
        }
        QTimer::singleShot(12000, &window, captureAndQuit);
        return app.exec();
    }

    window.show();
    return app.exec();
}
