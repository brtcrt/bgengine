#include "hosttray.h"

#include "appicon.h"
#include "autostart.h"
#include "hostconfig.h"
#include "wallpaperhost.h"

#include <QAction>
#include <QApplication>
#include <QProcess>
#include <QStandardPaths>

HostTray::HostTray(WallpaperHost *host, QObject *parent)
    : QObject(parent)
    , m_host(host)
{
    QAction *title = m_menu.addAction(QStringLiteral("BgEngine"));
    title->setEnabled(false);
    m_menu.addSeparator();

    QAction *settings = m_menu.addAction(QStringLiteral("Choose wallpaper..."));
    m_menu.setDefaultAction(settings);
    connect(settings, &QAction::triggered, this, &HostTray::openSettings);

    m_pauseAction = m_menu.addAction(QStringLiteral("Pause"));
    m_pauseAction->setCheckable(true);
    connect(m_pauseAction, &QAction::toggled, m_host, &WallpaperHost::setManuallyPaused);
    connect(m_host, &WallpaperHost::manuallyPausedChanged, this, [this] {
        m_pauseAction->setChecked(m_host->isManuallyPaused());
    });

    m_menu.addSeparator();

    m_pauseFullscreenAction = m_menu.addAction(QStringLiteral("Pause during games and fullscreen apps"));
    m_pauseFullscreenAction->setCheckable(true);
    connect(m_pauseFullscreenAction, &QAction::triggered, this, [this](bool checked) {
        setPauseRule(true, checked);
    });

    m_pauseBatteryAction = m_menu.addAction(QStringLiteral("Pause on battery"));
    m_pauseBatteryAction->setCheckable(true);
    connect(m_pauseBatteryAction, &QAction::triggered, this, [this](bool checked) {
        setPauseRule(false, checked);
    });

    if (Autostart::supported()) {
        m_autostartAction = m_menu.addAction(QStringLiteral("Start when I sign in"));
        m_autostartAction->setCheckable(true);
        connect(m_autostartAction, &QAction::triggered, this, [](bool checked) {
            Autostart::setEnabled(checked, QCoreApplication::applicationFilePath());
        });
    }

    // The settings window can change these too, so refresh whenever the menu opens.
    connect(&m_menu, &QMenu::aboutToShow, this, [this] {
        if (m_autostartAction) {
            m_autostartAction->setChecked(Autostart::enabled());
        }
    });

    m_menu.addSeparator();

    QAction *reload = m_menu.addAction(QStringLiteral("Reload"));
    connect(reload, &QAction::triggered, m_host, &WallpaperHost::reloadConfig);

    QAction *quit = m_menu.addAction(QStringLiteral("Turn off live wallpaper"));
    connect(quit, &QAction::triggered, qApp, &QCoreApplication::quit);

    connect(m_host->config(), &HostConfig::changed, this, &HostTray::syncFromConfig);
    syncFromConfig();

    m_tray.setIcon(bgengineIcon());
    m_tray.setToolTip(QStringLiteral("BgEngine live wallpaper"));
    m_tray.setContextMenu(&m_menu);
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) {
            openSettings();
        }
    });
}

void HostTray::show()
{
    m_tray.show();
}

void HostTray::showWelcome()
{
    m_tray.showMessage(QStringLiteral("BgEngine is running"),
                       QStringLiteral("Your live wallpaper lives here in the tray. Click the icon to choose a different one."),
                       QSystemTrayIcon::Information,
                       8000);
    openSettings();
}

void HostTray::openSettings()
{
    QString preview = QStandardPaths::findExecutable(QStringLiteral("bgengine-preview"),
                                                     {QCoreApplication::applicationDirPath()});
    if (preview.isEmpty()) {
        preview = QStandardPaths::findExecutable(QStringLiteral("bgengine-preview"));
    }

    if (preview.isEmpty() || !QProcess::startDetached(preview, {})) {
        m_tray.showMessage(QStringLiteral("BgEngine"),
                           QStringLiteral("The settings window is missing. Try downloading BgEngine again."),
                           QSystemTrayIcon::Warning);
    }
}

void HostTray::syncFromConfig()
{
    const WallpaperConfig &config = m_host->config()->values();
    m_pauseFullscreenAction->setChecked(config.pauseOnFullscreen);
    m_pauseBatteryAction->setChecked(config.pauseOnBattery);
}

void HostTray::setPauseRule(bool fullscreen, bool enabled)
{
    WallpaperConfig config = m_host->config()->values();
    if (fullscreen) {
        config.pauseOnFullscreen = enabled;
    } else {
        config.pauseOnBattery = enabled;
    }
    m_host->config()->update(config);
}
