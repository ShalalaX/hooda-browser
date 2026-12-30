#ifndef NEONEXUS_COMPAT_KCOMPONENTDATA_H
#define NEONEXUS_COMPAT_KCOMPONENTDATA_H
#include "kaboutdata.h"
class KComponentData {
public:
    KComponentData() = default;
    explicit KComponentData(const KAboutData &d) : m_data(d) {}
    QString componentName() const { return m_data.componentName(); }
private:
    KAboutData m_data;
};
#endif
