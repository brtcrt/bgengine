#include "autostart.h"

#include <QDir>
#include <QSettings>

namespace
{
#ifdef Q_OS_WIN
const QString RunValueName = QStringLiteral("BgEngine");

QSettings runKey()
{
    return QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                     QSettings::NativeFormat);
}
#endif
}

namespace Autostart
{
bool supported()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

bool enabled()
{
#ifdef Q_OS_WIN
    return runKey().contains(RunValueName);
#else
    return false;
#endif
}

void setEnabled(bool enabled, const QString &executable)
{
#ifdef Q_OS_WIN
    QSettings key = runKey();
    if (enabled && !executable.isEmpty()) {
        key.setValue(RunValueName, QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(executable)));
    } else {
        key.remove(RunValueName);
    }
#else
    Q_UNUSED(enabled)
    Q_UNUSED(executable)
#endif
}
}
