// Aero Game Launcher - the window's size and place: the outer size for a client area at a DPI, the smallest size, and the saved place
// brought back whole onto a monitor. No window and no settings here: AeroTests checks every case.
#pragma once
#include <windows.h>

namespace aero::app {

// The scale a window is drawn at, from what Windows says (0 = nothing): of the window itself (Windows 10 1607 and newer), of the monitor it is on (Windows 10 1507 and
// 1511 have only this one), and the one for all the monitors (Windows 7)
constexpr UINT DpiDin(UINT alFerestrei, UINT alMonitorului, UINT alTuturor) {
    return alFerestrei ? alFerestrei : alMonitorului ? alMonitorului : alTuturor ? alTuturor : 96u;
}

// the outer size (0, 0 based) of a window whose client area is cw x ch in 96-DPI pixels. The client area and the frame are scaled
// with the SAME dpi: two different ones made the smallest window cut its own content.
RECT MarimeFereastra(int cw, int ch, UINT dpi);

// Windows 10 and 11 draw a window 7 pixels (at 96 DPI) narrower than its rectangle on the left, right and bottom: a window snapped to
// the edge is saved a few pixels outside. The area a window may use, with that invisible frame added; Windows 7 has none.
RECT ZonaFerestrei(const RECT& lucru, bool ramaInvizibila, UINT dpi);

// `salvat` cut to the area's size, then moved just enough to be whole inside it; one that is already inside stays as it is
RECT AduInZona(RECT salvat, const RECT& zona);

// the smallest outer size: the client area cw x ch at `dpi`, but never more than the area (a small screen wins)
SIZE MarimeMinima(int cw, int ch, UINT dpi, const RECT& zona);

// The saved place as it is used now: a size saved at another scale (`dpiSalvat`, 0 = not known) is brought to this one, is never under `minim`, and is
// whole inside `zona`
RECT LoculSalvat(RECT salvat, UINT dpiSalvat, UINT dpi, const RECT& zona, const SIZE& minim);

// A window's place to save: the normal one also while it is maximized or minimized, in screen pixels. `maximizata` = maximized, or minimized from there.
// false = Windows does not say
bool LoculNormal(HWND h, RECT& loc, bool& maximizata);

}  // namespace aero::app
