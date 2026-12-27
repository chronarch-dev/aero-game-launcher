// Aero Game Launcher - see Zona.h.
#include "app/Zona.h"

#include <algorithm>

#include "common/Dll.h"

namespace aero::app {

RECT MarimeFereastra(int cw, int ch, UINT dpi) {
    using PAdjustForDpi = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    RECT r{0, 0, MulDiv(cw, static_cast<int>(dpi), 96), MulDiv(ch, static_cast<int>(dpi), 96)};
    // user32.dll is a KnownDLL and already loaded: GetModuleHandle is enough. The function exists only on Windows 10 1607 and newer.
    static const auto f = Functie<PAdjustForDpi>(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi");
    if (f) f(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    else AdjustWindowRectEx(&r, WS_OVERLAPPEDWINDOW, FALSE, 0);
    return {0, 0, r.right - r.left, r.bottom - r.top};
}

RECT ZonaFerestrei(const RECT& lucru, bool ramaInvizibila, UINT dpi) {
    const LONG x = ramaInvizibila ? MulDiv(7, static_cast<int>(dpi), 96) : 0;
    return {lucru.left - x, lucru.top, lucru.right + x, lucru.bottom + x};
}

RECT AduInZona(RECT salvat, const RECT& zona) {
    const LONG w = std::min(salvat.right - salvat.left, zona.right - zona.left);
    const LONG h = std::min(salvat.bottom - salvat.top, zona.bottom - zona.top);
    const LONG x = std::clamp(salvat.left, zona.left, zona.right - w);
    const LONG y = std::clamp(salvat.top, zona.top, zona.bottom - h);
    return {x, y, x + w, y + h};
}

SIZE MarimeMinima(int cw, int ch, UINT dpi, const RECT& zona) {
    const RECT r = MarimeFereastra(cw, ch, dpi);
    return {std::min(r.right, zona.right - zona.left), std::min(r.bottom, zona.bottom - zona.top)};
}

RECT LoculSalvat(RECT salvat, UINT dpiSalvat, UINT dpi, const RECT& zona, const SIZE& minim) {
    LONG w = salvat.right - salvat.left, h = salvat.bottom - salvat.top;
    if (dpiSalvat != 0 && dpi != 0 && dpiSalvat != dpi) {
        w = MulDiv(w, static_cast<int>(dpi), static_cast<int>(dpiSalvat));
        h = MulDiv(h, static_cast<int>(dpi), static_cast<int>(dpiSalvat));
    }
    salvat.right = salvat.left + std::max(w, minim.cx);
    salvat.bottom = salvat.top + std::max(h, minim.cy);
    return AduInZona(salvat, zona);
}

bool LoculNormal(HWND h, RECT& loc, bool& maximizata) {
    const bool minimizata = IsIconic(h) != FALSE;
    maximizata = IsZoomed(h) != FALSE;
    if (!minimizata && !maximizata) return GetWindowRect(h, &loc) != FALSE;
    WINDOWPLACEMENT p{};
    p.length = sizeof p;
    if (!GetWindowPlacement(h, &p)) return false;
    if (minimizata && (p.flags & WPF_RESTORETOMAXIMIZED)) maximizata = true;
    // rcNormalPosition counts from the work area's corner, not from the monitor's: a taskbar at the top or on the left moves it
    loc = p.rcNormalPosition;
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(MonitorFromRect(&loc, MONITOR_DEFAULTTONEAREST), &mi))
        OffsetRect(&loc, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    return true;
}

}  // namespace aero::app
