#pragma once

#include <QList>
#include <QObject>
#include <QTimer>

#include "desktopintegration.h"

class HostConfig;
class QQmlComponent;
class QQmlEngine;
class QQuickWindow;

// Owns one WallpaperWindow per monitor, keeps them attached to the desktop
// and decides when they should be paused.
class WallpaperHost : public QObject
{
    Q_OBJECT

public:
    explicit WallpaperHost(QQmlEngine *engine, QObject *parent = nullptr);
    ~WallpaperHost() override;

    bool start();
    void stop(); // tears the windows down and restores the normal wallpaper

    HostConfig *config() const;
    void reloadConfig();

    bool isManuallyPaused() const;
    void setManuallyPaused(bool paused);

Q_SIGNALS:
    void manuallyPausedChanged();

private:
    struct Surface
    {
        QQuickWindow *window = nullptr;
        DesktopIntegration::Monitor monitor;
    };

    void scheduleRebuild(int delayMs);
    void rebuild();
    void destroySurfaces();
    void tick();
    void updatePauseState();

    QQmlEngine *m_engine = nullptr;
    HostConfig *m_config = nullptr;
    QQmlComponent *m_component = nullptr;
    QList<Surface> m_surfaces;
    QTimer m_rebuildTimer;
    QTimer m_stateTimer;
    bool m_manuallyPaused = false;
    bool m_running = false;
};
