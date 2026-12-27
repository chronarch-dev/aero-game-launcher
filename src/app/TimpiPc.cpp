// Aero Game Launcher - see TimpiPc.h.
#include "app/TimpiPc.h"

#include <wtsapi32.h>

#include "common/Dll.h"

namespace aero::app {
namespace {

using PCompus = HRESULT(WINAPI*)(BOOL*);

std::uint64_t Numar(const FILETIME& t) { return ULARGE_INTEGER{{t.dwLowDateTime, t.dwHighDateTime}}.QuadPart; }
bool LaFel(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }

bool FerestreCompuse() {
    static const auto intreaba = Functie<PCompus>(IncarcaDllSistem(L"dwmapi.dll"), "DwmIsCompositionEnabled");
    BOOL da = FALSE;
    return intreaba && SUCCEEDED(intreaba(&da)) && da;
}

std::uint64_t Tot(const TimpiPc& a, const TimpiPc& b) { return b.kernelCuLiber - a.kernelCuLiber + b.utilizator - a.utilizator; }
std::optional<std::uint64_t> AlDwm(const TimpiPc& a, const TimpiPc& b) {
    if (!a.dwm || !b.dwm || a.dwm->pid != b.dwm->pid || b.dwm->timp < a.dwm->timp) return std::nullopt;
    return b.dwm->timp - a.dwm->timp;
}

}  // namespace

std::optional<std::vector<ProcesPc>> ProcesePc() {
    // not imported: wtsapi32.dll is not one of the libraries Windows 7 always takes from its own folder
    static const HMODULE dll = IncarcaDllSistem(L"wtsapi32.dll");
    static const auto enumera = Functie<decltype(&WTSEnumerateProcessesExW)>(dll, "WTSEnumerateProcessesExW");
    static const auto elibereaza = Functie<decltype(&WTSFreeMemoryExW)>(dll, "WTSFreeMemoryExW");
    DWORD sesiune = 0, nivel = 1, n = 0;
    LPWSTR brut = nullptr;
    if (!enumera || !elibereaza || !ProcessIdToSessionId(GetCurrentProcessId(), &sesiune)) return std::nullopt;
    if (!enumera(WTS_CURRENT_SERVER_HANDLE, &nivel, sesiune, &brut, &n) || !brut) return std::nullopt;
    std::vector<ProcesPc> r;
    const auto* p = reinterpret_cast<const WTS_PROCESS_INFO_EXW*>(brut);
    for (DWORD i = 0; i < n; ++i)
        r.push_back({p[i].ProcessId, p[i].pProcessName ? p[i].pProcessName : L"",
                     static_cast<std::uint64_t>(p[i].KernelTime.QuadPart) + static_cast<std::uint64_t>(p[i].UserTime.QuadPart)});
    elibereaza(WTSTypeProcessInfoLevel1, brut, n);
    return r;
}

std::wstring CaleProces(DWORD pid) {
    const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return {};
    std::wstring s(1024, L'\0');
    DWORD n = static_cast<DWORD>(s.size());
    s.resize(QueryFullProcessImageNameW(p, 0, s.data(), &n) ? n : 0);
    CloseHandle(p);
    return s;
}

std::optional<TimpiPc::Dwm> GasesteDwm(const std::vector<ProcesPc>& procese, const std::function<std::wstring(DWORD)>& cale, bool compus) {
    wchar_t s[MAX_PATH] = {};
    const UINT n = GetSystemDirectoryW(s, MAX_PATH);
    const std::wstring alWindows = n > 0 && n < MAX_PATH ? std::wstring(s, n) + L"\\dwm.exe" : L"";
    std::optional<TimpiPc::Dwm> ramas;
    int ramasi = 0;
    for (const ProcesPc& p : procese) {
        if (!LaFel(p.nume, L"dwm.exe")) continue;
        const std::wstring unde = cale(p.pid);
        if (!unde.empty() && LaFel(unde, alWindows)) return TimpiPc::Dwm{p.pid, p.timp};
        if (!unde.empty()) continue;  // it lies elsewhere: only the name is the same
        ++ramasi;
        ramas = TimpiPc::Dwm{p.pid, p.timp};
    }
    return compus && ramasi == 1 ? ramas : std::nullopt;
}

TimpiPc TimpiAcum() {
    TimpiPc t;
    FILETIME l{}, k{}, u{}, creat{}, iesit{}, ek{}, eu{};
    if (GetSystemTimes(&l, &k, &u)) {
        t.liber = Numar(l);
        t.kernelCuLiber = Numar(k);
        t.utilizator = Numar(u);
    }
    if (GetProcessTimes(GetCurrentProcess(), &creat, &iesit, &ek, &eu)) t.ai = Numar(ek) + Numar(eu);
    if (const auto procese = ProcesePc()) t.dwm = GasesteDwm(*procese, CaleProces, FerestreCompuse());
    return t;
}

std::optional<double> DwmProcent(const TimpiPc& a, const TimpiPc& b) {
    const std::uint64_t tot = Tot(a, b);
    const auto dwm = AlDwm(a, b);
    if (tot == 0 || !dwm) return std::nullopt;
    return 100.0 * static_cast<double>(*dwm) / static_cast<double>(tot);
}

std::optional<double> AltiiProcent(const TimpiPc& a, const TimpiPc& b, std::uint64_t masurate) {
    const std::uint64_t tot = Tot(a, b), nuAleLor = b.liber - a.liber + b.ai - a.ai + masurate + AlDwm(a, b).value_or(0);
    if (tot == 0) return std::nullopt;
    return nuAleLor >= tot ? 0.0 : 100.0 * static_cast<double>(tot - nuAleLor) / static_cast<double>(tot);
}

}  // namespace aero::app
