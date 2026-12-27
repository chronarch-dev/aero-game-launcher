// Aero Game Launcher - see Ecran.h.
#include "app/Ecran.h"

#include "app/TimpiPc.h"

namespace aero::app {

bool AcoperaTot(const RECT& f, const RECT& e) {
    return e.right > e.left && e.bottom > e.top && f.left <= e.left && f.top <= e.top && f.right >= e.right && f.bottom >= e.bottom;
}

std::wstring FaraCale(const std::wstring& cale) { return cale.substr(cale.find_last_of(L"\\/:") + 1); }

std::wstring CineTineEcranul() {
    const HWND h = GetForegroundWindow();
    if (!h || h == GetShellWindow() || h == GetDesktopWindow()) return {};
    RECT r{};
    MONITORINFO m{};
    m.cbSize = sizeof m;
    const HMONITOR monitor = MonitorFromWindow(h, MONITOR_DEFAULTTONULL);
    if (!monitor || !GetWindowRect(h, &r) || !GetMonitorInfoW(monitor, &m) || !AcoperaTot(r, m.rcMonitor)) return {};
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    // from the list: a program started as administrator is in it too, while its path is not said
    if (const auto procese = ProcesePc())
        for (const ProcesPc& p : *procese)
            if (p.pid == pid) return FaraCale(p.nume);
    return FaraCale(CaleProces(pid));
}

int StareaEcranuluiDin(HRESULT(WINAPI* intreaba)(QUERY_USER_NOTIFICATION_STATE*)) {
    QUERY_USER_NOTIFICATION_STATE s{};
    return SUCCEEDED(intreaba(&s)) ? static_cast<int>(s) : 0;
}
int StareaEcranului() { return StareaEcranuluiDin(SHQueryUserNotificationState); }

bool AcoperitaDin(const RECT& zona, DWORD alNostru, const std::function<DWORD(POINT)>& alCui) {
    const LONG w = zona.right - zona.left, h = zona.bottom - zona.top;
    for (LONG y = 1; y < 10; y += 2)  // tenths: 1, 3, 5, 7, 9
        for (LONG x = 1; x < 10; x += 2) {
            const DWORD cine = alCui(POINT{zona.left + w * x / 10, zona.top + h * y / 10});
            if (cine == 0 || cine != alNostru) return true;
        }
    return false;
}

bool Acoperita(HWND fereastra) {
    RECT zona{};
    POINT colt{};
    if (!GetClientRect(fereastra, &zona) || !ClientToScreen(fereastra, &colt)) return true;  // there is no such window: nothing of ours is seen
    OffsetRect(&zona, colt.x, colt.y);
    const DWORD noi = GetCurrentProcessId();
    // The game that runs beside the launcher ("game") is this same exe, started by what measures it: it always stands over a part of this window, and it is not another program
    const auto AcelasiExe = [noi](DWORD pid) {
        const std::wstring al = CaleProces(pid);
        return !al.empty() && CompareStringOrdinal(al.c_str(), -1, CaleProces(noi).c_str(), -1, TRUE) == CSTR_EQUAL;
    };
    return AcoperitaDin(zona, noi, [&](POINT p) {
        DWORD pid = 0;
        if (const HWND h = WindowFromPoint(p)) GetWindowThreadProcessId(h, &pid);
        return pid != 0 && pid != noi && AcelasiExe(pid) ? noi : pid;
    });
}

std::optional<unsigned> ProtectiaEcranului() {
    BOOL pornita = FALSE;
    INT secunde = 0;
    if (!SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE, 0, &pornita, 0)) return std::nullopt;
    if (!pornita) return 0u;
    if (!SystemParametersInfoW(SPI_GETSCREENSAVETIMEOUT, 0, &secunde, 0)) return std::nullopt;
    return secunde > 0 ? static_cast<unsigned>(secunde) : 0u;
}

}  // namespace aero::app
