#pragma once

#include <QByteArray>
#include <QString>

// The host listens on a per-user local socket (a named pipe on Windows).
// Commands are single lines: "reload" (re-read WallpaperConfig) and "quit".
namespace HostIpc
{
QString serverName();

// Returns true if a running host received the command.
bool send(const QByteArray &command, int timeoutMs = 1000);

// Path to the bgengine-host executable next to the calling app, or empty.
QString hostExecutable();
}
