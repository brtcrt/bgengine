#include "desktopintegration.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

// Non-Windows fallback so the host can be built and exercised on Linux.
// It shows ordinary windows (one per screen) instead of living behind the desktop;
// on Plasma the real wallpaper is the KPackage in wallpapers/.

namespace DesktopIntegration
{
QList<Monitor> monitors()
{
    QList<Monitor> result;
    for (QScreen *screen : QGuiApplication::screens()) {
        result.append({screen->geometry(), screen->name()});
    }
    return result;
}

bool attach(QWindow *window, const Monitor &monitor)
{
    window->setTitle(QStringLiteral("BgEngine host - %1").arg(monitor.name));
    window->setGeometry(QRect(monitor.rect.topLeft() + QPoint(40, 40), QSize(960, 540)));
    window->show();
    return true;
}

bool desktopAlive()
{
    return true;
}

void releaseDesktop()
{
}

QList<bool> fullscreenMonitors(const QList<Monitor> &monitors)
{
    return QList<bool>(monitors.size(), false);
}

bool presentationMode()
{
    return false;
}

bool onBattery()
{
    return false;
}

void restoreStaticWallpaper()
{
}
}
