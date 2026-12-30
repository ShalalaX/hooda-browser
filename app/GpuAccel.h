#ifndef HOODA_GPU_ACCEL_H
#define HOODA_GPU_ACCEL_H

#include <QString>

class KHTMLView;

namespace Hooda {

struct GpuInfo {
    bool requested = true;
    bool active = false;
    QString vendorCategory; // "AMD", "Intel", "NVIDIA", "Apple", "Hardware GPU", or "Software"
    QString vendor;
    QString renderer;
    QString glVersion;
    QString statusSummary;
};

namespace GpuAccel {

// Must be called BEFORE QApplication is constructed.
void configureBeforeApp(bool enableHwAccel);

// Probes active GPU vendor/renderer (AMD, Intel, NVIDIA, Apple) and enables hardware
// viewport acceleration when a real GPU is available. Skipped safely in offscreen mode.
GpuInfo detectAndInitialize(bool enableHwAccel);

// Returns cached GPU probe info from startup.
const GpuInfo &currentInfo();

// Classifies a GL_VENDOR / GL_RENDERER pair into vendor category and whether it is real hardware.
QString classifyVendor(const QString &vendor, const QString &renderer, bool *isHardwareOut = nullptr);

// Attaches a hardware-accelerated QOpenGLWidget rendering canvas to a KHTMLView when active.
void attachToView(KHTMLView *view);

} // namespace GpuAccel

} // namespace Hooda

#endif // HOODA_GPU_ACCEL_H
