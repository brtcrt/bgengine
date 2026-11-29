#include "desktopintegration.h"

#include <QDebug>
#include <QWindow>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <iterator>

// How this works
// --------------
// Explorer draws the wallpaper and the desktop icons. Sending Progman the
// undocumented message 0x052C makes it split the wallpaper into its own WorkerW
// window behind the icons. We parent our windows into that layer so they
// render above the static wallpaper but below the icons. This is the same trick
// Lively Wallpaper and Wallpaper Engine use; it is not a supported API.
//
// Two layouts exist:
//  * Before Windows 11 24H2: a top-level WorkerW sits right behind the top-level
//    window that hosts SHELLDLL_DefView (the icons). We become its child.
//  * Windows 11 24H2+: SHELLDLL_DefView and the wallpaper WorkerW are both
//    children of Progman. We become a child of Progman, z-ordered directly
//    below SHELLDLL_DefView (and therefore above the WorkerW).

namespace
{
constexpr UINT SpawnWorkerWMessage = 0x052C;

struct DesktopLayer
{
    HWND progman = nullptr;
    HWND parent = nullptr;      // window our wallpaper windows become children of
    HWND insertAfter = nullptr; // sibling to sit directly below (24H2 layout)
};

DesktopLayer g_layer;
QWindow *g_parentWrapper = nullptr; // QWindow::fromWinId(g_layer.parent)

BOOL CALLBACK findWorkerBehindIcons(HWND topLevel, LPARAM out)
{
    if (FindWindowExW(topLevel, nullptr, L"SHELLDLL_DefView", nullptr)) {
        // The wallpaper WorkerW is the next top-level WorkerW after the icon host.
        *reinterpret_cast<HWND *>(out) = FindWindowExW(nullptr, topLevel, L"WorkerW", nullptr);
        return FALSE;
    }
    return TRUE;
}

DesktopLayer locateLayer(HWND progman)
{
    DesktopLayer layer;
    layer.progman = progman;

    // 24H2+ layout
    HWND defView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    HWND innerWorker = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
    if (defView && innerWorker) {
        layer.parent = progman;
        layer.insertAfter = defView;
        return layer;
    }

    // Classic layout
    HWND worker = nullptr;
    EnumWindows(findWorkerBehindIcons, reinterpret_cast<LPARAM>(&worker));
    if (worker) {
        layer.parent = worker;
    }
    return layer;
}

DesktopLayer findDesktopLayer()
{
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) {
        return {};
    }

    // Different Windows builds respond to different parameters, try both.
    const WPARAM attempts[][2] = {{0xD, 0x1}, {0, 0}};
    for (const auto &params : attempts) {
        DWORD_PTR result = 0;
        SendMessageTimeoutW(progman, SpawnWorkerWMessage, params[0], params[1], SMTO_NORMAL, 1000, &result);

        DesktopLayer layer = locateLayer(progman);
        if (layer.parent) {
            return layer;
        }
    }

    qWarning() << "BgEngine: could not find the desktop WorkerW layer";
    return {};
}

BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        const RECT &r = info.rcMonitor;
        reinterpret_cast<QList<DesktopIntegration::Monitor> *>(data)->append({
            QRect(r.left, r.top, r.right - r.left, r.bottom - r.top),
            QString::fromWCharArray(info.szDevice),
        });
    }
    return TRUE;
}

bool isShellWindow(HWND window)
{
    if (window == GetShellWindow() || window == g_layer.parent || window == g_layer.progman) {
        return true;
    }

    wchar_t className[64] = {};
    GetClassNameW(window, className, static_cast<int>(std::size(className)));
    const QString name = QString::fromWCharArray(className);
    return name == QLatin1String("Progman") || name == QLatin1String("WorkerW")
        || name == QLatin1String("Shell_TrayWnd") || name == QLatin1String("Shell_SecondaryTrayWnd");
}
}

namespace DesktopIntegration
{
QList<Monitor> monitors()
{
    QList<Monitor> result;
    EnumDisplayMonitors(nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&result));
    return result;
}

bool attach(QWindow *window, const Monitor &monitor)
{
    if (!desktopAlive()) {
        releaseDesktop();
        g_layer = findDesktopLayer();
        if (!g_layer.parent) {
            return false;
        }
        g_parentWrapper = QWindow::fromWinId(reinterpret_cast<WId>(g_layer.parent));
    }

    // Qt makes this a real WS_CHILD of the Explorer window.
    window->setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    window->setParent(g_parentWrapper);
    window->show();

    // Position natively: the monitor rect is in physical screen pixels and the
    // parent's client area spans the virtual screen, so map between the two.
    POINT corners[2] = {
        {monitor.rect.left(), monitor.rect.top()},
        {monitor.rect.left() + monitor.rect.width(), monitor.rect.top() + monitor.rect.height()},
    };
    MapWindowPoints(HWND_DESKTOP, g_layer.parent, corners, 2);

    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const HWND insertAfter = g_layer.insertAfter ? g_layer.insertAfter : HWND_TOP;
    SetWindowPos(hwnd, insertAfter,
                 corners[0].x, corners[0].y,
                 corners[1].x - corners[0].x, corners[1].y - corners[0].y,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return true;
}

bool desktopAlive()
{
    return g_layer.parent && IsWindow(g_layer.parent) && FindWindowW(L"Progman", nullptr) == g_layer.progman;
}

void releaseDesktop()
{
    // The wrapper only refers to Explorer's window, deleting it doesn't destroy it.
    delete g_parentWrapper;
    g_parentWrapper = nullptr;
    g_layer = {};
}

QList<bool> fullscreenMonitors(const QList<Monitor> &monitors)
{
    QList<bool> covered(monitors.size(), false);

    HWND foreground = GetForegroundWindow();
    if (!foreground || isShellWindow(foreground) || !IsWindowVisible(foreground) || IsIconic(foreground)) {
        return covered;
    }

    RECT windowRect{};
    if (!GetWindowRect(foreground, &windowRect)) {
        return covered;
    }

    HMONITOR monitor = MonitorFromWindow(foreground, MONITOR_DEFAULTTONULL);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) {
        return covered;
    }

    const RECT &m = info.rcMonitor;
    const bool coversMonitor = windowRect.left <= m.left && windowRect.top <= m.top
        && windowRect.right >= m.right && windowRect.bottom >= m.bottom;
    if (!coversMonitor) {
        return covered;
    }

    const QRect monitorRect(m.left, m.top, m.right - m.left, m.bottom - m.top);
    for (qsizetype i = 0; i < monitors.size(); ++i) {
        if (monitors[i].rect == monitorRect) {
            covered[i] = true;
        }
    }
    return covered;
}

bool presentationMode()
{
    QUERY_USER_NOTIFICATION_STATE state{};
    if (FAILED(SHQueryUserNotificationState(&state))) {
        return false;
    }
    return state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

bool onBattery()
{
    SYSTEM_POWER_STATUS status{};
    return GetSystemPowerStatus(&status) && status.ACLineStatus == 0;
}

void restoreStaticWallpaper()
{
    // Re-applying the current wallpaper makes Explorer repaint over our last frame.
    wchar_t path[MAX_PATH] = {};
    if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path, 0)) {
        SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, path, SPIF_SENDCHANGE);
    }
}
}
