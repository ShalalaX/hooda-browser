#ifndef NEONEXUS_COMPAT_KICONLOADER_H
#define NEONEXUS_COMPAT_KICONLOADER_H

#include <QIcon>
#include <QPixmap>
#include <QString>

class KIconLoader {
public:
    enum Group { Desktop = 0, Toolbar, MainToolbar, Small, Panel, Dialog, User };
    enum StdSizes { SizeSmall = 16, SizeSmallMedium = 22, SizeMedium = 32, SizeLarge = 48, SizeHuge = 64, SizeEnormous = 128 };
    enum States { DefaultState = 0, ActiveState = 1, DisabledState = 2 };

    explicit KIconLoader(const QString & = QString()) {}
    static KIconLoader *global() {
        static KIconLoader s_loader;
        return &s_loader;
    }
    QPixmap loadIcon(const QString &name, Group, int size = 16, int = DefaultState,
                     const QStringList & = {}, QString * = nullptr, bool = false) const {
        QIcon icon = QIcon::fromTheme(name);
        return icon.isNull() ? QPixmap() : icon.pixmap(size, size);
    }
    QString iconPath(const QString &, int, bool = false) const { return QString(); }
};

inline QPixmap SmallIcon(const QString &name, int size = 16, int state = KIconLoader::DefaultState) {
    return KIconLoader::global()->loadIcon(name, KIconLoader::Small, size, state);
}
inline QPixmap MainBarIcon(const QString &name, int size = 22, int state = KIconLoader::DefaultState) {
    return KIconLoader::global()->loadIcon(name, KIconLoader::MainToolbar, size, state);
}

#endif
