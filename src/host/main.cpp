#include "appicon.h"
#include "hostipc.h"
#include "wallpaperconfig.h"
#include "hosttray.h"
#include "wallpaperhost.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlEngine>
#include <QTimer>

// bgengine-host: the Windows counterpart of the Plasma wallpaper package.
// Runs in the tray, draws BgEngineView behind the desktop icons on every monitor
// and reloads whenever bgengine-preview applies new settings.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("bgengine-host"));
    QApplication::setOrganizationName(QStringLiteral("brtcrt"));
    QApplication::setApplicationDisplayName(QStringLiteral("BgEngine"));
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(bgengineIcon());

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Animated shader and video wallpapers."));
    parser.addHelpOption();
    const QCommandLineOption quitOption(QStringLiteral("quit"), QStringLiteral("Stop the running BgEngine host."));
    parser.addOption(quitOption);
    parser.process(app);

    // Single instance: if one is already running, hand it the command and leave.
    const bool quitRequested = parser.isSet(quitOption);
    if (HostIpc::send(quitRequested ? "quit" : "reload") || quitRequested) {
        return 0;
    }

    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    const QString serverName = HostIpc::serverName();
    if (!server.listen(serverName)) {
        // A crashed instance can leave a stale socket file behind on Unix.
        QLocalServer::removeServer(serverName);
        if (!server.listen(serverName)) {
            qWarning() << "BgEngine: settings changes won't apply live:" << server.errorString();
        }
    }

    QQmlEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + QStringLiteral("/../qml"));
    engine.addImportPath(QStringLiteral(BGENGINE_BUILD_IMPORT_PATH));

    const bool firstLaunch = !WallpaperConfig::exists();

    WallpaperHost host(&engine);
    HostTray tray(&host);

    QObject::connect(&server, &QLocalServer::newConnection, &server, [&server, &host] {
        while (QLocalSocket *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QLocalSocket::readyRead, socket, [socket, &host] {
                bool quit = false;
                while (socket->canReadLine()) {
                    const QByteArray command = socket->readLine().trimmed();
                    if (command == "reload") {
                        host.reloadConfig();
                    } else if (command == "quit") {
                        quit = true;
                    }
                }
                socket->write("ok\n");
                socket->flush();
                if (quit) {
                    QTimer::singleShot(0, qApp, &QCoreApplication::quit);
                }
            });
        }
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &host, &WallpaperHost::stop);

    if (!host.start()) {
        return 1;
    }
    tray.show();
    if (firstLaunch) {
        tray.showWelcome();
    }

    return app.exec();
}
