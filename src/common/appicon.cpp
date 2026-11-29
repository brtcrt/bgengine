#include "appicon.h"

#include <QPainter>
#include <QPixmap>
#include <QRadialGradient>

QIcon bgengineIcon()
{
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        QRadialGradient gradient(QPointF(size * 0.35, size * 0.35), size * 0.75);
        gradient.setColorAt(0.0, QColor(0xff, 0xd1, 0x66));
        gradient.setColorAt(0.5, QColor(0xe8, 0x5d, 0x75));
        gradient.setColorAt(1.0, QColor(0x3a, 0x2c, 0x8f));
        painter.setBrush(gradient);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QRectF(1, 1, size - 2, size - 2));
        painter.end();

        icon.addPixmap(pixmap);
    }
    return icon;
}
