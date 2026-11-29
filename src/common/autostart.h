#pragma once

#include <QString>

// "Start BgEngine when I sign in". Windows only (HKCU Run key); a no-op elsewhere.
namespace Autostart
{
bool supported();
bool enabled();
void setEnabled(bool enabled, const QString &executable);
}
