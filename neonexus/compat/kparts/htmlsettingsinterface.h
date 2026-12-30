#ifndef NEONEXUS_COMPAT_KPARTS_HTMLSETTINGSINTERFACE_H
#define NEONEXUS_COMPAT_KPARTS_HTMLSETTINGSINTERFACE_H

#include <QString>
#include <QVariant>

namespace KParts {

class HtmlSettingsInterface {
public:
    enum HtmlSettingsType {
        AutoLoadImages,
        DnsPrefetchEnabled,
        JavaEnabled,
        JavascriptEnabled,
        MetaRefreshEnabled,
        PluginsEnabled,
        PrivateBrowsingEnabled,
        OfflineStorageDatabaseEnabled,
        OfflineWebApplicationCacheEnabled,
        LocalStorageEnabled,
        UserDefinedStyleSheetURL
    };

    enum JavaScriptAdvice {
        JavaScriptDunno = 0,
        JavaScriptAccept,
        JavaScriptReject
    };

    enum JSWindowOpenPolicy {
        JSWindowOpenAllow = 0,
        JSWindowOpenAsk,
        JSWindowOpenDeny,
        JSWindowOpenSmart
    };

    enum JSWindowStatusPolicy {
        JSWindowStatusAllow = 0,
        JSWindowStatusIgnore
    };

    enum JSWindowMovePolicy {
        JSWindowMoveAllow = 0,
        JSWindowMoveIgnore
    };

    enum JSWindowResizePolicy {
        JSWindowResizeAllow = 0,
        JSWindowResizeIgnore
    };

    enum JSWindowFocusPolicy {
        JSWindowFocusAllow = 0,
        JSWindowFocusIgnore
    };

    virtual ~HtmlSettingsInterface() = default;
    virtual QVariant htmlSettingsProperty(HtmlSettingsType type) const = 0;
    virtual bool setHtmlSettingsProperty(HtmlSettingsType type, const QVariant &value) = 0;

    static const char *javascriptAdviceToText(JavaScriptAdvice advice) {
        switch (advice) {
        case JavaScriptAccept: return "Accept";
        case JavaScriptReject: return "Reject";
        default: return "Dunno";
        }
    }

    static JavaScriptAdvice textToJavascriptAdvice(const QString &text) {
        if (text.compare(QLatin1String("accept"), Qt::CaseInsensitive) == 0) return JavaScriptAccept;
        if (text.compare(QLatin1String("reject"), Qt::CaseInsensitive) == 0) return JavaScriptReject;
        return JavaScriptDunno;
    }

    static void splitDomainAdvice(const QString &configStr, QString &domain,
                                  JavaScriptAdvice &javaAdvice, JavaScriptAdvice &javaScriptAdvice) {
        const QStringList parts = configStr.split(QLatin1Char(':'));
        domain = parts.value(0);
        javaAdvice = textToJavascriptAdvice(parts.value(1));
        javaScriptAdvice = textToJavascriptAdvice(parts.value(2));
    }
};

} // namespace KParts

Q_DECLARE_INTERFACE(KParts::HtmlSettingsInterface, "org.neonexus.HtmlSettingsInterface")

#endif
