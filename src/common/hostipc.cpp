#include "hostipc.h"

#include <QCoreApplication>
#include <QLocalSocket>
#include <QStandardPaths>

namespace HostIpc
{
QString serverName()
{
    // Named pipes are machine wide on Windows, so keep one per user session.
    QString user = qEnvironmentVariable("USERNAME");
    if (user.isEmpty()) {
        user = qEnvironmentVariable("USER");
    }
    return QStringLiteral("bgengine-host-") + user;
}

bool send(const QByteArray &command, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }

    socket.write(command + '\n');
    if (!socket.waitForBytesWritten(timeoutMs)) {
        return false;
    }

    // The host answers "ok" once it has handled the command.
    socket.waitForReadyRead(timeoutMs);
    socket.disconnectFromServer();
    return true;
}

QString hostExecutable()
{
    const QString local = QStandardPaths::findExecutable(QStringLiteral("bgengine-host"),
                                                         {QCoreApplication::applicationDirPath()});
    return local.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("bgengine-host")) : local;
}
}
