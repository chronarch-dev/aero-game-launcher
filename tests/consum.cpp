// Tests - see Consum.h.
#include "Consum.h"

#include <windows.h>
#include <intrin.h>
#include <psapi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "PornireLauncher.h"

namespace aero::test {
namespace {

bool Numar(const std::wstring& s, unsigned minim, unsigned maxim, unsigned& out) {
    if (s.empty() || s.size() > 6 || std::any_of(s.begin(), s.end(), [](wchar_t c) { return c < L'0' || c > L'9'; })) return false;
    out = static_cast<unsigned>(std::stoul(s));
    return out >= minim && out <= maxim;
}

double Secunde() {  // since the first call
    static const auto Citeste = [] {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        return t.QuadPart;
    };
    static const long long inceput = Citeste();
    LARGE_INTEGER f{};
    QueryPerformanceFrequency(&f);
    return static_cast<double>(Citeste() - inceput) / static_cast<double>(f.QuadPart);
}
void AsteaptaPana(double t) {
    for (double raman; (raman = t - Secunde()) > 0;) Sleep(std::max<DWORD>(1, static_cast<DWORD>(raman * 1000)));
}

// so many MB of its own, all of it written: Windows gives nothing until it is touched
class Memorie {
public:
    explicit Memorie(unsigned mb) : cere_(mb > 0) {
        const std::size_t n = static_cast<std::size_t>(mb) << 20;
        if (cere_) p_ = static_cast<unsigned char*>(VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        for (std::size_t i = 0; p_ && i < n; i += 4096) p_[i] = static_cast<unsigned char>(i >> 12 | 1);
    }
    ~Memorie() {
        if (p_) VirtualFree(p_, 0, MEM_RELEASE);
    }
    Memorie(const Memorie&) = delete;
    Memorie& operator=(const Memorie&) = delete;
    bool Buna() const { return p_ || !cere_; }

private:
    bool cere_;
    unsigned char* p_ = nullptr;
};
// its pages leave the RAM, and are still its own. false = they did not
bool GolesteRam(unsigned mb) {
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
    PROCESS_MEMORY_COUNTERS m{};
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m) && (mb < 50 || m.WorkingSetSize < static_cast<SIZE_T>(mb) << 19);
}

// The cycles this thread has run, and how many there are in a second
double Tacte() {
    ULONG64 n = 0;
    QueryThreadCycleTime(GetCurrentThread(), &n);
    return static_cast<double>(n);
}
double TactePeSecunda() {
    const double t = Secunde();
    const std::uint64_t a = __rdtsc();
    Sleep(100);
    return static_cast<double>(__rdtsc() - a) / (Secunde() - t);
}

// Works until this thread has run `tinta` cycles, or the clock says `pana`: a quarter of a millisecond in its own code, then as much in the kernel, which copies
// memory for it (the same call on every Windows since 7)
void Lucreaza(double tinta, double pana, double tactePeSecunda) {
    static unsigned char din[256 * 1024] = {1}, la[256 * 1024];
    static volatile unsigned suma = 0;
    const auto felie = static_cast<std::uint64_t>(tactePeSecunda / 4000);
    while (Tacte() < tinta && Secunde() < pana) {
        for (const std::uint64_t t = __rdtsc(); __rdtsc() - t < felie;) suma = suma * 31 + 7;
        for (const std::uint64_t t = __rdtsc(); __rdtsc() - t < felie;) {
            SIZE_T n = 0;
            ReadProcessMemory(GetCurrentProcess(), din, la, sizeof la, &n);
        }
    }
}

// a right this process already has, turned on or off
bool PuneDrept(const wchar_t* drept, bool pornit) {
    HANDLE jeton = nullptr;
    TOKEN_PRIVILEGES p{};
    p.PrivilegeCount = 1;
    p.Privileges[0].Attributes = pornit ? SE_PRIVILEGE_ENABLED : 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &jeton)) return false;
    const bool pus = LookupPrivilegeValueW(nullptr, drept, &p.Privileges[0].Luid) && AdjustTokenPrivileges(jeton, FALSE, &p, 0, nullptr, nullptr) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(jeton);
    return pus;
}

bool Scrie(unsigned ori) {
    if (ori == 0) return true;
    wchar_t eu[MAX_PATH] = {};
    const std::wstring f = std::wstring(eu, GetModuleFileNameW(nullptr, eu, MAX_PATH)) + L".written" + std::to_wstring(GetCurrentProcessId());
    const HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const char mie[1000] = {};
    bool ok = true;
    for (unsigned i = 0; i < ori; ++i) {
        DWORD n = 0;
        ok = WriteFile(h, mie, sizeof mie, &n, nullptr) && n == sizeof mie && ok;
    }
    CloseHandle(h);
    return ok;
}

}  // namespace

bool CitesteConsum(const std::vector<std::wstring>& a, Consum& c) {
    c = {};
    if (a.size() < 3 || !Numar(a[0], 0, 100000, c.mb) || !Numar(a[1], 0, 100, c.procent) || !Numar(a[2], 1, 3600, c.secunde)) return false;
    for (std::size_t i = 3; i < a.size(); ++i) {
        const bool areUrmator = i + 1 < a.size();
        if (a[i] == L"--child" && !c.copil) c.copil = true;
        else if (a[i] == L"--closed" && !c.inchis) c.inchis = true;
        else if (a[i] == L"--spike" && c.varf == 0 && areUrmator && Numar(a[i + 1], 1, 100000, c.varf)) ++i;
        else if (a[i] == L"--write" && c.scrieri == 0 && areUrmator && Numar(a[i + 1], 1, 100000, c.scrieri)) ++i;
        else if (a[i] == L"--more" && c.inca == 0 && areUrmator && Numar(a[i + 1], 1, 100, c.inca)) ++i;
        else if (a[i] == L"--short" && c.scurt == 0 && areUrmator && Numar(a[i + 1], 1, 3600, c.scurt)) ++i;
        else return false;
    }
    return true;
}

std::wstring LinieConsum(const Consum& c) {
    std::wstring s = std::to_wstring(c.mb) + L" " + std::to_wstring(c.procent) + L" " + std::to_wstring(c.secunde);
    if (c.varf) s += L" --spike " + std::to_wstring(c.varf);
    if (c.scrieri) s += L" --write " + std::to_wstring(c.scrieri);
    if (c.copil) s += L" --child";
    if (c.inchis) s += L" --closed";
    if (c.inca) s += L" --more " + std::to_wstring(c.inca);
    if (c.scurt) s += L" --short " + std::to_wstring(c.scurt);
    return s;
}

bool SeInchide() {
    ACL nimeni{};
    SECURITY_DESCRIPTOR sd{};
    return InitializeAcl(&nimeni, sizeof nimeni, ACL_REVISION) && InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) &&
           SetSecurityDescriptorDacl(&sd, TRUE, &nimeni, FALSE) && SetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, &sd);
}

bool AreDrept(const wchar_t* drept) {
    HANDLE jeton = nullptr;
    PRIVILEGE_SET p{};
    p.PrivilegeCount = 1;
    BOOL are = FALSE;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &jeton)) return false;
    const bool stiut = LookupPrivilegeValueW(nullptr, drept, &p.Privilege[0].Luid) && PrivilegeCheck(jeton, &p, &are);
    CloseHandle(jeton);
    return stiut && are;
}
FaraDrept::FaraDrept(const wchar_t* drept) : drept_(drept), era_(AreDrept(drept)) {
    if (era_) PuneDrept(drept_, false);
}
FaraDrept::~FaraDrept() {
    if (era_) PuneDrept(drept_, true);
}

int Consuma(const Consum& c) {
    Secunde();
    if (c.inchis && !c.copil && !SeInchide()) return 2;
    Consum altul = c;  // another one like it, alone
    altul.copil = false;
    altul.inca = altul.scurt = 0;
    for (unsigned i = 0; i < c.inca + (c.copil ? 1 : 0) + (c.scurt ? 1 : 0); ++i) {
        if (c.scurt && i == 0) altul.secunde = c.scurt;
        else altul.secunde = c.secunde;
        const HANDLE h = PornesteConsum(altul);
        if (!h) return 2;
        CloseHandle(h);
    }
    const Memorie aLui(c.mb);
    if (!aLui.Buna()) return 2;
    if (!GolesteRam(c.mb)) return 4;
    const double tacte = c.procent ? TactePeSecunda() : 0, capat = c.secunde, mijloc = capat / 2;
    bool trecut = false;  // the middle of its time
    for (double t; (t = Secunde()) < capat;) {
        if (!trecut && t >= mijloc) {
            trecut = true;
            if (c.varf) {
                const Memorie inPlus(c.varf);
                if (!inPlus.Buna()) return 2;
                AsteaptaPana(t + 0.1);
            }
            if (!Scrie(c.scrieri)) return 2;
            continue;
        }
        // One second at a time: the work first, then rest. Windows keeps the times in steps of up to 16 ms, so short stretches of work would be kept wrongly
        const double pana = std::min({std::floor(t) + 1, capat, trecut ? capat : mijloc});
        if (c.procent) Lucreaza(tacte * pana * c.procent / 100, pana, tacte);
        AsteaptaPana(pana);
    }
    return c.procent && Tacte() < tacte * (capat * c.procent / 100 - capat * 0.01) ? 3 : 0;
}

}  // namespace aero::test
