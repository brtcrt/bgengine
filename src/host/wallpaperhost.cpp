#include "wallpaperhost.h"

#include "hostconfig.h"

#include <QDebug>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QScreen>

namespace
{
constexpr int StateIntervalMs = 1000;
constexpr int RebuildDelayMs = 750;
constexpr int RetryDelayMs = 3000;
}

WallpaperHost::WallpaperHost(QQmlEngine *engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_config(new HostConfig(this))
{
    m_rebuildTimer.setSingleShot(true);
    connect(&m_rebuildTimer, &QTimer::timeout, this, &WallpaperHost::rebuild);

    m_stateTimer.setInterval(StateIntervalMs);
    connect(&m_stateTimer, &QTimer::timeout, this, &WallpaperHost::tick);

    // React quickly to monitor changes; tick() also catches anything these miss.
    const auto rebuildSoon = [this] {
        scheduleRebuild(RebuildDelayMs);
    };
    connect(qGuiApp, &QGuiApplication::screenAdded, this, rebuildSoon);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, rebuildSoon);
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, rebuildSoon);
}

WallpaperHost::~WallpaperHost()
{
    stop();
}

bool WallpaperHost::start()
{
    m_component = new QQmlComponent(m_engine,
                                    QUrl(QStringLiteral("qrc:/BgEngineHost/qml/WallpaperWindow.qml")),
                                    QQmlComponent::PreferSynchronous,
                                    this);
    if (m_component->isError()) {
        qCritical().noquote() << "BgEngine: failed to load WallpaperWindow.qml:" << m_component->errorString();
        return false;
    }

    m_running = true;
    rebuild();
    m_stateTimer.start();
    return true;
}

void WallpaperHost::stop()
{
    if (!m_running) {
        return;
    }

    m_running = false;
    m_stateTimer.stop();
    m_rebuildTimer.stop();
    destroySurfaces();
    DesktopIntegration::restoreStaticWallpaper();
}

HostConfig *WallpaperHost::config() const
{
    return m_config;
}

void WallpaperHost::reloadConfig()
{
    m_config->reload();
    updatePauseState();
}

bool WallpaperHost::isManuallyPaused() const
{
    return m_manuallyPaused;
}

void WallpaperHost::setManuallyPaused(bool paused)
{
    if (m_manuallyPaused == paused) {
        return;
    }

    m_manuallyPaused = paused;
    updatePauseState();
    Q_EMIT manuallyPausedChanged();
}

void WallpaperHost::scheduleRebuild(int delayMs)
{
    if (m_running) {
        m_rebuildTimer.start(delayMs);
    }
}

void WallpaperHost::rebuild()
{
    if (!m_running) {
        return;
    }

    destroySurfaces();

    const QList<DesktopIntegration::Monitor> monitors = DesktopIntegration::monitors();
    for (const DesktopIntegration::Monitor &monitor : monitors) {
        QObject *object = m_component->createWithInitialProperties({
            {QStringLiteral("config"), QVariant::fromValue(m_config)},
        });
        auto *window = qobject_cast<QQuickWindow *>(object);
        if (!window) {
            qCritical().noquote() << "BgEngine: could not create a wallpaper window:" << m_component->errorString();
            delete object;
            continue;
        }

        if (!DesktopIntegration::attach(window, monitor)) {
            // Explorer may still be starting (login, or after a crash). Try again shortly.
            delete window;
            destroySurfaces();
            scheduleRebuild(RetryDelayMs);
            return;
        }

        m_surfaces.append({window, monitor});
    }

    updatePauseState();
}

void WallpaperHost::destroySurfaces()
{
    for (const Surface &surface : std::as_const(m_surfaces)) {
        delete surface.window;
    }
    m_surfaces.clear();

    // Only safe once no window is parented to the desktop layer anymore.
    DesktopIntegration::releaseDesktop();
}

void WallpaperHost::tick()
{
    if (m_rebuildTimer.isActive()) {
        return;
    }

    // Explorer restarted: our windows went with its desktop window.
    if (!m_surfaces.isEmpty() && !DesktopIntegration::desktopAlive()) {
        qInfo() << "BgEngine: desktop layer went away, reattaching";
        destroySurfaces();
        scheduleRebuild(RetryDelayMs);
        return;
    }

    // Resolution, arrangement or DPI changes.
    QList<DesktopIntegration::Monitor> attached;
    for (const Surface &surface : std::as_const(m_surfaces)) {
        attached.append(surface.monitor);
    }
    if (attached != DesktopIntegration::monitors()) {
        scheduleRebuild(RebuildDelayMs);
        return;
    }

    updatePauseState();
}

void WallpaperHost::updatePauseState()
{
    if (m_surfaces.isEmpty()) {
        return;
    }

    const WallpaperConfig &config = m_config->values();
    const bool pauseAll = m_manuallyPaused
        || (config.pauseOnBattery && DesktopIntegration::onBattery())
        || (config.pauseOnFullscreen && DesktopIntegration::presentationMode());

    QList<bool> covered(m_surfaces.size(), false);
    if (config.pauseOnFullscreen && !pauseAll) {
        QList<DesktopIntegration::Monitor> monitors;
        for (const Surface &surface : std::as_const(m_surfaces)) {
            monitors.append(surface.monitor);
        }
        covered = DesktopIntegration::fullscreenMonitors(monitors);
    }

    for (qsizetype i = 0; i < m_surfaces.size(); ++i) {
        m_surfaces[i].window->setProperty("paused", pauseAll || covered.value(i));
    }
}
