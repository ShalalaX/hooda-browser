#include "GpuAccel.h"

#include <khtmlview.h>

#include <QApplication>
#include <QCoreApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPointer>
#include <QSurfaceFormat>

namespace Hooda {
namespace GpuAccel {

namespace {

GpuInfo g_gpuInfo;

class GpuCanvasWidget : public QOpenGLWidget {
public:
    explicit GpuCanvasWidget(KHTMLView *view, QWidget *parent)
        : QOpenGLWidget(parent), m_view(view) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFocusPolicy(Qt::NoFocus);
        setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
    }

protected:
    void initializeGL() override {
        if (!isValid() || !context()) {
            fallbackToSoftware();
        }
    }

    void paintGL() override {
        if (!m_view || !isValid()) {
            fallbackToSoftware();
            return;
        }
        QPainter p(this);
        if (!p.isActive()) {
            fallbackToSoftware();
            return;
        }
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        m_view->paintToPainter(&p, rect());
    }

private:
    void fallbackToSoftware() {
        if (m_view) {
            m_view->setGpuOverlay(nullptr);
        }
        hide();
    }

    QPointer<KHTMLView> m_view;
};

} // namespace

QString classifyVendor(const QString &vendor, const QString &renderer, bool *isHardwareOut) {
    const QString combined = (vendor + QLatin1Char(' ') + renderer).toLower();

    // Detect CPU / software fallback OpenGL implementations so we don't degrade performance on VMs/RDP
    const bool isSoftware =
        combined.contains(QLatin1String("llvmpipe")) ||
        combined.contains(QLatin1String("swiftshader")) ||
        combined.contains(QLatin1String("softpipe")) ||
        combined.contains(QLatin1String("gdi generic")) ||
        combined.contains(QLatin1String("microsoft basic")) ||
        combined.contains(QLatin1String("mesa software")) ||
        combined.trimmed().isEmpty();

    if (isSoftware) {
        if (isHardwareOut) *isHardwareOut = false;
        return QStringLiteral("Software");
    }

    if (isHardwareOut) *isHardwareOut = true;

    if (combined.contains(QLatin1String("nvidia")) ||
        combined.contains(QLatin1String("geforce")) ||
        combined.contains(QLatin1String("quadro")) ||
        combined.contains(QLatin1String("rtx ")) ||
        combined.contains(QLatin1String("gtx "))) {
        return QStringLiteral("NVIDIA");
    }
    if (combined.contains(QLatin1String("amd")) ||
        combined.contains(QLatin1String("ati ")) ||
        combined.contains(QLatin1String("radeon")) ||
        combined.contains(QLatin1String("advanced micro devices"))) {
        return QStringLiteral("AMD");
    }
    if (combined.contains(QLatin1String("intel")) ||
        combined.contains(QLatin1String("iris")) ||
        combined.contains(QLatin1String("uhd graphics")) ||
        combined.contains(QLatin1String("hd graphics")) ||
        combined.contains(QLatin1String("arc(")) ||
        combined.contains(QLatin1String("arc "))) {
        return QStringLiteral("Intel");
    }
    if (combined.contains(QLatin1String("apple"))) {
        return QStringLiteral("Apple");
    }
    return QStringLiteral("Hardware GPU");
}

void configureBeforeApp(bool enableHwAccel) {
    g_gpuInfo.requested = enableHwAccel;
    if (!enableHwAccel) {
        return;
    }
    if (qEnvironmentVariable("QT_QPA_PLATFORM").compare(QLatin1String("offscreen"), Qt::CaseInsensitive) == 0) {
        return;
    }

    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts, true);
#ifdef Q_OS_WIN
    // Prefer native desktop OpenGL ICDs for AMD Radeon, Intel UHD/Iris/Arc, and NVIDIA GeForce/RTX
    QCoreApplication::setAttribute(Qt::AA_UseDesktopOpenGL, true);
#endif

    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::DefaultRenderableType);
    fmt.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    fmt.setSwapInterval(1);
    fmt.setRedBufferSize(8);
    fmt.setGreenBufferSize(8);
    fmt.setBlueBufferSize(8);
    fmt.setAlphaBufferSize(8);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);
}

GpuInfo detectAndInitialize(bool enableHwAccel) {
    g_gpuInfo = GpuInfo();
    g_gpuInfo.requested = enableHwAccel;

    if (!enableHwAccel) {
        g_gpuInfo.active = false;
        g_gpuInfo.vendorCategory = QStringLiteral("Software");
        g_gpuInfo.statusSummary = QStringLiteral("Disabled in settings (using CPU rasterizer)");
        return g_gpuInfo;
    }

    if (QApplication::platformName().compare(QLatin1String("offscreen"), Qt::CaseInsensitive) == 0) {
        g_gpuInfo.active = false;
        g_gpuInfo.vendorCategory = QStringLiteral("Software");
        g_gpuInfo.statusSummary = QStringLiteral("Headless offscreen mode (CPU rasterizer)");
        return g_gpuInfo;
    }

    QOffscreenSurface surface;
    surface.setFormat(QSurfaceFormat::defaultFormat());
    surface.create();
    if (!surface.isValid()) {
        g_gpuInfo.active = false;
        g_gpuInfo.vendorCategory = QStringLiteral("Software");
        g_gpuInfo.statusSummary = QStringLiteral("GPU surface unavailable (fell back to CPU rasterizer)");
        return g_gpuInfo;
    }

    QOpenGLContext ctx;
    ctx.setFormat(QSurfaceFormat::defaultFormat());
    if (!ctx.create() || !ctx.makeCurrent(&surface)) {
        g_gpuInfo.active = false;
        g_gpuInfo.vendorCategory = QStringLiteral("Software");
        g_gpuInfo.statusSummary = QStringLiteral("OpenGL context unavailable (fell back to CPU rasterizer)");
        return g_gpuInfo;
    }

    QOpenGLFunctions *funcs = ctx.functions();
    if (funcs) {
        const auto *v = funcs->glGetString(GL_VENDOR);
        const auto *r = funcs->glGetString(GL_RENDERER);
        const auto *ver = funcs->glGetString(GL_VERSION);
        if (v) g_gpuInfo.vendor = QString::fromLatin1(reinterpret_cast<const char *>(v));
        if (r) g_gpuInfo.renderer = QString::fromLatin1(reinterpret_cast<const char *>(r));
        if (ver) g_gpuInfo.glVersion = QString::fromLatin1(reinterpret_cast<const char *>(ver));
    }
    ctx.doneCurrent();

    bool isHardware = false;
    g_gpuInfo.vendorCategory = classifyVendor(g_gpuInfo.vendor, g_gpuInfo.renderer, &isHardware);
    g_gpuInfo.active = isHardware;

    if (isHardware) {
        g_gpuInfo.statusSummary = QStringLiteral("Active — %1 (%2, OpenGL %3)")
            .arg(g_gpuInfo.vendorCategory,
                 g_gpuInfo.renderer.isEmpty() ? g_gpuInfo.vendor : g_gpuInfo.renderer,
                 g_gpuInfo.glVersion.section(QLatin1Char(' '), 0, 0));
    } else {
        g_gpuInfo.statusSummary = QStringLiteral("Software renderer detected (%1) — using native CPU rasterizer")
            .arg(g_gpuInfo.renderer.isEmpty() ? QStringLiteral("none") : g_gpuInfo.renderer);
    }

    return g_gpuInfo;
}

const GpuInfo &currentInfo() {
    return g_gpuInfo;
}

void attachToView(KHTMLView *view) {
    if (!view || !g_gpuInfo.active || !view->viewport()) {
        return;
    }
    auto *canvas = new GpuCanvasWidget(view, view->viewport());
    view->setGpuOverlay(canvas);
}

} // namespace GpuAccel
} // namespace Hooda
