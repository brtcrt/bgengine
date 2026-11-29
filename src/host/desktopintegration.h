#pragma once

#include <QList>
#include <QRect>
#include <QString>

class QWindow;

// Everything platform specific the host needs. desktopintegration_win.cpp is the
// real implementation; desktopintegration_generic.cpp just opens normal windows.
namespace DesktopIntegration
{
struct Monitor
{
    // Physical screen pixels on Windows (what Win32 uses), logical elsewhere.
    QRect rect;
    QString name;

    bool operator==(const Monitor &other) const = default;
};

QList<Monitor> monitors();

// Puts the window behind the desktop icons, covering the monitor.
// Returns false if the desktop layer isn't available (e.g. Explorer is restarting).
bool attach(QWindow *window, const Monitor &monitor);

// False once the desktop layer we attached to is gone (Explorer restarted).
// The host then destroys its windows, calls releaseDesktop() and attaches again.
bool desktopAlive();

// Drops the cached desktop layer. Every attached window must be destroyed first.
void releaseDesktop();

// For each monitor: is a fullscreen app covering it?
QList<bool> fullscreenMonitors(const QList<Monitor> &monitors);

// Exclusive fullscreen D3D app or Windows presentation mode.
bool presentationMode();

bool onBattery();

// Repaint the normal wallpaper after our windows are gone.
void restoreStaticWallpaper();
}
