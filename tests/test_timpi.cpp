// Tests: whose the processor time of the PC was (src/app/TimpiPc): the arithmetic on numbers written by hand, which dwm.exe is the one of Windows, then
// Windows' own answers, with a program that only has its name running beside it.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "Consum.h"
#include "PornireLauncher.h"
#include "Test.h"
#include "app/TimpiPc.h"

namespace aero::test {
namespace {

using namespace aero::app;

bool Este(const std::optional<double>& x, double asteptat) { return x && std::fabs(*x - asteptat) < 1e-9; }

std::uint64_t Folosit(HANDLE p) {
    FILETIME c{}, e{}, k{}, u{};
    if (!GetProcessTimes(p, &c, &e, &k, &u)) return 0;
    return ULARGE_INTEGER{{k.dwLowDateTime, k.dwHighDateTime}}.QuadPart + ULARGE_INTEGER{{u.dwLowDateTime, u.dwHighDateTime}}.QuadPart;
}
const ProcesPc* CuPid(const std::vector<ProcesPc>& v, DWORD pid) {
    const auto i = std::find_if(v.begin(), v.end(), [&](const ProcesPc& p) { return p.pid == pid; });
    return i == v.end() ? nullptr : &*i;
}

void TestSocoteala() {
    // 1000 of processor time, 700 of it idle (Windows counts the idle one in the kernel's), 60 ours, 40 measured: 200 are the others', 50 of them dwm.exe's
    TimpiPc a, b;
    a.kernelCuLiber = 5000;
    a.utilizator = 3000;
    a.liber = 4000;
    a.ai = 100;
    a.dwm = TimpiPc::Dwm{7, 900};
    b.kernelCuLiber = 5900;
    b.utilizator = 3100;
    b.liber = 4700;
    b.ai = 160;
    b.dwm = TimpiPc::Dwm{7, 950};
    AERO_CHECK(Este(AltiiProcent(a, b, 40), 15) && Este(DwmProcent(a, b), 5));
    AERO_CHECK(Este(AltiiProcent(a, b, 190), 0) && Este(AltiiProcent(a, b, 500), 0));  // never under 0
    AERO_CHECK(!AltiiProcent(a, a, 0) && !DwmProcent(a, a));                            // no time between them
    // nobody can say what dwm.exe used, before or after, or it is another one now: no figure of its own, and it stays among the others
    for (int cum = 0; cum < 4; ++cum) {
        TimpiPc x = a, y = b;
        if (cum == 0) x.dwm.reset();
        if (cum == 1) y.dwm.reset();
        if (cum == 2) y.dwm->pid = 8;
        if (cum == 3) y.dwm->timp = 800;
        AERO_CHECK(!DwmProcent(x, y) && Este(AltiiProcent(x, y, 40), 20));
    }
}

void TestCare() {
    wchar_t s[MAX_PATH] = {};
    const std::wstring sistem(s, GetSystemDirectoryW(s, MAX_PATH));
    std::map<DWORD, std::wstring> cai;
    const auto Care = [&](const std::vector<ProcesPc>& v, bool compus) {
        const auto d = GasesteDwm(v, [&](DWORD pid) { return cai[pid]; }, compus);
        return d ? d->pid : 0;
    };
    const ProcesPc joc{1, L"game.exe", 5}, unu{2, L"dwm.exe", 10}, doi{3, L"DWM.exe", 20};
    // Windows 8 and newer: its place is not said
    AERO_CHECK(Care({joc, unu}, true) == 2 && Care({joc}, true) == 0 && Care({}, true) == 0);
    AERO_CHECK(Care({joc, unu}, false) == 0);      // the windows are not put together: it may not run at all, and this one is only called so
    AERO_CHECK(Care({unu, joc, doi}, true) == 0);  // two, and nobody can say which
    cai[3] = L"D:\\Games\\dwm.exe";                // one of them lies elsewhere: not it, in whatever order they come
    AERO_CHECK(Care({unu, joc, doi}, true) == 2 && Care({doi, joc, unu}, true) == 2 && Care({doi}, true) == 0 && Care({doi}, false) == 0);
    cai[3] = sistem + L"\\x\\dwm.exe";
    AERO_CHECK(Care({doi, unu}, true) == 2 && Care({doi}, true) == 0);
    // Windows 7: its place is said, and is enough
    cai[2] = sistem + L"\\DWM.EXE";
    AERO_CHECK(Care({unu, doi}, true) == 2 && Care({doi, unu}, false) == 2);
    cai[3].clear();
    AERO_CHECK(Care({doi, unu}, true) == 2 && Care({unu, doi}, true) == 2);
    cai[1] = sistem + L"\\dwm.exe";
    AERO_CHECK(Care({joc}, true) == 0);
    const auto d = GasesteDwm({unu}, [&](DWORD) { return std::wstring(); }, true);
    AERO_CHECK(d && d->timp == 10);
}

// the real one, when Windows says it here (a PC with a desktop, and not a Windows 7 with the glass turned off), then a program called dwm.exe that lies in
// another folder beside it: that is one of the others
void TestPePcUlAcesta() {
    constexpr int kAdevarat = 2, kFals = 5;
    const TimpiPc t0 = TimpiAcum();
    if (!t0.dwm) {
        Sarite(kAdevarat, "Windows does not say here what dwm.exe uses");
    } else {
        Sleep(500);
        const TimpiPc b = TimpiAcum();
        const auto dwm = DwmProcent(t0, b);
        std::printf("info: dwm.exe: process %lu, %.2f%% of the processor in half a second, its place %s\n", t0.dwm->pid, dwm.value_or(-1),
                    CaleProces(t0.dwm->pid).empty() ? "not said" : "said");
        AERO_CHECK(b.dwm && b.dwm->pid == t0.dwm->pid && dwm && *dwm >= 0 && *dwm <= 100);
        const auto toate = ProcesePc();
        const ProcesPc* p = toate ? CuPid(*toate, t0.dwm->pid) : nullptr;
        AERO_CHECK(p && CompareStringOrdinal(p->nume.c_str(), -1, L"dwm.exe", -1, TRUE) == CSTR_EQUAL && p->timp >= b.dwm->timp);
    }

    if (!ProcesePc()) return Sarite(kFals, "Windows does not list the processes here");
    const HANDLE fals = PornesteConsum({0, 100, 6}, L"dwm.exe");
    AERO_CHECK(fals != nullptr);
    Sleep(2500);
    const DWORD pid = fals ? GetProcessId(fals) : 0;
    const auto acum = ProcesePc();
    const ProcesPc* p = acum ? CuPid(*acum, pid) : nullptr;
    const TimpiPc t1 = TimpiAcum();
    // it is there, and works, half of it in the kernel: the list says both halves, in the units of GetProcessTimes, or it would be off by a second
    AERO_CHECK(p && CompareStringOrdinal(p->nume.c_str(), -1, L"dwm.exe", -1, TRUE) == CSTR_EQUAL && p->timp > 10000000 &&
               std::fabs(static_cast<double>(p->timp) - static_cast<double>(Folosit(fals))) < 3e6);
    AERO_CHECK(p && !CaleProces(pid).empty() && !GasesteDwm({*p}, CaleProces, true));  // alone in the list, it is still not the one of Windows
    // the real one is still found beside it, or still not
    AERO_CHECK(t1.dwm.has_value() == t0.dwm.has_value() && (!t1.dwm || t1.dwm->pid == t0.dwm->pid));
    // so all it used is among the others
    const double tot = static_cast<double>(t1.kernelCuLiber - t0.kernelCuLiber + t1.utilizator - t0.utilizator), alLui = p ? static_cast<double>(p->timp) : 1e18;
    AERO_CHECK(AltiiProcent(t0, t1, 0).value_or(0) >= 100 * alLui / tot * 0.9);
    if (fals) {
        const std::wstring unde = CaleProces(pid);
        TerminateProcess(fals, 0);
        WaitForSingleObject(fals, 5000);
        CloseHandle(fals);
        // a program of that name outside of the system folder does not stay on anybody's disk; Windows may hold it for a moment after it has ended
        for (int i = 0; i < 40 && !unde.empty() && !DeleteFileW(unde.c_str()); ++i) Sleep(50);
    }
}

}  // namespace

void TestTimpi() {
    TestSocoteala();
    TestCare();
    TestPePcUlAcesta();
}

}  // namespace aero::test
