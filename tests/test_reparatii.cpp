// Tests: an update while something else happens at the same time - a second updater, the installer, a file that changes or is held in the
// middle of the work. test_stari.cpp starts from what a power cut left; here the work itself is disturbed. Everything is in
// teste_reparatii_tmp\, next to AeroTests.exe, and removed at the end.
#include <windows.h>
#include <knownfolders.h>
#include <psapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "Pachet.h"
#include "PornireLauncher.h"
#include "Test.h"
#include "app/Locuri.h"
#include "app/Setari.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/PeProbe.h"
#include "common/WindowsVersion.h"
#include "common/Zip.h"
#include "launcher/Pornire.h"
#include "update/Instalator.h"
#include "update/Lacat.h"
#include "update/Online.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::update::Loc;
using aero::update::RezultatInstalare;
using aero::update::RezultatSetup;
using Octeti = std::vector<std::uint8_t>;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string Continut(const std::wstring& c) {
    Octeti b;
    std::string e;
    return aero::fs::CitesteFisier(c, b, 1u << 20, &e) ? std::string(b.begin(), b.end()) : "<missing>";
}

void Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    AERO_CHECK(aero::fs::CreeazaDosare(c.substr(0, c.find_last_of(L'\\')), &e) && aero::fs::ScrieFisier(c, s.data(), s.size(), &e));
}

// A copy of this program in the place of one of ours (LasaLinia, below): started, it only leaves its command line next to it
void PuneProba(const std::wstring& exe) {
    wchar_t eu[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, eu, MAX_PATH);
    Octeti b;
    std::string e;
    AERO_CHECK(aero::fs::CitesteFisier(eu, b, 256u << 20, &e));
    // as a program without a console, like the launcher: for one that has it, started by a program without, Windows opens a terminal on the person's screen
    const std::size_t antet = b.size() > 0x40 ? b[0x3C] | b[0x3D] << 8 : 0, subsistem = antet + 4 + 20 + 68;  // the same place in PE32 and PE32+
    AERO_CHECK(b.size() > subsistem + 2 && b[subsistem] == IMAGE_SUBSYSTEM_WINDOWS_CUI);
    if (b.size() > subsistem + 2) b[subsistem] = IMAGE_SUBSYSTEM_WINDOWS_GUI;
    Pune(exe, std::string(b.begin(), b.end()));
    AERO_CHECK(aero::pe::SondeazaFisier(exe).subsistem == IMAGE_SUBSYSTEM_WINDOWS_GUI);
}
// The window with which a program of ours waits for a person, on this thread's desktop: "<title>: <text>"; "" = it has none. One without words (Windows puts a shadow under a message, a window
// too) is said only when there is no other. `inchide`: the program is ended too
std::string Agatat(const std::wstring& exe, bool inchide) {
    struct Cautat {
        const std::wstring& exe;
        std::string spune;
        DWORD pid = 0;
    } c{exe, {}};
    EnumWindows([](HWND w, LPARAM l) -> BOOL {
        Cautat& x = *reinterpret_cast<Cautat*>(l);
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        const HANDLE p = IsWindowVisible(w) ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
        if (!p) return TRUE;
        std::wstring cale(32768, L'\0');
        DWORD n = static_cast<DWORD>(cale.size());
        const bool alLui = QueryFullProcessImageNameW(p, 0, cale.data(), &n) && CompareStringOrdinal(cale.c_str(), static_cast<int>(n), x.exe.c_str(), -1, TRUE) == CSTR_EQUAL;
        CloseHandle(p);
        if (!alLui) return TRUE;
        wchar_t titlu[256] = {}, text[1024] = {};
        DWORD_PTR r = 0;
        GetWindowTextW(w, titlu, 256);
        if (const HWND t = GetDlgItem(w, 0xFFFF)) SendMessageTimeoutW(t, WM_GETTEXT, 1024, reinterpret_cast<LPARAM>(text), SMTO_ABORTIFHUNG, 1000, &r);  // where a message box has its words
        const bool cuvinte = titlu[0] || text[0];
        if (!cuvinte) GetClassNameW(w, titlu, 256);
        if (cuvinte || x.spune.empty()) x.spune = (cuvinte ? "" : "a window without words, ") + aero::json::Utf8(titlu) + ": " + aero::json::Utf8(text), x.pid = pid;
        return !cuvinte;
    }, reinterpret_cast<LPARAM>(&c));
    if (const HANDLE capat = inchide && c.pid ? OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, c.pid) : nullptr) {
        TerminateProcess(capat, 9);
        WaitForSingleObject(capat, 5000);
        CloseHandle(capat);
    }
    return c.spune;
}
// It ends by itself in this time. If not, what it waits with is said; the one who started it ends it
bool SeTermina(const LauncherPornit& l, const std::wstring& exe, DWORD ms) {
    if (l && WaitForSingleObject(l.Proces(), ms) == WAIT_OBJECT_0) return true;
    std::printf("  it has not ended; its window: %s\n", Agatat(exe, false).c_str());
    return false;
}

// what it left, once it has ended; "<missing>" = nobody started it. One that still waits for a click by then fails here, by its window's name, and is ended: else it would keep its folder, and
// every test after this one would fail for it
std::string Linia(const std::wstring& exe) {
    const std::wstring f = exe + L".line";
    std::string s = Continut(f), e;
    for (int i = 0; i < 200 && s == "<missing>"; ++i) {
        Sleep(50);
        s = Continut(f);
    }
    for (int i = 0; i < 200 && aero::fs::EFolosit(exe); ++i) Sleep(50);
    if (s == "<missing>" || aero::fs::EFolosit(exe)) {  // a program that runs does not hold its own file, so it is not seen by that alone
        const std::string fereastra = Agatat(exe, true);
        if (!fereastra.empty()) std::printf("  it waits for a click: %s\n", fereastra.c_str());
        AERO_CHECK(fereastra.empty());
    }
    aero::fs::StergeFisier(f, &e);
    return s;
}
// ... and where it ran: its current folder, then the person's folders as Windows gives them to it (local, roaming, temporary). Written before the line
std::vector<std::wstring> Unde(const std::wstring& exe) {
    std::vector<std::wstring> r;
    std::wstring s = aero::json::Utf16(Continut(exe + L".where"));
    std::string e;
    aero::fs::StergeFisier(exe + L".where", &e);
    for (std::size_t p; (p = s.find(L'\n')) != std::wstring::npos; s.erase(0, p + 1)) r.push_back(aero::fs::CaleCompleta(s.substr(0, p)));
    r.resize(4);
    return r;
}

// what the launcher takes from Windows at run time (IncarcaDllSistem). The last one is not in Windows 7
constexpr const wchar_t* kDlluriSistem[] = {L"version.dll", L"bcrypt.dll", L"dwmapi.dll", L"wtsapi32.dll", L"winhttp.dll", L"shcore.dll", L"dwrite.dll", L"dxgi.dll", L"d3d11.dll", L"d3d9.dll", L"pdh.dll", L"d3d12.dll"};

// TestVeciniiDllurilor, in the copy: before each of them is loaded, a file that is no DLL under the name of each one it needs and that is not loaded yet
std::string IncarcaCuVecini(const std::wstring& exe) {
    wchar_t sistem[MAX_PATH] = {};
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\')), dinSistem = std::wstring(sistem, GetSystemDirectoryW(sistem, MAX_PATH)) + L"\\";
    std::string s, e;
    aero::fs::PermiteDosar(dosar);
    for (const wchar_t* nume : kDlluriSistem) {
        std::vector<std::wstring> vecini;
        for (const std::string& i : aero::pe::SondeazaFisier(dinSistem + nume).importuri) {
            const std::wstring v = aero::json::Utf16(i);
            const bool set = _wcsnicmp(v.c_str(), L"api-ms-", 7) == 0 || _wcsnicmp(v.c_str(), L"ext-ms-", 7) == 0;  // names of sets, not of files
            if (!set && !GetModuleHandleW(v.c_str()) && aero::fs::ScrieFisier(dosar + L"\\" + v, "no DLL", 6, &e)) vecini.push_back(v);
        }
        const bool lipsa = _wcsicmp(nume, L"d3d12.dll") == 0 && GetFileAttributesW((dinSistem + nume).c_str()) == INVALID_FILE_ATTRIBUTES;
        bool bun = (aero::IncarcaDllSistem(nume) == nullptr) == lipsa;
        for (const std::wstring& v : vecini) {
            wchar_t c[MAX_PATH] = {};
            const HMODULE m = GetModuleHandleW(v.c_str());
            bun = bun && (!m || (GetModuleFileNameW(m, c, MAX_PATH) && _wcsnicmp(c, dinSistem.c_str(), dinSistem.size()) == 0));
        }
        s += aero::json::Utf8(nume) + " " + std::to_string(vecini.size()) + " " + (bun ? "1" : "0") + ";";
    }
    return s;
}

// TestDllPlantat, in the copy: what Windows may ask for by name in our place and is no KnownDLL. A file that is no DLL is put next to the copy under each name that
// is not loaded yet, then the name is asked for as Windows does. "<name> <1 = Windows' own, from its folder>;"
std::string CereDupaNume(const std::wstring& exe, const std::function<void()>& paza) {
    wchar_t sistem[MAX_PATH] = {};
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\')), dinSistem = std::wstring(sistem, GetSystemDirectoryW(sistem, MAX_PATH)) + L"\\";
    std::string s, e;
    aero::fs::PermiteDosar(dosar);
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, nullptr);  // no message on the person's screen about a file that is no DLL
    std::vector<const wchar_t*> puse;
    for (const wchar_t* nume : {L"cryptbase.dll", L"uxtheme.dll", L"dwmapi.dll", L"propsys.dll", L"ntmarta.dll", L"profapi.dll", L"winmm.dll", L"xmllite.dll", L"winspool.drv", L"mpr.dll", L"sspicli.dll", L"userenv.dll"})
        if (!GetModuleHandleW(nume) && aero::fs::ScrieFisier(dosar + L"\\" + nume, "no DLL", 6, &e)) puse.push_back(nume);
    paza();
    for (const wchar_t* nume : puse) {
        wchar_t c[MAX_PATH] = {};
        const HMODULE m = LoadLibraryExW(nume, nullptr, 0);
        const bool alLui = m && GetModuleFileNameW(m, c, MAX_PATH) && _wcsnicmp(c, dinSistem.c_str(), dinSistem.size()) == 0;
        s += aero::json::Utf8(nume) + (alLui ? " 1;" : " 0;");
    }
    return s;
}

// TestDllPlantat, in the copy: a window and the folder dialog, as our installer has them (nothing is shown), and every DLL that came with them, by where Windows
// took it from: "here:<name>;" = next to the copy, "there:<name>;" = the system folder, "other:<name>;" = somewhere else (a side-by-side one)
std::string DlluriDupaFereastra(const std::wstring& exe, const std::function<void()>& paza) {
    wchar_t sistem[MAX_PATH] = {};
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\') + 1), dinSistem = std::wstring(sistem, GetSystemDirectoryW(sistem, MAX_PATH)) + L"\\";
    const auto Module = [] {
        std::vector<HMODULE> m(1024);
        DWORD n = 0;
        if (!EnumProcessModules(GetCurrentProcess(), m.data(), static_cast<DWORD>(m.size() * sizeof(HMODULE)), &n)) n = 0;
        m.resize(std::min<std::size_t>(m.size(), n / sizeof(HMODULE)));
        return m;
    };
    aero::fs::PermiteDosar(dosar);  // the answer goes there
    const std::vector<HMODULE> inainte = Module();
    paza();  // what the fallback takes beforehand is counted too: it has to come from the system folder
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const HWND f = CreateWindowExW(0, L"EDIT", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    IFileOpenDialog* d = nullptr;
    const bool gata = f && SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)));
    std::string s;
    for (const HMODULE m : Module()) {
        if (std::find(inainte.begin(), inainte.end(), m) != inainte.end()) continue;
        wchar_t c[MAX_PATH] = {};
        const std::wstring p(c, GetModuleFileNameW(m, c, MAX_PATH));
        const auto In = [&p](const std::wstring& unde) { return _wcsnicmp(p.c_str(), unde.c_str(), unde.size()) == 0 && p.find(L'\\', unde.size()) == std::wstring::npos; };
        s += (In(dosar) ? "here:" : In(dinSistem) ? "there:" : "other:") + aero::json::Utf8(p.substr(p.find_last_of(L'\\') + 1)) + ";";
    }
    if (d) d->Release();
    if (f) DestroyWindow(f);
    if (SUCCEEDED(com)) CoUninitialize();
    return gata ? s : "no window";
}

// opened so that nobody can move, delete or read it
class Tinut {
public:
    explicit Tinut(const std::wstring& c) : h_(CreateFileW(c.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {
        AERO_CHECK(h_ != INVALID_HANDLE_VALUE);
    }
    ~Tinut() {
        if (h_ != INVALID_HANDLE_VALUE) CloseHandle(h_);
    }
    Tinut(const Tinut&) = delete;
    Tinut& operator=(const Tinut&) = delete;

private:
    HANDLE h_;
};

// a mutex taken by somebody the rest of us have only `drepturi` on (0 = none), as when its owner was started as administrator
class Strain {
public:
    Strain(const std::wstring& nume, DWORD drepturi) {
        SID_IDENTIFIER_AUTHORITY lume = SECURITY_WORLD_SID_AUTHORITY;
        PSID toti = nullptr;
        alignas(DWORD) BYTE lista[128] = {};
        const PACL acl = reinterpret_cast<PACL>(lista);
        SECURITY_DESCRIPTOR sd{};
        if (AllocateAndInitializeSid(&lume, 1, SECURITY_WORLD_RID, 0, 0, 0, 0, 0, 0, 0, &toti) && InitializeAcl(acl, sizeof lista, ACL_REVISION) &&
            (!drepturi || AddAccessAllowedAce(acl, ACL_REVISION, drepturi, toti)) &&
            InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) && SetSecurityDescriptorDacl(&sd, TRUE, acl, FALSE)) {
            SECURITY_ATTRIBUTES sa{sizeof sa, &sd, FALSE};
            h_ = CreateMutexW(&sa, TRUE, nume.c_str());
        }
        if (toti) FreeSid(toti);
    }
    ~Strain() { Termina(); }
    Strain(const Strain&) = delete;
    Strain& operator=(const Strain&) = delete;
    bool Bun() const { return h_ != nullptr; }
    void Termina() const {
        if (!h_) return;
        ReleaseMutex(h_);
        CloseHandle(h_);
        h_ = nullptr;
    }

private:
    mutable HANDLE h_ = nullptr;
};

// everything below the folder, path = content, folders too
void Arbore(const std::wstring& dosar, const std::wstring& rel, std::vector<std::string>& out) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + rel + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        const bool d = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        out.push_back(aero::json::Utf8(rel + L"\\" + n) + (d ? "\\" : " = " + Continut(dosar + rel + L"\\" + n)));
        if (d) Arbore(dosar, rel + L"\\" + n, out);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

// the last time anything about the file changed, its name included: a rename there and back leaves its trace here
long long Schimbat(const std::wstring& c) {
    const HANDLE h = CreateFileW(c.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    FILE_BASIC_INFO b{};
    if (h != INVALID_HANDLE_VALUE) {
        GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b);
        CloseHandle(h);
    }
    return b.ChangeTime.QuadPart;
}

struct Banc {
    std::wstring baza = DosarExe() + L"\\teste_reparatii_tmp";
    aero::update::Tinta t;
    Loc& l = t.loc;
    CheiePachet k;
    std::string e;
    std::wstring nou, vechi, next, jurnal, parcat;

    Banc() {
        aero::fs::Reseteaza();
        aero::fs::Rabdare(0);  // a file that is held here stays held: nothing is waited for (TestTinutOClipa has the other half)
        AERO_CHECK(aero::fs::PermiteDosar(baza));
        t.loc = Loc{baza + L"\\rad", baza + L"\\date"};
        nou = l.radacina + L"\\.aero-new";
        vechi = l.radacina + L"\\.aero-old";
        next = aero::update::DosarNext(l);
        jurnal = aero::update::FisierJurnal(l);
        parcat = aero::update::FisierJurnalPrev(l);
        DeLaZero();
    }
    ~Banc() {
        AERO_CHECK(Sterge());
        AERO_CHECK(aero::fs::Stare().refuzate == 0);
        aero::fs::Reseteaza();
        aero::fs::Rabdare(1000);
    }

    // the exe of a program that has just ended may be held for a moment longer, by Windows or by an antivirus; what we would hold stays held
    bool Sterge() {
        std::string prima;
        for (int i = 0; i < 100; ++i) {
            if (aero::fs::StergeArbore(baza, &e) && !Exista(baza)) {
                if (i) std::printf("  info: the test folder was held for %d ms: %s\n", i * 50, prima.c_str());
                return true;
            }
            if (prima.empty()) prima = e;
            Sleep(50);
        }
        std::printf("  the test folder cannot be deleted: %s\n", prima.c_str());
        return false;
    }
    void DeLaZero() { AERO_CHECK(Sterge() && aero::fs::CreeazaDosare(baza, &e)); }

    // the launcher's exe FIRST in the manifest; `multe` small files give the work a length that another thread can meet
    static Pac Versiunea(std::int64_t build, int multe = 0, std::vector<std::string> inPlus = {}) {
        const std::string v = " " + std::to_string(build);
        Pac p;
        p.build = build;
        p.fisiere = {{"AeroGame.exe", "MZ launcher" + v}, {"AeroUpdater.exe", "MZ updater" + v}, {"app/a.dll", "a" + v}};
        for (int i = 0; i < multe; ++i) p.fisiere.insert(p.fisiere.begin() + 1, {"many/" + std::to_string(1000 + i) + ".dat", "many" + v});
        for (const std::string& f : inPlus) p.fisiere.push_back({f, "extra" + v});
        return p;
    }
    RezultatSetup Instaleaza(const Pac& p) {
        const Octeti b = Fa(k, p);
        return aero::update::InstaleazaComplet(b.data(), b.size(), t, true, k.publica);
    }
    // exactly this version, every file of it, and nothing of the transaction left
    bool Intreaga(const Pac& p) const {
        for (const auto& f : p.fisiere) {
            std::wstring c = aero::json::Utf16(f.first);
            std::replace(c.begin(), c.end(), L'/', L'\\');
            if (Continut(l.radacina + L"\\" + c) != f.second) return false;
        }
        return Curat();
    }
    bool Curat() const {
        const aero::update::Resturi r = aero::update::ResturiTranzactie(l);
        return std::none_of(r.dosare.begin(), r.dosare.end(), Exista) && std::none_of(r.fisiere.begin(), r.fisiere.end(), Exista);
    }
    std::vector<std::string> Tot() const {
        std::vector<std::string> v;
        Arbore(baza, L"", v);
        std::sort(v.begin(), v.end());
        return v;
    }
    // version 1 installed, then an update to 2 cut in the middle of its swap: a.dll replaced, the rest still waits
    void Intrerupt() {
        DeLaZero();
        AERO_CHECK(Instaleaza(Versiunea(1)).ok);
        AERO_CHECK(aero::fs::Muta(l.radacina + L"\\app\\a.dll", vechi + L"\\app\\a.dll", &e));
        Pune(l.radacina + L"\\app\\a.dll", "a 2");
        Pune(nou + L"\\AeroGame.exe", "MZ launcher 2");
        Pune(nou + L"\\AeroUpdater.exe", "MZ updater 2");
        Pune(next + L"\\manifest.json", "{}");
        Pune(jurnal, R"({"format": 1, "state": "swap", "from_build": 1, "from_rev": 0, "to_build": 2, "to_rev": 0, "files": [
            {"path": "app/a.dll", "existed": true, "new": true}, {"path": "AeroUpdater.exe", "existed": true, "new": true},
            {"path": "AeroGame.exe", "existed": true, "new": true}]})");
    }
    // the same, and the old a.dll is nowhere any more: only the installer can repair it
    void Pierdut() {
        Intrerupt();
        AERO_CHECK(aero::fs::StergeFisier(vechi + L"\\app\\a.dll", &e));
        RezultatInstalare r;
        AERO_CHECK(aero::update::Reia(l, &r) && !r.ok && !r.restaurat && Exista(jurnal));
    }
};

// this process' rights, cut: it may look at the names of the whole PC, not make one there
HANDLE JetonTaiat() {
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID taiat = nullptr;
    HANDLE eu = nullptr, mic = nullptr, fir = nullptr;
    if (AllocateAndInitializeSid(&nt, 1, SECURITY_RESTRICTED_CODE_RID, 0, 0, 0, 0, 0, 0, 0, &taiat) &&
        OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY, &eu)) {
        SID_AND_ATTRIBUTES sid{taiat, 0};
        if (CreateRestrictedToken(eu, 0, 0, nullptr, 0, nullptr, 1, &sid, &mic))
            DuplicateTokenEx(mic, TOKEN_IMPERSONATE | TOKEN_QUERY, nullptr, SecurityImpersonation, TokenImpersonation, &fir);
    }
    if (mic) CloseHandle(mic);
    if (eu) CloseHandle(eu);
    if (taiat) FreeSid(taiat);
    return fir;
}

// the tests' own door to the launcher. A copy of this program stands for it, so that a door that fails starts nothing either
void TestUsa() {
    Banc b;
    const std::wstring exe = b.l.radacina + L"\\AeroGame.exe", steag = b.l.radacina + L"\\portable.flag", setari = b.l.radacina + L"\\data\\settings.json";
    PuneProba(exe);
    PornireLauncher p = Pregateste(b.baza, exe, L"");
    AERO_CHECK(CeLipseste(p).empty());
    {
        const LauncherPornit l(p);
        AERO_CHECK(l && l.DeCeNu().empty() && Linia(exe) == aero::json::Utf8(L"\"" + exe + L"\""));
        // the variables are not only set: they are what Windows itself answers there
        const std::vector<std::wstring> unde = Unde(exe);
        AERO_CHECK(unde[0] == b.l.radacina);
        for (std::size_t i = 1; i < unde.size(); ++i) {
            if (aero::fs::Acopera(b.baza, unde[i]) == 0) std::printf("  the person's folder %zu: %s\n", i, aero::json::Utf8(unde[i]).c_str());
            AERO_CHECK(aero::fs::Acopera(b.baza, unde[i]) > 0);
        }
    }
    // each thing missing, one at a time: not started, and it says what
    const std::wstring afara = DosarExe();
    std::vector<std::pair<std::string, std::function<void()>>> strica = {
        {"portable.flag", [&] { AERO_CHECK(aero::fs::StergeFisier(steag, &b.e)); }},
        {"updates", [&] { AERO_CHECK(aero::fs::StergeFisier(setari, &b.e)); }},
        {"updates", [&] { Pune(setari, R"({"updates": "auto"})"); }},
        {"updates", [&] { Pune(setari, "not settings"); }},
        {"the launcher is not", [&] { p.exe = afara + L"\\teste_nobody\\AeroGame.exe"; }},  // where there is none: a broken door must find nothing either
        {"next to AeroTests", [&] { p.dosar = afara.substr(0, afara.find_last_of(L'\\')); }},
        {"next to AeroTests", [&] { p.dosar = afara; }},
    };
    for (const wchar_t* v : {L"LOCALAPPDATA", L"APPDATA", L"USERPROFILE", L"TEMP", L"TMP"}) {
        const std::string nume = aero::json::Utf8(v) + " does";
        strica.push_back({nume, [&p, v] { p.mediu.erase(v); }});
        strica.push_back({nume, [&p, v, afara] { p.mediu[v] = afara; }});
        strica.push_back({nume, [&p, v] { p.mediu[v] += L"\\nowhere"; }});
    }
    for (const auto& [ce, cum] : strica) {
        p = Pregateste(b.baza, exe, L"");
        AERO_CHECK(CeLipseste(p).empty());
        cum();
        const LauncherPornit l(p);
        if (l || l.DeCeNu().find(ce) == std::string::npos) std::printf("  the door, without \"%s\": %s\n", ce.c_str(), l ? "STARTED" : l.DeCeNu().c_str());
        AERO_CHECK(!l && l.DeCeNu().find(ce) != std::string::npos);
    }
    Sleep(200);
    AERO_CHECK(!Exista(exe + L".line"));
    // it ends with the test, and so does what it has started: here the one that stays is started by the first, which has ended already
    {
        const LauncherPornit l(Pregateste(b.baza, exe, L"--twice"));
        for (int i = 0; i < 200 && !Exista(exe + L".line"); ++i) Sleep(50);
        AERO_CHECK(l && WaitForSingleObject(l.Proces(), 5000) == WAIT_OBJECT_0 && Exista(exe + L".line") && aero::fs::EFolosit(exe));
    }
    for (int i = 0; i < 60 && aero::fs::EFolosit(exe); ++i) Sleep(50);
    AERO_CHECK(!aero::fs::EFolosit(exe));
    // no test has another door. First, that one would be seen: a file with each of the ways to start a program, and one with none
    const std::wstring altele = b.baza + L"\\other tests";
    Pune(altele + L"\\test_clean.cpp", "nothing is started here");
    // 15: Windows' and C's own, then every function and class of ours that starts the program it is given (the class that measures the launcher, the tool that uses
    // it, the updater's and the installer's own start): a test that used one of them by itself would start the launcher past this door
    AERO_CHECK(AltePorniri(altele).empty() && kPorniri.size() == 15);
    for (const std::string& ce : kPorniri) {
        Pune(altele + L"\\test_x.cpp", "    " + ce + "(exe);\n");
        AERO_CHECK(AltePorniri(altele) == std::vector<std::string>{"test_x.cpp: " + ce});
    }
    // ... as it would be written there. (In two pieces here: this file is one of those that are looked at)
    const std::string clasa = std::string("Masura") + "tor";
    Pune(altele + L"\\test_x.cpp", "#include \"app/" + clasa + ".h\"\n    const aero::app::" + clasa + " m({dosar + L\"\\\\AeroGame.exe\", L\"\"});\n");
    AERO_CHECK(AltePorniri(altele) == std::vector<std::string>{"test_x.cpp: " + clasa});
    // this file may have four of them, by their names; the other eleven are seen in it too
    Pune(altele + L"\\test_x.cpp", "nothing");
    std::string toate;
    std::vector<std::string> vazute;
    for (const std::string& ce : kPorniri) {
        toate += ce + "(exe);\n";
        if (ce != "PornesteDinNou" && ce != "PornesteUpdater" && ce != "ReiaUpdateNeterminat" && ce != "PornesteProgram") vazute.push_back("test_reparatii.cpp: " + ce);
    }
    Pune(altele + L"\\test_reparatii.cpp", toate);
    AERO_CHECK(vazute.size() == 11 && AltePorniri(altele) == vazute);
    for (const std::string& s : AltePorniri(DosarExe() + L"\\..\\..\\..\\tests")) {
        std::printf("  started without the door: %s\n", s.c_str());
        AERO_CHECK(false);
    }
}

// The real launcher, started as a person starts it while somebody works in its folder. On a desktop of its own: nobody sees its message, and no
// game loses the screen for it. The message is found, checked and closed; the start must end by itself, with nobody else's window opened.
// `laMesaj` = what happens while the message is read; `dupa` = what is looked at once it has ended, with the desktop still there: a program it has
// just started lives on that desktop too
void PornesteSiCiteste(PornireLauncher p, const std::wstring& date, const std::function<void()>& laMesaj = {}, const std::function<void()>& dupa = {}) {
    p.birou = L"aero_tests_" + std::to_wstring(GetCurrentProcessId());
    const HDESK birou = CreateDesktopW(p.birou.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    AERO_CHECK(birou != nullptr);
    if (!birou) return;
    if (const LauncherPornit l(p); !l) {
        std::printf("  the launcher was not started: %s\n", l.DeCeNu().c_str());
        AERO_CHECK(false);
    } else {
        struct Cautat {
            DWORD pid;
            HWND h;
        } c{l.Pid(), nullptr};
        bool vazut = false, liber = false;
        std::thread([&] {
            if (!SetThreadDesktop(birou)) return;
            for (int i = 0; i < 200 && !c.h && WaitForSingleObject(l.Proces(), 50) == WAIT_TIMEOUT; ++i)
                EnumWindows([](HWND w, LPARAM l) -> BOOL {
                    Cautat& x = *reinterpret_cast<Cautat*>(l);
                    DWORD pid = 0;
                    wchar_t clasa[16] = {};
                    GetWindowThreadProcessId(w, &pid);
                    if (pid != x.pid || !IsWindowVisible(w) || !GetClassNameW(w, clasa, 16) || lstrcmpW(clasa, L"#32770") != 0) return TRUE;
                    x.h = w;
                    return FALSE;
                }, reinterpret_cast<LPARAM>(&c));
            if (!c.h) return;
            vazut = aero::app::SeFoloseste(date);
            liber = !aero::app::ExistaSemn(aero::app::NumeMutex(date));
        }).join();
        if (laMesaj) laMesaj();
        std::thread([&] {
            if (c.h && SetThreadDesktop(birou)) PostMessageW(c.h, WM_CLOSE, 0, 0);
        }).join();
        DWORD cod = 99;
        const bool iesit = WaitForSingleObject(l.Proces(), 10000) == WAIT_OBJECT_0;
        GetExitCodeProcess(l.Proces(), &cod);
        AERO_CHECK(c.h && vazut && liber);
        AERO_CHECK(iesit && cod == 0);
        if (dupa) dupa();
    }
    CloseDesktop(birou);
}

// what a start does before its window, while somebody works in its folder, and with an update that was left unfinished
void TestPornirea() {
    Banc b;
    const std::wstring mutex = aero::app::NumeMutex(b.l.date);
    int spus = 0;
    using aero::launcher::Asteptare;
    AERO_CHECK(aero::launcher::AsteaptaUpdate(b.l.date, [] { return false; }, [&] { ++spus; }) == Asteptare::Porneste && spus == 0);
    // done by the time the person closes the message: the launcher that is there now starts, not this one
    bool lucreaza = true, vazut = false, liber = false;
    const auto Lucreaza = [&] { return lucreaza; };
    AERO_CHECK(aero::launcher::AsteaptaUpdate(b.l.date, Lucreaza, [&] {
        ++spus;
        vazut = aero::app::SeFoloseste(b.l.date);
        liber = !aero::app::ExistaSemn(mutex);
        lucreaza = false;
    }) == Asteptare::DinNou);
    AERO_CHECK(spus == 1 && vazut && liber && !aero::app::SeFoloseste(b.l.date));
    lucreaza = true;  // still at it
    AERO_CHECK(aero::launcher::AsteaptaUpdate(b.l.date, Lucreaza, [&] { ++spus; }) == Asteptare::Iesi && spus == 2);
    // a second start, and the first launcher has no window for a moment, or none any more: asked again, its window first, until one of the two passes
    using aero::launcher::AlDoilea;
    using aero::launcher::AsteaptaPrimul;
    int intrebat = 0, plecat = 0;
    AERO_CHECK(AsteaptaPrimul([&] { return ++intrebat == 4; }, [&] { return ++plecat, false; }, 10000) == AlDoilea::Trimis && intrebat == 4 && plecat == 3);
    AERO_CHECK(AsteaptaPrimul([] { return true; }, [] { return true; }, 0) == AlDoilea::Trimis);  // it has answered: nobody starts beside it
    intrebat = plecat = 0;
    AERO_CHECK(AsteaptaPrimul([&] { return ++intrebat, false; }, [&] { return ++plecat == 3; }, 10000) == AlDoilea::Porneste && intrebat == 3);
    const ULONGLONG t0 = GetTickCount64();
    AERO_CHECK(AsteaptaPrimul([] { return false; }, [] { return false; }, 200) == AlDoilea::NuRaspunde);
    const ULONGLONG cat = GetTickCount64() - t0;
    AERO_CHECK(cat >= 190 && cat < 3000);
    // with the same arguments
    const std::wstring exe = b.baza + L"\\new place\\AeroGame.exe", pachet = L"D:\\Down loads\\next.agupdate";
    std::wstring er;
    PuneProba(exe);
    // in the same current folder too, or a file given by a short name would be looked for in another place
    wchar_t aici[MAX_PATH] = {};
    AERO_CHECK(GetCurrentDirectoryW(MAX_PATH, aici) != 0 && SetCurrentDirectoryW(b.baza.c_str()));
    AERO_CHECK(aero::launcher::PornesteDinNou(exe, {L"--portable", L"--library", L"D:\\", pachet}, &er) && er.empty());
    AERO_CHECK(SetCurrentDirectoryW(aici));
    AERO_CHECK(Linia(exe) == aero::json::Utf8(L"\"" + exe + L"\" \"--portable\" \"--library\" \"D:\\\\\" \"" + pachet + L"\""));
    AERO_CHECK(Unde(exe)[0] == b.baza);
    AERO_CHECK(!aero::launcher::PornesteDinNou(b.baza + L"\\nobody.exe", {}, &er) && !er.empty());

    // an unfinished update, and no updater to be found: said, unless the new version is in place and only its cleanup waits
    using aero::launcher::Reluare;
    using aero::launcher::ReiaUpdateNeterminat;
    aero::app::Locuri loc;
    loc.dosarExe = b.l.radacina;
    loc.date = b.l.date;
    AERO_CHECK(ReiaUpdateNeterminat(loc, false, L"") == Reluare::Nimic);
    b.Intrerupt();
    AERO_CHECK(aero::fs::StergeFisier(b.l.radacina + L"\\AeroUpdater.exe", &b.e));
    AERO_CHECK(ReiaUpdateNeterminat(loc, false, L"") == Reluare::NuPorneste && ReiaUpdateNeterminat(loc, true, L"") == Reluare::Nimic);
    std::string commit = Continut(b.jurnal);
    commit.replace(commit.find("\"swap\""), 6, "\"commit\"");
    Pune(b.jurnal, commit);
    AERO_CHECK(ReiaUpdateNeterminat(loc, false, L"") == Reluare::Nimic && Exista(b.jurnal));

    // what the updater is started with. Resumed: the copy that was installing, and the file the person has just opened goes along
    b.Intrerupt();
    const std::wstring copie = aero::update::ExeUpdater(b.l), alProgramului = b.l.radacina + L"\\AeroUpdater.exe";
    PuneProba(copie);
    AERO_CHECK(ReiaUpdateNeterminat(loc, false, pachet) == Reluare::Pornita);
    AERO_CHECK(Linia(copie) == aero::json::Utf8(aero::update::LinieUpdater(copie, L"", b.l, GetCurrentProcessId(), false, pachet)));
    // a new update: the copy is made again from the program's own, whatever the last update left there
    PuneProba(alProgramului);
    Pune(copie, "MZ the one before");
    AERO_CHECK(aero::launcher::PornesteUpdater(loc, pachet, &er));
    AERO_CHECK(Linia(copie) == aero::json::Utf8(aero::update::LinieUpdater(copie, pachet, b.l, GetCurrentProcessId(), false)));
}

// one at a time. The second one waits for the first, and touches nothing meanwhile
void TestLacat() {
    using aero::update::Lacat;
    Banc b;
    {
        const Lacat unu(b.l, 0), doi(b.l, 0);  // the same thread may take it again: the installer calls what the updater calls
        AERO_CHECK(unu.Luat() && doi.Luat());
        bool altul = true, lucreaza = false;
        std::thread([&] {
            altul = Lacat(b.l, 50).Luat();
            lucreaza = aero::update::SeLucreaza(b.l);
        }).join();
        AERO_CHECK(!altul && lucreaza);
        // one of the two folders is enough: an installed launcher started with --portable has the same program and another data folder
        const std::wstring rad2 = b.l.radacina + L"2", date2 = b.l.date + L"2";
        for (const Loc& x : {Loc{b.l.radacina, date2}, Loc{rad2, b.l.date}}) {
            std::thread([&] { altul = Lacat(x, 0).Luat(); }).join();
            AERO_CHECK(!altul && aero::update::SeLucreaza(x));
        }
        const Loc alt{rad2, date2};  // another launcher
        std::thread([&] { altul = Lacat(alt, 0).Luat(); }).join();
        AERO_CHECK(altul && !aero::update::SeLucreaza(alt));
    }
    // in every session of the PC, in any letter case, and the same before the folder is made
    std::wstring majuscule = b.l.date;
    CharUpperBuffW(majuscule.data(), static_cast<DWORD>(majuscule.size()));
    const std::wstring inainteDe = aero::update::NumeLacat(b.l.date);
    AERO_CHECK(inainteDe.rfind(L"Global\\AeroGameLauncher.", 0) == 0 && inainteDe == aero::update::NumeLacat(majuscule) &&!Exista(b.l.date));
    AERO_CHECK(aero::fs::CreeazaDosare(b.l.date, &b.e) && inainteDe == aero::update::NumeLacat(b.l.date) && inainteDe != aero::update::NumeLacat(b.l.radacina));
    // asking takes nothing: the one that comes meanwhile gets it
    AERO_CHECK(!aero::update::SeLucreaza(b.l));
    AERO_CHECK(Lacat(b.l, 0).Luat());
    AERO_CHECK(!aero::update::SeLucreaza(b.l));
    AERO_CHECK(!aero::update::SeLucreaza(b.l));
    // the first one was killed: the lock is free again, nobody has to clean anything
    Lacat* mort = nullptr;
    std::thread([&] { mort = new Lacat(b.l, 0); }).join();
    std::thread([&] { AERO_CHECK(Lacat(b.l, 0).Luat()); }).join();
    delete mort;  // its thread is gone: only the handles are left to close

    // held by somebody with more rights (the installer started as administrator): Windows answers "access denied", which is not "nobody".
    // `drepturi` = what such an owner leaves to the others: to wait for it, or nothing at all
    for (const DWORD drepturi : {static_cast<DWORD>(SYNCHRONIZE), DWORD{0}}) {
        const Loc sus{b.l.radacina, b.l.date + (drepturi ? L"_wait" : L"_none")};
        const Strain al(aero::update::NumeLacat(sus.date), drepturi), launcher(aero::app::NumeMutex(sus.date), drepturi);
        AERO_CHECK(al.Bun() && launcher.Bun() && aero::app::SeFoloseste(sus.date));
        bool luat = true, asteptat = false, lucreaza = false;
        std::thread([&] {
            lucreaza = aero::update::SeLucreaza(sus);
            const ULONGLONG t = GetTickCount64();
            luat = Lacat(sus, 200).Luat();
            asteptat = GetTickCount64() - t >= 150;
        }).join();
        AERO_CHECK(lucreaza && !luat && asteptat);
        // it ends while the second one waits: now it is its turn
        std::thread fir([&] { luat = Lacat(sus, 20000).Luat(); });
        Sleep(100);
        al.Termina();
        fir.join();
        AERO_CHECK(luat && !aero::update::SeLucreaza(sus));
    }
    AERO_CHECK(!aero::app::SeFoloseste(b.l.date));

    // the real launcher, started in a folder where somebody works: it steps aside at once (its selftest answers 2, without a window). Only
    // on a Windows it runs on: elsewhere (GitHub's Windows Server) it would show its message about that
    constexpr int kCuLauncherul = 23;
    const int rulate = Rulate();
    if (aero::os::Verifica().stare != aero::os::Stare::Oficial) {
        Sarite(kCuLauncherul, "the launcher does not run on this Windows, so it was not started in a folder where somebody works");
    } else {
        const std::wstring exe = b.l.radacina + L"\\AeroGame.exe", date = b.l.radacina + L"\\data";
        Octeti e;
        AERO_CHECK(aero::fs::CitesteFisier(DosarExe() + L"\\app\\AeroGame.exe", e, 64u << 20, &b.e));
        Pune(exe, std::string(e.begin(), e.end()));
        {  // a launcher that was started as administrator holds the folder: the same answer, "access denied", and it is not "nobody" either
            const Strain primul(aero::app::NumeMutex(date), 0);
            const LauncherPornit l(Pregateste(b.baza, exe, L"--portable --selftest --only os"));
            DWORD cod = 0;
            AERO_CHECK(primul.Bun() && SeTermina(l, exe, 20000) && GetExitCodeProcess(l.Proces(), &cod) && cod == 2 &&
                       !Exista(date + L"\\selftest.json"));
            // started as a person starts it, it waits for that one (15 s, and then it says that it is open). "Denied" is not "it has gone" either: it would start itself again and end, and
            // so would the next one, for ever
            PornireLauncher om = Pregateste(b.baza, exe, L"--portable");
            om.birou = L"aero_tests_" + std::to_wstring(GetCurrentProcessId());
            const HDESK birou = CreateDesktopW(om.birou.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
            {
                const LauncherPornit asteapta(om);
                AERO_CHECK(birou && asteapta && WaitForSingleObject(asteapta.Proces(), 2000) == WAIT_TIMEOUT);
            }
            if (birou) CloseDesktop(birou);
        }
        std::optional<Lacat> eu;
        eu.emplace(Loc{b.l.radacina, date}, 0);
        {
            const LauncherPornit l(Pregateste(b.baza, exe, L"--portable --selftest --only os"));
            DWORD cod = 0;
            AERO_CHECK(SeTermina(l, exe, 20000) && GetExitCodeProcess(l.Proces(), &cod) && cod == 2 &&
                       !Exista(date + L"\\selftest.json"));
        }
        // started as a person starts it: it says why, and the place of the launcher stays free for the one the updater starts at the end
        const PornireLauncher p = Pregateste(b.baza, exe, L"--portable");
        PornesteSiCiteste(p, date);
        // the update ends while the message is read. The exe of the launcher that shows it was moved aside: the new one is started
        PornesteSiCiteste(p, date, [&] {
            AERO_CHECK(aero::fs::Muta(exe, b.l.date + L"\\before.exe", &b.e));
            PuneProba(exe);
            eu.reset();
        }, [&] {
            const std::string linie = Linia(exe);
            if (linie != aero::json::Utf8(L"\"" + exe + L"\" \"--portable\"")) std::printf("  started after the message: %s\n", linie.c_str());
            AERO_CHECK(linie == aero::json::Utf8(L"\"" + exe + L"\" \"--portable\""));
        });
        // it was the uninstaller, and it ends while the message is read: there is nothing to start, and nobody is told that it could not be started. A second
        // message would keep the launcher there, and it would not end by itself
        aero::fs::Rabdare(5000);  // the program that ran from it has just ended: Windows may hold its file for a moment longer (Banc::Sterge)
        const bool sters = aero::fs::StergeFisier(exe, &b.e);
        aero::fs::Rabdare(0);
        if (!sters) std::printf("  the exe that has just ended: %s\n", b.e.c_str());
        AERO_CHECK(sters);
        Pune(exe, std::string(e.begin(), e.end()));
        eu.emplace(Loc{b.l.radacina, date}, 0);
        PornesteSiCiteste(p, date, [&] {
            AERO_CHECK(aero::fs::Muta(exe, b.l.date + L"\\uninstalled.exe", &b.e));
            eu.reset();
        });
        if (Rulate() - rulate != kCuLauncherul) AERO_CHECK(Rulate() - rulate == kCuLauncherul);
    }

    // only one of the two names is somebody else's: the other one is not kept either
    {
        const Strain date(aero::update::NumeLacat(b.l.date), SYNCHRONIZE);
        bool jumatate = true, altul = false;
        std::thread([&] {
            const Lacat eu(b.l, 0);
            jumatate = eu.Luat();
            std::thread([&] { altul = Lacat(Loc{b.l.radacina, b.l.date + L"2"}, 0).Luat(); }).join();
        }).join();
        AERO_CHECK(date.Bun() && !jumatate && altul);
    }

    // a program with its rights cut (a sandbox) may look for a name and not make one: the wait still ends
    struct Taiat {
        std::atomic<bool> gata{false}, luat{true};
        std::atomic<ULONGLONG> ms{0};
    };
    const auto taiat = std::make_shared<Taiat>();
    const HANDLE jeton = JetonTaiat();
    AERO_CHECK(jeton != nullptr);
    std::thread sandbox([taiat, jeton, l = b.l] {
        const BOOL pus = SetThreadToken(nullptr, jeton);
        const ULONGLONG t = GetTickCount64();
        taiat->luat = !pus || Lacat(l, 200).Luat();
        taiat->ms = GetTickCount64() - t;
        taiat->gata = true;
    });
    for (int i = 0; i < 200 && !taiat->gata; ++i) Sleep(50);
    AERO_CHECK(taiat->gata && !taiat->luat && taiat->ms >= 200);
    if (taiat->gata) sandbox.join();
    else sandbox.detach();
    if (jeton) CloseHandle(jeton);

    // the updater, the installer and the uninstaller, each sent in while the lock is held
    const Pac doi = Banc::Versiunea(2);
    const std::function<bool()> cine[] = {
        [&] {
            aero::update::RezultatUpdater r;
            return aero::update::Lucreaza(b.l, L"", "x64", b.k.publica, r) && r.restaurat;
        },
        [&] { return b.Instaleaza(doi).ok; },
        [&] { return aero::update::Dezinstaleaza(b.l, b.k.publica).ok; },
    };
    for (const auto& f : cine) {
        b.Intrerupt();
        const std::vector<std::string> inainte = b.Tot();
        std::atomic<bool> gata{false};
        bool bun = false, neatins = false;
        std::thread fir;
        {
            const Lacat eu(b.l, 0);
            AERO_CHECK(eu.Luat());
            fir = std::thread([&] {
                bun = f();
                gata = true;
            });
            Sleep(250);
            neatins = !gata && b.Tot() == inainte;
        }
        fir.join();
        AERO_CHECK(neatins);
        AERO_CHECK(bun && b.Curat());
    }

    // both at once, again and again: an update (then the installer's repair), and a second updater sent in by a launcher started meanwhile.
    // Always one whole version
    int amestec = 0;
    const Pac unu = Banc::Versiunea(1), mare = Banc::Versiunea(2, 12);
    for (int i = 0; i < 40; ++i) {
        if (i % 2) {
            b.Pierdut();
        } else {
            b.DeLaZero();
            AERO_CHECK(b.Instaleaza(unu).ok);
        }
        std::atomic<bool> gata{false};
        std::thread altul([&] {
            while (!gata) {
                if (!aero::update::ExistaNeterminat(b.l)) continue;
                aero::update::RezultatUpdater r;
                aero::update::Lucreaza(b.l, L"", "x64", b.k.publica, r);
            }
        });
        const bool ok = b.Instaleaza(mare).ok;
        gata = true;
        altul.join();
        if (!ok || !b.Intreaga(mare)) ++amestec;
    }
    if (amestec) std::printf("  two at once: %d of 40 did not end with one whole version\n", amestec);
    AERO_CHECK(amestec == 0);
}

// what the person is told, and what is left behind
void TestMarunte() {
    Banc b;
    // a first installation that fails half way: there was no version to restore, so nothing says so, and nothing is left
    AERO_CHECK(aero::fs::CreeazaDosare(b.l.radacina + L"\\app\\a.dll\\x", &b.e));  // a folder where a file must go
    RezultatSetup r = b.Instaleaza(Banc::Versiunea(1));
    AERO_CHECK(!r.ok && !r.restaurat && r.fisierFolosit.empty() && r.detaliu.find("swap app/a.dll") != std::string::npos);
    AERO_CHECK(b.Curat() && !Exista(b.l.radacina + L"\\AeroUpdater.exe") && !Exista(b.l.radacina + L"\\AeroGame.exe"));
    // over a version that was there, it is said
    b.DeLaZero();
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok && aero::fs::CreeazaDosare(b.l.radacina + L"\\new.dat\\x", &b.e));
    r = b.Instaleaza(Banc::Versiunea(2, 0, {"new.dat"}));
    AERO_CHECK(!r.ok && r.restaurat && b.Intreaga(Banc::Versiunea(1)));

    // installed, and its cleanup waits (a file of the backup is held): the installer said "Installed", so the launcher does not say it
    // again. The journal also shows the plan: the launcher's own exe is the last to go, although the package lists it first
    b.DeLaZero();
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok && b.Instaleaza(Banc::Versiunea(2)).ok);
    const std::wstring copie = aero::update::DosarCopie(b.l, 0, 0) + L"\\app\\a.dll";
    AERO_CHECK(Continut(copie) == "a 1");
    {
        const Tinut h(copie);
        AERO_CHECK(b.Instaleaza(Banc::Versiunea(3)).ok && Exista(b.jurnal));
    }
    const std::string j = Continut(b.jurnal);
    AERO_CHECK(j.find("AeroGame.exe") != std::string::npos && j.find("AeroGame.exe") > j.find("AeroUpdater.exe") &&
               j.find("AeroGame.exe") > j.find("app/a.dll"));
    RezultatInstalare ri;
    AERO_CHECK(aero::update::Reia(b.l, &ri) && ri.ok && ri.anuntat && b.Intreaga(Banc::Versiunea(3)));

    // a read-only file (a backup program's mark) does not keep the cleanup waiting for ever
    SetFileAttributesW((aero::update::DosarUpdate(b.l) + L"\\installed.json").c_str(), FILE_ATTRIBUTE_READONLY);
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(4)).ok && b.Intreaga(Banc::Versiunea(4)));
    AERO_CHECK(aero::update::CeEInstalat(b.l, b.k.publica).build == 4);

    // a power cut between the two moves of a file, and the person puts a file of that name there: the old one is not thrown away for it
    b.Intrerupt();
    const std::wstring exe = b.l.radacina + L"\\AeroGame.exe";
    AERO_CHECK(aero::fs::Muta(exe, b.vechi + L"\\AeroGame.exe", &b.e));
    Pune(exe, "MZ somebody else's");
    AERO_CHECK(aero::update::Reia(b.l, &ri) && !ri.ok && !ri.restaurat && ri.schimbat && ri.fisier == "AeroGame.exe" && Exista(b.jurnal));
    AERO_CHECK(Continut(b.vechi + L"\\AeroGame.exe") == "MZ launcher 1" && Continut(exe) == "MZ somebody else's");
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(3)).ok && b.Intreaga(Banc::Versiunea(3)));

    // half-written files of a killed updater go with the next work, whoever does it; what only looks like one, and one still being written, stay
    const std::wstring upd = aero::update::DosarUpdate(b.l), alMeu = upd + L"\\notes.aero-tmp.txt", scris = upd + L"\\result.json.aero-tmp7-7";
    const auto Ramase = [&] {
        for (const std::wstring& c : {upd + L"\\setup.agupdate.aero-tmp1234-5", upd + L"\\journal.json.aero-tmp99-1", b.l.radacina + L"\\portable.flag.aero-tmp1-1"})
            if (Exista(c)) return true;
        return false;
    };
    const std::function<bool()> cine[] = {
        [&] {
            aero::update::RezultatUpdater ru;
            return !aero::update::Lucreaza(b.l, L"", "x64", b.k.publica, ru);  // nothing unfinished
        },
        [&] { return b.Instaleaza(Banc::Versiunea(4)).ok; },
        [&] { return aero::update::Dezinstaleaza(b.l, b.k.publica).ok && !Exista(b.l.radacina); },
    };
    for (const auto& f : cine) {
        Pune(upd + L"\\setup.agupdate.aero-tmp1234-5", "half");
        Pune(upd + L"\\journal.json.aero-tmp99-1", "half");
        Pune(b.l.radacina + L"\\portable.flag.aero-tmp1-1", "");
        Pune(alMeu, "mine");
        Pune(scris, "now");
        const Tinut h(scris);
        AERO_CHECK(Ramase() && f() && !Ramase() && Exista(alMeu) && Exista(scris));
    }

    // is it only the cleanup that waits? Then nobody is told that something could not be undone (an updater that cannot be started)
    b.Intrerupt();
    AERO_CHECK(!aero::update::RamasDoarCuratenia(b.l));
    std::string commit = Continut(b.jurnal);
    commit.replace(commit.find("\"swap\""), 6, "\"commit\"");
    Pune(b.jurnal, commit);
    AERO_CHECK(aero::update::RamasDoarCuratenia(b.l));
    AERO_CHECK(aero::fs::Muta(b.jurnal, b.parcat, &b.e) && aero::update::RamasDoarCuratenia(b.l));  // a repair of it that had only begun
    Pune(b.jurnal, "not a journal");
    AERO_CHECK(!aero::update::RamasDoarCuratenia(b.l));
    b.DeLaZero();
    AERO_CHECK(!aero::update::RamasDoarCuratenia(b.l));

    // uninstalled with an update left unfinished: also the files only that update brought, and everything of the transaction
    b.Intrerupt();
    const std::wstring pachet = b.baza + L"\\p.agupdate";
    const auto Lista = [&](const std::string& fisier, const std::wstring& dosar) {  // the signed list of a version that brings `fisier` too
        const Octeti p = Fa(b.k, Banc::Versiunea(2, 0, {fisier}));
        AERO_CHECK(aero::fs::ScrieFisier(pachet, p.data(), p.size(), &b.e));
        const aero::update::Rezultat v = aero::update::Verifica(pachet, b.k.publica);
        Octeti mb, sig, cl;
        AERO_CHECK(v.Ok() && aero::update::CitesteSemnat(pachet, v.manifest, b.k.publica, mb, sig, cl, &b.e));
        Pune(dosar + L"\\manifest.json", std::string(mb.begin(), mb.end()));
        Pune(dosar + L"\\manifest.sig", std::string(sig.begin(), sig.end()));
    };
    Lista("app/only_in_2.dll", b.next);
    Pune(b.l.radacina + L"\\app\\only_in_2.dll", "extra 2");
    Lista("app/only_parked.dll", b.next + L"-prev");  // the update a repair had set aside
    Pune(b.l.radacina + L"\\app\\only_parked.dll", "extra 2");
    Pune(b.l.date + L"\\settings.json", "{\"mine\": true}");
    Pune(b.nou + L"-prev\\x.dll", "x");
    Pune(b.parcat, "{}");
    r = aero::update::Dezinstaleaza(b.l, b.k.publica);
    AERO_CHECK(r.ok && !Exista(b.l.radacina) && b.Curat() && Continut(b.l.date + L"\\settings.json") == "{\"mine\": true}");

    // files that are held stay, and the next try still knows about them, those of the unfinished update too, and those of one that a repair had
    // set aside: each file is only on its own list
    const std::wstring app = b.l.radacina + L"\\app\\", tinute[] = {app + L"a.dll", app + L"only_in_2.dll", app + L"only_parked.dll"};
    b.Intrerupt();
    Lista("app/only_in_2.dll", b.next);
    Lista("app/only_parked.dll", b.next + L"-prev");
    Pune(tinute[1], "extra 2");
    Pune(tinute[2], "extra 2");
    {
        std::vector<std::unique_ptr<Tinut>> h;
        for (const std::wstring& c : tinute) h.push_back(std::make_unique<Tinut>(c));
        const auto Toate = [&] { return std::all_of(std::begin(tinute), std::end(tinute), Exista); };
        std::size_t intrebat = 0;
        // the person gives up: which file it is was said, and what Windows starts to uninstall is still there, so its entry stays too
        std::string spus;
        r = aero::update::Dezinstaleaza(b.l, b.k.publica, [&](const std::string& f) {
            spus = f;
            return false;
        });
        AERO_CHECK(!r.ok && spus.rfind("app/", 0) == 0 && r.fisierFolosit == spus && r.detaliu.rfind("delete " + spus, 0) == 0 && Toate() && !aero::update::ExistaNeterminat(b.l) &&
                   !aero::update::ProgramulAPlecat(b.l) && Exista(b.l.radacina + L"\\AeroUpdater.exe") && !Exista(b.l.radacina + L"\\AeroGame.exe"));
        r = aero::update::Dezinstaleaza(b.l, b.k.publica, [&](const std::string&) {  // let go one by one
            if (intrebat < h.size()) h[intrebat].reset();
            return ++intrebat < 6;
        });
        AERO_CHECK(r.ok && intrebat == 3 && r.fisierFolosit.empty() && !Exista(b.l.radacina) && aero::update::ProgramulAPlecat(b.l) && b.Curat() &&
                   !aero::update::CeEInstalat(b.l, b.k.publica).exista);
    }

    // a file held in the copy of the version before: said too, and the uninstaller is still there to be started again, because it goes after everything else
    // (the last two: what the swap of an update has set aside and could not delete then, and its journal)
    for (const std::wstring& unde : {aero::update::DosarBackup(b.l) + L"\\1.0\\app\\a.dll", aero::update::DosarDescarcari(b.l) + L"\\x.agupdate", b.vechi + L"\\app\\a.dll", b.parcat}) {
        b.DeLaZero();
        AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok && b.Instaleaza(Banc::Versiunea(2)).ok && Exista(aero::update::DosarBackup(b.l)));
        Pune(unde, "held");
        {
            const Tinut h(unde);
            r = aero::update::Dezinstaleaza(b.l, b.k.publica, [](const std::string&) { return false; });
            AERO_CHECK(!r.ok && Exista(unde) && r.detaliu.find("(error 32)") != std::string::npos && !r.fisierFolosit.empty() && !aero::update::ProgramulAPlecat(b.l) &&
                       !Exista(b.l.radacina + L"\\AeroGame.exe"));
        }
        r = aero::update::Dezinstaleaza(b.l, b.k.publica);
        AERO_CHECK(r.ok && aero::update::ProgramulAPlecat(b.l) && !Exista(b.l.radacina) && !Exista(unde));
    }
}

// An update has ended after the installer looked at what is there (another one was still being installed, or was left unfinished): the newer version is not replaced
// without a question, and nothing is changed until it is answered
void TestPesteAltaVersiune() {
    Banc b;
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok && b.Instaleaza(Banc::Versiunea(3)).ok);
    const std::vector<std::string> inainte = b.Tot();
    const RezultatSetup r = b.Instaleaza(Banc::Versiunea(2));
    AERO_CHECK(!r.ok && !r.restaurat && !r.amestec && r.problema == aero::update::Problema::Niciuna);
    AERO_CHECK(b.Tot() == inainte);
    // asked about: installed when it is the version that the person knows of, and not when another one has come since
    AERO_CHECK(r.maiNoua.exista && r.maiNoua.build == 3);
    aero::update::Instalat stiuta;
    stiuta.exista = true;
    const Octeti p = Fa(b.k, Banc::Versiunea(2));
    for (const int build : {1, 3}) {
        stiuta.build = build;
        const RezultatSetup s = aero::update::InstaleazaComplet(p.data(), p.size(), b.t, true, b.k.publica, &stiuta);
        AERO_CHECK(s.ok == (build == 3) && s.maiNoua.exista == (build == 1));
    }
    AERO_CHECK(b.Intreaga(Banc::Versiunea(2)));
}

// What an installation that succeeded does not leave: how an update before it has ended (the launcher would tell it as news), and the flag of a portable copy that
// lay in the same folder (the launcher would run as portable, and could not be uninstalled)
void TestCeRamaneDinainte() {
    Banc b;
    const std::wstring rezultat = aero::update::FisierRezultat(b.l), data = b.l.radacina + L"\\data", steag = b.l.radacina + L"\\portable.flag";
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(2)).ok);
    Pune(rezultat, "{}");
    AERO_CHECK(!b.Instaleaza(Banc::Versiunea(1)).ok && Exista(rezultat));  // nothing was installed: it still has to be told
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(3)).ok && !Exista(rezultat));

    b.DeLaZero();
    aero::update::Tinta portabil = b.t;
    portabil.portabil = true;
    portabil.loc.date = data;
    const Octeti p = Fa(b.k, Banc::Versiunea(3));
    AERO_CHECK(aero::update::InstaleazaComplet(p.data(), p.size(), portabil, true, b.k.publica).ok && Exista(steag) && !aero::update::EInstalare(b.l.radacina));
    Pune(data + L"\\library.json", "{\"games\": []}");
    AERO_CHECK((aero::update::DateFolosite(b.t, b.t) == std::vector<std::wstring>{b.l.date, data}));  // the copy there may be open: it makes its sign from its own data
    // its updates, and the versions before it, go too. While one of those files is held it is not over: the flag is still there, so the next try finds the rest
    Pune(data + L"\\backup\\2.0\\AeroGame.exe", "MZ launcher 2");
    {
        const Tinut h(data + L"\\update\\installed.json");
        AERO_CHECK(!b.Instaleaza(Banc::Versiunea(3)).ok && Exista(steag));
    }
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(3)).ok && !Exista(steag) && aero::update::EInstalare(b.l.radacina));
    AERO_CHECK(!Exista(data + L"\\update") && !Exista(data + L"\\backup"));
    AERO_CHECK(Continut(data + L"\\library.json") == "{\"games\": []}");  // the person's own files stay
    AERO_CHECK(aero::update::DateFolosite(b.t, b.t) == std::vector<std::wstring>{b.l.date});
}

// The selftest's report is of this run or there is none: an earlier one, which said yes, does not stay when this one ends before its own. And the earlier runs that
// cannot be read are not "the first run": what is compared with them would say yes to anything
void TestRaportulDeAzi() {
    constexpr int kVerificari = 7;
    Banc b;
    const int rulate = Rulate();
    if (aero::os::Verifica().stare != aero::os::Stare::Oficial) return Sarite(kVerificari, "the launcher does not run on this Windows, so its selftest was not started");
    const std::wstring exe = b.l.radacina + L"\\AeroGame.exe", raport = b.l.radacina + L"\\data\\selftest.json", rezumat = b.l.radacina + L"\\data\\summary.txt",
                       istoric = b.l.radacina + L"\\data\\history";
    Octeti e;
    AERO_CHECK(aero::fs::CitesteFisier(DosarExe() + L"\\app\\AeroGame.exe", e, 64u << 20, &b.e));
    Pune(exe, std::string(e.begin(), e.end()));
    const auto Ruleaza = [&](const std::wstring& argumente) {
        const LauncherPornit l(Pregateste(b.baza, exe, L"--portable --selftest --only exe --summary " + aero::update::Argument(rezumat) + L" --history " + argumente));
        DWORD cod = 99;
        return SeTermina(l, exe, 60000) && GetExitCodeProcess(l.Proces(), &cod) ? static_cast<int>(cod) : -1;
    };
    // it cannot begin: a folder of the history with a name that is too long
    Pune(raport, "{\"ok\": true}");
    Pune(rezumat, "PENTRU RAPORT: DA");
    AERO_CHECK(Ruleaza(aero::update::Argument(istoric + std::wstring(260, L'x'))) == 2 && !Exista(raport) && !Exista(rezumat));
    // there is something with the history's name, and it is not one
    AERO_CHECK(aero::fs::CreeazaDosare(istoric + L"\\istoric.jsonl", &b.e));
    const int cod = Ruleaza(aero::update::Argument(istoric));
    const std::string r = Continut(raport);
    if (cod != 1 || r.find("\"history.read\"") == std::string::npos) std::printf("  a history that cannot be read: exit code %d\n", cod);
    AERO_CHECK(cod == 1 && r.find("\"history.read\"") != std::string::npos);
    if (Rulate() - rulate != kVerificari) AERO_CHECK(Rulate() - rulate == kVerificari);
}

// The list of what a run must check, broken in each way that would leave it with nothing to ask: always a "no", with its reason in the first line of the summary, and then nothing is
// asked to be done by hand. A check of the list that was skipped is a "no" too when the list does not say otherwise, said apart from the others, with what to do about it
void TestListaCeruta() {
    constexpr int kVerificari = 14;
    Banc b;
    const int rulate = Rulate();
    if (aero::os::Verifica().stare != aero::os::Stare::Oficial) return Sarite(kVerificari, "the launcher does not run on this Windows, so its selftest was not started");
    const std::wstring exe = b.l.radacina + L"\\AeroGame.exe", lista = b.l.radacina + L"\\data\\list.json", rezumat = b.l.radacina + L"\\data\\summary.txt";
    Octeti e;
    AERO_CHECK(aero::fs::CitesteFisier(DosarExe() + L"\\app\\AeroGame.exe", e, 64u << 20, &b.e));
    Pune(exe, std::string(e.begin(), e.end()));
    const auto Zice = [&](const std::string& ceruta) {
        Pune(lista, ceruta);
        const LauncherPornit l(Pregateste(b.baza, exe, L"--portable --selftest --only os --games --expect " + aero::update::Argument(lista) + L" --summary " + aero::update::Argument(rezumat)));
        DWORD cod = 99;
        const bool gata = SeTermina(l, exe, 60000) && GetExitCodeProcess(l.Proces(), &cod);
        if (cod != 1) std::printf("  the list %s: exit code %lu\n", ceruta.c_str(), cod);
        AERO_CHECK(gata && cod == 1);
        return Continut(rezumat);
    };
    const auto Are = [](const std::string& s, const char* x) { return s.find(x) != std::string::npos; };
    for (const char* rau : {R"({"eticheta":"x","manuale":3})", R"({"eticheta":"x","auto":[],"manuale":3})", R"({"eticheta":"x","auto":"lib.play","manuale":3})"}) {
        const std::string s = Zice(rau);
        const bool bun = s.rfind("NU. De ce: ", 0) == 0 && Are(s, "expect.file") && !Are(s, "Teste manuale");
        AERO_CHECK(bun);
        if (!bun) std::printf("  the summary for the list %s:\n%s\n", rau, s.c_str());
    }
    const std::string s = Zice(R"({"eticheta":"x","auto":[{"test":"expect.label","ce":"Eticheta e a build-ului"},{"test":"games.scan_disks","ce":"Discurile","daca_sarita":"Porneste-l altfel"}]})");
    const bool bun = Are(s.substr(0, s.find('\n')), "Eticheta e a build-ului") && Are(s, "SARITE, din cele cerute (1):") && Are(s, "DE FACUT: Porneste-l altfel");
    AERO_CHECK(bun);
    if (!bun) std::printf("  the summary with a check that could not run here:\n%s\n", s.c_str());
    if (Rulate() - rulate != kVerificari) AERO_CHECK(Rulate() - rulate == kVerificari);
}

// A package that needs a newer Windows than this one (min_windows): the updater and the installer refuse it before they change anything, and the launcher is told
// which Windows it needs. One whose min_windows is no version at all is refused as damaged: nobody can say where it runs
void TestWindowsCerut() {
    Banc b;
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok);
    Octeti adevarat;  // the updater looks at the version of the launcher that is there, so it has to be a real one
    AERO_CHECK(aero::fs::CitesteFisier(DosarExe() + L"\\app\\AeroGame.exe", adevarat, 64u << 20, &b.e));
    Pune(b.l.radacina + L"\\AeroGame.exe", std::string(adevarat.begin(), adevarat.end()));
    Pac doi = Banc::Versiunea(2);
    const std::wstring pachet = b.baza + L"\\p.agupdate";
    for (const char* cere : {"99.0", "99.0.1", "abc", "6.1."}) {
        doi.minWindows = cere;
        const bool versiune = cere[0] == '9';
        const Octeti p = Fa(b.k, doi);
        AERO_CHECK(aero::fs::ScrieFisier(pachet, p.data(), p.size(), &b.e));
        const std::vector<std::string> inainte = b.Tot();
        aero::update::RezultatUpdater ru;
        AERO_CHECK(aero::update::Lucreaza(b.l, pachet, "x64", b.k.publica, ru) && !ru.ok && ru.problema == (versiune ? "min_windows" : "damaged"));
        if (versiune) AERO_CHECK(ru.detaliu == cere);
        const RezultatSetup r = b.Instaleaza(doi);
        AERO_CHECK(!r.ok && !r.amestec && r.problema == (versiune ? aero::update::Problema::Windows : aero::update::Problema::Deteriorat));
        AERO_CHECK(b.Tot() == inainte);
    }
    doi.minWindows = "6.1";
    AERO_CHECK(b.Instaleaza(doi).ok && b.Intreaga(doi));
}

// What a DLL of Windows needs is looked for beside it, in the system folder, not beside our program (Dll.cpp): a copy of this program puts files under those names
// next to itself, files that are no DLLs, and then loads what the launcher loads
void TestVeciniiDllurilor() {
    Banc b;
    const std::wstring exe = b.baza + L"\\neighbours\\held.exe";
    PuneProba(exe);
    std::wstring e;
    AERO_CHECK(aero::update::PornesteProgram(exe, aero::update::Argument(exe) + L" --system-dlls", b.baza, &e));
    const std::string s = Linia(exe);  // "<name> <how many neighbours were put> <1 = loaded, all of them from the system folder>;"
    int puse = 0, dlluri = 0;
    for (std::size_t p = 0, q; (q = s.find(';', p)) != std::string::npos; p = q + 1, ++dlluri) {
        const std::string x = s.substr(p, q - p);
        const std::size_t a = x.find(' '), c = x.rfind(' ');
        puse += std::atoi(x.substr(a + 1, c - a - 1).c_str());
        if (x.substr(c + 1) != "1") std::printf("  %s\n", x.c_str());
        AERO_CHECK(x.substr(c + 1) == "1");
    }
    AERO_CHECK(dlluri == static_cast<int>(std::size(kDlluriSistem)));
    if (!puse) Sarite(1, "every DLL that Windows' own need was loaded already: where they are looked for could not be seen");
}

// A file with the name of a Windows DLL, next to our program: Windows takes it for the DLL when it asks by name. After the first call of each of our programs
// (os::VerificaLaPornire) it no longer does. Without that call it is taken, and that is looked at too, or nobody would know that the file was in the way
void TestDllPlantat() {
    Banc b;
    const std::wstring exe = b.baza + L"\\planted\\held.exe";
    // the guard as this Windows has it, and its fallback alone, as on a Windows 7 without KB2533623. On a Windows that our programs refuse (a build server's), what follows the guard in that first
    // call is a message for a person (TestMesajulRefuzului): there the guard is tried by itself, and that way is tried everywhere
    const bool refuzat = aero::os::Verifica().stare != aero::os::Stare::Oficial;
    const std::pair<const char*, std::wstring> paze[] = {
        {"not guarded", L""}, {"guarded", refuzat ? L" --guard-alone" : L" --guarded"}, {"guarded, on a Windows that is refused", L" --guard-alone"},
        {"the function is missing", L" --fallback"}, {"the function refuses", L" --refused"},
        {"the function says yes, and it is not enough", L" --not-enough"}};  // the second guard does its part whatever the first one answers (Dll.h)
    for (const auto& [cum, paza] : paze) {
        b.DeLaZero();
        PuneProba(exe);
        std::wstring e;
        AERO_CHECK(aero::update::PornesteProgram(exe, aero::update::Argument(exe) + L" --planted-dlls" + paza, b.baza, &e));
        const std::string s = Linia(exe);  // "<name> <1 = Windows' own>;"
        const bool alaturi = s.find(" 0;") != std::string::npos;
        std::printf("  a DLL next to the exe, %s: %s\n", cum, s.c_str());
        AERO_CHECK(s.find(';') != std::string::npos && alaturi == paza.empty());
    }
    // The same with what Windows itself loads for a window and the folder dialog: first which DLLs those are here, then a copy of each next to the exe (Windows' own
    // files, so that they work from there too), without the guard and with each
    wchar_t sistem[MAX_PATH] = {};
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\') + 1), dinSistem = std::wstring(sistem, GetSystemDirectoryW(sistem, MAX_PATH)) + L"\\";
    std::vector<std::wstring> cerute;
    for (std::size_t rand = 0; rand <= std::size(paze); ++rand) {
        const bool intai = rand == 0;
        const auto& [cum, paza] = paze[intai ? 0 : rand - 1];
        b.DeLaZero();
        PuneProba(exe);
        for (const std::wstring& n : cerute) AERO_CHECK(CopyFileW((dinSistem + n).c_str(), (dosar + n).c_str(), FALSE));
        std::wstring e;
        AERO_CHECK(aero::update::PornesteProgram(exe, aero::update::Argument(exe) + L" --window" + paza, b.baza, &e));
        const std::string s = Linia(exe);
        std::string aici;
        for (std::size_t p = 0, q; (q = s.find(';', p)) != std::string::npos; p = q + 1) {
            const std::string x = s.substr(p, q - p);
            if (x.rfind("here:", 0) == 0) aici += x.substr(5) + " ";
            if (intai && x.rfind("there:", 0) == 0) cerute.push_back(aero::json::Utf16(x.substr(6)));
        }
        std::printf("  a window and the folder dialog, %s: %zu DLLs asked for, taken from next to the exe: %s\n", intai ? "seen" : cum, cerute.size(), aici.empty() ? "none" : aici.c_str());
        if (cerute.empty() || s.find("there:") == std::string::npos) std::printf("  ... %s\n", s.c_str());
        AERO_CHECK(!cerute.empty() && s.find("there:") != std::string::npos);
        if (intai || !paza.empty()) AERO_CHECK(aici.empty());
        else if (aici.empty()) Sarite(1, "this Windows took none of its own DLLs from next to the exe: that the guard keeps them away could not be seen");
    }
}

// The message of our programs on a Windows that they refuse: here that of a Windows Server, on a real one its own. It waits for a person, and no test may wait with it: it is found by its window,
// with its words, and ended. On a desktop of its own, so nobody sees it; where none can be made, on this one
void TestMesajulRefuzului() {
    Banc b;
    const std::wstring exe = b.baza + L"\\asks\\held.exe";
    PuneProba(exe);
    PornireLauncher p = Pregateste(b.baza, exe, L"--asks");
    p.birou = L"aero_tests_" + std::to_wstring(GetCurrentProcessId());
    const HDESK birou = CreateDesktopW(p.birou.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!birou) p.birou.clear();
    {
        const LauncherPornit l(p);
        std::string spune, inca;
        bool acolo = false, dupa = true;
        std::thread([&] {
            acolo = !birou || SetThreadDesktop(birou);
            for (int i = 0; acolo && i < 200 && spune.find("Windows Server") == std::string::npos; ++i, Sleep(50)) spune = Agatat(exe, false);  // its words come a moment after it
            inca = Agatat(exe, true);
            dupa = !Agatat(exe, false).empty();
        }).join();
        const bool bun = spune.rfind("Aero Game Launcher: ", 0) == 0 && spune.find("Windows Server") != std::string::npos && inca == spune && !dupa;
        if (!bun) std::printf("  the message on a Windows that is refused: \"%s\", then \"%s\"\n", spune.c_str(), inca.c_str());
        AERO_CHECK(l && acolo && bun && WaitForSingleObject(l.Proces(), 5000) == WAIT_OBJECT_0);
    }
    if (birou) CloseDesktop(birou);
}

// The program of a 16-bit or an MS-DOS game, on a 64-bit Windows: refused, and the reason is one that a person can read
void TestProgramVechi() {
    Banc b;
    DWORD inainte = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, &inainte);  // no window of Windows' own about it
    for (const wchar_t* mostra : {L"ne_windows.bin", L"mz_dos.bin"}) {
        b.DeLaZero();
        const std::wstring exe = b.baza + L"\\old\\game.exe";
        AERO_CHECK(aero::fs::CreeazaDosare(b.baza + L"\\old", &b.e) && CopyFileW((DosarExe() + L"\\..\\..\\..\\tests\\pe\\" + mostra).c_str(), exe.c_str(), FALSE));
        std::wstring deCe;
        const bool pornit = aero::update::PornesteProgram(exe, aero::update::Argument(exe), b.baza, &deCe);
        std::printf("  an old program: %s\n", pornit ? "STARTED" : aero::json::Utf8(deCe).c_str());
        AERO_CHECK(!pornit && deCe == aero::i18n::T(aero::i18n::Text::WhyNotThisWindows));
    }
    SetThreadErrorMode(inainte, nullptr);
}

// Where a system DLL passes one of its functions on to: "CRYPTBASE.SystemFunction036"; "" = it has it itself, "?" = it does not have it
std::string Trimisa(HMODULE m, const std::string& nume) {
    const auto* b = reinterpret_cast<const std::uint8_t*>(m);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(b + reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    const auto* x = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(b + d.VirtualAddress);
    const auto* nume32 = reinterpret_cast<const DWORD*>(b + x->AddressOfNames);
    const auto* functii = reinterpret_cast<const DWORD*>(b + x->AddressOfFunctions);
    const auto* locuri = reinterpret_cast<const WORD*>(b + x->AddressOfNameOrdinals);
    for (DWORD i = 0; i < x->NumberOfNames; ++i) {
        if (nume != reinterpret_cast<const char*>(b + nume32[i])) continue;
        const DWORD rva = functii[locuri[i]];
        return rva >= d.VirtualAddress && rva < d.VirtualAddress + d.Size ? reinterpret_cast<const char*>(b + rva) : "";
    }
    return "?";
}

// What our programs import is loaded before the first line of ours, so no guard of ours can help there: only DLLs that Windows takes from its own folder
// (tools/pe_check.py looks at that), and no function of theirs that is passed on to another DLL than Windows' innermost ones and its API sets
void TestImporturiTrimise() {
    aero::json::Valoare toate;
    AERO_CHECK(aero::json::Parseaza(Continut(DosarExe() + L"\\..\\..\\..\\tools\\win7_imports.json"), toate));
    std::size_t dlluri = 0, functii = 0;
    std::string lipsa;
    for (const char* dll : {"advapi32.dll", "gdi32.dll", "kernel32.dll", "ole32.dll", "shell32.dll", "user32.dll"}) {
        const HMODULE m = aero::IncarcaDllSistem(aero::json::Utf16(dll).c_str());
        const aero::json::Valoare* lista = toate.Cauta(dll);
        AERO_CHECK(m && lista && lista->EsteLista());
        if (!m || !lista) continue;
        ++dlluri;
        for (std::size_t i = 0; i < lista->Marime(); ++i, ++functii) {
            const std::string nume = (*lista)[i].CaText();
            std::string unde = Trimisa(m, nume);
            if (unde == "?") {
                lipsa += nume + " ";
                continue;
            }
            for (char& c : unde) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
            const bool bun = unde.empty() || unde.rfind("ntdll.", 0) == 0 || unde.rfind("kernelbase.", 0) == 0 || unde.rfind("kernel32.", 0) == 0 ||
                             unde.rfind("api-ms-", 0) == 0 || unde.rfind("ext-ms-", 0) == 0;
            if (!bun) std::printf("  %s!%s is passed on to %s\n", dll, nume.c_str(), unde.c_str());
            AERO_CHECK(bun);
        }
    }
    AERO_CHECK(dlluri == toate.Marime() && functii > 200);  // a seventh DLL in the list is looked at too
    // the list is one for both: these five are only in the 64-bit DLLs, and only the 64-bit programs import them
    const std::string doar64 = sizeof(void*) == 8 ? "" : "RtlLookupFunctionEntry RtlUnwindEx RtlVirtualUnwind GetWindowLongPtrW SetWindowLongPtrW ";
    if (lipsa != doar64) std::printf("  not in this Windows' DLLs: %s\n", lipsa.c_str());
    AERO_CHECK(lipsa == doar64);
    // ... and one that is passed on would be seen: the one that was imported until it was looked at
    AERO_CHECK(Trimisa(GetModuleHandleW(L"advapi32.dll"), "SystemFunction036").rfind("CRYPTBASE.", 0) == 0);
}

// how long the updater waits for the launcher, and the second one for the first: numbers that a person sees, not only one against the other
static_assert(aero::update::kAsteptareLauncher == 60000 && aero::update::kAsteptareLacat == 180000);

// The uninstaller's order (update::DezinstaleazaTot): given up while the launcher is open or an update is being installed, nothing has been touched, neither the
// files nor what leads to them; and the entry in Windows goes last, only when the program has gone
void TestOrdineaDezinstalarii() {
    Banc b;
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok && b.Instaleaza(Banc::Versiunea(2)).ok);
    const std::vector<std::string> inainte = b.Tot();
    std::string facut;  // what was asked and done, in order
    bool renunta = true, intrareaPleaca = true;
    std::unique_ptr<app::Semn> deschis;
    std::unique_ptr<Tinut> tinut;
    aero::update::PasiDezinstalare p;
    p.ocupat = [&] { facut += "busy "; return !renunta; };
    p.deschis = [&] { facut += "open "; deschis.reset(); return !renunta; };
    p.tinut = [&](const std::string& f) { facut += f + " "; tinut.reset(); return !renunta; };
    p.legaturi = [&] { facut += Exista(b.l.radacina + L"\\AeroGame.exe") ? "links " : "links-too-late "; };
    p.intrare = [&] { facut += aero::update::ProgramulAPlecat(b.l) ? "entry " : "entry-too-early "; return intrareaPleaca; };
    const auto Merge = [&] {
        facut.clear();
        return aero::update::DezinstaleazaTot(b.l, b.k.publica, p);
    };
    // the launcher is open: its sign is the data folder's
    deschis = std::make_unique<app::Semn>(app::NumeMutex(b.l.date));
    AERO_CHECK(!Merge() && facut == "open " && b.Tot() == inainte);
    // somebody still works in there
    {
        std::atomic<bool> luat{false}, gata{false};
        std::thread altul([&] {
            const aero::update::Lacat lacat(b.l, 0);
            luat = lacat.Luat();
            while (!gata) Sleep(10);
        });
        for (int i = 0; i < 500 && !luat; ++i) Sleep(10);
        AERO_CHECK(luat && !Merge() && facut == "busy " && b.Tot() == inainte);
        gata = true;
        altul.join();
    }
    // a file is held and the person gives up: the entry stays, there is something to start again from
    tinut = std::make_unique<Tinut>(b.l.radacina + L"\\app\\a.dll");
    auto r = Merge();
    AERO_CHECK(r && !r->fisiere.ok && r->intrare && facut == "links app/a.dll " && !aero::update::ProgramulAPlecat(b.l));
    // closed when it is asked, and the rest goes; an entry that Windows does not let go is said
    renunta = false;
    intrareaPleaca = false;
    b.DeLaZero();
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(1)).ok);
    deschis = std::make_unique<app::Semn>(app::NumeMutex(b.l.date));
    r = Merge();
    AERO_CHECK(r && r->fisiere.ok && !r->intrare && facut == "open links entry " && !Exista(b.l.radacina));
}

// the work disturbed while it runs
void TestInMers() {
    Banc b;
    const Pac unu = Banc::Versiunea(1, 150), doi = Banc::Versiunea(2, 150);
    // the first file the update puts in place is changed before the last one is: the check after the swap finds it, and version 1 comes back
    AERO_CHECK(b.Instaleaza(unu).ok);
    const std::string prim = doi.fisiere[1].first;  // the exe is listed first and goes last
    std::wstring rel = aero::json::Utf16(prim);
    std::replace(rel.begin(), rel.end(), L'/', L'\\');
    std::atomic<bool> gata{false}, stricat{false};
    std::thread altul([&] {
        while (!gata && !stricat) {
            if (!Exista(b.vechi + L"\\" + rel) || !Exista(b.l.radacina + L"\\" + rel)) continue;
            const HANDLE h = CreateFileW((b.l.radacina + L"\\" + rel).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) continue;
            DWORD n = 0;
            stricat = WriteFile(h, "MANY", 4, &n, nullptr) && n == 4;
            CloseHandle(h);
        }
    });
    RezultatSetup r = b.Instaleaza(doi);
    gata = true;
    altul.join();
    AERO_CHECK(stricat);
    AERO_CHECK(!r.ok && r.restaurat && r.detaliu.find("check after the swap: " + prim) != std::string::npos && b.Intreaga(unu));

    // the package as it was written to the disk cannot be read: the disk's fault, nobody is told to download the installer again
    int prinse = 0;
    bool niciuna = true;
    for (int i = 0; i < 40 && prinse < 3; ++i) {
        const std::wstring temporar = aero::update::DosarUpdate(b.l) + L"\\setup.agupdate";
        gata = false;
        std::thread tine([&] {
            while (!gata) {
                const HANDLE h = CreateFileW(temporar.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                if (h == INVALID_HANDLE_VALUE) continue;
                Sleep(30);
                CloseHandle(h);
                return;
            }
        });
        r = b.Instaleaza(doi);
        gata = true;
        tine.join();
        if (r.detaliu.rfind("written package: ", 0) == 0) ++prinse;
        niciuna = niciuna && r.problema == aero::update::Problema::Niciuna;
    }
    AERO_CHECK(niciuna);  // one check, however many times it had to be tried
    if (!prinse) Sarite(1, "the written package was never held in time, its message was not checked");
}

// A file that another program holds for a moment (an antivirus that looks at what has just been written): waited for. Without the patience every one of these
// fails, and that is looked at too, or nobody would know that the file was really held
void TestTinutOClipa() {
    Banc b;
    const std::wstring dosar = b.baza + L"\\held\\one\\two", f = dosar + L"\\a.txt", g = b.baza + L"\\moved\\a.txt";
    Octeti octeti;
    const std::pair<const char*, std::function<bool()>> lucruri[] = {
        {"write", [&] { return aero::fs::ScrieFisier(f, "new", 3, &b.e) && Continut(f) == "new"; }},
        {"move", [&] { return aero::fs::Muta(f, g, &b.e) && Exista(g) && !Exista(f); }},
        {"move the folder", [&] { return aero::fs::MutaDosar(dosar, b.baza + L"\\moved", &b.e) && Exista(g); }},
        {"delete", [&] { return aero::fs::StergeFisier(f, &b.e) && !Exista(f); }},
        // the file is two folders down: the reason that is given is still the file's
        {"delete the folder", [&] { return aero::fs::StergeArbore(b.baza + L"\\held", &b.e) ? !Exista(dosar) : (AERO_CHECK(b.e == "cannot delete (error 32)"), false); }},
        {"read", [&] { return aero::fs::CitesteFisier(f, octeti, 100, &b.e) && octeti.size() == 3; }},
        {"ask whether it is held", [&] { return !aero::fs::EFolosit(f) && Exista(f); }},
        // a package: opened here and by the archive's reader. It is no package, and that it can only say after it has read it
        {"check a package", [&] { return aero::update::Verifica(f, b.k.publica).motiv != aero::update::Motiv::Citire; }},
        {"open a package", [&] { aero::zip::Arhiva z; return !z.DeschideFisier(f, &b.e) && b.e.find("(error 32)") == std::string::npos; }},
    };
    for (const auto& [ce, lucru] : lucruri)
        for (const bool rabda : {false, true}) {
            b.DeLaZero();
            Pune(f, "old");
            if (std::string(ce) == "move") AERO_CHECK(aero::fs::CreeazaDosare(b.baza + L"\\moved", &b.e));
            aero::fs::Rabdare(rabda ? 5000 : 0);
            auto tinut = std::make_unique<Tinut>(f);
            std::thread lasa;  // without patience it is held to the end, however slow the disk is
            if (rabda) lasa = std::thread([&] {
                Sleep(300);
                tinut.reset();
            });
            const ULONGLONG t0 = GetTickCount64();
            const bool ok = lucru();
            const ULONGLONG cat = GetTickCount64() - t0;
            if (lasa.joinable()) lasa.join();
            tinut.reset();
            aero::fs::Rabdare(0);
            if (ok != rabda) std::printf("  held for a moment, %s: %s after %llu ms, %s\n", ce, ok ? "done" : "failed", cat, b.e.c_str());
            AERO_CHECK(ok == rabda && cat < 4000);  // without patience it does not wait either
        }
    // Deleted already, but somebody still looks at it: it is in the list, its folder is "not empty", and nobody can open it (every deletion on Windows 7). And
    // a folder that is itself held, with nothing in it
    for (const bool rabda : {false, true})
        for (const bool peDuca : {true, false}) {
            b.DeLaZero();
            Pune(f, "old");
            if (!peDuca) AERO_CHECK(aero::fs::StergeFisier(f, &b.e));
            const HANDLE h = CreateFileW((peDuca ? f : dosar).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | (peDuca ? FILE_SHARE_DELETE : 0), nullptr,
                                         OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            AERO_CHECK(h != INVALID_HANDLE_VALUE);
            if (peDuca) {
                const HANDLE s = CreateFileW(f.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
                FILE_DISPOSITION_INFO sterge{TRUE};
                AERO_CHECK(s != INVALID_HANDLE_VALUE && SetFileInformationByHandle(s, FileDispositionInfo, &sterge, sizeof sterge));
                CloseHandle(s);
                AERO_CHECK(GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_ACCESS_DENIED && !RemoveDirectoryW(dosar.c_str()));
            }
            aero::fs::Rabdare(rabda ? 5000 : 0);
            std::thread lasa;
            if (rabda) lasa = std::thread([&] {
                Sleep(300);
                CloseHandle(h);
            });
            const bool ok = aero::fs::StergeArbore(b.baza + L"\\held", &b.e) && !Exista(b.baza + L"\\held");
            if (lasa.joinable()) lasa.join();
            else CloseHandle(h);
            aero::fs::Rabdare(0);
            if (ok != rabda) std::printf("  %s, still looked at: %s, %s\n", peDuca ? "a deleted file" : "an empty folder", ok ? "gone" : "not gone", b.e.c_str());
            AERO_CHECK(ok == rabda);
        }
    // An empty folder taken away while somebody looks at it (StergeDosarGol): done = gone, its name free. First as Windows alone leaves it: Windows 7 keeps the name
    // until whoever looks lets go; newer ones may free it at once, and then there is nothing to wait for
    {
        b.DeLaZero();
        bool ramane = false;
        for (const bool alNostru : {false, true}) {
            const std::wstring gol = b.baza + (alNostru ? L"\\empty\\ours" : L"\\empty\\bare");
            AERO_CHECK(aero::fs::CreeazaDosare(gol, &b.e));
            const HANDLE h = CreateFileW(gol.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            AERO_CHECK(h != INVALID_HANDLE_VALUE);
            aero::fs::Rabdare(5000);
            std::thread lasa([&] {
                Sleep(300);
                CloseHandle(h);
            });
            const bool ok = alNostru ? aero::fs::StergeDosarGol(gol) : RemoveDirectoryW(gol.c_str()) != 0;
            const bool plecat = GetFileAttributesW(gol.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() != ERROR_ACCESS_DENIED;
            lasa.join();
            aero::fs::Rabdare(0);
            if (alNostru) AERO_CHECK(ok && plecat);
            else ramane = ok && !plecat;
        }
        if (!ramane) Sarite(1, "this Windows frees the name of a deleted folder at once: the wait for it could not be seen");
    }
    // a program of ours that is started right after it was written
    for (const bool rabda : {false, true}) {
        b.DeLaZero();
        const std::wstring exe = b.baza + L"\\held.exe";
        PuneProba(exe);
        aero::fs::Rabdare(rabda ? 5000 : 0);
        auto tinut = std::make_unique<Tinut>(exe);
        std::thread lasa;  // without patience it is held to the end, however slow the disk is
        if (rabda) lasa = std::thread([&] {
            Sleep(300);
            tinut.reset();
        });
        std::wstring deCe;
        const bool ok = aero::update::PornesteProgram(exe, aero::update::Argument(exe), b.baza, &deCe);
        if (lasa.joinable()) lasa.join();
        tinut.reset();
        aero::fs::Rabdare(0);
        AERO_CHECK(ok == rabda && deCe.empty() == rabda && (!ok || Linia(exe) != "<missing>"));
    }
    // the journal, with the updater's patience: "held" is said after about that long, not after as many times that long as it is tried
    b.Intrerupt();
    {
        const Tinut h(b.jurnal);
        aero::fs::Rabdare(2000);
        RezultatInstalare ri;
        const ULONGLONG t0 = GetTickCount64();
        AERO_CHECK(aero::update::Reia(b.l, &ri) && !ri.ok);
        const ULONGLONG cat = GetTickCount64() - t0;
        aero::fs::Rabdare(0);
        if (cat >= 7000) std::printf("  a journal that is held: said after %llu ms\n", cat);
        AERO_CHECK(cat < 7000);
    }
    // a whole update, with one of the old files held while it is being replaced
    const Pac unu = Banc::Versiunea(1), doi = Banc::Versiunea(2);
    for (const bool rabda : {false, true}) {
        b.DeLaZero();
        AERO_CHECK(b.Instaleaza(unu).ok);
        aero::fs::Rabdare(rabda ? 5000 : 0);
        auto tinut = std::make_unique<Tinut>(b.l.radacina + L"\\app\\a.dll");
        std::thread lasa;  // as above
        if (rabda) lasa = std::thread([&] {
            Sleep(500);
            tinut.reset();
        });
        const RezultatSetup r = b.Instaleaza(doi);
        if (lasa.joinable()) lasa.join();
        tinut.reset();
        aero::fs::Rabdare(0);
        AERO_CHECK(r.ok == rabda && b.Intreaga(rabda ? doi : unu));
    }
}

// The full installer's repair, when it fails too: what it found comes back exactly as it was, and it never says "restored"
void TestReparatiePicata() {
    Banc b;
    RezultatInstalare ri;
    // 1. half way through its swap
    b.Pierdut();
    const Pac trei = Banc::Versiunea(3, 0, {"new.dat"});
    AERO_CHECK(aero::fs::CreeazaDosare(b.l.radacina + L"\\new.dat\\x", &b.e));
    std::vector<std::string> inainte = b.Tot();
    RezultatSetup r = b.Instaleaza(trei);
    AERO_CHECK(!r.ok && !r.restaurat && r.problema == aero::update::Problema::Niciuna && r.detaliu.find("swap new.dat") != std::string::npos);
    AERO_CHECK(b.Tot() == inainte);
    // 2. before it: the package on the disk is not the one that was verified
    const Octeti p = Fa(b.k, trei);
    const std::wstring pachet = b.baza + L"\\p.agupdate";
    AERO_CHECK(aero::fs::ScrieFisier(pachet, p.data(), p.size(), &b.e));
    aero::update::Manifest altul = aero::update::Verifica(pachet, b.k.publica).manifest;
    ++altul.build;
    inainte = b.Tot();
    ri = aero::update::Repara(pachet, altul, b.l, b.k.publica);
    AERO_CHECK(!ri.ok && !ri.restaurat && b.Tot() == inainte);
    // 3. a file in use: found before anything is moved, not even the journal
    {
        const Tinut h(b.l.radacina + L"\\AeroUpdater.exe");
        const long long atunci = Schimbat(b.jurnal);
        AERO_CHECK(atunci != 0);
        ri = aero::update::Repara(pachet, aero::update::Verifica(pachet, b.k.publica).manifest, b.l, b.k.publica);
        AERO_CHECK(!ri.ok && ri.fisier == "AeroUpdater.exe" && Schimbat(b.jurnal) == atunci);
    }
    // what stood in the way is gone: repaired
    AERO_CHECK(aero::fs::StergeArbore(b.l.radacina + L"\\new.dat", &b.e));
    AERO_CHECK(b.Instaleaza(trei).ok && b.Intreaga(trei));

    // 4. while it unpacks, all three folders are set aside, the ones that did not exist too: a power cut here can always be undone
    b.Pierdut();
    AERO_CHECK(aero::fs::StergeArbore(b.next, &b.e));
    const Pac mare = Banc::Versiunea(4, 150);
    std::atomic<bool> gata{false}, vazut{false}, toate{false};
    std::thread priveste([&] {
        while (!gata && !vazut) {
            if (!Exista(b.nou + L"\\many") || !Exista(b.parcat)) continue;
            toate = Exista(b.nou + L"-prev") && Exista(b.vechi + L"-prev") && Exista(b.next + L"-prev");
            vazut = true;
        }
    });
    AERO_CHECK(b.Instaleaza(mare).ok && b.Intreaga(mare));
    gata = true;
    priveste.join();
    AERO_CHECK(vazut && toate);

    // 5. a repair that was cut is undone, and a file is held in a folder that was set aside: the journal goes back last, so the next start
    //    knows that it is not finished
    b.Intrerupt();
    AERO_CHECK(aero::fs::MutaDosar(b.nou, b.nou + L"-prev", &b.e) && aero::fs::Muta(b.jurnal, b.parcat, &b.e));
    {
        const Tinut h(b.nou + L"-prev\\AeroUpdater.exe");
        AERO_CHECK(aero::update::Reia(b.l, &ri) && !ri.ok && !ri.restaurat && Exista(b.parcat) && !Exista(b.jurnal));
    }
    AERO_CHECK(aero::update::Reia(b.l, &ri) && ri.restaurat && b.Intreaga(Banc::Versiunea(1)));

    // 6. an update never goes over a repair that was cut (Reia first): nothing moves
    b.Intrerupt();
    AERO_CHECK(aero::fs::ScrieFisier(pachet, p.data(), p.size(), &b.e) && aero::fs::Muta(b.jurnal, b.parcat, &b.e));
    inainte = b.Tot();
    ri = aero::update::Instaleaza(pachet, aero::update::Verifica(pachet, b.k.publica).manifest, b.l, b.k.publica);
    AERO_CHECK(!ri.ok && !ri.schimbat && ri.detaliu.find("unfinished") != std::string::npos && b.Tot() == inainte);
}

// One state more beside the 440: an antivirus takes a NEW file from .aero-new before its turn, and the update is undone. All the old
// files are there, and the installed version's signed manifest proves it: "restored". Without that proof, the careful answer stays
void TestManifestulInstalat() {
    Banc b;
    const std::wstring upd = b.l.radacina + L"\\AeroUpdater.exe", semnatura = aero::update::DosarUpdate(b.l) + L"\\installed.sig";
    const auto Vine = [&] {
        b.Intrerupt();
        AERO_CHECK(aero::fs::StergeFisier(b.nou + L"\\AeroUpdater.exe", &b.e));
    };
    RezultatInstalare r;
    Vine();
    AERO_CHECK(aero::update::Reia(b.l, &r, b.k.publica) && r.restaurat && std::string(aero::update::NumeRezultat(r)) == "failed" &&
               b.Intreaga(Banc::Versiunea(1)));
    const std::function<void()> faraDovada[] = {
        [&] { Pune(upd, "MZ updater 2"); },                                          // it is the new file, not the old one
        [&] { AERO_CHECK(aero::fs::StergeFisier(semnatura, &b.e)); },                // no signature
        [&] { Pune(semnatura, std::string(64, 'x')); },                              // not ours
        [&] { Pune(b.jurnal, R"({"format": 1, "state": "swap", "from_build": 1, "from_rev": 0, "to_build": 2, "to_rev": 0, "files": [
                  {"path": "app/a.dll", "existed": true, "new": true}, {"path": "AeroUpdater.exe", "existed": true, "new": true},
                  {"path": "mine.txt", "existed": true, "new": true}]})");
              Pune(b.l.radacina + L"\\mine.txt", "a file no version brought"); },
    };
    for (const auto& strica : faraDovada) {
        Vine();
        strica();
        AERO_CHECK(aero::update::Reia(b.l, &r, b.k.publica) && !r.ok && !r.restaurat &&
                   std::string(aero::update::NumeRezultat(r)) == "rollback_failed" && Exista(b.jurnal));
    }
    Vine();  // no key: as before
    AERO_CHECK(aero::update::Reia(b.l, &r) && !r.restaurat && Exista(b.jurnal));
    AERO_CHECK(b.Instaleaza(Banc::Versiunea(3)).ok && b.Intreaga(Banc::Versiunea(3)));  // the installer ends it in any case
}

}  // namespace

bool LasaLinia() {
    wchar_t eu[MAX_PATH] = {};
    const std::wstring exe(eu, GetModuleFileNameW(nullptr, eu, MAX_PATH));
    if (lstrcmpiW(exe.substr(exe.find_last_of(L'\\') + 1).c_str(), L"AeroTests.exe") == 0) return false;
    const std::wstring linie = GetCommandLineW();
    if (linie.find(L"--twice") != std::wstring::npos) {  // another one like it stays in its place
        aero::launcher::PornesteDinNou(exe, {L"--stay"}, nullptr);
        return true;
    }
    if (linie.find(L"--asks") != std::wstring::npos) {  // TestMesajulRefuzului
        (void)aero::os::VerificaLaPornire();            // on a Windows that our programs refuse, their own message: it does not come back from it
        const aero::os::Decizie server = aero::os::Decide({10, 0, 20348, 3});
        MessageBoxW(nullptr, aero::os::MesajBlocat(server, LANG_ENGLISH).c_str(), L"Aero Game Launcher", aero::os::StilMesajBlocat(LANG_ENGLISH));
        return true;
    }
    const bool plantate = linie.find(L"--planted-dlls") != std::wstring::npos;
    const bool fereastra = linie.find(L"--window") != std::wstring::npos;
    bool drumBun = true;
    // the guard, and what it says that each of its halves has done: nothing before it, then Windows' own always loaded first, and the function where it has worked
    const auto Paza = [&] {
        bool functia = false, dinainte = true;
        drumBun = !aero::PazaDlluriAcum().functia && !aero::PazaDlluriAcum().dinainte;
        if (linie.find(L"--fallback") != std::wstring::npos) aero::DoarDllurileSistemului(nullptr);
        else if (linie.find(L"--refused") != std::wstring::npos) aero::DoarDllurileSistemului([](DWORD) -> BOOL { return FALSE; });
        else if (linie.find(L"--not-enough") != std::wstring::npos) {
            aero::DoarDllurileSistemului([](DWORD) -> BOOL { return TRUE; });
            functia = true;
        } else if (const bool singura = linie.find(L"--guard-alone") != std::wstring::npos; singura || linie.find(L"--guarded") != std::wstring::npos) {
            if (singura) aero::DoarDllurileSistemului();
            else (void)aero::os::VerificaLaPornire();  // as the launcher, the updater and the installer start
            // there on Windows 8 and newer, and on a Windows 7 with KB2533623
            functia = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetDefaultDllDirectories") != nullptr;
        } else dinainte = false;
        drumBun = drumBun && aero::PazaDlluriAcum().functia == functia && aero::PazaDlluriAcum().dinainte == dinainte;
    };
    if (plantate || fereastra || linie.find(L"--system-dlls") != std::wstring::npos) {
        std::string s = plantate ? CereDupaNume(exe, Paza) : fereastra ? DlluriDupaFereastra(exe, Paza) : IncarcaCuVecini(exe);
        if (!drumBun) s = "it says that it took another way than it did";
        std::string e;
        aero::fs::ScrieFisier(exe + L".line", s.data(), s.size(), &e);
        return true;
    }
    wchar_t aici[MAX_PATH] = {}, temporar[MAX_PATH + 1] = {};
    GetCurrentDirectoryW(MAX_PATH, aici);
    std::wstring unde = std::wstring(aici) + L"\n";
    for (const KNOWNFOLDERID& f : {FOLDERID_LocalAppData, FOLDERID_RoamingAppData}) {
        PWSTR p = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(f, KF_FLAG_DONT_VERIFY, nullptr, &p)) && p) unde += p;
        CoTaskMemFree(p);
        unde += L"\n";
    }
    GetTempPathW(MAX_PATH + 1, temporar);
    unde += std::wstring(temporar) + L"\n";
    // the one that stays holds its own file meanwhile: that is how it is seen (fs::EFolosit)
    const bool ramane = linie.find(L"--stay") != std::wstring::npos;
    const HANDLE tinut = ramane ? CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr) : INVALID_HANDLE_VALUE;
    const std::pair<const wchar_t*, std::wstring> note[] = {{L".where", unde}, {L".line", linie}};
    for (const auto& [nume, text] : note) {
        const std::string s = aero::json::Utf8(text);
        const HANDLE h = CreateFileW((exe + nume).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD n = 0;
        if (h != INVALID_HANDLE_VALUE) {
            WriteFile(h, s.data(), static_cast<DWORD>(s.size()), &n, nullptr);
            CloseHandle(h);
        }
    }
    if (ramane) Sleep(60000);
    if (tinut != INVALID_HANDLE_VALUE) CloseHandle(tinut);
    return true;
}

void TestReparatii() {
    TestUsa();
    TestManifestulInstalat();
    TestPornirea();
    TestLacat();
    TestMarunte();
    TestOrdineaDezinstalarii();
    TestPesteAltaVersiune();
    TestCeRamaneDinainte();
    TestRaportulDeAzi();
    TestListaCeruta();
    TestWindowsCerut();
    TestVeciniiDllurilor();
    TestDllPlantat();
    TestMesajulRefuzului();
    TestImporturiTrimise();
    TestProgramVechi();
    TestInMers();
    TestTinutOClipa();
    TestReparatiePicata();
}

}  // namespace aero::test
