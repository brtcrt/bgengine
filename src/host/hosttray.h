#pragma once

#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

class QAction;
class WallpaperHost;

// Tray icon and menu: open the settings window (bgengine-preview), pause,
// pause rules, start at sign-in, turn off.
class HostTray : public QObject
{
    Q_OBJECT

public:
    explicit HostTray(WallpaperHost *host, QObject *parent = nullptr);

    void show();

    // First launch: say hello and open the settings window.
    void showWelcome();

private:
    void openSettings();
    void syncFromConfig();
    void setPauseRule(bool fullscreen, bool enabled);

    WallpaperHost *m_host = nullptr;
    QSystemTrayIcon m_tray;
    QMenu m_menu;
    QAction *m_pauseAction = nullptr;
    QAction *m_pauseFullscreenAction = nullptr;
    QAction *m_pauseBatteryAction = nullptr;
    QAction *m_autostartAction = nullptr;
};
