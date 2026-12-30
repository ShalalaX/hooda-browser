#ifndef HOODA_ICONS_H
#define HOODA_ICONS_H

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <cmath>
#include <functional>

namespace NeoNexus {

// Crisp 2x HiDPI vector icons painted natively with QPainter (zero blurry bitmap Unicode glyphs).
class HoodaIcons {
public:
    static QIcon make(int logicalSize, const std::function<void(QPainter &, qreal)> &drawFn) {
        const qreal dpr = 2.0;
        const int px = static_cast<int>(logicalSize * dpr);
        QPixmap pm(px, px);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        drawFn(p, static_cast<qreal>(logicalSize));
        p.end();
        QIcon ic;
        ic.addPixmap(pm);
        return ic;
    }

    static QPen strokePen(const QColor &c, qreal width = 1.75) {
        QPen pen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        return pen;
    }

    static QIcon back(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.8));
            p.drawLine(QPointF(s * 0.78, s * 0.50), QPointF(s * 0.24, s * 0.50));
            QPainterPath head;
            head.moveTo(s * 0.48, s * 0.24);
            head.lineTo(s * 0.22, s * 0.50);
            head.lineTo(s * 0.48, s * 0.76);
            p.drawPath(head);
        });
    }

    static QIcon forward(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.8));
            p.drawLine(QPointF(s * 0.22, s * 0.50), QPointF(s * 0.76, s * 0.50));
            QPainterPath head;
            head.moveTo(s * 0.52, s * 0.24);
            head.lineTo(s * 0.78, s * 0.50);
            head.lineTo(s * 0.52, s * 0.76);
            p.drawPath(head);
        });
    }

    static QIcon reload(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.75));
            const QRectF r(s * 0.20, s * 0.20, s * 0.60, s * 0.60);
            p.drawArc(r, 45 * 16, 295 * 16);
            QPainterPath arr;
            arr.moveTo(s * 0.62, s * 0.16);
            arr.lineTo(s * 0.78, s * 0.30);
            arr.lineTo(s * 0.58, s * 0.34);
            p.drawPath(arr);
        });
    }

    static QIcon home(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.7));
            QPainterPath roof;
            roof.moveTo(s * 0.16, s * 0.48);
            roof.lineTo(s * 0.50, s * 0.18);
            roof.lineTo(s * 0.84, s * 0.48);
            p.drawPath(roof);
            QPainterPath body;
            body.moveTo(s * 0.26, s * 0.44);
            body.lineTo(s * 0.26, s * 0.82);
            body.lineTo(s * 0.74, s * 0.82);
            body.lineTo(s * 0.74, s * 0.44);
            p.drawPath(body);
        });
    }

    static QIcon lock(const QColor &c) {
        return make(16, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.55));
            p.setBrush(Qt::NoBrush);
            // Shackle
            QPainterPath sh;
            sh.moveTo(s * 0.32, s * 0.46);
            sh.lineTo(s * 0.32, s * 0.34);
            sh.arcTo(QRectF(s * 0.32, s * 0.14, s * 0.36, s * 0.36), 180, -180);
            sh.lineTo(s * 0.68, s * 0.46);
            p.drawPath(sh);
            // Body
            p.drawRoundedRect(QRectF(s * 0.22, s * 0.46, s * 0.56, s * 0.40), 2.2, 2.2);
        });
    }

    static QIcon warning(const QColor &c) {
        return make(16, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.55));
            QPainterPath tri;
            tri.moveTo(s * 0.50, s * 0.14);
            tri.lineTo(s * 0.88, s * 0.84);
            tri.lineTo(s * 0.12, s * 0.84);
            tri.closeSubpath();
            p.drawPath(tri);
            p.drawLine(QPointF(s * 0.50, s * 0.38), QPointF(s * 0.50, s * 0.58));
            p.drawPoint(QPointF(s * 0.50, s * 0.72));
        });
    }

    static QIcon info(const QColor &c) {
        return make(16, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.5));
            p.drawEllipse(QRectF(s * 0.14, s * 0.14, s * 0.72, s * 0.72));
            p.drawLine(QPointF(s * 0.50, s * 0.46), QPointF(s * 0.50, s * 0.70));
            p.drawPoint(QPointF(s * 0.50, s * 0.32));
        });
    }

    static QIcon star(const QColor &c, bool filled) {
        return make(16, [c, filled](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.4));
            p.setBrush(filled ? QBrush(c) : Qt::NoBrush);
            QPainterPath starPath;
            const qreal cx = s * 0.5, cy = s * 0.52;
            const qreal rOut = s * 0.38, rIn = s * 0.17;
            for (int i = 0; i < 10; ++i) {
                const double ang = (-90.0 + i * 36.0) * 3.14159265358979323846 / 180.0;
                const qreal r = (i % 2 == 0) ? rOut : rIn;
                QPointF pt(cx + r * std::cos(ang), cy + r * std::sin(ang));
                if (i == 0) starPath.moveTo(pt);
                else starPath.lineTo(pt);
            }
            starPath.closeSubpath();
            p.drawPath(starPath);
        });
    }

    static QIcon extensions(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.65));
            p.setBrush(Qt::NoBrush);
            // Clean puzzle piece outline
            QPainterPath path;
            path.moveTo(s * 0.20, s * 0.34);
            path.lineTo(s * 0.40, s * 0.34);
            path.cubicTo(s * 0.40, s * 0.16, s * 0.62, s * 0.16, s * 0.62, s * 0.34);
            path.lineTo(s * 0.78, s * 0.34);
            path.lineTo(s * 0.78, s * 0.50);
            path.cubicTo(s * 0.94, s * 0.50, s * 0.94, s * 0.70, s * 0.78, s * 0.70);
            path.lineTo(s * 0.78, s * 0.84);
            path.lineTo(s * 0.20, s * 0.84);
            path.closeSubpath();
            p.drawPath(path);
        });
    }

    static QIcon menu(const QColor &c) {
        return make(18, [c](QPainter &p, qreal s) {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            const qreal r = 1.6;
            p.drawEllipse(QPointF(s * 0.50, s * 0.24), r, r);
            p.drawEllipse(QPointF(s * 0.50, s * 0.50), r, r);
            p.drawEllipse(QPointF(s * 0.50, s * 0.76), r, r);
        });
    }

    static QIcon plus(const QColor &c) {
        return make(16, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.8));
            p.drawLine(QPointF(s * 0.50, s * 0.22), QPointF(s * 0.50, s * 0.78));
            p.drawLine(QPointF(s * 0.22, s * 0.50), QPointF(s * 0.78, s * 0.50));
        });
    }

    static QIcon close(const QColor &c) {
        return make(12, [c](QPainter &p, qreal s) {
            p.setPen(strokePen(c, 1.6));
            p.drawLine(QPointF(s * 0.25, s * 0.25), QPointF(s * 0.75, s * 0.75));
            p.drawLine(QPointF(s * 0.75, s * 0.25), QPointF(s * 0.25, s * 0.75));
        });
    }
};

} // namespace NeoNexus

#endif // HOODA_ICONS_H
