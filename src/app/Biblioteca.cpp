// Aero Game Launcher - see Biblioteca.h.
#include "app/Biblioteca.h"

#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <map>
#include <new>
#include <set>
#include <unordered_set>

#include "app/Magazine.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/NumeExe.h"

namespace aero::app {
namespace {

std::wstring Mic(std::wstring_view s) {
    std::wstring r(s);
    if (!r.empty()) CharLowerBuffW(r.data(), static_cast<DWORD>(r.size()));
    return r;
}
bool Incepe(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && s.substr(0, p.size()) == p; }
bool Termina(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && s.substr(s.size() - p.size()) == p; }
bool Are(std::wstring_view s, std::wstring_view p) { return s.find(p) != std::wstring_view::npos; }

std::wstring Tulpina(std::wstring_view nume) {  // "Zebu.exe" -> "Zebu"
    const std::size_t p = nume.find_last_of(L'.');
    return std::wstring(p == std::wstring_view::npos ? nume : nume.substr(0, p));
}
std::wstring NumeFisier(std::wstring_view cale) {
    const std::size_t p = cale.find_last_of(L"\\/");
    return std::wstring(p == std::wstring_view::npos ? cale : cale.substr(p + 1));
}
std::wstring Parinte(std::wstring_view cale) {
    const std::size_t p = cale.find_last_of(L"\\/");
    return p == std::wstring_view::npos ? std::wstring() : std::wstring(cale.substr(0, p));
}
std::wstring Uneste(const std::wstring& a, std::wstring_view b) {
    if (a.empty()) return std::wstring(b);
    return a.back() == L'\\' ? a + std::wstring(b) : a + L"\\" + std::wstring(b);
}
// letters and digits only, lower case: "Zebu's Escape!" -> "zebusescape"
std::wstring Normal(std::wstring_view s) {
    std::wstring r;
    for (wchar_t c : Mic(s))
        if (IsCharAlphaNumericW(c)) r += c;
    return r;
}
// "Carrots_vs_Wombats" -> "Carrots vs Wombats"
std::wstring NumeAfisat(std::wstring s) {
    for (wchar_t& c : s)
        if (c == L'_') c = L' ';
    while (!s.empty() && s.back() == L' ') s.pop_back();
    while (!s.empty() && s.front() == L' ') s.erase(0, 1);
    return s;
}

// folder names that say nothing about the game: the game's name is taken from the first folder above them. The first ones are always a part of what is
// above them; the others may also be the name somebody gave to one game among many ("D:\Games\Game")
bool DosarTehnic(std::wstring_view n) {
    static const wchar_t* const k[] = {L"bin", L"bin32", L"bin64", L"binaries", L"win32", L"win64", L"x86", L"x64", L"system", L"system32", L"exe", L"retail",
                                       L"shipping", L"wingdk", L"winsteam", L"x86_64", L"amd64", L"win_x64", L"win_x86", L"win-x64", L"win-x86", L"windows32", L"windows64",
                                       L"windows_x64", L"windows_x86", L"windows-x64", L"windows-x86"};
    const std::wstring m = Mic(n);
    return std::any_of(std::begin(k), std::end(k), [&](const wchar_t* g) { return m == g; });
}
bool DosarGeneric(std::wstring_view n) {
    const std::wstring m = Mic(n);
    return DosarTehnic(n) || m == L"redist" || m == L"game" || m == L"release" || m == L"program" || m == L"windows" || m == L"app";
}

// how much of a name's writing is there: a space, a capital ("oldfarm" 0, "Old Farm" 2)
int Scris(const std::wstring& nume) { return (Are(nume, L" ") ? 1 : 0) + (Mic(nume) != nume ? 1 : 0); }

std::wstring FaraBara(std::wstring s) {  // "E:\" -> "E:"
    while (!s.empty() && s.back() == L'\\') s.pop_back();
    return s;
}

// where a path is: "e:\", "\\server\share\"
std::wstring LocDe(const std::wstring& cale) {
    std::size_t n = cale.rfind(L"\\\\", 0) == 0 ? cale.find(L'\\', 2) : cale.find(L'\\');
    if (n != std::wstring::npos && n > 2) n = cale.find(L'\\', n + 1);  // after the share
    return Mic(n == std::wstring::npos ? cale : cale.substr(0, n)) + L"\\";
}

struct Intrare {
    std::wstring nume;
    bool dosar = false;
    std::uint64_t marime = 0;
};

// one folder's entries, without "." / "..", without reparse points (junctions and links are not followed: no loops, and
// nothing outside what was asked is reached), without hidden system entries
bool Listeaza(const std::wstring& dosar, std::vector<Intrare>& out) {
    out.clear();
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileExW(Uneste(dosar, L"*").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (d.cFileName[0] == L'.' && (d.cFileName[1] == 0 || (d.cFileName[1] == L'.' && d.cFileName[2] == 0))) continue;
        if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if ((d.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && (d.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)) continue;
        Intrare e;
        e.nume = d.cFileName;
        e.dosar = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        e.marime = (static_cast<std::uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
        out.push_back(std::move(e));
    } while (FindNextFileW(h, &d));
    FindClose(h);
    return true;
}

// the folder Windows runs from, in small letters
const std::wstring& DosarulWindows() {
    static const std::wstring d = [] {
        wchar_t b[MAX_PATH] = {};
        const UINT n = GetSystemWindowsDirectoryW(b, MAX_PATH);
        return Mic(std::wstring_view(b, n < MAX_PATH ? n : 0));
    }();
    return d;
}

bool EsteExe(std::wstring_view nume) { return Termina(Mic(nume), L".exe"); }
// The small exe of a packed Unreal game has "Engine" beside it, and the project's folder, which is called as it: "MoonRepair.exe", "MoonRepair", "Engine". It is the game's, though
// "repair" is a tool's word and the folder it lies in ("WindowsNoEditor") does not say otherwise
bool EProiectUnreal(const std::wstring& exe) {
    const std::wstring proiect = Uneste(Parinte(exe), Tulpina(NumeFisier(exe)));  // what a project has in it; any folder may be called as a tool beside it
    return fs::Raspunde(Uneste(Parinte(exe), L"Engine")) && (fs::Raspunde(proiect + L"\\Binaries") || fs::Raspunde(proiect + L"\\Content"));
}
bool EInfoGog(std::wstring_view nume) { return Incepe(Mic(nume), L"goggame-") && Termina(Mic(nume), L".info"); }

// what the Xbox app starts a game with; it lies beside MicrosoftGame.config
constexpr const wchar_t* kAjutorXbox = L"gamelaunchhelper.exe";

bool Windows64() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow = FALSE;
    return IsWow64Process(GetCurrentProcess(), &wow) && wow;
#endif
}

// does this Windows start such a program? `pe64` = one of 64 bits (nullopt = the one it runs on). One for ARM64: neither of the two
bool PornesteAici(pe::Tip t, std::optional<bool> pe64 = std::nullopt) {
    if (t == pe::Tip::Arm64) return false;
    return (pe64 ? *pe64 : Windows64()) ? t != pe::Tip::MsDos && t != pe::Tip::Biti16 : t != pe::Tip::Biti64;
}
constexpr int kNuPorneste = 100;  // what one that it does not start loses (ScorPrincipal)

bool TipBun(pe::Tip t) {
    return t == pe::Tip::Biti16 || t == pe::Tip::Biti32 || t == pe::Tip::Biti64 || t == pe::Tip::Arm64 || t == pe::Tip::NetAnyCpu ||
           t == pe::Tip::Net32Preferat || t == pe::Tip::MsDos;
}

// The folders of the library and the removed ones, as what they are and not as they are written: a junction or a SUBST letter is another way to
// the same folder. `cai` knows those of the folders. But a folder that is not there today, or was not asked yet, is known only as it is written. So
// everything here is asked with both, and one is enough: `real` = the path as it is, `scris` = the same one as it is written.
class Reguli {
public:
    Reguli(const OptiuniScanare& o, const CaiReale& cai) {
        for (const std::wstring& d : o.excluse) scoase_.push_back({cai.Stiuta(d), d});
        for (const std::wstring& d : o.dosare) puse_.push_back({cai.Stiuta(d), d});
    }
    bool AreScoase() const { return !scoase_.empty(); }
    bool Exclus(std::wstring_view real, std::wstring_view scris) const { return Rest(scoase_, real, scris) < Rest(puse_, real, scris); }  // the closest decides
    bool InDosare(std::wstring_view real, std::wstring_view scris) const { return Rest(puse_, real, scris) != std::wstring::npos; }
    bool AdaugatInauntru(std::wstring_view real, std::wstring_view scris) const {
        return std::any_of(puse_.begin(), puse_.end(), [&](const Dosar& d) { return fs::Acopera(real, d.real) > 0 || fs::Acopera(scris, d.scris) > 0; });
    }

private:
    struct Dosar {
        std::wstring real, scris;
    };
    // how much of the path is left below the closest of these folders: the same number whichever of the two it was seen by
    static std::size_t Rest(const std::vector<Dosar>& v, std::wstring_view real, std::wstring_view scris) {
        std::size_t r = std::wstring::npos;
        for (const Dosar& d : v) {
            if (const std::size_t n = fs::Acopera(d.real, real)) r = std::min(r, real.size() - n);
            if (const std::size_t n = fs::Acopera(d.scris, scris)) r = std::min(r, scris.size() - n);
        }
        return r;
    }
    std::vector<Dosar> scoase_, puse_;
};

bool Da(const std::atomic<bool>* x) { return x && x->load(std::memory_order_relaxed); }

// must the search end now? `aicea` = a test asked for it here. The launcher that closes wins: there is no list to show any more
bool Opreste(const OptiuniScanare& o, bool aicea, StatScanare& s) {
    if (Da(o.opreste)) s.oprita = true;
    else if (Da(o.opresteOmul) || aicea) s.oprita = s.opritaDeUtilizator = true;
    return s.oprita;
}

constexpr std::size_t kMulte = 200;   // programs looked at in one game's folder
constexpr std::size_t kToate = 5000;  // ... and gathered in one place, which may be of many games: what is over it is lost

// What a file beside a program says, as bits. kTare: this is a game. kBrowser: the program has Chromium in it; that says nothing, except in Steam's own folder of
// games. Every other bit is one library that games use and other programs too: in Program Files one of them is not enough (Scaner::Ajung)
constexpr unsigned kTare = 1, kBrowser = 2, kSlab = 4;
unsigned Semn(std::wstring_view numeFisier) {
    const std::wstring n = Mic(numeFisier);
    // NW.js has its own two, "nw_100_percent.pak" and "nw_200_percent.pak": games are made with it
    for (const wchar_t* x : {L"chrome_100_percent.pak", L"chrome_200_percent.pak", L"resources.pak", L"cef.pak", L"cef_100_percent.pak", L"cef_200_percent.pak",
                             L"cef_extensions.pak", L"devtools_resources.pak", L"content_shell.pak", L"pdf_viewer_resources.pak", L"blink_image_resources_200_percent.pak",
                             L"content_resources_200_percent.pak", L"ui_resources_200_percent.pak", L"views_resources_200_percent.pak"})
        if (n == x) return kBrowser;
    // what a store writes beside each game it installs, also beside one made with Chromium: GOG; Amazon; the Xbox app
    if (EInfoGog(n) || n == L"fuel.json" || n == L"microsoftgame.config") return kTare;
    static const wchar_t* const slabe[][2] = {{L"bass.dll", L"bass_"}, {L"d3dx9_", L"d3dx9_"}, {L"d3dx10_", L"d3dx10_"}, {L"d3dx11_", L"d3dx11_"},
                                              {L"xinput1_", L"xinput1_"}, {L"x3daudio", L"x3daudio"}, {L"openal32", L"openal32"}, {L"sdl.dll", L"sdl2.dll"}};
    for (std::size_t i = 0; i < std::size(slabe); ++i)
        if (Incepe(n, slabe[i][0]) || Incepe(n, slabe[i][1])) return kSlab << i;
    static const wchar_t* const dll[] = {L"xactengine", L"fmod", L"binkw32", L"binkw64", L"bink2w", L"steam_api", L"physxloader", L"physx3", L"unityplayer",
                                         L"glide2x", L"glide3x", L"mss32.dll", L"mss64.dll", L"eax.dll", L"xlive.dll", L"galaxy.dll", L"galaxy64.dll",
                                         L"eossdk-", L"granny2", L"d3d8.dll", L"ddraw.dll", L"dinput8.dll", L"dinput.dll", L"cg.dll", L"cggl.dll", L"wwise"};
    for (const wchar_t* d : dll)
        if (Incepe(n, d)) return kTare;
    static const wchar_t* const ext[] = {L".pak", L".vpk", L".pck", L".big", L".rgssad", L".rgss2a", L".rgss3a", L".rpa", L".bsa",
                                         L".ba2", L".wad", L".pk3", L".pk4", L".gcf", L".ff", L".forge", L".rpf", L".upk", L".xnb",
                                         L".pfp", L".dzip", L".assets", L".bik", L".bk2", L".usm"};
    for (const wchar_t* e : ext)
        if (Termina(n, e)) return kTare;
    return n == L"data.win" || n == L"game.ini" || n == L"resources.assets" ? kTare : 0;
}

// The target of a shortcut, read without resolving it (Resolve could search the disks and rewrite the .lnk). One that Windows Installer made has only its icon there, a file
// called as the program: the program is then the one of that name in the folder the shortcut starts in
bool TintaScurtatura(const std::wstring& lnk, std::wstring& tinta, std::wstring* argumente = nullptr, std::wstring* pornire = nullptr) {
    // a path as it is written there may have variables in it
    const auto Intreaga = [](const wchar_t* c) {
        wchar_t ext[MAX_PATH * 2] = {};
        const DWORD n = ExpandEnvironmentStringsW(c, ext, MAX_PATH * 2);
        return std::wstring(n > 0 && n <= MAX_PATH * 2 ? ext : c);
    };
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&sl)))) return false;
    bool ok = false;
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pf)))) {
        if (SUCCEEDED(pf->Load(lnk.c_str(), STGM_READ))) {
            wchar_t buf[MAX_PATH * 2] = {};
            if (SUCCEEDED(sl->GetPath(buf, MAX_PATH * 2, nullptr, SLGP_RAWPATH)) && buf[0]) {
                tinta = Intreaga(buf);
                ok = true;
            }
            wchar_t arg[1024] = {}, loc[MAX_PATH * 2] = {};
            if (argumente && SUCCEEDED(sl->GetArguments(arg, 1024))) *argumente = arg;
            const std::wstring din = SUCCEEDED(sl->GetWorkingDirectory(loc, MAX_PATH * 2)) && loc[0] ? Intreaga(loc) : std::wstring();
            if (pornire && !din.empty()) *pornire = din;
            if (ok && TintaDeInstalator(tinta)) {
                const std::wstring aici = magazine::CaleLocala(din), p = aici.empty() ? std::wstring() : Uneste(aici, NumeFisier(tinta));
                if (!p.empty() && EsteExe(p) && TipBun(pe::SondeazaFisier(p).tip)) tinta = p;
            }
        }
        pf->Release();
    }
    sl->Release();
    return ok;
}

// The key of a row (Joc::cheie) is its program; for a shortcut also what that one gives the program, after a line's end, which no path has: its arguments, and the folder it starts
// in when that is another than the program's. So two shortcuts to one DOSBox, one Java or one store's client are two games, and the same shortcut twice is one
std::wstring CoadaCheii(const std::wstring& tinta, const std::wstring& argumente, std::wstring pornire) {
    // a folder that is not there says nothing: Windows starts such a shortcut all the same
    const DWORD a = pornire.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(pornire.c_str());
    pornire = a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) ? std::wstring() : FaraBara(Mic(fs::CaleReala(pornire)));
    if (pornire == Parinte(Mic(fs::CaleReala(tinta)))) pornire.clear();
    const std::size_t de = argumente.find_first_not_of(L' '), pana = argumente.find_last_not_of(L' ');
    const std::wstring arg = de == std::wstring::npos ? std::wstring() : Mic(argumente.substr(de, pana - de + 1));
    return arg.empty() && pornire.empty() ? std::wstring() : L"\n" + arg + L"\n" + pornire;
}
std::wstring ExeCheii(const std::wstring& cheie) { return cheie.substr(0, cheie.find(L'\n')); }
bool AleOmului(Sursa s) { return s == Sursa::Scurtatura || s == Sursa::Desktop; }  // what the person put in Desktop\Games

bool AltCuvant(std::wstring_view mic, std::size_t i, std::size_t n);  // with ClasificaNume, below

// what lies beside a game, often with its name in its own (in small letters): any other program there comes first. Not when the word is only the end of another one, nor when the
// game's folder, `joc`, has the whole name in its own: "Toolbox Dramas\toolbox.exe"
bool NumeDeLanga(std::wstring_view mic, std::wstring_view joc = {}) {
    const std::wstring a = Normal(Tulpina(mic)), d = Normal(joc);
    for (const std::wstring_view x : {L"editor", L"tool", L"benchmark", L"test", L"debug", L"trainer", L"patch", L"unpack", L"readme", L"manual", L"cheat", L"keygen", L"crack"})
        for (std::size_t p = mic.find(x); p != std::wstring_view::npos; p = mic.find(x, p + 1))
            if (!AltCuvant(mic, p, x.size()) && !(a.size() > x.size() && Are(d, a))) return true;
    return false;
}

// "Zebu" and "Zebu Deluxe", "beta-win64" and "Beta"
bool Seamana(std::wstring_view exe, std::wstring_view nume) {
    const std::wstring x = Normal(exe), n = Normal(nume);
    return !x.empty() && (x == n || (x.size() >= 3 && n.size() >= 3 && (Are(x, n) || Are(n, x))));
}

struct DinJoc {  // a program in a game's folder
    std::wstring fisier;
    pe::Tip tip = pe::Tip::NuEExe;
    bool consola = false;  // for the command prompt
};

// Is one of these programs the game's, `joc` = its folder, and does this Windows start it? Then it comes before those that it does not start: a DOS program on 64 bits. It is called as the
// folder or as one of those: "questw.exe", "winquest.exe"; "wint95.exe" of "Winter Saga 3D". What else lies there never counts, whatever its name is: a viewer, the game's editor, the DOSBox
// it runs in. Only when none of those is called as the folder, not even in its first four letters ("WINTER3D.EXE"), do the names say nothing, and any other program with a window will do; one
// without, when those are for the command prompt too
bool PornesteUnulAlJocului(const std::vector<DinJoc>& programe, std::wstring_view joc) {
    // what a name has after the game's: the start of a tool's ("quested", "questmap", "questcfg")?
    const auto DeUnealta = [](const std::wstring& rest) {
        if (Incepe(rest, L"edition")) return false;
        for (const std::wstring_view x : {L"ed", L"map", L"cfg", L"conf", L"view", L"util", L"serv", L"srv"})
            if (Incepe(rest, x)) return true;
        return false;
    };
    // ... or what one for Windows adds to it ("carm95" beside "carma")?
    const auto DeWindows = [](const std::wstring& rest) {
        for (const std::wstring_view x : {L"w", L"win", L"32", L"95", L"98", L"w32", L"w95", L"w98", L"win32", L"win95", L"win98"})
            if (rest == x) return true;
        return false;
    };
    const std::wstring dosar = Normal(joc);
    const auto Comun = [](const std::wstring& a, const std::wstring& b) {  // how many letters they begin with alike
        std::size_t k = 0;
        while (k < a.size() && k < b.size() && a[k] == b[k]) ++k;
        return k;
    };
    // what they have in common may be a word of its own: "view32.exe" in "Viewpoint", "demo32.exe" in "Demonworld"
    const auto Cuvant = [](const std::wstring& s) {
        for (const std::wstring_view x : {L"conf", L"view", L"util", L"serv", L"demo", L"play", L"read", L"help", L"menu", L"inst", L"start"})
            if (s == x) return true;
        return false;
    };
    std::vector<std::wstring> nume;  // what the game is called by those that do not start here
    for (const DinJoc& p : programe) {
        if (PornesteAici(p.tip) || NumeDeLanga(Mic(p.fisier), joc)) continue;
        const std::wstring t = Normal(Tulpina(p.fisier));
        const std::size_t k = Comun(t, dosar);
        // one that is wholly in the folder's name has nothing after the game's: "CONFLICT.EXE" of "Global Conflict" only begins as "config" would
        if ((k < 4 && !Seamana(t, dosar)) || (!Are(dosar, t) && DeUnealta(t.substr(k)))) continue;
        nume.push_back(t);
        if (k >= 4) nume.push_back(t.substr(0, k));  // "ewinter32.exe"
    }
    const bool mut = nume.empty();
    nume.push_back(dosar);
    const auto AlLui = [&](const std::wstring& t) {
        for (const std::wstring& n : nume) {  // "winter95" beside "WINTER2", whatever the folder is called; "cc95" beside "CC"
            const std::size_t k = Comun(t, n);
            if (k > 0 && (k >= 4 || k == n.size()) && DeWindows(t.substr(k)) && !Cuvant(t.substr(0, k))) return true;
        }
        bool da = false;
        std::size_t lung = 0;  // the longest of the names that it begins with: "hunted" is "Hunted", not "HUNT" and something of an editor's
        for (const std::wstring& n : nume) {
            if (!Seamana(t, n)) continue;
            da = true;
            if (Incepe(t, n)) lung = std::max(lung, n.size());
        }
        return da && !(lung && DeUnealta(t.substr(lung)));
    };
    const bool deConsola = std::any_of(programe.begin(), programe.end(), [](const DinJoc& p) { return !PornesteAici(p.tip) && p.consola; });
    return std::any_of(programe.begin(), programe.end(), [&](const DinJoc& p) {
        const std::wstring m = Mic(p.fisier);
        if (!PornesteAici(p.tip) || NumeDeLanga(m, joc) || Incepe(m, L"dosbox") || Incepe(m, L"scummvm") || Incepe(m, L"otvdm")) return false;
        return mut ? !p.consola || deConsola : AlLui(Normal(Tulpina(p.fisier)));
    });
}

// what a shortcut to a game leads to, when it is not an exe: something that Explorer starts and that starts the game
bool PornesteUnJoc(std::wstring_view tinta) {
    const std::wstring m = Mic(tinta);
    return Termina(m, L".bat") || Termina(m, L".cmd") || Termina(m, L".com");
}

// Games are called "steam.exe" and "origin.exe" too. The stores' own have more of theirs beside them ("steamapps", "steamclient.dll", "OriginER.exe"); "steam_api.dll" is a game's
bool EClient(const std::wstring& exe, const std::vector<Intrare>& langa) {
    const std::wstring t = Mic(Tulpina(exe));
    return (t != L"steam" && t != L"origin") || std::any_of(langa.begin(), langa.end(), [&](const Intrare& e) {
        const std::wstring n = Mic(e.nume);
        return Incepe(n, t) && Tulpina(n) != t && n[t.size()] != L'_';
    });
}

// "Play Old Quest" is what an installer calls its shortcut. The word goes when what is left is how the game's program or one of its folders is called, and the whole is not
// ("Playground" stays)
std::wstring FaraPlay(const std::wstring& nume, const std::wstring& tinta) {
    if (nume.size() < 7 || Mic(nume.substr(0, 5)) != L"play ") return nume;
    const std::wstring rest = NumeAfisat(nume.substr(5)), r = Normal(rest), tot = Normal(nume);
    if (r.size() < 3) return nume;
    bool gasit = false;
    std::wstring d = Parinte(tinta);
    for (int i = 0; i <= 4 && !d.empty(); ++i) {
        const std::wstring n = Normal(i == 0 ? Tulpina(NumeFisier(tinta)) : NumeFisier(d));
        if (i > 0) d = Parinte(d);
        if (Are(n, tot)) return nume;
        gasit = gasit || (n.size() >= 3 && (Are(n, r) || Are(r, n)));
    }
    return gasit ? rest : nume;
}

// the badge of a game that a .bat starts: that of the best program right in its folder
pe::Tip TipDinDosar(const std::wstring& dosar) {
    std::vector<Intrare> v;
    int cate = 0;
    if (!Listeaza(dosar, v)) return pe::Tip::NuEExe;
    const std::wstring joc = NumeDinDosar(dosar);
    std::vector<DinJoc> programe;
    std::vector<int> scor;
    for (const Intrare& e : v) {
        if (e.dosar || !EsteExe(e.nume) || ClasificaNume(e.nume, joc) != TipExe::Joc || ++cate > static_cast<int>(kMulte)) continue;
        const pe::Rezultat p = pe::SondeazaFisier(Uneste(dosar, e.nume));
        if (!TipBun(p.tip) || p.dll) continue;
        programe.push_back({e.nume, p.tip, p.subsistem == 3});
        scor.push_back(ScorPrincipal(joc, e.nume, e.marime, p));
    }
    if (programe.empty()) return pe::Tip::NuEExe;
    if (!PornesteUnulAlJocului(programe, joc))  // as in Scaner::Alege
        for (std::size_t i = 0; i < scor.size(); ++i)
            if (!PornesteAici(programe[i].tip)) scor[i] += kNuPorneste;
    return programe[static_cast<std::size_t>(std::max_element(scor.begin(), scor.end()) - scor.begin())].tip;
}

class Scaner {
public:
    Scaner(const OptiuniScanare& o, StatScanare& s) : o_(o), s_(s), r_(o, s.cai) {}

    // `coada` = what a shortcut gives its program (CoadaCheii)
    void Adauga(Joc j, const std::wstring& coada = {}) {
        if (ClasificaNume(NumeFisier(j.exe)) == TipExe::Dezinstalator) {  // whoever says that it is a game, a store's file too
            ++s_.excluse;
            return;
        }
        const std::wstring exe = Mic(j.sursa == Sursa::Scurtatura ? fs::CaleReala(j.exe) : Real(j.exe));
        j.cheie = exe + coada;
        if (Are(exe, L"\\steamapps\\common\\")) j.magazin = magazine::Magazin::Steam;  // whoever made the game
        if (j.sursa == Sursa::Disc || j.sursa == Sursa::Dosar) umblate_.push_back({Mic(FaraBara(Real(j.dosar))), exe, j.tip, j.magazin, j.idMagazin});
        const bool noua = vazute_.insert(exe).second;
        if (AleOmului(j.sursa) ? !scurtaturi_.insert(j.cheie).second : !noua) return;  // a walk's row is no second one beside a shortcut to that program
        // no name: a game right in "E:\" has no folder to take it from, and a shortcut may be called "_". Its exe has one
        if (j.nume.empty()) j.nume = NumeDinVersiune(j.exe);
        if (j.nume.empty()) j.nume = NumeAfisat(Tulpina(NumeFisier(j.exe)));
        if (j.nume.empty()) j.nume = NumeFisier(j.exe);
        jocuri_.push_back(std::move(j));
    }
    std::vector<Joc>& Jocuri() { return jocuri_; }
    static bool AlNimanui(const std::wstring& dosar) { return ELoc(dosar); }
    // A shortcut to this program is not the game that lies around it: an editor, a server, Java, a store's client. A launcher starts the game, so it is that game
    static bool AltcevaDecatJocul(const std::wstring& program) { return !EDeJoc(program) || EUnealta(Tulpina(NumeFisier(program)), false); }

    // One game, one row. A shortcut that the person made leads to one program of a game, and the walk may have chosen another ("LAUNCHER_x64.exe", and the game beside it): the
    // shortcut wins, with its name, its program and its arguments. Two shortcuts are two rows, whatever they lead to: the person made both.
    //  - The game a shortcut is about is the one with that very exe, else the one with the closest folder around it, as in Potriveste. Its row goes, when it is another exe.
    //  - A program that lies among games ("Games", a drive, any folder with other games below it) has that folder as its own: a shortcut that leads to one of the others is not
    //    about it.
    //  - What lies below the folder the shortcut leads into is that game's too, when the folder has signs of a game or when it is only one game. Two or more below a folder without
    //    such signs are a collection, and the shortcut its menu: each keeps its row. Below a folder that is nobody's own ("Games", a shelf, Program Files) nothing is.
    //  - A shortcut to a tool wins over nothing (AltcevaDecatJocul): with Steam's client in Desktop\Games, every game below its folder would go.
    //  - Nor does one to DOSBox or ScummVM win over what lies below it. And a program that is not called as its folder, and that starts no other by its name ("Old games\chess.exe",
    //    not "menu.exe"), is one more game there: those below it keep their rows, unless their folder has no name of its own ("Farm\My Games\12\farm.exe").
    void ScurtaturaCastiga() {
        if (std::none_of(jocuri_.begin(), jocuri_.end(), [](const Joc& j) { return j.sursa == Sursa::Scurtatura; })) return;
        std::vector<Umblat>& u = umblate_;
        for (Umblat& x : u) {
            const std::wstring a = Normal(NumeFisier(x.dosar)), b = Normal(Tulpina(NumeFisier(x.exe)));
            const bool numit = !a.empty() && !b.empty() && (Are(a, b) || Are(b, a));
            x.numit = numit;
            x.raft = ELoc(x.dosar) || rafturi_.count(x.dosar) || std::any_of(u.begin(), u.end(), [&](const Umblat& y) { return y.dosar == x.dosar && y.exe != x.exe; });
            x.loc = x.raft || (!numit && std::any_of(u.begin(), u.end(), [&](const Umblat& y) { return y.dosar != x.dosar && fs::Acopera(x.dosar, y.dosar) > 0; }));
        }
        // is this program of that game, when others lie in its folder? Right beside its exe, or in the same folder below ("Quest\bin\quest.exe" and "Quest\start.exe")
        const auto Langa = [](const Umblat& x, const std::wstring& t) {
            const std::size_t n = x.dosar.size() + 1, p = x.exe.find(L'\\', n);
            return p == std::wstring::npos ? !x.raft && Parinte(t) == x.dosar : fs::Acopera(x.exe.substr(0, p), t) > 0;
        };
        std::unordered_set<std::wstring> afara;
        for (Joc& s : jocuri_) {
            if (s.sursa != Sursa::Scurtatura) continue;
            const std::wstring t = ExeCheii(s.cheie), d = Parinte(t);
            const Umblat* al = nullptr;
            std::size_t lung = 0;
            for (const Umblat& x : u) {
                const bool chiar = x.exe == t;
                const std::size_t n = chiar ? t.size() : fs::Acopera(x.dosar, t);
                if (n <= lung || (!chiar && x.loc && !Langa(x, t))) continue;
                al = &x;
                lung = n;
            }
            const bool program = EsteExe(t);  // else a .bat, which has the badge of what it starts
            if (al && !program && !TipBun(s.tip)) s.tip = al->tip;
            if (AltcevaDecatJocul(s.exe)) continue;  // the game's editor is not the game that its store starts
            if (al && (s.magazin == magazine::Magazin::Niciunul || s.magazin == al->magazin)) {
                s.magazin = al->magazin;
                s.idMagazin = al->idMagazin;
            }
            if (al && al->exe != t) afara.insert(al->exe);
            const std::wstring tulpina = Tulpina(NumeFisier(s.exe));  // as it is written: "StartGame"
            if (ELoc(d) || rafturi_.count(d) || EMotor(tulpina)) continue;
            const bool ratacit = program && !Seamana(tulpina, NumeFisier(d)) && !PornesteAltul(tulpina);
            std::vector<const Umblat*> sub;
            for (const Umblat& x : u)
                if (x.dosar != d && fs::Acopera(d, x.dosar) > 0) sub.push_back(&x);
            if (sub.empty()) continue;
            std::vector<Intrare> v;
            const bool unul = std::all_of(sub.begin(), sub.end(), [&](const Umblat* x) { return x->dosar == sub.front()->dosar; });
            if (!unul && !(Listeaza(d, v) && (Semne(d, v) & ~kBrowser) != 0)) continue;
            for (const Umblat* x : sub)
                if (x->exe != t && !(ratacit && (x->numit || !NuSpuneNimic(NumeFisier(x->dosar))))) afara.insert(x->exe);
            if (!program && !TipBun(s.tip)) s.tip = sub.front()->tip;
        }
        jocuri_.erase(std::remove_if(jocuri_.begin(), jocuri_.end(), [&](const Joc& j) { return (j.sursa == Sursa::Disc || j.sursa == Sursa::Dosar) && afara.count(j.cheie); }),
                      jocuri_.end());
    }

    // A game of a walk that is called as a folder on the way to it, "oldfarm": a shortcut of the person's may have the name as it is meant, "Old Farm". Only how it is written is taken,
    // when the folder has no space in it or no capital and the shortcut has more of the two: the letters and the digits are the same, all of them, so it is no other game's name. No
    // row comes from here, and nothing about how the game is started. What a store's file calls the game stays. The Desktop comes before Start; then the first one in the alphabet, so
    // that every search says the same
    void CumSeScrie() {
        const auto CaDosarul = [](const Joc& j) {
            for (std::wstring d = Parinte(j.exe); !d.empty(); d = Parinte(d))
                if (NumeAfisat(NumeFisier(d)) == j.nume) return true;
            return false;
        };
        std::map<std::wstring, std::vector<Joc*>> cauta;  // by the letters and the digits of the name
        for (Joc& j : jocuri_)
            if (!AleOmului(j.sursa) && !j.numeDeMagazin && Scris(j.nume) < 2 && !Normal(j.nume).empty() && CaDosarul(j)) cauta[Normal(j.nume)].push_back(&j);
        for (const auto* locuri : {&o_.scurtaturiDesktop, &o_.scurtaturiStart}) {
            std::map<std::wstring, std::set<std::wstring>> gasite;
            for (const std::wstring& d : *locuri) {
                std::size_t dosare = 0;  // a Desktop full of folders must not hide the one that everybody has
                const std::wstring loc = LocDe(d);
                if (cauta.empty() || d.empty() || s_.tacute.count(loc)) continue;
                if (fs::Raspunde(loc)) NumeleScurtaturilor(d, 0, dosare, cauta, gasite);
                else s_.tacute.insert(loc);
            }
            for (const auto& [n, scrise] : gasite) {
                std::vector<Joc*>& ale = cauta[n];
                ale.erase(std::remove_if(ale.begin(), ale.end(), [&](Joc* j) {
                    const auto bun = std::find_if(scrise.begin(), scrise.end(), [&](const std::wstring& x) { return Scris(x) > Scris(j->nume); });
                    if (bun == scrise.end()) return false;
                    j->nume = *bun;
                    return true;
                }), ale.end());
                if (ale.empty()) cauta.erase(n);
            }
        }
    }
    // the names of the shortcuts here that have the letters of a game in `cauta`. Of an address, only one that a store starts a game by; and none is read that would have to be
    // downloaded first (OneDrive keeps such files)
    void NumeleScurtaturilor(const std::wstring& dosar, int adancime, std::size_t& dosare, const std::map<std::wstring, std::vector<Joc*>>& cauta, std::map<std::wstring, std::set<std::wstring>>& out) const {
        std::vector<Intrare> v;
        if (Opreste(o_, false, s_) || ++dosare > 2000 || !Listeaza(dosar, v)) return;
        for (const Intrare& e : v) {
            const std::wstring cale = Uneste(dosar, e.nume), m = Mic(e.nume);
            if (e.dosar) {
                if (adancime < 3) NumeleScurtaturilor(cale, adancime + 1, dosare, cauta, out);
                continue;
            }
            const bool url = Termina(m, L".url");
            if (!url && !Termina(m, L".lnk")) continue;
            const std::wstring nume = magazine::NumeCuminte(NumeAfisat(Tulpina(e.nume))), n = Normal(nume);
            if (nume.empty() || !cauta.count(n)) continue;
            if (url) {
                const DWORD a = GetFileAttributesW(cale.c_str());
                if (a == INVALID_FILE_ATTRIBUTES || (a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)) || !magazine::UrlDeMagazin(Text(cale))) continue;
            }
            out[n].insert(nume);
        }
    }

    // At the end: which games have their store's program on this PC. The walk saw it, or it is where the last search did, or, Steam's, where Windows or Steam's own list of
    // libraries says that Steam is. Only what is there now counts
    void Clientii() {
        const auto EAcolo = [&](const std::wstring& program) { return !program.empty() && !s_.tacute.count(LocDe(program)) && fs::Raspunde(program); };
        std::vector<std::wstring> steam{o_.clientSteam};
        if (const std::wstring s = magazine::CaleLocala(o_.steam); !s.empty()) steam.push_back(Uneste(s, L"steam.exe"));
        for (const std::wstring& b : biblioteci_)  // a list of Steam's is no reason to wake up another drive
            for (const auto* v : {&o_.discuri, &o_.dosare})
                if (std::any_of(v->begin(), v->end(), [&](const std::wstring& d) { return !d.empty() && LocDe(d) == LocDe(b); })) steam.push_back(Uneste(b, L"steam.exe"));
        for (std::size_t i = 0; s_.clientSteam.empty() && i < steam.size(); ++i)
            if (EAcolo(steam[i])) s_.clientSteam = steam[i];
        for (const std::wstring* const e : {&o_.clientEpic, &o_.programEpicNou})
            if (s_.clientEpic.empty() && EAcolo(*e)) s_.clientEpic = *e;
        const auto Plecat = [&](const std::wstring& atunci, const std::wstring& acum) { return !atunci.empty() && acum.empty() && !s_.tacute.count(LocDe(atunci)) && fs::Raspunde(LocDe(atunci)); };
        s_.steamPlecat = Plecat(o_.clientSteam, s_.clientSteam);
        s_.epicPlecat = Plecat(o_.clientEpic, s_.clientEpic);
        for (Joc& j : jocuri_)
            j.clientAici = (j.magazin == magazine::Magazin::Steam && !s_.clientSteam.empty()) || (j.magazin == magazine::Magazin::Epic && !s_.clientEpic.empty());
    }

    // a place (a drive, a user's folder) begins, and ends: each has the whole limit for itself
    void Loc(const std::wstring& loc) {
        deLa_ = s_.dosare;
        limita_ = false;
        loc_ = loc;
        while (!loc_.empty() && loc_.back() == L'\\') loc_.pop_back();
        s_.cai.Afla(loc);
        locReal_ = s_.cai.Stiuta(loc);
        while (!locReal_.empty() && locReal_.back() == L'\\') locReal_.pop_back();
    }
    void GataLoc(const std::wstring& loc) {
        if (limita_) s_.limite.push_back(loc);
        limita_ = false;
    }

    bool Limita() {
        if (limita_ || s_.oprita) return true;
        ++s_.dosare;
        if (s_.dosare - deLa_ > o_.maxDosare) limita_ = true;
        Opreste(o_, o_.opresteDupa && s_.dosare > o_.opresteDupa, s_);
        if (o_.progres) o_.progres->dosare.store(s_.dosare, std::memory_order_relaxed);
        return limita_ || s_.oprita;
    }

    // Desktop\Games: every exe and every shortcut, also in subfolders. It is the user's own list: only an installer, an uninstaller and a redistributable are left out (PusDeOm)
    void Desktop(const std::wstring& dosar, int adancime) {
        if (adancime > 4 || Limita()) return;
        std::vector<Intrare> v;
        if (!Listeaza(dosar, v)) return;
        for (const Intrare& e : v) {
            const std::wstring cale = Uneste(dosar, e.nume);
            if (e.dosar) {
                Desktop(cale, adancime + 1);
                continue;
            }
            const std::wstring m = Mic(e.nume);
            if (Termina(m, L".exe")) {
                ++s_.exe;
                if (!PusDeOm(cale)) {
                    ++s_.excluse;
                    continue;
                }
                Joc j;
                j.exe = cale;
                j.dosar = dosar;
                j.nume = NumeDinVersiune(cale);
                if (j.nume.empty()) j.nume = NumeAfisat(Tulpina(e.nume));
                j.tip = pe::SondeazaFisier(cale).tip;
                j.sursa = Sursa::Desktop;
                j.gasitPrin = dosar;
                j.incredere = 100;
                Adauga(std::move(j));
            } else if (Termina(m, L".lnk")) {
                std::wstring tinta, argumente, pornire;
                if (!TintaScurtatura(cale, tinta, &argumente, &pornire) || TintaDeInstalator(tinta) || (!EsteExe(tinta) && !PornesteUnJoc(tinta)) ||
                    GetFileAttributesW(tinta.c_str()) == INVALID_FILE_ATTRIBUTES) {
                    ++s_.scurtaturiStricate;
                    s_.stricate.push_back(cale);
                    continue;
                }
                ++s_.exe;
                if (!PusDeOm(tinta)) {
                    ++s_.excluse;
                    continue;
                }
                Joc j;
                j.exe = tinta;
                j.dosar = Parinte(tinta);
                j.nume = FaraPlay(NumeAfisat(Tulpina(e.nume)), tinta);
                j.tip = pe::SondeazaFisier(tinta).tip;
                if (!TipBun(j.tip) && !EsteExe(tinta)) {
                    j.tip = TipDinDosar(j.dosar);
                    if (!TipBun(j.tip) && Termina(Mic(tinta), L".com")) j.tip = pe::Tip::MsDos;  // such a program has no header of its own
                }
                j.sursa = Sursa::Scurtatura;
                j.gasitPrin = cale;
                j.incredere = 100;
                Adauga(std::move(j), CoadaCheii(tinta, argumente, pornire));
            }
        }
    }

    std::vector<std::wstring> AleJocurilor() const {  // StatScanare::aleJocurilor
        std::vector<std::wstring> r;
        for (const AlUnuia& x : aleJocurilor_) r.push_back(x.dosar);
        return r;
    }

    // A user folder (or --library), and a drive or any other folder that is walked. Both go by the same rule (Uita). In the person's own folder what has no
    // signs of a game counts too: every program right in it, and each subfolder with a program as one game
    void Radacina(const std::wstring& rad) {
        disc_ = false;
        sus_ = FaraBara(rad).size();
        Continut c = Uita(rad, 0, 1 + o_.adancimeJoc, true, true);
        if (const std::wstring n = NumeSteam(FaraBara(rad)); !n.empty()) DinMagazin(c, FaraBara(rad), n);  // the person added one game's own folder
        Arata(std::move(c), rad, Sursa::Dosar);
    }
    // A letter for a folder of a drive that was walked before it, or for a game's own folder (SUBST X: D:\Games\Old Game), is walked too
    void Disc(const std::wstring& rad) {
        disc_ = true;
        sus_ = FaraBara(rad).size() + 1;
        Arata(Uita(rad, 0, o_.adancimeDisc, false, false), rad, Sursa::Disc);
    }
    // After the drives: Steam's libraries that none of the walks went through to the end, because they lie too deep or the folder limit came first. Only those on a drive
    // that was walked: a list of Steam's is no reason to wake up a USB disk or a server
    void BiblioteciSteam() {
        if (const std::wstring s = magazine::CaleLocala(o_.steam); !s.empty()) ListaSteam(s);
        for (std::size_t i = 0; i < biblioteci_.size() && !s_.oprita; ++i) {
            const std::wstring apps = Uneste(biblioteci_[i], L"steamapps");
            const auto disc = std::find_if(o_.discuri.begin(), o_.discuri.end(), [&](const std::wstring& d) { return !d.empty() && fs::Acopera(FaraBara(d), apps) > 0; });
            if (disc == o_.discuri.end() || s_.tacute.count(LocDe(*disc))) continue;
            Loc(apps);
            if (steamapps_.count(Mic(locReal_)) || !Coboara(apps)) continue;
            disc_ = true;
            sus_ = apps.size() + 1;
            Arata(Uita(apps, 0, 1, false, false), *disc, Sursa::Disc);
            GataLoc(apps);
        }
    }

private:
    struct Exe {
        std::wstring cale;
        std::uint64_t marime = 0;
        unsigned semne = 0;   // signs of a game beside it, or in the folder it belongs to (Semn)
        bool citit = false;   // the file was read: `pe` is known
        int instalator = -1;  // -1 = not looked at yet
        pe::Rezultat pe;
    };
    struct Gasit {
        std::wstring dosar;      // its folder
        std::vector<Exe> exe;    // the programs in it
        Joc joc;                 // the row in the list, without its source
        bool unic = false;       // everything in that folder is this game
        bool alLui = false;      // its exe is called as its folder
        bool unealta = false;    // a launcher, an editor, a server
        bool cunoscut = false;   // found before this walk, in a folder the person added: it counts, but it is not shown twice
        bool sigur = false;      // a store's own file says that this folder is this game: no other folder takes it, or gives it a name
        std::wstring numit;      // the folder its name is from, when that is not joc.dosar (NumeDeSus)
    };
    struct Continut {
        std::vector<Gasit> jocuri;
        std::vector<Exe> rest;  // the programs that are in none of them; only inside a game (`inJoc`)
        std::vector<Exe> libere;  // the same on a drive, also where nothing says that there is a game: for the folder above, if that is a shelf (Raft)
        bool intreg = true;     // false = Stop or the limit came before its end
        bool engine = false, fisiere = false;  // there is Unreal's "Engine" right in it; a file that may be a game's
    };
    // what people keep beside their programs too: such a file does not say that the folder is a game's (a disc's image does: DOS games come with theirs)
    static constexpr const wchar_t* kAleOmului[] = {L".txt", L".nfo", L".url", L".lnk", L".ini", L".pdf", L".doc", L".docx", L".rtf", L".htm", L".html", L".jpg", L".png", L".zip", L".rar", L".7z"};
    struct AlUnuia {
        std::wstring dosar;
        bool alLui = false;
    };
    // a subfolder on a drive, for Raft: the programs in it that no game has, and where its games are among those found below the folder
    struct Copil {
        std::wstring dosar;
        std::vector<Exe> libere;
        std::size_t de = 0, cate = 0;
    };
    // a game that a walk gave, as it is on the disk and in small letters
    struct Umblat {
        std::wstring dosar, exe;
        pe::Tip tip = pe::Tip::Eroare;
        magazine::Magazin magazin = magazine::Magazin::Niciunul;
        std::string idMagazin;
        bool raft = false;  // its folder is nobody's own, or has more programs that are a row each
        bool loc = false;   // the same, or there are other games below it
        bool numit = false; // its exe is called as its folder
    };

    // The rule: is this folder one game, or a place with games? It asks whether a program is called as its folder, and goes from the bottom up: what is
    // below a folder is known before the folder itself is judged. "Its programs" are those right in it or anywhere below its "bin", "x64", "System", with
    // signs of a game beside them or in the folder.
    //  1. A store's folder (steam.exe) is never a game: only what is below it.
    //  2. A program beside "Engine" (Unreal): one game, with everything below it.
    //  3. A program that is called as the folder: one game. Below it only what has a name of its own is another one: an exe called as its own subfolder,
    //     or another product's name in the exe. Launchers, editors and servers are not.
    //  4. No program is called so. Two games below it, or one that is called as its folder: a place with games. All are shown, and the program that lies
    //     there too, with its own name. Otherwise that program is the folder's game ("Half-Moon 2\hm2.exe"). Only a launcher, above one game: that game.
    // Where it lies counts too: a game of Steam is searched as deep as any other, however deep "steamapps\common" is on the drive, and in Program Files one library
    // that other programs also use does not make a game (Ajung).
    // tests/test_app.cpp, TestAsezari, has the table of folders this rule was made for: a change of it must pass the whole table.
    // Where a store wrote a file about the game in the folder, or about the folder in its own list, the file is asked after the rule (DinFisiere).
    Continut Uita(const std::wstring& dosar, int adancime, int pana, bool inJoc, bool alOmului) {
        Fisiere f;
        Continut r = Judeca(dosar, adancime, pana, inJoc, alOmului, f);
        const bool doarSemnul = f.itch || f.epic || f.blizzard;  // these stores say that the folder is one game, and nothing in it says which program
        if (doarSemnul && r.intreg && r.jocuri.empty()) DinAdanc(r, dosar);
        NumeDeSus(r, dosar);
        if (!f.citit) return r;
        DinFisiere(r, dosar, f);
        for (Gasit& g : r.jocuri)
            if (g.unic && g.dosar == dosar && g.joc.magazin == magazine::Magazin::Niciunul) g.joc.magazin = f.AlCui();
        // the only game there, though its folder is a deeper one
        const auto EJoc = [](const Gasit& g) { return !g.unealta && !g.cunoscut; };
        if (doarSemnul && !ELoc(dosar) && std::count_if(r.jocuri.begin(), r.jocuri.end(), EJoc) == 1)
            if (Joc& j = std::find_if(r.jocuri.begin(), r.jocuri.end(), EJoc)->joc; j.magazin == magazine::Magazin::Niciunul) j.magazin = f.AlCui();
        return r;
    }
    // A store says that this folder is a game, but its program lies deeper, with no signs of one beside it ("quest\quest-win\quest.exe"): the best one there is it
    void DinAdanc(Continut& c, const std::wstring& dosar) {
        Gasit g;
        g.dosar = dosar;
        g.unic = true;
        g.exe = c.libere.empty() ? c.rest : c.libere;
        const std::wstring s = Sus(dosar), n = NumeDinDosar(s);
        if (g.exe.empty() || !Alege(g, n, false)) return;
        c.libere.clear();
        c.rest.clear();
        PuneNume(g.joc, dosar, s, n);
        c.jocuri.push_back(std::move(g));
    }
    // what stores wrote right in a folder
    struct Fisiere {
        bool citit = false;             // the folder was read, and its games count: it is not a removed one, nor the root of a drive
        std::vector<std::wstring> gog;  // goggame-*.info
        bool amazon = false, xbox = false, ea = false;  // fuel.json; MicrosoftGame.config with the Xbox app's helper; __Installer\installerdata.xml
        bool epic = false, itch = false, blizzard = false;  // ".egstore", or Epic's list; ".itch" with a receipt; ".build.info" beside "Data"
        magazine::Magazin AlCui() const {  // EA's games are sold by the others too: theirs is the store it came from
            using magazine::Magazin;
            return !gog.empty() ? Magazin::Gog : epic ? Magazin::Epic : amazon ? Magazin::Amazon : xbox ? Magazin::Xbox : itch ? Magazin::Itch : blizzard ? Magazin::BattleNet : ea ? Magazin::Ea : Magazin::Niciunul;
        }
    };
    // "pc" and "Content" say nothing about the game in them. When it is the only one below this folder, it is shown with this folder's name; so is the project beside Unreal's
    // "Engine". With others there, or when this folder says nothing either (a drive, "Games", "Downloads"), it is its exe that says what it is. Only what is shown changes: not the
    // exe, not the game's folder, not how many games there are
    void NumeDeSus(Continut& c, const std::wstring& dosar) const {
        const std::wstring sus = Sus(dosar), nume = NumeDinDosar(sus);
        const bool alNimanui = ELoc(dosar);
        if (nume.empty() && !alNimanui) return;
        const auto cate = std::count_if(c.jocuri.begin(), c.jocuri.end(), [](const Gasit& g) { return !g.unealta && (g.unic || !g.numit.empty()); });
        // is this folder the game's own, whatever else lies in it (its editor)? The exe is called as it, there are a game's files right in it, or it is Steam that made it. The last two do
        // not say which one is the game when two of them lie in folders like "Release" and "App"
        const auto FaraNumeleLui = [&](const Gasit& g) {
            const std::wstring d = FaraBara(g.numit.empty() ? g.dosar : g.numit), x = NumeFisier(d);
            return !g.unealta && g.unic && Parinte(d) == FaraBara(dosar) && (EMutDeTot(x) || NuSpuneCe(x, g.joc.exe));
        };
        const bool unulSingur = std::count_if(c.jocuri.begin(), c.jocuri.end(), [&](const Gasit& g) {
            return FaraNumeleLui(g) || (!g.unealta && !g.numit.empty() && FaraBara(g.numit) == FaraBara(sus));  // ... or has this folder's name already
        }) == 1;
        const auto AlJocului = [&](const Gasit& g) {
            return Seamana(Tulpina(NumeFisier(g.joc.exe)), nume) || (unulSingur && (CuDateDeJoc(dosar) || Are(Mic(FaraBara(dosar)), L"\\steamapps\\common\\")));
        };
        c.jocuri.erase(std::remove_if(c.jocuri.begin(), c.jocuri.end(), [&](Gasit& g) {
            const std::wstring de = FaraBara(g.numit.empty() ? g.joc.dosar : g.numit), n = NumeFisier(de);
            const bool impachetat = EImpachetat(n);
            // a game in "Windows" or "Release" has its name from this folder already (Sus); with other games here, that name is no more its own than theirs
            if (!g.sigur && g.unic && EMutDeTot(NumeFisier(g.dosar)) && Parinte(g.dosar) == FaraBara(dosar) && FaraBara(g.joc.dosar) == FaraBara(sus) && !ExeFaraNume(g.joc.exe)) {
                if (!c.intreg) return true;  // there may be another one here
                if (cate > 1 && !AlJocului(g)) {
                    g.joc.nume = NumeDinExe(g.joc.exe);
                    g.joc.dosar = g.dosar;
                }
                return false;
            }
            if (g.sigur || g.unealta || !g.unic || Parinte(de) != FaraBara(dosar) || g.joc.nume != Eticheta(de, n, g.joc.exe)) return false;
            if (alNimanui) {
                if ((DosarFaraNume(n) || (DosarGeneric(n) && Mic(n) != L"game")) && !ExeFaraNume(g.joc.exe)) g.joc.nume = NumeDinExe(g.joc.exe);
                return false;
            }
            // "Classic", "remastered_2023": of the game above it, alone there or not. "Vanilla\vanilla.exe" is called so itself
            if (EEditie(n) && !CaExeul(Normal(n), g.joc.exe) && !NumeMut(nume) && !FaraNumeLaUnreal(sus)) {
                g.joc.nume = NumeAfisat(nume) + L" " + NumeAfisat(n);
                return false;
            }
            if (impachetat && FaraNumeLaUnreal(sus) && !ExeFaraNume(g.joc.exe)) return false;  // it has its exe's name already, and the folder above says it no better
            if (!impachetat && c.engine && FaraNumeLaUnreal(sus)) return false;  // the project's own folder says more than "Windows" or "5.3_x64" above it
            // a version or "Build" ("Old Quest\v1.0\game.exe") too
            const bool faraNume = NuSpuneCe(n, g.joc.exe);
            // DOSBox and ScummVM may also be there for themselves: with nothing beside their folder they are
            if (!(EMotor(n) ? c.fisiere : c.engine || (faraNume && Normal(Tulpina(NumeFisier(g.joc.exe))) != Normal(n)))) return false;
            if (!c.intreg) return true;  // there may be another game here: what this one is called is not known yet
            if (cate == 1) {
                g.joc.nume = Eticheta(sus, nume, g.joc.exe);
                g.numit = sus;
            } else if (faraNume && !ExeFaraNume(g.joc.exe) && (DosarFaraNume(n) || AlJocului(g))) g.joc.nume = AlJocului(g) ? Eticheta(sus, nume, g.joc.exe) : NumeDinExe(g.joc.exe);
            // two versions side by side, and neither exe says of what: "Old Quest v1.0" and "Old Quest v1.1"
            else if (faraNume && ExeFaraNume(g.joc.exe) && !FaraNumeLaUnreal(sus) && !NumeMut(nume)) g.joc.nume = NumeAfisat(nume) + L" " + NumeAfisat(n);
            return false;
        }), c.jocuri.end());
        // the same when their exes say something, and the rows would be called alike, after them ("oq" and "oq") or after this folder ("Old Quest" twice)
        if (alNimanui || FaraNumeLaUnreal(sus) || NumeMut(nume)) return;
        const auto Dosarul = [](const Gasit& g) { return NumeFisier(FaraBara(g.numit.empty() ? g.dosar : g.numit)); };
        const auto Versiune = [&](const Gasit& g) { return !g.sigur && FaraNumeleLui(g) && !DosarFaraNume(Dosarul(g)); };
        std::map<std::wstring, int> laFel;
        for (const Gasit& g : c.jocuri)
            if (Versiune(g)) ++laFel[Mic(g.joc.nume)];
        for (Gasit& g : c.jocuri)
            if (Versiune(g) && laFel[Mic(g.joc.nume)] > 1) g.joc.nume = NumeAfisat(nume) + L" " + NumeAfisat(Dosarul(g));
    }
    // where Unreal 4 puts a game that it has packed, and Unreal the part of it that people play, when it has a server too: never a game's name
    static bool EImpachetat(std::wstring_view dosar) { return Mic(dosar) == L"windowsnoeditor" || Mic(dosar) == L"windowsclient"; }
    // does the folder above it say nothing about the game either? What the project's own folders are called, a place for everything, "426_x64". (A version, "v1.0": Eticheta)
    static bool FaraNumeLaUnreal(const std::wstring& dosar) {
        const std::wstring m = Mic(NumeFisier(FaraBara(dosar)));
        // "Builds" and the like are climbed over (NumeDeSus), but not when they lie right in "Games" or on a drive: nothing above them says more
        return EDeLucru(m) || ELoc(dosar) || (NuSpuneNimic(m) && (!DosarFaraNume(m) || ELoc(Parinte(FaraBara(dosar)))));
    }
    // what those who make a game, and the engines' editors, call the folder that it comes out in; `m` in small letters
    static bool EDeLucru(std::wstring_view m) { return m == L"build" || m == L"stagedbuilds" || m == L"staging" || m == L"packaged" || m == L"intermediate"; }
    // No game's name, word by word: a number, a version and what people write beside one ("v1.2", "1.0 beta", "beta 3"), what it was made for ("426_x64", "v1.0-win64", "debug"), which
    // disc it is. The words of a version say so only with a number, or after one of the others ("Windows Build"): "Alpha" may be a game, and "Beta v2" is something called Beta.
    // "Game 2" is as good a name as any
    static bool NumeMut(std::wstring_view dosar) {
        const std::wstring m = Mic(dosar);
        std::wstring cuvant, primul;
        bool cifra = false, versiune = false, incepeMut = false;
        for (std::size_t i = 0; i <= m.size(); ++i) {
            if (i < m.size() && IsCharAlphaNumericW(m[i])) {
                cuvant += m[i];
                cifra = cifra || (m[i] >= L'0' && m[i] <= L'9');
                continue;
            }
            const std::wstring f = FaraCifre(cuvant);
            bool alVersiunii = false, altul = f.empty() || (DosarGeneric(cuvant) && f != L"game" && f != L"program" && f != L"app");
            for (const wchar_t* x : {L"v", L"ver", L"version", L"build", L"alpha", L"beta", L"rc", L"a", L"b", L"final"}) alVersiunii = alVersiunii || f == x;
            for (const wchar_t* x : {L"files", L"disk", L"disc", L"cd", L"dvd", L"win", L"dx", L"debug", L"bit", L"windowsbuild", L"winbuild", L"buildwindows", L"buildwin"}) altul = altul || f == x;
            if ((!alVersiunii && !altul) || (alVersiunii && (primul == L"alpha" || primul == L"beta" || primul == L"rc"))) return false;
            if (primul.empty()) {
                incepeMut = (altul && !f.empty()) || f == L"build";
                primul = f.empty() ? cuvant : f;  // (a number is one too: "1.0 beta" is a version)
            }
            versiune = versiune || alVersiunii;
            cuvant.clear();
        }
        return cifra || !versiune || incepeMut;
    }
    // which edition of a game this is, and nothing more: every word is one of these, or a number, and not all are numbers. "Gold" alone may be a game's name, "Gold Edition" is none
    static bool EEditie(std::wstring_view dosar) {
        const std::wstring m = Mic(dosar);
        std::wstring cuvant;
        bool editie = false, poate = false, scris = false;
        for (std::size_t i = 0; i <= m.size(); ++i) {
            if (i < m.size() && IsCharAlphaNumericW(m[i])) {
                cuvant += m[i];
                continue;
            }
            if (!FaraCifre(cuvant).empty()) {
                bool stiut = false;
                for (const wchar_t* x : {L"classic", L"clasic", L"original", L"remaster", L"remastered", L"remake", L"enhanced", L"definitive", L"deluxe", L"goty", L"hd", L"vanilla"}) stiut = stiut || cuvant == x;
                bool altul = false;
                for (const wchar_t* x : {L"gold", L"special", L"complete", L"ultimate", L"anniversary"}) altul = altul || cuvant == x;
                if (!stiut && !altul && cuvant != L"edition") return false;
                editie = editie || stiut;
                poate = poate || altul;
                scris = scris || cuvant == L"edition";
            }
            cuvant.clear();
        }
        return editie || (poate && scris);
    }
    // Is the exe called as its folder, or as it and more? "R42\r42sm.exe", "1942\1942hd.exe"; not "win\WindMill.exe", nor "2\2048.exe". `n` = Normal(the folder's name)
    static bool CaExeul(const std::wstring& n, const std::wstring& exe) {
        const std::wstring e = Normal(Tulpina(NumeFisier(exe)));
        const auto Cifra = [](wchar_t c) { return c >= L'0' && c <= L'9'; };
        return !n.empty() && Incepe(e, n) && (e.size() == n.size() || (n.size() >= 2 && Cifra(n.back()) && !Cifra(e[n.size()])));
    }
    // does this folder's name say nothing about the game whose exe is in it? A bare number may be the game's ("1942"), and so may "R42", when the exe is called so too
    static bool NuSpuneCe(const std::wstring& dosar, const std::wstring& exe) {
        const std::wstring n = Normal(dosar);
        return DosarFaraNume(dosar) || EDeLucru(Mic(dosar)) || (NumeMut(dosar) && !FaraCifre(n).empty() && !CaExeul(n, exe));
    }
    static std::wstring NumeDinExe(const std::wstring& exe) {
        const std::wstring v = NumeDinVersiune(exe);
        return v.empty() ? NumeDesfacut(FaraCoada(exe)) : v;
    }
    static std::wstring FaraCoada(const std::wstring& exe) {
        std::wstring t = Tulpina(NumeFisier(exe));
        if (const std::size_t p = Mic(t).rfind(L"-win"); p != std::wstring::npos && p > 0 && Termina(Mic(t), L"-shipping")) t.resize(p);  // "Farm-Win64-Shipping" is "Farm"
        // what a program was made for is no part of the game's name: "OldFarm_x64", "OldFarm-win-x64". Only after such a sign: "Born to Win" stays whole
        for (bool taiat = true; taiat;) {
            taiat = false;
            for (const std::wstring_view x : {L"x86_64", L"x64", L"x86", L"win64", L"win32", L"windows", L"win", L"64bit", L"32bit"})
                if (t.size() > x.size() + 1 && Termina(Mic(t), x) && Are(L"_-.", std::wstring_view(t).substr(t.size() - x.size() - 1, 1))) {
                    t.resize(t.size() - x.size() - 1);
                    taiat = true;
                    break;
                }
        }
        return t;
    }
    // of the folders that are a part of what is above them, those that are no "bin" and that nobody calls a game so: "Windows", "Release", "App" ("Game" is a name)
    static bool EMutDeTot(std::wstring_view dosar) { return DosarGeneric(dosar) && !DosarTehnic(dosar) && Mic(dosar) != L"game"; }
    static bool EMotor(std::wstring_view dosar) { return Mic(dosar) == L"dosbox" || Mic(dosar) == L"scummvm"; }
    static bool DosarFaraNume(std::wstring_view dosar) {
        const std::wstring m = Mic(dosar);
        for (const wchar_t* x : {L"pc", L"data", L"gamedata", L"content", L"live", L"bin_ship", L"_retail_", L"windowsnoeditor", L"windowsclient", L"builds", L"src"})
            if (m == x) return true;
        return false;
    }
    Continut Judeca(const std::wstring& dosar, int adancime, int pana, bool inJoc, bool alOmului, Fisiere& fisiere) {
        Continut r;
        if (disc_) {
            const std::wstring real = FaraBara(Real(dosar));
            for (const AlUnuia& x : aleJocurilor_) {
                const std::size_t n = fs::Acopera(x.dosar, real);
                if (n == 0) continue;
                if (n == real.size()) {
                    Gasit g;
                    g.dosar = dosar;
                    g.unic = g.cunoscut = true;
                    g.alLui = x.alLui;
                    r.jocuri.push_back(std::move(g));
                }
                return r;
            }
        }
        std::vector<Intrare> v;
        if (Limita()) {
            r.intreg = false;
            return r;
        }
        if (!Listeaza(dosar, v)) return r;
        const std::wstring numele = Mic(NumeFisier(FaraBara(dosar)));
        // the Unreal Engine itself, installed to make games with: no program in it is a game
        if (numele == L"engine" && std::any_of(v.begin(), v.end(), [](const Intrare& e) { return e.dosar && Mic(e.nume) == L"source"; })) return r;
        const bool scos = Exclus(dosar), loc = adancime == 0 && !alOmului;  // a removed folder, and the root of a drive, are only walked through
        unsigned semne = 0;
        bool magazin = false, engine = false;
        fisiere.citit = !scos && !loc;
        for (const Intrare& e : v) {
            if (!fisiere.citit) break;
            const std::wstring m = Mic(e.nume);
            if (e.dosar) {
                fisiere.ea = fisiere.ea || (m == L"__installer" && EAici(Uneste(dosar, e.nume)));
                fisiere.itch = fisiere.itch || (m == L".itch" && ItchAici(Uneste(dosar, e.nume)));
                fisiere.epic = fisiere.epic || m == L".egstore";
            } else if (m == L".build.info") fisiere.blizzard = CuDosarulData(v);
            else if (EInfoGog(m)) {
                if (fisiere.gog.size() < 64) fisiere.gog.push_back(Uneste(dosar, e.nume));
            } else if (m == L"fuel.json") fisiere.amazon = true;
            else if (m == L"microsoftgame.config")  // copies that other stores sell may have it too: the Xbox app's own has the helper beside it
                fisiere.xbox = std::any_of(v.begin(), v.end(), [](const Intrare& x) { return !x.dosar && Mic(x.nume) == kAjutorXbox; });
        }
        semne = Semne(dosar, v, &engine);
        r.engine = engine;
        r.fisiere = std::any_of(v.begin(), v.end(), [](const Intrare& e) {
            const std::wstring m = Mic(e.nume);
            return !e.dosar && std::none_of(std::begin(kAleOmului), std::end(kAleOmului), [&](const wchar_t* x) { return Termina(m, x); });
        });
        const std::wstring sus = Sus(dosar), nume = NumeDinDosar(sus);
        std::vector<Exe> aici, rest;
        for (const Intrare& e : v) {
            if (e.dosar || !EsteExe(e.nume)) continue;
            ++s_.exe;
            TipExe t = ClasificaNume(e.nume, nume);
            if (t == TipExe::Utilitar && engine && EProiectUnreal(Uneste(dosar, e.nume))) t = TipExe::Joc;
            const bool client = t == TipExe::ClientMagazin && EClient(e.nume, v);
            magazin = magazin || client;
            if (client)
                for (const auto& [program, unde] : {std::pair{L"steam.exe", &s_.clientSteam}, std::pair{L"epicgameslauncher.exe", &s_.clientEpic}})
                    if (Mic(e.nume) == program) *unde = Uneste(dosar, e.nume);
            if (client || (t != TipExe::Joc && t != TipExe::ClientMagazin)) ++s_.excluse;
            else if (!scos && !loc && aici.size() < kToate) aici.push_back({Uneste(dosar, e.nume), e.marime, semne});
        }
        if (magazin) aici.clear();
        // "HotelPiano_Data" beside "HotelPiano.exe": all that is in it is that game's, and no program there is the one that starts it. Not looked into
        const auto DateleLui = [&](const std::wstring& n) {
            const std::wstring m = Mic(n);
            return Termina(m, L"_data") && std::any_of(v.begin(), v.end(), [&](const Intrare& e) { return !e.dosar && EsteExe(e.nume) && Mic(Tulpina(e.nume)) + L"_data" == m; });
        };
        const std::size_t direct = aici.size();
        const bool judecat = !scos && !loc && !magazin;
        // A project of Unreal's editor: what it keeps in these is its own, copies of the game too, half made or old. Somebody's own folder is searched as it is
        const bool proiect = disc_ && std::any_of(v.begin(), v.end(), [](const Intrare& e) { return !e.dosar && Termina(Mic(e.nume), L".uproject"); });
        const auto AlEditorului = [&](const std::wstring& n) {
            const std::wstring m = proiect ? Mic(n) : std::wstring();
            return m == L"intermediate" || m == L"saved" || m == L"deriveddatacache";
        };
        // "Crack" beside a game's program is never another game. A game is called so too: in a folder of its own among others it stays one
        const bool cuProgram = !loc && !ELoc(dosar) && std::any_of(v.begin(), v.end(), [](const Intrare& e) { return !e.dosar && EsteExe(e.nume); });
        // A folder called "Windows" may be a game's: Unreal 5 packs one so for this system, and people who make games with other engines call it so too. The system's own, and any copy
        // of one, has System32 in it
        const auto WindowsDeJoc = [&](const Intrare& e) {
            const std::wstring d = Uneste(dosar, e.nume);
            return Mic(e.nume) == L"windows" && !fs::Raspunde(Uneste(d, L"System32")) && Mic(d) != DosarulWindows();
        };
        // a store says that this is a game's own folder: nothing in it is the system's, whatever it is called
        const bool alMagazinului = !ELoc(dosar) &&
                                   (fisiere.itch || fisiere.epic || fisiere.blizzard || fisiere.amazon || fisiere.xbox || fisiere.ea || !fisiere.gog.empty());
        const auto Intra = [&](const Intrare& e, bool joc) {
            return e.dosar && (((!DosarExclus(e.nume) || JocInRedist(Uneste(dosar, e.nume))) && (joc || !DosarSistem(e.nume) || WindowsDeJoc(e))) || JocDeMagazin(Uneste(dosar, e.nume))) && !AlEditorului(e.nume) && !(cuProgram && (Mic(e.nume) == L"crack" || Mic(e.nume) == L"cracks")) &&
                   Coboara(Uneste(dosar, e.nume));
        };

        // its "bin" and the like: whatever is there is its own
        const int panaBin = direct > 0 && semne ? std::max(pana, adancime + o_.adancimeJoc) : pana;
        std::vector<Gasit> dinBin;  // games there that are called as their own folder
        if (judecat && adancime < panaBin)
            for (const Intrare& e : v) {
                if (!DosarTehnic(e.nume) || !Intra(e, true) || (numele == L"common" && !NumeSteam(Uneste(dosar, e.nume)).empty())) continue;  // (a game of Steam's in "Retail")
                ++inauntru_;
                Continut c = Uita(Uneste(dosar, e.nume), adancime + 1, panaBin, true, false);
                --inauntru_;
                r.intreg = r.intreg && c.intreg;
                for (Gasit& g : c.jocuri)
                    if (g.alLui && !g.unealta) dinBin.push_back(std::move(g));
                    else Ia(aici, g.exe, kTare);
                Ia(aici, c.rest, semne);
            }
        const bool binIntreg = r.intreg;
        if (!dinBin.empty() && !r.intreg) return r;  // whose they are is not known yet
        const auto AlNumelui = [&](const Exe& x) { return Seamana(Tulpina(NumeFisier(x.cale)), nume); };
        const auto Unealta = [](const Exe& x) { return EUnealta(Tulpina(NumeFisier(x.cale))); };
        // called as this folder, and not only with its name in it: "Old Quest Trainer.exe" is no "Old Quest"
        const auto Intocmai = [&](const Exe& x) { return !Unealta(x) && Normal(Tulpina(NumeFisier(x.cale))) == Normal(nume); };
        // "Games" is a place and no game's name: "Game.exe" in it is one among the others, and none of the others is a part of it. So are a drive, "Downloads", the Desktop and a
        // person's own folder, whatever is unpacked right in them
        const bool loculJocurilor = ELoc(dosar);
        // "Games" right in the folder that the person added is searched as if it were the one added. Not every place is: "Program Files" is one too. Nor is one that lies deeper: it may
        // be a part of a game ("Old Casino\bin\oc.exe" and "Old Casino\Games")
        const bool caAlOmului = alOmului || (!disc_ && adancime == 1 && inauntru_ == 0 && LocCuJocuri(NumeFisier(FaraBara(dosar))));
        // but "x64" and "Retail" may be folders that somebody keeps games in: two games, of different names, and no program outside them that has signs of a game or this folder's
        // name in its own: they would be its own
        if (std::none_of(dinBin.begin(), dinBin.end(), [&](const Gasit& g) { return Normal(NumeFisier(g.dosar)) != Normal(NumeFisier(dinBin.front().dosar)); }) ||
            !Ajung(aici, dosar, AlNumelui).empty() || (!loculJocurilor && std::any_of(aici.begin(), aici.end(), [&](const Exe& x) { return AlNumelui(x) && !Unealta(x); }))) {
            for (Gasit& g : dinBin) Ia(aici, g.exe, kTare);
            dinBin.clear();
        }
        std::vector<Exe> ale = Ajung(aici, dosar, AlNumelui);
        // In a place, any program that somebody keeps there has the signs of the game beside it. The game is the one that its data are called after: "StarDrift.exe" and "StarDrift_Data",
        // "OldFarm.exe" and "OldFarm" beside "Engine". (In the person's own folder each program has its row)
        // (An Unreal project's folder has "Binaries" or "Content" in it: "Zeta" with another "Zeta.exe" beside it is a game of its own)
        const auto Proiect = [&](const std::wstring& n) { return fs::Raspunde(Uneste(dosar, n) + L"\\Binaries") || fs::Raspunde(Uneste(dosar, n) + L"\\Content"); };
        std::vector<Exe> cuDateleLor;
        if (loculJocurilor && !caAlOmului)
            std::copy_if(ale.begin(), ale.end(), std::back_inserter(cuDateleLor), [&](const Exe& x) {
                const std::wstring t = Mic(Tulpina(NumeFisier(x.cale)));
                return !Unealta(x) && Parinte(x.cale) == FaraBara(dosar) && std::any_of(v.begin(), v.end(), [&](const Intrare& e) { return e.dosar && (Mic(e.nume) == t + L"_data" || (engine && Mic(e.nume) == t && Proiect(e.nume))); });
            });
        if (!cuDateleLor.empty()) aici = ale = cuDateleLor;
        const bool eJoc = !ale.empty();
        // a launcher with Chromium in it is no game, but above one game it is still that game's
        const bool cuBrowser = !eJoc && judecat && direct > 0 && (semne & kBrowser) && std::all_of(aici.begin(), aici.end(), Unealta), caJoc = eJoc || cuBrowser;
        const auto Chemat = [&](const Exe& x) { return loculJocurilor ? Normal(Tulpina(NumeFisier(x.cale))) == Normal(nume) : AlNumelui(x); };
        const bool unreal = eJoc && engine && direct > 0, seamana = eJoc && std::any_of(ale.begin(), ale.end(), Chemat);

        // what is below it
        const int panaJos = !caJoc ? pana : unreal || seamana ? adancime + o_.adancimeJoc : std::max(pana, adancime + o_.adancimeJoc);
        // Steam's folder of games is reached from its own folder, and each game in it is searched to `adancimeJoc`: how deep they lie on the drive does not count
        const bool steamapps = numele == L"steamapps", comun = numele == L"common" && Mic(NumeFisier(Parinte(FaraBara(dosar)))) == L"steamapps";
        const auto PanaLa = [&](const std::wstring& copil) {
            if (comun) return std::max(panaJos, adancime + 1 + o_.adancimeJoc);
            const std::wstring m = adancime < panaJos ? std::wstring() : Mic(copil);
            return m == L"steamapps" || (steamapps && m == L"common") ? adancime + 1 : panaJos;
        };
        if (steamapps && disc_) ListaSteam(Parinte(FaraBara(dosar)));
        std::vector<Gasit> jos = std::move(dinBin), faraSemne;
        std::vector<Copil> copii;
        const bool alPrimului = caJoc && !loculJocurilor;  // what lies here is a part of the game that is here; in a place it is not
        for (const Intrare& e : v) {
            const int panaLui = e.dosar ? PanaLa(e.nume) : 0;
            if (steamapps && Mic(e.nume) == L"downloading") continue;  // what has not come yet, in folders called "730": a game is in "common" when it is whole
            // what Steam says is a game's folder is one, whatever it is called
            const std::wstring numeSteam = comun && e.dosar ? NumeSteam(Uneste(dosar, e.nume)) : std::wstring();
            if (adancime >= panaLui || !(numeSteam.empty() ? Intra(e, inJoc || alPrimului || alMagazinului) : Coboara(Uneste(dosar, e.nume))) ||
                (DosarTehnic(e.nume) && (judecat || magazin) && numeSteam.empty()) || DateleLui(e.nume))
                continue;
            const bool alJocului = alPrimului || !numeSteam.empty();
            inauntru_ += alJocului;
            Continut c = Uita(Uneste(dosar, e.nume), adancime + 1, panaLui, inJoc || alJocului, false);
            inauntru_ -= alJocului;
            r.intreg = r.intreg && c.intreg;
            // "Crack" in a place is a game only when its exe is called so; anything else in it came for a game, with signs of one or without
            if (const std::wstring m = Mic(e.nume); loculJocurilor && (m == L"crack" || m == L"cracks")) {
                const std::wstring d = Uneste(dosar, e.nume);
                c.jocuri.erase(std::remove_if(c.jocuri.begin(), c.jocuri.end(), [&](const Gasit& g) { return !g.alLui || FaraBara(g.dosar) != d; }), c.jocuri.end());
                for (std::vector<Exe>* const v2 : {&c.rest, &c.libere})
                    v2->erase(std::remove_if(v2->begin(), v2->end(), [&](const Exe& x) { return Normal(Tulpina(NumeFisier(x.cale))) != m; }), v2->end());
            }
            // in a place, a program without signs, deeper, may be the game itself; not when it is known which one is
            if (disc_ && caJoc && loculJocurilor && !inJoc && cuDateleLor.empty()) {
                std::vector<Exe> dinEl = c.libere;
                Ia(rest, dinEl, 0);
            }
            if (c.intreg && Mic(e.nume) == L"steamapps") steamapps_.insert(Mic(FaraBara(Real(Uneste(dosar, e.nume)))));
            if (!numeSteam.empty()) DinMagazin(c, Uneste(dosar, e.nume), numeSteam);
            if (disc_) copii.push_back({Uneste(dosar, e.nume), std::move(c.libere), jos.size(), c.jocuri.size()});
            if ((caAlOmului || (!disc_ && judecat && inauntru_ == 0 && !c.rest.empty())) && c.intreg && c.jocuri.empty()) {
                Gasit g;
                g.dosar = Uneste(dosar, e.nume);
                g.exe = std::move(c.rest);
                faraSemne.push_back(std::move(g));
            } else {
                Ia(rest, c.rest, 0);
            }
            std::move(c.jocuri.begin(), c.jocuri.end(), std::back_inserter(jos));
        }
        // no program here has signs of a game, but one has the folder's name in its own (`peAproape`): then the tools below it, that have some, are its own ("Old Quest\oldquest.exe"
        // and an editor with a game's library). When it is called exactly so (`numit`), what lies in "data" and the like is too
        const bool farSemne = !caJoc && judecat && !loculJocurilor, numit = farSemne && std::any_of(aici.begin(), aici.end(), Intocmai);
        const bool peAproape = farSemne && std::any_of(aici.begin(), aici.end(), [&](const Exe& x) { return AlNumelui(x) && !Unealta(x); });
        const bool cuUnelte = peAproape && !jos.empty() && std::all_of(jos.begin(), jos.end(), [&](const Gasit& g) {
            return (g.unealta || (numit && DosarFaraNume(NumeFisier(FaraBara(g.dosar))))) && !g.sigur && !g.cunoscut;
        });
        // read only in part: its main exe, or the games that make it a place with games, may be among those that were not reached
        if ((caJoc || cuUnelte) && !r.intreg) return r;
        const auto CaDosarul = [&](const Gasit& g) {
            return std::any_of(g.exe.begin(), g.exe.end(), [&](const Exe& x) { return !Unealta(x) && Normal(Tulpina(NumeFisier(x.cale))) == Normal(NumeFisier(g.dosar)); });
        };
        if (cuUnelte) {
            Gasit eu;
            eu.dosar = dosar;
            eu.unic = true;
            eu.alLui = !DosarGeneric(NumeFisier(dosar));
            eu.exe = aici;
            Ia(eu.exe, rest, 0);
            for (std::vector<Gasit>* const v2 : {&jos, &faraSemne})
                for (Gasit& g : *v2) Ia(eu.exe, g.exe, 0);
            if (Alege(eu, nume, true)) {
                PuneNume(eu.joc, dosar, sus, nume);
                r.jocuri.push_back(std::move(eu));
                return r;
            }
        }

        if (caJoc) {
            const bool lansator = cuBrowser || std::all_of(ale.begin(), ale.end(), Unealta);
            // an Unreal game that was unpacked right in "Games": of what is below, "Engine" and the folder called as its exe are its own. The shelf does not see them either: `copii` says
            // where in `jos` the games of each folder are, so those places are counted before anything leaves
            if (unreal && loculJocurilor && !seamana) {
                const std::size_t baza = Uneste(dosar, L"").size();
                const auto AlEi = [&](const std::wstring& d) {
                    const std::wstring sub = d.substr(baza, d.find(L'\\', baza) - baza);
                    return Mic(sub) == L"engine" || (std::any_of(aici.begin(), aici.end(), [&](const Exe& x) { return Normal(Tulpina(NumeFisier(x.cale))) == Normal(sub); }) && Proiect(sub));
                };
                const auto Pleaca = [&](const Gasit& g) { return AlEi(g.dosar); };
                std::vector<Copil> raman;
                for (Copil& c : copii) {
                    if (AlEi(c.dosar)) continue;
                    c.de -= static_cast<std::size_t>(std::count_if(jos.begin(), jos.begin() + static_cast<std::ptrdiff_t>(c.de), Pleaca));
                    raman.push_back(std::move(c));
                }
                copii = std::move(raman);
                for (std::vector<Gasit>* const v2 : {&jos, &faraSemne}) v2->erase(std::remove_if(v2->begin(), v2->end(), Pleaca), v2->end());
            }
            const std::ptrdiff_t jocuriJos = std::count_if(jos.begin(), jos.end(), [](const Gasit& g) { return !g.unealta; });
            // in the person's own folder a game without signs of one counts too, when its exe is called as its folder. Two tools of one game look the same, and are then a row each: a
            // row too many is better than games that are not there
            const std::ptrdiff_t faraJos = caAlOmului ? std::count_if(faraSemne.begin(), faraSemne.end(), CaDosarul) : 0;
            const auto unul = std::find_if(jos.begin(), jos.end(), [](const Gasit& g) { return !g.unealta; });
            Gasit eu;
            eu.dosar = dosar;
            eu.unic = true;
            eu.unealta = lansator || (EUnealta(NumeFisier(dosar)) && !EImpachetat(NumeFisier(dosar)));  // "WindowsNoEditor" has the word in it, and is no editor's
            // called as its folder: right in it, or only through folders like "bin" ("arena\bin\legacy\arena_legacy_app.exe" is a part of the game that is above it)
            const auto Chiar = [&](const Exe& x) {
                for (std::wstring d = Parinte(x.cale); d.size() > FaraBara(dosar).size(); d = Parinte(d))
                    if (!DosarTehnic(NumeFisier(d))) return false;
                return !Unealta(x) && Seamana(Tulpina(NumeFisier(x.cale)), NumeFisier(dosar));
            };
            eu.alLui = !DosarGeneric(NumeFisier(dosar)) && std::any_of(ale.begin(), ale.end(), Chiar);
            if (!unreal && !seamana && !loculJocurilor && lansator && jocuriJos == 1 && faraJos == 0) {
                if (unul->sigur) {
                    r.jocuri.push_back(std::move(*unul));
                    return r;
                }
                if (!unul->cunoscut) {
                    eu.exe = std::move(unul->exe);
                    eu.joc = std::move(unul->joc);
                    PuneNume(eu.joc, dosar, sus, nume);
                }
                eu.cunoscut = unul->cunoscut;
                r.jocuri.push_back(std::move(eu));
                return r;
            }
            const bool unulNumit = std::any_of(jos.begin(), jos.end(), [](const Gasit& g) { return !g.unealta && g.alLui; });
            const bool loculLor = cuBrowser || cuDateleLor.size() > 1 || (!seamana && (loculJocurilor ? !jos.empty() || faraJos >= 1 : !unreal && (jocuriJos + faraJos >= 2 || unulNumit)));
            if (!loculLor) {
                std::wstring produs;
                if (seamana && !unreal && !jos.empty())
                    for (const Exe& x : ale)
                        if (produs.empty() && AlNumelui(x)) produs = Normal(NumeDinVersiune(x.cale));
                std::vector<Gasit> altele;
                eu.exe = std::move(aici);
                Ia(eu.exe, rest, 0);
                for (Gasit& g : faraSemne) Ia(eu.exe, g.exe, 0);
                for (Gasit& g : jos) {
                    bool alt = g.sigur || (seamana && !unreal && !g.unealta && (g.alLui || g.cunoscut));
                    if (!alt && seamana && !unreal && !g.unealta) {
                        const std::wstring p = Normal(NumeDinVersiune(g.joc.exe));
                        alt = !p.empty() && p != produs;
                    }
                    if (alt) altele.push_back(std::move(g));
                    else Ia(eu.exe, g.exe, 0);
                }
                if (Alege(eu, nume, true)) {
                    // alone in "Games", its name is that of its exe (Adauga)
                    if (loculJocurilor && !seamana) eu.joc.dosar = dosar;
                    else PuneNume(eu.joc, dosar, sus, nume);
                    // Unreal's own folder for a packed game is "Windows" (WindowsNoEditor before Unreal 5: Eticheta), and the one above may be a version or a "Build": the small exe
                    // is called as the project
                    if (unreal && FaraNumeLaUnreal(sus) && !ExeFaraNume(eu.joc.exe)) eu.joc.nume = NumeDinExe(eu.joc.exe);
                    r.jocuri.push_back(std::move(eu));
                }
                std::move(altele.begin(), altele.end(), std::back_inserter(r.jocuri));
                return r;
            }
            // the program that lies among the games, or each of them when their data say so; in the person's own folder each of those right in it has its row (below)
            std::vector<Gasit> rataciti(std::max<std::size_t>(cuDateleLor.size(), 1));
            for (std::size_t i = 0; i < rataciti.size(); ++i) {
                Gasit& ratacit = rataciti[i];
                ratacit.dosar = dosar;
                if (cuDateleLor.empty()) std::copy_if(ale.begin(), ale.end(), std::back_inserter(ratacit.exe), [&](const Exe& x) { return !Unealta(x) && !(caAlOmului && Parinte(x.cale) == FaraBara(dosar)); });
                else ratacit.exe = {cuDateleLor[i]};
                if (!Alege(ratacit, L"", true)) continue;
                // right in the folder, with only one other game below it: the folder may still be its own ("Grand Plum 4\GP4.exe", and "Tutor"), so it has the folder's name
                if (!loculJocurilor && jocuriJos + faraJos == 1 && Parinte(ratacit.joc.exe) == FaraBara(dosar)) {
                    ratacit.joc.nume = Eticheta(sus, nume, ratacit.joc.exe);
                    ratacit.numit = sus;
                }
                ratacit.joc.dosar = dosar;
                r.jocuri.push_back(std::move(ratacit));
            }
        }
        // A disc's copy, or what waits to be installed: an installer right in the folder, with its data beside it, and no program of its own. What lies deeper came with the installer
        // (a checker of sums, a reader of manuals) and is no game, unless it is called as this folder: some games keep their setup above their exe ("Quest City\Apps\Quest City.exe").
        // "autorun.exe" alone does not say so: many games on sale start by it
        const bool kit = judecat && inauntru_ == 0 && aici.empty() && std::any_of(v.begin(), v.end(), [&](const Intrare& e) {
            const std::wstring m = Mic(e.nume);
            return !e.dosar && EsteExe(m) && m != L"autorun.exe" && m != L"autoplay.exe" && ClasificaNume(e.nume, nume) == TipExe::Instalator;
        }) && CuDate(dosar);
        if (disc_) {
            if (!inJoc && !loc && !scos && !magazin && !steamapps && !comun) Raft(copii, jos, dosar, r.intreg);
            // what no game has, for the folder above: only that one may be a shelf. A store's own programs are none
            if (!magazin) {
                if (!eJoc) r.libere = aici;
                for (Copil& c : copii) Ia(r.libere, c.libere, 0);
                // the game that is installed below its kit: called as the folder, and the way to it does not say that it is only something made for the game ("NoCD", "Translation"; "Patch Quest 2 1.1"
                // may be the game, with that in it)
                const auto AlJocului = [&](const Exe& x) {
                    if (!AlNumelui(x) || Unealta(x)) return false;
                    for (std::wstring p = Parinte(x.cale); p.size() > FaraBara(dosar).size(); p = Parinte(p))
                        if (const std::wstring n = NumeFisier(p); DeLangaJoc(n) && !Are(Normal(n), Normal(nume)) && !Are(Normal(n), Normal(Tulpina(NumeFisier(x.cale))))) return false;
                    return true;
                };
                if (kit) r.libere.erase(std::remove_if(r.libere.begin(), r.libere.end(), [&](const Exe& x) { return !AlJocului(x); }), r.libere.end());
            }
        }
        if (!disc_ && !caAlOmului) {
            // deeper in the person's own folder, a game without signs of one is lost beside another that has some. It is shown when it is called as its folder: this one, that has
            // the other below it, or one beside the other's. Not when the other is only where this game's own exe lies ("Game", "pc", "DOSBOX", Unreal's project)
            const auto AlDosar = [](const Gasit& g) { return FaraBara(g.joc.dosar.empty() ? g.dosar : g.joc.dosar); };
            const auto Altul = [&](const Gasit& g) { return !g.unealta && !DosarFaraNume(NumeFisier(AlDosar(g))) && !EMotor(NumeFisier(AlDosar(g))); };
            const bool langaAltul = !engine && inauntru_ == 0 && std::any_of(jos.begin(), jos.end(), Altul);
            if (langaAltul && peAproape && r.intreg && std::any_of(jos.begin(), jos.end(), [&](const Gasit& g) { return Altul(g) && AlDosar(g) != FaraBara(sus); })) {
                Gasit eu;
                eu.dosar = dosar;
                eu.unic = eu.alLui = true;
                eu.exe = aici;
                if (Alege(eu, nume, false)) {
                    PuneNume(eu.joc, dosar, sus, nume);
                    r.jocuri.push_back(std::move(eu));
                }
            }
            for (Gasit& g : faraSemne) {
                const std::wstring s = Sus(g.dosar), n = NumeDinDosar(s);
                if (!langaAltul || !CaDosarul(g) || !Alege(g, n, false)) {
                    Ia(rest, g.exe, 0);
                    continue;
                }
                g.unic = g.alLui = true;
                PuneNume(g.joc, g.dosar, s, n);
                r.jocuri.push_back(std::move(g));
            }
        }
        std::move(jos.begin(), jos.end(), std::back_inserter(r.jocuri));
        if (caAlOmului) {
            if (!eJoc && aici.size() > direct) {  // a "bin" with no signs of a game: this folder's own
                Gasit g;
                g.dosar = dosar;
                g.exe.assign(aici.begin() + static_cast<std::ptrdiff_t>(direct), aici.end());
                faraSemne.push_back(std::move(g));
            }
            const bool unSingur = std::count_if(faraSemne.begin(), faraSemne.end(), [](const Gasit& g) { return !g.exe.empty(); }) == 1;  // "docs" is there too
            for (Gasit& g : faraSemne) {
                const std::wstring s = Sus(g.dosar), n = NumeDinDosar(s);
                if (!r.intreg && g.dosar == dosar) continue;
                if (!Alege(g, n, false)) continue;
                if (loculJocurilor && g.dosar == dosar) g.joc.dosar = dosar;  // its name is that of its exe (Adauga)
                else {
                    PuneNume(g.joc, g.dosar, s, n);
                    // "pc" and "Content" say no more when nothing lies beside the exe (NumeDeSus sees only the games with signs): the only game in the folder that was added has its name,
                    // and any other its exe's
                    if (g.dosar != dosar && (EMutDeTot(n) || NuSpuneCe(n, g.joc.exe))) {
                        if (!loculJocurilor && !nume.empty() && jos.empty() && unSingur && direct == 0) {
                            if (!r.intreg) continue;  // there may be another one here: what this one is called is not known yet
                            g.joc.nume = Eticheta(sus, nume, g.joc.exe);
                        } else if (!ExeFaraNume(g.joc.exe)) g.joc.nume = NumeDinExe(g.joc.exe);
                    }
                }
                r.jocuri.push_back(std::move(g));
            }
            // not when the "bin" beside them was read only in part, or when what was not read may make one game of it all, with another name
            for (std::size_t i = 0; binIntreg && (r.intreg || !peAproape) && i < direct; ++i) {
                Gasit g;
                g.dosar = dosar;
                g.exe = {aici[i]};
                if (!Alege(g, L"", true)) continue;
                g.joc.dosar = dosar;
                g.joc.incredere = 80;
                r.jocuri.push_back(std::move(g));
            }
        } else if (inJoc) {
            r.rest = std::move(rest);
            if (!eJoc) Ia(r.rest, aici, 0);
        }
        return r;
    }

    // "redist" is what came with a game, and is not looked into. The games of one series are started from there: a program that is no installer by its name, and a strong sign beside it
    static bool JocInRedist(const std::wstring& dosar) {
        std::vector<Intrare> v;
        if (Mic(NumeFisier(dosar)) != L"redist" || !Listeaza(dosar, v)) return false;
        return (Semne(dosar, v) & kTare) != 0 && std::any_of(v.begin(), v.end(), [](const Intrare& e) { return !e.dosar && EsteExe(e.nume) && ClasificaNume(e.nume) == TipExe::Joc; });
    }

    // A game may itself be called "Support" or "Recovery": the store that has put it there left its own mark right in the folder. Only asked of a folder that would be skipped by its name
    static bool JocDeMagazin(const std::wstring& dosar) {
        std::vector<Intrare> v;
        if (Mic(NumeFisier(dosar)) == L"epic online services" || !Listeaza(dosar, v)) return false;  // Epic's own services have its mark too
        return std::any_of(v.begin(), v.end(), [](const Intrare& e) {
            const std::wstring m = Mic(e.nume);
            return e.dosar ? m == L".itch" || m == L".egstore" : EInfoGog(m) || m == L"fuel.json";
        });
    }

    // A shelf: a folder in which at least three subfolders are a game that shows signs of one, and those are at least half of the subfolders with a program in them. On a shelf the
    // others are games too, though nothing beside them says so: old games, and those with an engine of their own. Each is judged as it is in a folder that the person added: its
    // best program. A subfolder that has no program of its own, but two or more folders with one, is a series, and each of those is a game.
    // A subfolder that is one more place with games ("Old ones\Quest") counts for neither, nor does one for tools: "My things" with "Games", "Emulators" and "Programs" in it is no
    // shelf. Never a shelf: a drive, Program Files, a person's own folders, a store's (ELocComun), one for programs or downloads (DosarDeUnelte), what was read only in part.
    // An installer has no row there either, whatever it is called: it is asked what it says about itself (SpuneCaNuEJoc).
    void Raft(std::vector<Copil>& copii, std::vector<Gasit>& jos, const std::wstring& dosar, bool intreg) {
        if (ELocComun(FaraBara(Real(dosar))) || DosarDeUnelte(NumeFisier(FaraBara(dosar)), false)) return;
        const auto De = [&](const Copil& c) { return jos.begin() + static_cast<std::ptrdiff_t>(c.de); };
        const auto Pana = [&](const Copil& c) { return De(c) + static_cast<std::ptrdiff_t>(c.cate); };
        const auto EJoc = [](const Gasit& g) { return !g.unealta; };
        const auto CateJocuri = [&](const Copil& c) { return std::count_if(De(c), Pana(c), EJoc); };
        const auto Numele = [](const Exe& x) { return Tulpina(NumeFisier(x.cale)); };
        // a subfolder's own program: right in it, or only through folders like "bin"
        const auto AlLui = [](const Copil& c, const Exe& x) {
            for (std::wstring d = Parinte(x.cale); d.size() > c.dosar.size(); d = Parinte(d))
                if (!DosarTehnic(NumeFisier(d))) return false;
            return true;
        };
        // it is a game itself: the one that was found there is the folder's own, or the only one is called as it ("7.Quests.2\7 Quests 2"), or a program right in it is
        const auto EInsusi = [&](const Copil& c) {
            const auto cate = CateJocuri(c);
            const std::wstring n = NumeFisier(c.dosar);
            return std::any_of(De(c), Pana(c), [&](const Gasit& g) {
                const std::wstring d = FaraBara(g.joc.dosar.empty() ? g.dosar : g.joc.dosar);
                return EJoc(g) && (d == c.dosar || FaraBara(g.numit) == c.dosar || (cate == 1 && Seamana(NumeFisier(d), n)));
            }) || (cate == 1 && std::any_of(c.libere.begin(), c.libere.end(), [&](const Exe& x) { return AlLui(c, x) && Seamana(Numele(x), n); }));
        };
        const auto cuJoc = std::count_if(copii.begin(), copii.end(), EInsusi);
        const auto cuProgram = cuJoc + std::count_if(copii.begin(), copii.end(), [&](const Copil& c) { return CateJocuri(c) == 0 && !c.libere.empty() && !DosarDeUnelte(NumeFisier(c.dosar)); });
        const bool raft = intreg && cuJoc >= 3 && 2 * cuJoc >= cuProgram;
        if (raft) rafturi_.insert(Mic(FaraBara(Real(dosar))));
        std::vector<Gasit> noi;
        std::vector<std::size_t> pleaca;
        for (Copil& c : copii) {
            if (!raft && intreg) break;
            const std::wstring nume = NumeFisier(c.dosar);
            // "Tools" on a shelf, "Crack" in a game's folder: what lies there and shows no signs of a game is none
            if (raft && DosarDeUnelte(nume)) c.libere.clear();
            if (raft)
                c.libere.erase(std::remove_if(c.libere.begin(), c.libere.end(), [&](const Exe& x) {
                    for (std::wstring d = Parinte(x.cale); d.size() > c.dosar.size(); d = Parinte(d)) {
                        const std::wstring m = Mic(NumeFisier(d));
                        if (m == L"crack" || m == L"cracks" || m == L"patch" || m == L"patches") return true;
                    }
                    return false;
                }), c.libere.end());
            // "Old Quest Trainer" beside "Old Quest" is made for it, also when it is called exactly as its own folder. There is no "Brain" beside "Brain Trainer"
            const auto AlVecinului = [&](const std::wstring& x) {
                std::wstring r = Normal(x);
                for (const std::wstring_view k : {L"trainer", L"patch", L"keygen", L"crack", L"cheats", L"cheat"})
                    if (const std::size_t p = r.find(k); p != std::wstring::npos) r.erase(p, k.size());
                r = FaraCifre(r);
                return std::any_of(copii.begin(), copii.end(), [&](const Copil& y) {
                    const std::wstring n = FaraCifre(Normal(NumeFisier(y.dosar)));
                    return y.dosar != c.dosar && n.size() >= 3 && Incepe(r, n);
                });
            };
            // a patch, a trainer or a key maker alone in its folder ("Quest Patch\q_patch.exe"): not when it is called exactly as the folder, as a game may be
            if (raft && std::all_of(c.libere.begin(), c.libere.end(), [&](const Exe& x) { return EPentruJoc(Numele(x)) && (Normal(Numele(x)) != Normal(nume) || AlVecinului(Numele(x))); })) c.libere.clear();
            if (c.libere.empty()) continue;
            const auto Pune = [&](std::wstring unde, std::vector<Exe> exe, bool maiJos = false) {
                Gasit g;
                std::wstring s = Sus(unde), n = NumeDinDosar(s);
                g.dosar = unde;
                g.exe = std::move(exe);
                while (Alege(g, n, false) && SpuneCaNuEJoc(g.joc.exe))
                    g.exe.erase(std::find_if(g.exe.begin(), g.exe.end(), [&](const Exe& x) { return x.cale == g.joc.exe; }));
                if (g.exe.empty() || g.joc.exe.empty() || SpuneCaNuEJoc(g.joc.exe)) return false;
                // Alone in "Strategy" ("Strategy\Great Chess\gc.exe"): the game's folder is the closest one above its exe that has a name, unless the exe is called as the upper one only
                if (maiJos) {
                    const std::wstring e = Tulpina(NumeFisier(g.joc.exe));
                    std::wstring ei = Sus(Parinte(g.joc.exe));
                    const auto NuNumeste = [&](const std::wstring& x) { return !CaExeul(Normal(x), g.joc.exe) && (NuSpuneNimic(x) || NumeMut(x) || EDeLucru(Mic(x))); };
                    while (ei.size() > unde.size() && NuNumeste(NumeFisier(ei))) ei = Sus(Parinte(ei));
                    if (ei.size() > unde.size() && !Prescurtare(NumeFisier(ei), NumeFisier(unde)) && (Seamana(e, NumeFisier(ei)) || !Seamana(e, NumeFisier(unde)))) {
                        unde = g.dosar = s = ei;
                        n = NumeDinDosar(s);
                    }
                }
                g.unic = true;
                g.alLui = Seamana(Tulpina(NumeFisier(g.joc.exe)), NumeFisier(unde));
                PuneNume(g.joc, unde, s, n);
                noi.push_back(std::move(g));
                return true;
            };
            std::vector<Exe> ale;
            std::copy_if(c.libere.begin(), c.libere.end(), std::back_inserter(ale), [&](const Exe& x) { return AlLui(c, x); });
            const auto cate = CateJocuri(c);
            if (cate == 0 && raft) {
                std::map<std::wstring, std::vector<Exe>> parti;  // by the first folder below it
                for (const Exe& x : c.libere) parti[x.cale.substr(0, x.cale.find(L'\\', c.dosar.size() + 1))].push_back(x);
                // "Quest\Files" and "Quest\Tools", "Quest\Game" and "Quest\Editor": the game, and its tools. When there are only such folders, the game's exe is in one of them ("Apps")
                // ("Map Editor", where every word says so. "Rocket Launcher", "Toolbox Dramas" and "Old Quest + Map Editor" are games, and so is "Old House\Launcher.exe": a launcher starts one)
                const auto DeUnelte = [&](const std::pair<const std::wstring, std::vector<Exe>>& p) {
                    const std::wstring d = NumeFisier(p.first);
                    return DosarDeUnelte(d) ||
                           DoarCuvintele(d, {L"editor", L"editors", L"tool", L"tools", L"launcher", L"server", L"config", L"settings", L"benchmark"},
                                         {L"map", L"maps", L"level", L"levels", L"mission", L"world", L"mod", L"modding", L"script", L"dedicated", L"game", L"harti"}) ||
                           std::all_of(p.second.begin(), p.second.end(), [&](const Exe& x) {
                               return (EPentruJoc(Numele(x)) || CuCuvantul(Numele(x), {L"editor", L"tool", L"tools", L"server", L"config", L"settings", L"benchmark"})) && !Seamana(Numele(x), d);
                           });
                };
                const bool cuJocul = ale.empty() && !std::all_of(parti.begin(), parti.end(), DeUnelte);
                for (auto p = parti.begin(); cuJocul && p != parti.end();) p = DeUnelte(*p) ? parti.erase(p) : std::next(p);
                if (cuJocul) c.libere.clear();
                for (const auto& p : parti)
                    if (cuJocul) c.libere.insert(c.libere.end(), p.second.begin(), p.second.end());
                // "Game" and "Release", and nothing with a name of its own: one game, and no series
                const bool faraNume = std::all_of(parti.begin(), parti.end(), [](const auto& p) { return DosarGeneric(NumeFisier(p.first)) || DosarFaraNume(NumeFisier(p.first)); });
                if (cuJocul && parti.size() >= 2 && !faraNume)
                    for (auto& [unde, exe] : parti) Pune(unde, std::move(exe));
                else Pune(c.dosar, c.libere, ale.empty());
                c.libere.clear();
            } else if (cate == 1 && !ale.empty()) {
                // One game was found below it, by its signs, and it has programs of its own that show none. That game stays as it is, its row too, unless
                //  - a program of this folder is called as the folder: then this folder is the game, and the one below a part of it, or a second game when it is called as its own;
                //  - this folder has a "bin" beside its program, as only a game's own has, and the one below is not called as its own: the same;
                //  - it lies only below a launcher, or has this folder's name already ("DOSBOX", "src"): then it is this folder's game;
                //  - the same program is in both: then they are one, the upper one when it has more than itself beside it.
                // "Old Quest Trainer.exe" is not called as "Old Quest" (whatever the digits), nor "trainer.exe" as "Quest + Trainer", nor is "unpack.exe" beside "Quest" the game
                // "Shooters". A second game, and not a part of the first: one that is called as its own folder, or as this one and more ("Quest\Quest 2"), or another product
                const auto unul = std::find_if(De(c), Pana(c), EJoc);
                if (unul->sigur || unul->cunoscut) continue;
                // "Quest 2 + NoCD\Quest 2": the folder is called after the game below it and something made for it. The program that is called as that something ("nocd.exe") is not the game; any other
                // may be: "Old Quest + Hunted + NoCD" has two
                const std::wstring numeJos = Normal(NumeFisier(FaraBara(unul->joc.dosar))), numeSus = Normal(nume);
                const bool cuAdaos = numeJos.size() >= 3 && numeJos.size() < numeSus.size() && Incepe(numeSus, numeJos);
                const auto CaDosarul = [&](const Exe& x) {
                    const std::wstring e = Normal(Numele(x)), a = FaraCifre(e), b = FaraCifre(numeSus);
                    const bool adaos = cuAdaos && DeLangaJoc(Numele(x)) && !Incepe(numeSus, e);
                    return !EUnealta(Numele(x)) && !e.empty() && (e == numeSus || (!NumeDeLanga(Mic(Numele(x))) && !adaos && ((e.size() >= 3 && Are(numeSus, e)) || (a.size() >= 3 && a == b))));
                };
                const auto alSau = std::find_if(ale.begin(), ale.end(), CaDosarul);
                const auto AltJoc = [&] {
                    // what lies in "Old Quest\Game" has this folder's name already: it is this folder's game
                    if (alSau == ale.end() || FaraBara(unul->joc.dosar) == c.dosar) return false;
                    const std::wstring d = Normal(nume), jos2 = Normal(NumeFisier(FaraBara(unul->joc.dosar))), p = Normal(NumeDinVersiune(alSau->cale)), q = Normal(NumeDinVersiune(unul->joc.exe));
                    // "Old Quest 2" is another game, "Old Quest Files" is not. "Old Quest Launcher" and "Old Quest" are one product, "Old Quest: The Next One" and "Old Quest" are two
                    const std::wstring rest = jos2.size() > d.size() && Incepe(jos2, d) ? jos2.substr(d.size()) : std::wstring();
                    const auto UnProdus = [](std::wstring lung, const std::wstring& scurt) {
                        const std::size_t i = lung.find(scurt);
                        if (i == std::wstring::npos) return false;
                        lung.erase(i, scurt.size());
                        for (const std::wstring_view x : {L"", L"launcher", L"start", L"starter", L"loader", L"menu", L"client", L"game", L"application", L"exe", L"64bit", L"32bit", L"dx9", L"dx10", L"dx11", L"dx12", L"directx9",
                                                          L"directx10", L"directx11", L"directx12", L"opengl", L"vulkan", L"multiplayer", L"singleplayer"})
                            if (lung == x) return true;
                        return DosarGeneric(lung);  // "x64", "Windows": what it was made for
                    };
                    // a number right after the game's name is the next game's, whatever follows: "Old Quest 2 (PC)"
                    const bool urmatorul = !rest.empty() && rest[0] >= L'0' && rest[0] <= L'9';
                    return urmatorul || (!rest.empty() && !NuSpuneNimic(rest)) || (!p.empty() && !q.empty() && !UnProdus(p, q) && !UnProdus(q, p));
                };
                // the same program twice. Half of the games call theirs "game.exe": those are one only when they are as big
                const auto alJos = std::find_if(unul->exe.begin(), unul->exe.end(), [&](const Exe& x) { return x.cale == unul->joc.exe; });
                const auto geamana = std::find_if(ale.begin(), ale.end(), [&](const Exe& x) {
                    const std::wstring m = Mic(Numele(x));
                    const bool oarecare = m == L"game" || m == L"main" || m == L"start" || m == L"play" || m == L"run" || m == L"joc";
                    return Mic(NumeFisier(x.cale)) == Mic(NumeFisier(unul->joc.exe)) && (!oarecare || (alJos != unul->exe.end() && alJos->marime == x.marime));
                });
                const bool copie = geamana != ale.end(), numit = !unul->numit.empty();
                // another "game.exe", with files of its own beside it, and the one below in a folder with a name: a second game, and no stray program
                const bool altul = !copie && FaraBara(unul->joc.dosar) != c.dosar && CuDate(c.dosar) &&
                                   std::any_of(ale.begin(), ale.end(), [&](const Exe& x) { return Mic(NumeFisier(x.cale)) == Mic(NumeFisier(unul->joc.exe)); });
                const bool alMeu = alSau != ale.end() || altul ||
                                   (!unul->alLui && std::any_of(ale.begin(), ale.end(), [&](const Exe& x) { return !EUnealta(Numele(x)) && !NumeDeLanga(Mic(Numele(x))); }) && CuBin(c.dosar));
                const bool lansator = std::all_of(ale.begin(), ale.end(), [&](const Exe& x) { return EUnealta(Numele(x)); }) &&
                                      std::any_of(ale.begin(), ale.end(), [&](const Exe& x) { return !EUnealta(Numele(x), false); });
                const bool alt = !copie && !numit && (unul->alLui || altul || AltJoc());
                if (!alMeu && (alt || !(numit || copie || lansator))) continue;
                const std::size_t care = static_cast<std::size_t>(unul - jos.begin());
                if (!raft) {  // this folder was read only in part: whether that row stays is not known yet
                    if (!alt) pleaca.push_back(care);
                    continue;
                }
                if (alt) Pune(c.dosar, std::move(ale));
                else if (numit || (copie ? !CuDate(Parinte(geamana->cale)) : !alMeu)) {
                    Gasit g = *unul;
                    const std::wstring s = Sus(c.dosar);
                    g.dosar = c.dosar;
                    g.unic = true;
                    g.numit.clear();
                    PuneNume(g.joc, c.dosar, s, NumeDinDosar(s));
                    noi.push_back(std::move(g));
                    pleaca.push_back(care);
                } else {
                    std::vector<Exe> toate = std::move(c.libere);
                    toate.insert(toate.end(), unul->exe.begin(), unul->exe.end());
                    if (Pune(c.dosar, std::move(toate))) pleaca.push_back(care);
                }
                c.libere.clear();
            }
        }
        for (auto i = pleaca.rbegin(); i != pleaca.rend(); ++i) jos.erase(jos.begin() + static_cast<std::ptrdiff_t>(*i));
        std::move(noi.begin(), noi.end(), std::back_inserter(jos));
    }

    // what is made for a game and is none: a whole word of its name says so ("q_patch", "QuestTrainer", "KEYGEN"; not "Patchwork", not "Dispatch")
    static bool EPentruJoc(const std::wstring& nume) { return CuCuvantul(nume, {L"patch", L"trainer", L"keygen", L"crack", L"cheat", L"cheats", L"unpack", L"readme"}); }
    static bool CuCuvantul(const std::wstring& nume, std::initializer_list<std::wstring_view> cuvinte) {
        const std::wstring m = Mic(nume);
        const auto Litera = [&](std::size_t i) { return IsCharAlphaW(m[i]) != FALSE; };
        const auto Mare = [&](std::size_t i) { return nume[i] != m[i]; };
        for (const std::wstring_view k : cuvinte)
            for (std::size_t p = m.find(k); p != std::wstring::npos; p = m.find(k, p + 1)) {
                const std::size_t j = p + k.size();
                if ((p == 0 || !Litera(p - 1) || (Mare(p) && !Mare(p - 1))) && (j == m.size() || !Litera(j) || (Mare(j) && !Mare(j - 1)))) return true;
            }
        return false;
    }
    // a folder whose name says nothing about the game in it
    static bool NuSpuneNimic(std::wstring_view dosar) {
        const std::wstring m = Mic(dosar);
        if (DosarGeneric(m) || DosarFaraNume(m) || DosarDeUnelte(m)) return true;
        // word by word, however they are put together: "Win32_x86", "bin-release", "disc 1", "12"
        std::wstring cuvant;
        for (std::size_t i = 0; i <= m.size(); ++i) {
            if (i < m.size() && IsCharAlphaNumericW(m[i])) {
                cuvant += m[i];
                continue;
            }
            const std::wstring f = FaraCifre(cuvant);
            const bool stiut = f.empty() || DosarGeneric(cuvant) || DosarFaraNume(cuvant) || f == L"main" || f == L"files" || f == L"disk" || f == L"disc" || f == L"cd" || f == L"dvd" || f == L"win" || f == L"dx" || f == L"debug" || f == L"final";
            if (!stiut) return false;
            cuvant.clear();
        }
        return true;
    }
    static std::wstring FaraCifre(std::wstring s) {
        s.erase(std::remove_if(s.begin(), s.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }), s.end());
        return s;
    }
    // "OQ2" for "Old Quest 2": the first letter of each word, and the digits
    static bool Prescurtare(const std::wstring& scurt, const std::wstring& lung) {
        std::wstring r;
        bool nou = true;
        for (const wchar_t c : Mic(lung)) {
            const bool semn = IsCharAlphaNumericW(c) != FALSE;
            if (semn && (nou || (c >= L'0' && c <= L'9'))) r += c;
            nou = !semn;
        }
        return r.size() >= 2 && r == Normal(scurt);
    }
    static bool CuBin(const std::wstring& dosar) {
        std::vector<Intrare> v;
        return Listeaza(dosar, v) && std::any_of(v.begin(), v.end(), [](const Intrare& e) { return e.dosar && DosarTehnic(e.nume); });
    }
    // is there anything right in this folder but programs and what people keep beside them?
    static bool CuDate(const std::wstring& dosar) {
        std::vector<Intrare> v;
        return Listeaza(dosar, v) && std::any_of(v.begin(), v.end(), [](const Intrare& e) {
            const std::wstring m = Mic(e.nume);
            return !e.dosar && !EsteExe(m) && std::none_of(std::begin(kAleOmului), std::end(kAleOmului), [&](const wchar_t* x) { return Termina(m, x); });
        });
    }
    // ... and are there a game's own files? A film that somebody left there, or a .torrent, is none, nor is a disc's image (a .bin with its .cue) or what an installer brings with it
    static bool CuDateDeJoc(const std::wstring& dosar) {
        std::vector<Intrare> v;
        if (!Listeaza(dosar, v)) return false;
        const bool disc = std::any_of(v.begin(), v.end(), [](const Intrare& e) { return !e.dosar && Termina(Mic(e.nume), L".cue"); });
        const auto AlInstalatorului = [&](const std::wstring& bin) {  // "setup_old_tale-1.bin" beside "setup_old_tale.exe"
            return std::any_of(v.begin(), v.end(), [&](const Intrare& e) { return !e.dosar && EsteExe(e.nume) && ClasificaNume(e.nume) == TipExe::Instalator && Incepe(bin, Mic(Tulpina(e.nume))); });
        };
        return std::any_of(v.begin(), v.end(), [&](const Intrare& e) {
            const std::wstring m = Mic(e.nume);
            return !e.dosar && ((Semn(m) & ~kBrowser) != 0 || Termina(m, L".dll") || Termina(m, L".dat") || (Termina(m, L".bin") && !disc && !AlInstalatorului(m)) || Termina(m, L".cfg"));
        });
    }
    // Where people keep what is no game beside their games, in the launcher's languages. Only on a shelf, and only for a program without any sign of a game beside it. Not "driver":
    // there is a game that is called so
    // `siCuvinte` = false: about the shelf itself. The games on it speak for it, so only its whole name counts
    static bool DosarDeUnelte(std::wstring_view dosar, bool siCuvinte = true) {
        const std::wstring n = Normal(dosar);
        for (const wchar_t* x : {L"crack", L"cracks", L"kit", L"kits", L"kituri", L"patch", L"patches", L"patchuri", L"update", L"updates", L"updateuri", L"trainer", L"trainers", L"cheats", L"keygen", L"keygens", L"mods",
                                 L"tools", L"unelte", L"utile", L"utilitare", L"utilities", L"utils", L"drivers", L"drivere", L"download", L"downloads", L"descarcari", L"desc\x0103rc\x0103ri",
                                 L"programs", L"programe", L"software", L"apps", L"aplicatii", L"aplica\x021Bii", L"installers", L"instalatoare", L"werkzeuge", L"treiber", L"programme", L"parches",
                                 L"herramientas", L"controladores", L"programas", L"descargas", L"utilidades", L"correctifs", L"outils", L"pilotes", L"programmes", L"logiciels",
                                 L"t\x00E9l\x00E9" L"chargements", L"\x0628\x0631\x0627\x0645\x062C", L"\x0623\x062F\x0648\x0627\x062A"})
            if (n == x) return true;
        // ... and with words beside it that add nothing: "Drivere video", "Kituri noi". Every one of them is known: "Unelte si jocuri" and "Kits of Alba" may have games in them. Nor is "programs" here:
        // a game is one too, and people put theirs in "Programe vechi"
        return siCuvinte && DoarCuvintele(dosar, {L"drivere", L"drivers", L"kituri", L"kits", L"unelte", L"utilitare", L"treiber", L"werkzeuge", L"outils", L"herramientas", L"controladores"},
                                          {L"video", L"audio", L"sound", L"sunet", L"placa", L"retea", L"network", L"wifi", L"chipset", L"nvidia", L"amd", L"intel", L"realtek", L"windows", L"pc", L"noi", L"nou",
                                           L"vechi", L"utile", L"diverse", L"altele", L"new", L"old", L"si", L"and", L"de", L"pentru", L"for"});
    }
    using Lista = std::initializer_list<std::wstring_view>;
    // every word of this name is one of `ce` or of `langa`, and at least one is of `ce`: then it is known what the folder is. With one word that is not known, it is not
    static bool DoarCuvintele(std::wstring_view nume, Lista ce, Lista langa) {
        const auto In = [](Lista l, const std::wstring& c) { return std::find(l.begin(), l.end(), c) != l.end(); };
        bool da = false;
        for (const std::wstring& c : Cuvinte(nume)) {
            if (In(ce, c)) da = true;
            else if (!In(langa, c)) return false;
        }
        return da;
    }
    // the words of a name, in small letters: "Quest 2 + NoCD" is "quest", "2", "nocd"
    using V = std::vector<std::wstring>;
    static V Cuvinte(std::wstring_view nume) {
        V r(1);
        for (const wchar_t c : Mic(nume))
            if (IsCharAlphaNumericW(c)) r.back() += c;
            else if (!r.back().empty()) r.emplace_back();
        if (r.back().empty()) r.pop_back();
        return r;
    }
    // Does this name begin as that of something made for a game: "NoCD v1.2", "Traducere RO", "trainer"? Not "Joc + patch": that is the game, with a patch
    static bool DeLangaJoc(std::wstring_view nume) {
        const V cuvinte = Cuvinte(nume);
        if (cuvinte.empty()) return false;
        if (cuvinte[0] == L"no" && cuvinte.size() > 1) return cuvinte[1] == L"cd" || cuvinte[1] == L"dvd";
        for (const wchar_t* x : {L"nocd", L"nodvd", L"crack", L"cracks", L"fix", L"patch", L"patches", L"update", L"updates", L"trainer", L"trainers", L"cheat", L"cheats", L"keygen", L"loader", L"save", L"saves",
                                 L"traducere", L"traduceri", L"translation", L"translations", L"traduction", L"traducci\x00F3n", L"traduccion", L"\x00FC" L"bersetzung", L"\x062A\x0631\x062C\x0645\x0629",
                                 L"manual", L"manuals", L"manuel", L"handbuch"})
            if (cuvinte[0] == x) return true;
        return false;
    }

    static std::string Text(const std::wstring& fisier, std::size_t maxim = magazine::kMaxFisier) {  // "" = not there, or larger than such a file is
        std::vector<std::uint8_t> b;
        std::string e;
        return fs::CitesteFisier(fisier, b, maxim, &e) ? std::string(b.begin(), b.end()) : std::string();
    }
    // the libraries that Steam's folder, or one of its libraries, knows of: Steam keeps the list in "config", and a copy of it in "steamapps"
    void ListaSteam(const std::wstring& steam) {
        for (const wchar_t* f : {L"config\\libraryfolders.vdf", L"steamapps\\libraryfolders.vdf"})
            for (std::wstring& b : magazine::BiblioteciSteam(Text(Uneste(steam, f))))
                if (biblioteci_.size() < 64 && std::none_of(biblioteci_.begin(), biblioteci_.end(), [&](const std::wstring& x) { return Mic(x) == Mic(b); })) biblioteci_.push_back(std::move(b));
        if (biblioteci_.size() < 64 && std::none_of(biblioteci_.begin(), biblioteci_.end(), [&](const std::wstring& x) { return Mic(x) == Mic(steam); })) biblioteci_.push_back(steam);
    }
    // The name Steam has for the game in this folder; "" = the folder is not one of "steamapps\common", or no file of Steam's speaks of it. A few games share a folder,
    // each with its own file (Half-Life 2 and its episodes): then the name is the one that is as the folder's, or the folder's own
    std::wstring NumeSteam(const std::wstring& dosar) { return DeLaSteam(dosar).nume; }
    magazine::JocSteam DeLaSteam(const std::wstring& dosar) {
        const std::wstring comun = Parinte(dosar), apps = Parinte(comun);
        if (Mic(NumeFisier(comun)) != L"common" || Mic(NumeFisier(apps)) != L"steamapps") return {};
        const auto [it, nou] = steam_.try_emplace(Mic(apps));
        if (nou) {
            WIN32_FIND_DATAW d;
            const HANDLE h = FindFirstFileExW(Uneste(apps, L"appmanifest_*.acf").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            if (h != INVALID_HANDLE_VALUE) {
                std::size_t n = 0;
                do {
                    magazine::JocSteam j;
                    if (!(d.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) && magazine::JocDinManifest(Text(Uneste(apps, d.cFileName)), j))
                        it->second[Mic(j.dosar)].push_back(j);
                } while (++n < 20000 && FindNextFileW(h, &d));
                FindClose(h);
            }
        }
        const auto g = it->second.find(Mic(NumeFisier(dosar)));
        if (g == it->second.end()) return {};
        const auto Ca = [&](const magazine::JocSteam& x) { return Normal(x.nume) == Normal(NumeFisier(dosar)); };
        // these two are shared also when only one of the games is installed, and their exe alone starts the one that is called as the folder
        const std::wstring m = Mic(NumeFisier(dosar));
        const bool comuna = m == L"half-life" || m == L"half-life 2";
        const auto unul = g->second.size() == 1 && !comuna ? g->second.begin() : std::find_if(g->second.begin(), g->second.end(), Ca);
        return unul != g->second.end() ? *unul : magazine::JocSteam{NumeAfisat(NumeFisier(dosar)), {}, {}};  // which of them this folder is, nobody knows: no number
    }
    // Epic's own lists, read once: what they say, by the game's folder in small letters. Only a name and an exe come from them, so a folder that is not walked is not looked for.
    // Both of Epic's launchers may have left one: the new one's is asked first (DinFisiere), and has its missing names from the old one's
    using PeDosare = std::map<std::wstring, std::vector<magazine::JocEpic>>;
    void CitesteEpic() {
        if (epicCitit_) return;
        epicCitit_ = true;
        if (!o_.epic.empty()) {
            WIN32_FIND_DATAW d;
            const HANDLE h = FindFirstFileExW(Uneste(o_.epic, L"*.item").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            if (h != INVALID_HANDLE_VALUE) {
                std::size_t n = 0;
                do {
                    magazine::JocEpic j;
                    if ((d.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || !magazine::JocDinItem(Text(Uneste(o_.epic, d.cFileName)), j) || j.extensie) continue;
                    PuneEpic(epic_, std::move(j));
                } while (++n < 20000 && FindNextFileW(h, &d));
                FindClose(h);
            }
        }
        if (o_.epicNou.empty()) return;
        for (magazine::JocEpic& j : DinEpicNou(o_.epicNou)) PuneEpic(epicNou_, std::move(j));
        for (auto& [unde, ale] : epicNou_)
            if (const auto vechi = epic_.find(unde); vechi != epic_.end())
                for (magazine::JocEpic& j : ale)
                    for (const magazine::JocEpic& x : vechi->second)
                        if (j.nume.empty() && !x.id.empty() && x.id == j.id) j.nume = x.nume;
    }
    // what one of the lists says about this folder; nullptr = nothing
    const std::vector<magazine::JocEpic>* AlDosarului(const PeDosare& lista, const std::wstring& dosar) const {
        if (lista.empty()) return nullptr;
        for (const std::wstring& cale : {Real(dosar), dosar})
            if (const auto g = lista.find(Mic(FaraBara(cale))); g != lista.end()) return &g->second;
        return nullptr;
    }
    // As what its folder is too: a game that was moved to another drive, with a junction left in its old place, is found in the new one. Asked only of the drives that this search
    // uses, and that answered. Epic's new launcher shows the games of Steam and of the Xbox app among its own: should its list have them one day, they are still theirs
    void PuneEpic(PeDosare& unde, magazine::JocEpic j) const {
        const std::wstring scris = Mic(FaraBara(j.dosar)), loc = LocDe(j.dosar);
        if (Are(scris, L"\\steamapps\\common\\") || Are(scris, L"\\xboxgames\\") || Are(scris, L"\\windowsapps\\")) return;
        const auto Aici = [&](const std::wstring& x) { return !x.empty() && LocDe(x) == loc; };
        const bool treaz = !s_.tacute.count(loc) && (Aici(o_.epic) || Aici(o_.epicNou) || std::any_of(o_.discuri.begin(), o_.discuri.end(), Aici) || std::any_of(o_.dosare.begin(), o_.dosare.end(), Aici));
        if (const std::wstring real = treaz ? Mic(FaraBara(fs::CaleReala(j.dosar))) : scris; real != scris) unde[real].push_back(j);
        unde[scris].push_back(std::move(j));
    }
    // the list of Epic's launcher of 2026, and the names from its catalog: that one lies in a folder of "cache" whose name is not ours to know ("prod")
    static std::vector<magazine::JocEpic> DinEpicNou(const std::wstring& dosar) {
        try {
            const std::string lista = Text(Uneste(dosar, L"installations.jsonl"), magazine::kMaxListaEpic);
            if (lista.empty()) return {};
            magazine::CatalogEpic nume;
            try {
                std::vector<Intrare> v;
                std::size_t citite = 0;
                if (Listeaza(Uneste(dosar, L"cache"), v))
                    for (const Intrare& e : v)
                        if (const std::string t = e.dosar && citite < 8 ? Text(Uneste(Uneste(Uneste(dosar, L"cache"), e.nume), L"catalog-cache.json"), magazine::kMaxCatalogEpic) : std::string(); !t.empty()) {
                            magazine::DinCatalogEpic(t, nume);
                            ++citite;
                        }
            } catch (const std::bad_alloc&) {  // such a big one, on a PC with little memory: only the names are lost
                nume.clear();
            }
            return magazine::JocuriEpicNou(lista, nume);
        } catch (const std::bad_alloc&) {  // the same: as if it were not there
            return {};
        }
    }
    // What the stores' files say about this folder. GOG's: those of a game's extensions are not games; of more than one game, unpacked together, none says what the folder is. Epic's
    // list: only while the exe it names is there (its file may be left from a game that is gone), and only when it names one. Then Amazon's, the Xbox app's and EA's own files, the
    // first one that names a program which is there: a game of EA may come from another store, which knows better what starts it
    void DinFisiere(Continut& c, const std::wstring& dosar, Fisiere& f) {
        if (DosarTehnic(NumeFisier(FaraBara(dosar)))) return;
        magazine::JocMagazin j;
        int cate = 0;
        for (const std::wstring& x : f.gog)
            if (magazine::JocMagazin g; magazine::JocDinGog(Text(x), g) && !g.extensie && ++cate == 1) j = std::move(g);
        if (cate == 1) Aplica(c, dosar, j, true);
        if (cate != 0) return;
        CitesteEpic();
        for (const PeDosare* const lista : {&epicNou_, &epic_})  // when the program that the new launcher's list names is not there, the old one's may be right
            if (const std::vector<magazine::JocEpic>* const e = AlDosarului(*lista, dosar);
                e && std::all_of(e->begin(), e->end(), [&](const magazine::JocEpic& x) { return Mic(x.exe) == Mic(e->front().exe); }) && Aplica(c, dosar, e->front(), false)) {
                f.epic = true;
                c.jocuri.front().joc.idMagazin = e->front().id;
                return;
            }
        if (f.amazon && magazine::JocDinFuel(Text(Uneste(dosar, L"fuel.json")), j) && Aplica(c, dosar, j, false)) return;
        if (f.xbox && magazine::JocDinXbox(Text(Uneste(dosar, L"MicrosoftGame.config")), j)) {
            // the game's own exe is encrypted: only the store starts it, through the helper that lies beside the file. The badge is still the game's, when it can be read
            const std::wstring exe = Uneste(FaraBara(dosar), j.exe);
            if (TipBun(pe::SondeazaFisier(Uneste(FaraBara(dosar), kAjutorXbox)).tip)) j.exe = kAjutorXbox;
            if (Aplica(c, dosar, j, true)) {
                if (const pe::Tip t = pe::SondeazaFisier(exe).tip; TipBun(t)) c.jocuri.front().joc.tip = t;
                return;
            }
        }
        if (f.ea && magazine::JocDinEa(Text(Uneste(dosar, L"__Installer\\installerdata.xml")), Windows64(), j)) Aplica(c, dosar, j, true);
    }
    // When a store says what starts the game, the folder is one row, the first one: with it go the other programs right in the folder, its tools, and, when it is a Windows program
    // (DOSBox), the DOS programs. Any other game that the rule found below it stays one, and in a folder for games ("Games") everything that has a folder of its own does. false = it
    // does not say, or that program is not there; `siNumele` = its name is good all the same
    bool Aplica(Continut& c, const std::wstring& dosar, const magazine::JocMagazin& j, bool siNumele) {
        Exe e;
        e.cale = Uneste(FaraBara(dosar), j.exe);
        // the file is where it says, a program, and in this folder also when a link lies on the way to it
        if (!j.exe.empty() && ClasificaNume(NumeFisier(j.exe)) != TipExe::Dezinstalator && fs::Acopera(FaraBara(Real(dosar)), fs::CaleReala(e.cale)) > 0)
            e.pe = pe::SondeazaFisier(e.cale);
        e.citit = true;
        if (!TipBun(e.pe.tip) || e.pe.dll) {
            // nothing here that it starts, so it may be left from a game that is gone: only the game that is this folder gets its name, never one below it
            for (Gasit& g : c.jocuri)
                if (siNumele && !j.nume.empty() && g.unic && !g.cunoscut && g.dosar == dosar) {
                    g.joc.nume = j.nume;
                    g.joc.numeDeMagazin = true;
                    g.joc.dosar = dosar;
                    g.sigur = true;
                    g.unealta = false;
                }
            return false;
        }
        Gasit eu;
        eu.dosar = dosar;
        eu.unic = eu.sigur = true;
        eu.joc.nume = j.nume;
        eu.joc.numeDeMagazin = !j.nume.empty();
        if (j.nume.empty()) {  // that of its folder, but "Content" says nothing; nor does the Desktop above it, and then its exe does
            std::wstring s = Sus(dosar);
            while (DosarFaraNume(NumeFisier(s)) && Parinte(s).size() >= sus_ && !ELoc(Parinte(s))) s = Parinte(s);
            eu.joc.nume = DosarFaraNume(NumeFisier(s)) && !ExeFaraNume(e.cale) ? NumeDinExe(e.cale) : Eticheta(s, NumeDinDosar(s), e.cale);
        }
        eu.joc.exe = e.cale;
        eu.joc.dosar = dosar;
        eu.joc.tip = e.pe.tip;
        eu.joc.argumente = j.argumente;
        if (!j.pornire.empty()) {
            const std::wstring d = j.pornire == L"." ? FaraBara(dosar) : Uneste(FaraBara(dosar), j.pornire);
            const DWORD a = GetFileAttributesW(d.c_str());
            if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) eu.joc.pornire = d;
        }
        eu.joc.incredere = 100;
        eu.joc.spusDeMagazin = true;
        eu.exe.push_back(e);
        const bool loc = ELoc(dosar);  // unpacked right among other games: those in folders of their own are not its own, whatever they are
        // what lies in folders without a name of their own ("Client", "Game\bin") is this game's, and no second one; what has a name of its own stays a row
        const auto FaraNumeleLui = [&](const Gasit& g) {
            std::wstring d = FaraBara(g.dosar);
            for (; d.size() > FaraBara(dosar).size(); d = Parinte(d))
                if (const std::wstring n = NumeFisier(d); !DosarGeneric(n) && !DosarFaraNume(n) && Mic(n) != L"client") return false;
            return true;
        };
        std::vector<Gasit> altele;
        for (Gasit& g : c.jocuri) {
            const std::wstring alEi = Mic(g.joc.exe), alMagazinului = Mic(e.cale);  // the file may write the folder in other letters than the disk
            const bool alLui = !g.sigur && (g.dosar == dosar || alEi == alMagazinului || (!loc && FaraNumeleLui(g)) ||
                                            (!loc && (g.unealta || Parinte(alEi) == Parinte(alMagazinului) || (g.joc.tip == pe::Tip::MsDos && e.pe.tip != pe::Tip::MsDos))));
            if (alLui) Ia(eu.exe, g.exe, 0);
            else altele.push_back(std::move(g));
        }
        c.jocuri.clear();
        c.rest.clear();
        c.jocuri.push_back(std::move(eu));
        std::move(altele.begin(), altele.end(), std::back_inserter(c.jocuri));
        return true;
    }
    // What was found in a folder that is one game for a store gets that game's name. A game without any sign of one is in the list too: the store says that it is a game.
    // A folder that was read only in part is not judged: there may be two games in it, and the one that was seen is not the one with this name
    void DinMagazin(Continut& c, const std::wstring& dosar, const std::wstring& nume) {
        if (!c.intreg) {
            c.jocuri.clear();
            return;
        }
        if (c.jocuri.empty() && !c.rest.empty()) {
            Gasit g;
            g.dosar = dosar;
            g.exe = std::move(c.rest);
            g.unic = true;
            c.rest.clear();
            if (Alege(g, NumeFisier(dosar), false)) c.jocuri.push_back(std::move(g));
        }
        // the only one that was found lies deeper, and a program right in the folder is called as the game, though it has no signs of one: that one starts it
        const auto CaJocul = [&](const Exe& x) {
            const std::wstring t = Tulpina(NumeFisier(x.cale));
            return Parinte(x.cale) == dosar && !EUnealta(t) && (Normal(t) == Normal(NumeFisier(dosar)) || Normal(t) == Normal(nume));
        };
        if (c.jocuri.size() == 1 && !c.jocuri[0].cunoscut && !c.jocuri[0].sigur && c.jocuri[0].dosar != dosar && std::any_of(c.rest.begin(), c.rest.end(), CaJocul)) {
            Gasit g;
            g.dosar = dosar;
            g.unic = true;
            g.exe = std::move(c.rest);
            c.rest.clear();
            Ia(g.exe, c.jocuri[0].exe, 0);
            if (Alege(g, NumeFisier(dosar), false)) c.jocuri[0] = std::move(g);
        }
        const auto EJoc = [](const Gasit& g) { return !g.unealta; };
        const std::ptrdiff_t jocuri = std::count_if(c.jocuri.begin(), c.jocuri.end(), EJoc);
        auto al = c.jocuri.size() == 1 ? c.jocuri.begin() : jocuri == 1 ? std::find_if(c.jocuri.begin(), c.jocuri.end(), EJoc) : c.jocuri.end();
        // more of them: the one that is the folder itself
        if (al == c.jocuri.end()) al = std::find_if(c.jocuri.begin(), c.jocuri.end(), [&](const Gasit& g) { return g.unic && g.dosar == dosar; });
        if (al == c.jocuri.end() || al->cunoscut) return;
        al->joc.nume = nume;
        al->joc.numeDeMagazin = true;
        al->joc.dosar = dosar;
        al->joc.incredere = 100;
        al->joc.idMagazin = DeLaSteam(FaraBara(dosar)).id;
        al->sigur = true;
        al->unealta = false;
    }

    void Arata(Continut c, const std::wstring& rad, Sursa sursa) {
        for (Gasit& g : c.jocuri) {
            if (g.cunoscut) continue;
            // a letter for a folder inside it finds no other games there. Never a whole drive, whatever lies in its root: "\\?\Volume{...}", or "E:" when
            // Windows says nothing better
            const std::wstring real = FaraBara(Real(g.dosar));
            if (g.unic && real.find(L'\\', 4) != std::wstring::npos) aleJocurilor_.push_back({real, g.alLui});
            g.joc.sursa = sursa;
            g.joc.gasitPrin = rad;
            Adauga(std::move(g.joc));
        }
    }

    // the walk never goes through a link (Listeaza), so below the place only the beginning of the path differs: Windows is not asked for each folder
    std::wstring Real(const std::wstring& cale) const { return cale.size() >= loc_.size() ? locReal_ + cale.substr(loc_.size()) : cale; }
    bool Exclus(const std::wstring& cale) const { return r_.AreScoase() && r_.Exclus(Real(cale), cale); }
    // the walk goes into this folder: not into a removed one, unless a folder the person added is somewhere inside it
    bool Coboara(const std::wstring& d) const { return !Exclus(d) || r_.AdaugatInauntru(Real(d), d); }

    // what people and stores call the folder they keep games in, in the launcher's languages
    static bool LocCuJocuri(std::wstring_view dosar) {
        const std::wstring n = Normal(dosar);
        for (const wchar_t* x : {L"games", L"mygames", L"pcgames", L"goggames", L"epicgames", L"xboxgames", L"steamgames", L"jocuri", L"jocurilemele", L"jocuripc", L"spiele", L"meinespiele",
                                 L"pcspiele", L"juegos", L"misjuegos", L"juegospc", L"jeux", L"mesjeux", L"jeuxpc", L"\x0623\x0644\x0639\x0627\x0628", L"\x0627\x0644\x0639\x0627\x0628",
                                 L"\x0627\x0644\x0623\x0644\x0639\x0627\x0628", L"\x0627\x0644\x0627\x0644\x0639\x0627\x0628"})
            if (n == x) return true;
        return false;
    }

    // Where everything is put, games or not: a drive, the folders Windows makes for programs, a person's. Never a shelf, whatever lies in it. "Windows" is not here: the system's own is
    // never walked through (WindowsDeJoc), and another one is somebody's
    static bool ELocComun(const std::wstring& dosar) {
        const std::wstring d = FaraBara(dosar), n = Mic(NumeFisier(d));
        const std::wstring sus = Mic(NumeFisier(Parinte(d)));
        if (LocDe(d) == Mic(d) + L"\\" || sus == L"users" || Incepe(n, L"onedrive")) return true;
        // OneDrive keeps the Desktop and the documents under their names in the language of Windows: "OneDrive\Bureau"
        if (Incepe(sus, L"onedrive"))
            for (const wchar_t* x : {L"bureau", L"escritorio", L"documente", L"dokumente", L"documentos", L"\x0633\x0637\x062D \x0627\x0644\x0645\x0643\x062A\x0628", L"\x0627\x0644\x0645\x0633\x062A\x0646\x062F\x0627\x062A"})
                if (n == x) return true;
        for (const wchar_t* x : {L"program files", L"program files (x86)", L"programdata", L"users", L"desktop", L"downloads", L"documents",
                                 // the one people make for themselves, in the launcher's languages
                                 L"download", L"descarcari", L"desc\x0103rc\x0103ri", L"descargas", L"t\x00E9l\x00E9" L"chargements", L"\x0627\x0644\x062A\x0646\x0632\x064A\x0644\x0627\x062A"})
            if (n == x) return true;
        return false;
    }
    // a folder that is nobody's own: one of those, and "Games"
    static bool ELoc(const std::wstring& dosar) { return ELocComun(dosar) || LocCuJocuri(NumeFisier(FaraBara(dosar))); }

    static bool EAici(const std::wstring& dosar) { return fs::Raspunde(dosar + L"\\installerdata.xml"); }  // "__Installer": the EA app's and Origin's, in each game's folder
    static bool ItchAici(const std::wstring& dosar) { return fs::Raspunde(dosar + L"\\receipt.json.gz") || fs::Raspunde(dosar + L"\\receipt.json"); }  // ".itch", of today and of before
    static bool CuDosarulData(const std::vector<Intrare>& v) {  // Battle.net's ".build.info" lies beside the folder with the game's data
        return std::any_of(v.begin(), v.end(), [](const Intrare& e) { return e.dosar && Mic(e.nume) == L"data"; });
    }

    // What lies right in a folder and says that it is a game's, as bits (Semn). `engine` = there is Unreal's "Engine", which is one of them
    static unsigned Semne(const std::wstring& dosar, const std::vector<Intrare>& v, bool* engine = nullptr) {
        unsigned r = 0;
        for (const Intrare& e : v) {
            const std::wstring n = Mic(e.nume);
            if (!e.dosar) {
                r |= EsteExe(e.nume) ? 0 : Semn(e.nume);
                if (n == L".build.info" && CuDosarulData(v)) r |= kTare;
            } else if (Termina(n, L"_data") || n == L".egstore") r |= kTare;  // ".egstore": Epic's, in the folder of each game it installs
            else if (n == L"__installer" && EAici(Uneste(dosar, e.nume))) r |= kTare;
            else if (n == L".itch" && ItchAici(Uneste(dosar, e.nume))) r |= kTare;
            else if (n == L"engine" && EUnreal(Uneste(dosar, e.nume))) {
                r |= kTare;
                if (engine) *engine = true;
            }
        }
        return r;
    }

    // the "Engine" of a game made with Unreal. Another program may have a folder of that name, with none of these in it; the one with "Source" is the Unreal
    // Engine itself
    static bool EUnreal(const std::wstring& dosar) {
        const auto Are = [&](const wchar_t* x) {
            const DWORD a = GetFileAttributesW(Uneste(dosar, x).c_str());
            return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
        };
        return !Are(L"Source") && (Are(L"Binaries") || Are(L"Extras") || Are(L"Content"));
    }
    // Those of a folder's programs whose signs are enough to make it a game. One strong sign is. In Program Files (not in "Microsoft Games", Windows 7's own) one
    // library that other programs use too is not: a second one, or a program that is called as the folder, must say the same; but it is in a folder the person
    // added. In Steam's folder of games all is enough, as everything there came as a game or for one
    template <typename F>
    std::vector<Exe> Ajung(const std::vector<Exe>& aici, const std::wstring& dosar, const F& alNumelui) const {
        std::vector<Exe> r;
        if (std::none_of(aici.begin(), aici.end(), [](const Exe& x) { return x.semne != 0; })) return r;
        const std::wstring cale = Mic(Real(dosar)) + L"\\";
        const bool steam = Are(cale, L"\\steamapps\\common\\");
        const bool programe = disc_ && (Are(cale, L"\\program files\\") || Are(cale, L"\\program files (x86)\\")) && !Are(cale, L"\\microsoft games\\");
        const bool numit = programe && std::any_of(aici.begin(), aici.end(), [&](const Exe& x) { return (x.semne & ~kBrowser) != 0 && alNumelui(x); });
        std::copy_if(aici.begin(), aici.end(), std::back_inserter(r), [&](const Exe& x) {
            const unsigned s = x.semne & ~kBrowser;
            if (steam) return x.semne != 0;
            return s != 0 && (!programe || numit || (s & kTare) != 0 || (s & (s - 1)) != 0);
        });
        return r;
    }
    static bool EUnealta(std::wstring_view nume, bool siLansatorul = true) {
        const std::wstring m = Mic(nume);
        for (const std::wstring_view x : {L"launcher", L"editor", L"tool", L"benchmark", L"server", L"config", L"mod manager", L"modmanager"}) {
            if (!siLansatorul && x == L"launcher") continue;
            for (std::size_t p = m.find(x); p != std::wstring::npos; p = m.find(x, p + 1))
                if (!AltCuvant(m, p, x.size())) return true;
        }
        return false;
    }
    // by its name it starts something else: a launcher, a loader, a menu. "start" only as a word, or in "startup" and the like: neither "startrek" nor "StarTrek" is one
    static bool PornesteAltul(const std::wstring& nume) {
        const std::wstring m = Mic(nume);
        for (const wchar_t* x : {L"launch", L"loader", L"menu", L"meniu"})
            if (Are(m, x)) return true;
        for (std::size_t p = m.find(L"start"); p != std::wstring::npos; p = m.find(L"start", p + 1)) {
            const std::size_t j = p + 5;
            const std::wstring rest = m.substr(j);
            if (j == m.size() || !IsCharAlphaW(m[j]) || (nume[j] != m[j] && nume[j - 1] == m[j - 1]) || Incepe(rest, L"up") || Incepe(rest, L"er") || Incepe(rest, L"game") || Incepe(rest, L"joc")) return true;
        }
        return m == L"play" || m == L"run" || m == L"autorun" || m == L"autoplay";
    }
    static void Ia(std::vector<Exe>& unde, std::vector<Exe>& din, unsigned semne) {
        for (Exe& x : din) {
            if (unde.size() >= kToate) return;
            x.semne |= semne;
            unde.push_back(std::move(x));
        }
    }

    // the folder a game has its name from: the first one above "bin", "Win64" and the like, but not above the place that is searched, nor one that is nobody's own ("Games",
    // "Downloads", the Desktop)
    std::wstring Sus(const std::wstring& dosar) const {
        std::wstring d = dosar;
        while (DosarGeneric(NumeFisier(d)) && Parinte(d).size() >= sus_ && !Exclus(Parinte(d)) && !ELoc(Parinte(d))) d = Parinte(d);
        return d;
    }
    static void PuneNume(Joc& j, const std::wstring& dosar, const std::wstring& sus, const std::wstring& nume) {
        // "Windows" is no name, whatever the game in it is made with, and the folder above it may say as little (a version, "Build"): the exe says more than both
        const bool mut = EMutDeTot(NumeFisier(FaraBara(dosar))) && FaraNumeLaUnreal(sus) && !ExeFaraNume(j.exe);
        j.nume = mut ? NumeDinExe(j.exe) : Eticheta(sus, nume, j.exe);
        j.dosar = nume.empty() ? dosar : sus;
    }
    // What a game is called by its folder. "MP" is a part of the game above it: "Old Quest MP". A number, a version ("v1.0") and the like (NumeMut) or "Build" say something only when the exe is called so too
    // ("2048\2048.exe"): else the name is the exe's, from its version resource or its file ("12\OldFarm4.exe": "Old Farm 4")
    static std::wstring Eticheta(const std::wstring& dosar, const std::wstring& nume, const std::wstring& exe) {
        const std::wstring m = Mic(nume), n = Normal(nume);
        if (ELoc(dosar) && !exe.empty()) return NumeDinExe(exe);  // a place is no game's name ("Downloads\x64\quest.exe": "x64" is a part of what is above it)
        if ((EImpachetat(m) || m == L"windows") && !exe.empty()) return NumeDinExe(exe);  // neither is ever a game's name
        if (m == L"mp" || m == L"sp" || m == L"multiplayer" || m == L"singleplayer") {
            std::wstring p = Parinte(FaraBara(dosar));
            while (DosarGeneric(NumeFisier(p)) && !ELoc(Parinte(p))) p = Parinte(p);  // "Old Quest\Game\MP"
            const std::wstring sus = NumeDinDosar(p);
            if (!sus.empty() && !ELoc(p) && !DosarGeneric(sus)) return NumeAfisat(sus) + L" " + NumeAfisat(nume);
        }
        if (n.empty() || !(NumeMut(m) || EDeLucru(m)) || exe.empty() || CaExeul(n, exe)) return NumeAfisat(nume);
        return ExeFaraNume(exe) ? NumeAfisat(nume) : NumeDinExe(exe);  // "1942\game.exe": the number says more than that
    }
    static bool ExeFaraNume(const std::wstring& exe) {  // "game.exe", "Game_x64.exe"
        const std::wstring e = Mic(FaraCoada(exe));
        for (const wchar_t* x : {L"game", L"main", L"start", L"play", L"run", L"launcher"})
            if (e == x) return NumeDinVersiune(exe).empty();
        return false;
    }
    static std::wstring NumeDesfacut(const std::wstring& s) {  // "OldFarm4" -> "Old Farm 4"; "oq3" and "q3" are short for a name, and stay whole
        std::wstring r;
        std::size_t litere = 0;  // how many letters end here
        for (std::size_t i = 0; i < s.size(); ++i) {
            const auto Cifra = [&](std::size_t p) { return s[p] >= L'0' && s[p] <= L'9'; };
            const auto Mare = [&](std::size_t p) { return IsCharAlphaW(s[p]) && Mic(std::wstring(1, s[p]))[0] != s[p]; };
            if (i > 0 && IsCharAlphaNumericW(s[i - 1]) && ((Mare(i) && !Mare(i - 1)) || (Cifra(i) && litere >= 3))) r += L' ';
            litere = IsCharAlphaW(s[i]) ? litere + 1 : 0;
            r += s[i];
        }
        return NumeAfisat(r);
    }

    // the main exe of a game: the best of its programs, to `adancimeJoc` levels below its folder. false = none of them can be one
    bool Alege(Gasit& g, const std::wstring& nume, bool cuSemne) {
        const std::size_t baza = Uneste(g.dosar, L"").size();
        std::vector<std::pair<int, Exe*>> v;
        std::map<std::wstring, int> cate;  // the programs of each folder
        for (const Exe& x : g.exe) ++cate[Parinte(x.cale)];
        std::size_t cititeAcum = 0;
        for (Exe& x : g.exe) {
            const std::wstring_view relativ = std::wstring_view(x.cale).substr(baza);
            if (std::count(relativ.begin(), relativ.end(), L'\\') > o_.adancimeJoc) continue;
            if (!x.citit && ++cititeAcum > kMulte) continue;
            if (!x.citit) x.pe = pe::SondeazaFisier(x.cale);
            const bool bun = TipBun(x.pe.tip) && !x.pe.dll;
            if (!x.citit && !bun) ++s_.excluse;
            x.citit = true;
            // eight programs or more in a folder below the game's are its tools: a small exe right in the game's folder comes before a big one of theirs
            const std::wstring unde = Parinte(x.cale);
            const int unelte = unde.size() >= baza && cate[unde] >= 8 ? 20 : 0;
            if (bun) v.push_back({ScorPrincipal(nume, relativ, x.marime, x.pe) - unelte, &x});
        }
        // a program that this Windows cannot start comes after another one of the game's, not after whatever else lies beside it
        std::vector<DinJoc> programe;
        for (const auto& x : v) programe.push_back({NumeFisier(x.second->cale), x.second->pe.tip, x.second->pe.subsistem == 3});
        if (!PornesteUnulAlJocului(programe, nume))
            for (auto& x : v)
                if (!PornesteAici(x.second->pe.tip)) x.first += kNuPorneste;
        std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        // the installer check reads the file: only for the best few, until one passes
        for (std::size_t i = 0; i < v.size() && i < 6; ++i) {
            Exe& x = *v[i].second;
            if (x.instalator < 0) {
                x.instalator = AreMarcajInstalator(x.cale);
                if (x.instalator) ++s_.excluse;
            }
            if (x.instalator) continue;
            g.joc.exe = x.cale;
            g.joc.tip = x.pe.tip;
            const int urm = i + 1 < v.size() ? v[i + 1].first : -1000;
            const int inc = v[i].first - urm >= 30 ? 90 : v[i].first - urm >= 10 ? 70 : 50;
            g.joc.incredere = std::max(10, std::min(100, inc + (cuSemne ? 10 : -10)));
            return true;
        }
        return false;
    }

    const OptiuniScanare& o_;
    StatScanare& s_;
    const Reguli r_;
    std::wstring loc_, locReal_;  // the place that is searched now, as it is written and as it is
    std::map<std::wstring, std::map<std::wstring, std::vector<magazine::JocSteam>>> steam_;  // for each "steamapps": the folders of its games, and what Steam says about them
    PeDosare epic_, epicNou_;  // by the game's folder: what the lists of Epic's two launchers say (CitesteEpic)
    bool epicCitit_ = false;
    std::vector<std::wstring> biblioteci_;            // the folders Steam installs games in, by its own lists
    std::unordered_set<std::wstring> steamapps_;      // those of them that were walked to their end, as they are
    std::vector<AlUnuia> aleJocurilor_;       // the folders that have only a game that was found in them, as they are
    std::size_t sus_ = 0;                     // a game's name is not taken from a folder whose path is shorter than this
    bool disc_ = false;                       // a drive is walked, not a folder of the person
    std::vector<Joc> jocuri_;
    std::unordered_set<std::wstring> vazute_;      // the programs that have a row
    std::unordered_set<std::wstring> scurtaturi_;  // the keys of the person's own rows: a program may have more of those
    std::vector<Umblat> umblate_;  // all that the walks gave, also what a shortcut had already: only all of them say what a folder is
    std::unordered_set<std::wstring> rafturi_;  // the shelves (Raft), as they are and in small letters
    int inauntru_ = 0;      // how many of the folders above the one that is judged now are games
    std::size_t deLa_ = 0;  // folders visited before the place that is searched now
    bool limita_ = false;   // that place's limit was reached
};

std::wstring DesktopGames() {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &p)) && p) r = Uneste(p, L"Games");
    if (p) CoTaskMemFree(p);
    return r;
}

// by name, as Explorer sorts ("Game 2" before "Game 10")
void Sorteaza(std::vector<Joc>& v) {
    std::stable_sort(v.begin(), v.end(), [](const Joc& a, const Joc& b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS, a.nume.c_str(), -1, b.nume.c_str(), -1,
                               nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
}

}  // namespace

const char* Cod(Sursa s) {
    switch (s) {
        case Sursa::Dosar: return "folder";
        case Sursa::Desktop: return "desktop";
        case Sursa::Scurtatura: return "shortcut";
        case Sursa::Disc: return "disk";
    }
    return "?";
}

namespace {

// What a tool is called, in small letters, and where in its name that is looked for. `joc` = a game may be called so too: then the folder's name decides
enum class Loc { Tot, Inceput, Sfarsit, Cuvant, Oriunde };
struct NumeUnealta {
    const wchar_t* k;
    Loc loc;
    bool joc;
};
constexpr NumeUnealta kUnelte[] = {
    {L"report", Loc::Tot, false}, {L"java", Loc::Tot, false}, {L"javaw", Loc::Tot, false}, {L"node", Loc::Tot, false}, {L"cmd", Loc::Tot, false}, {L"pythonw", Loc::Tot, false},
    {L"7za", Loc::Tot, false}, {L"7zr", Loc::Tot, false}, {L"7zg", Loc::Tot, false}, {L"7zfm", Loc::Tot, false}, {L"7zip", Loc::Tot, false},
    {L"7z", Loc::Inceput, false}, {L"python", Loc::Inceput, false}, {L"notepad", Loc::Inceput, false}, {L"server", Loc::Sfarsit, false}, {L"update", Loc::Sfarsit, false},
    {L"config", Loc::Cuvant, true}, {L"settings", Loc::Cuvant, true}, {L"register", Loc::Cuvant, true}, {L"activation", Loc::Cuvant, true}, {L"helper", Loc::Cuvant, true},
    {L"cleanup", Loc::Cuvant, true}, {L"repair", Loc::Cuvant, true}, {L"migrat", Loc::Cuvant, true}, {L"updater", Loc::Cuvant, false}, {L"patcher", Loc::Cuvant, false},
    {L"protect", Loc::Tot, false}, {L"hltv", Loc::Tot, false}, {L"binkplay", Loc::Tot, false}, {L"technochunk", Loc::Tot, false}, {L"elementviewer", Loc::Oriunde, false}, {L"nvstream", Loc::Oriunde, false},
    {L"dedicated", Loc::Cuvant, false}, {L"touchup", Loc::Cuvant, false}, {L"redistcheck", Loc::Cuvant, false}, {L"vconsole", Loc::Cuvant, false},
    // "crash" alone would also take "CrashButterfly.exe": only the crash tools' own names
    {L"crashhandler", Loc::Oriunde, false}, {L"crashreport", Loc::Oriunde, false}, {L"crashsender", Loc::Oriunde, false}, {L"crashpad", Loc::Oriunde, false}, {L"crash_reporter", Loc::Oriunde, false},
    {L"crashrpt", Loc::Oriunde, false}, {L"crashdump", Loc::Oriunde, false}, {L"bssndrpt", Loc::Oriunde, false}, {L"bugsplat", Loc::Oriunde, true}, {L"errorreport", Loc::Oriunde, false},
    {L"bugreport", Loc::Oriunde, false}, {L"sendreport", Loc::Oriunde, false}, {L"dxdiag", Loc::Oriunde, false}, {L"qtwebengineprocess", Loc::Oriunde, false}, {L"cefsharp", Loc::Oriunde, false},
    {L"subprocess", Loc::Oriunde, false}, {L"unrar", Loc::Oriunde, false}, {L"winrar", Loc::Oriunde, false}, {L"regsvr", Loc::Oriunde, false}, {L"srcds", Loc::Oriunde, false}, {L"hlds", Loc::Oriunde, false}};

// `n` letters from `i` begin or end a word of this name: "GameConfig", "config_tool", "gameconfig". They are no word of it in "RiseOfTheSettingSun", nor when they only end
// another word. `mic` = the name in small letters
bool ECuvant(std::wstring_view nume, std::wstring_view mic, std::size_t i, std::size_t n) {
    const auto Litera = [&](std::size_t p) { return IsCharAlphaW(nume[p]) != FALSE; };
    const auto Mare = [&](std::size_t p) { return nume[p] != mic[p]; };
    const auto Mica = [&](std::size_t p) { return p < nume.size() && Litera(p) && !Mare(p); };
    const std::size_t j = i + n;
    const bool incepe = i == 0 || !Litera(i - 1) || (Mare(i) && (!Mare(i - 1) || Mica(i + 1)));
    const bool termina = j == nume.size() || !Litera(j) || (Mare(j) && (!Mare(j - 1) || Mica(j + 1)));
    if ((!incepe && !termina) || (Mica(j) && Mare(j - 1) && Mica(j - 2))) return false;
    return !AltCuvant(mic, i, n);
}

// These `n` letters are only the end of another word: "server" in "observer"
bool AltCuvant(std::wstring_view mic, std::size_t i, std::size_t n) {
    const std::size_t j = i + n;
    for (const std::wstring_view w : {L"observer", L"conserver", L"preserver", L"dispatcher", L"reactivation", L"deactivation", L"inactivation", L"immigrat", L"emigrat", L"contest", L"protest",
                                      L"greatest", L"fastest", L"latest", L"dispatch", L"creditor"})
        if (w.size() > n && j >= w.size() && mic.substr(j - w.size(), w.size()) == w) return true;
    return false;
}

bool NumeDeUnealta(std::wstring_view numeFisier, std::wstring_view dosar) {
    const std::wstring nume = Tulpina(numeFisier), mic = Mic(nume), a = Normal(nume), d = Normal(dosar);
    for (const NumeUnealta& u : kUnelte) {
        const std::wstring_view k = u.k;
        bool da = false;
        switch (u.loc) {
            case Loc::Tot: da = mic == k; break;
            case Loc::Inceput: da = Incepe(mic, k) && (mic.size() == k.size() || !IsCharAlphaW(mic[k.size()])); break;
            case Loc::Sfarsit: da = Termina(mic, k) && ECuvant(nume, mic, mic.size() - k.size(), k.size()); break;
            case Loc::Cuvant:
                for (std::size_t p = mic.find(k); p != std::wstring::npos && !da; p = mic.find(k, p + 1)) da = ECuvant(nume, mic, p, k.size());
                break;
            case Loc::Oriunde: da = Are(mic, k); break;
        }
        if (da && !(u.joc && a.size() > k.size() && Are(d, a))) return true;
    }
    return Are(mic, L"language") && Are(mic, L"changer");
}

}  // namespace

TipExe ClasificaNume(std::wstring_view numeFisier, std::wstring_view dosar) {
    const std::wstring n = Mic(numeFisier);
    // our own programs: a portable copy inside a games folder, the installer among the downloads. The third name is the launcher's before 25.12.2026: never published,
    // but the test PCs still have copies of it
    if (n == Mic(L"" AERO_EXE) || Incepe(n, Mic(L"" AERO_EXE_INSTALATOR)) || Incepe(n, L"aerogamelauncher") || Incepe(n, L"aeroupdater") || Incepe(n, L"aerosetup"))
        return TipExe::Utilitar;
    if (Incepe(n, L"unins") || Are(n, L"uninst")) return TipExe::Dezinstalator;  // "Old Quest_uninst.exe" too: it has the game's name, and would be taken for it
    // Wise's and Installer VISE's, which lie beside many games of 1997 - 2005, not all with a mark in them; and what people's languages call one
    for (const wchar_t* x : {L"unwise", L"unvise", L"deinst", L"dezinst", L"desinst", L"d\x00E9sinst", L"disinst"})
        if (Incepe(n, x)) return TipExe::Dezinstalator;
    if (n == L"remove.exe") return TipExe::Dezinstalator;
    static const wchar_t* const redist[] = {L"vcredist", L"vc_redist", L"dxsetup", L"dxwebsetup", L"directx", L"dotnetfx", L"ndp",
                                            L"netfx", L"physx", L"oalinst", L"xnafx", L"ue4prereq", L"ueprereq", L"vcruntime",
                                            L"windowsdesktop-runtime", L"dotnet-runtime", L"msxml", L"wic_x"};
    for (const wchar_t* r : redist)
        if (Incepe(n, r)) return TipExe::Redistribuibil;
    if (Are(n, L"redist") || Are(n, L"prereq")) return TipExe::Redistribuibil;
    // "setup" and "install" as the end of a word, wherever it is: "QuestSetup.exe", "QuestSetup_1.2.exe", "ccsetup563.exe", "winsetupEN.exe", "quest-install.exe"; not "Upsetups.exe".
    // "instal" begins the word in the person's language too: "Instalare.exe", "Instaleaza.exe"
    const auto Capat = [&](std::wstring_view k, bool siMare) {
        for (std::size_t p = n.find(k); p != std::wstring::npos; p = n.find(k, p + 1)) {
            const std::size_t j = p + k.size();
            if (j == n.size() || !IsCharAlphaW(n[j]) || (siMare && numeFisier[j] != n[j] && numeFisier[j - 1] == n[j - 1])) return true;
        }
        return false;
    };
    if (Incepe(n, L"setup") || Incepe(n, L"instal") || Capat(L"setup", true) || Capat(L"install", false) || Incepe(n, L"instmsi") || Are(n, L"_setup") || Are(n, L"-setup") || Are(n, L" setup") ||
        Are(n, L"installer") || n == L"autorun.exe" || n == L"autoplay.exe" || n == L"_isdel.exe")  // the last one: InstallShield's helper, beside the "setup.exe" of old kits
        return TipExe::Instalator;
    static const wchar_t* const magazin[] = {L"steam.exe", L"steamservice.exe", L"steamwebhelper.exe", L"steamerrorreporter.exe",
                                             L"epicgameslauncher.exe", L"galaxyclient.exe", L"galaxyclientservice.exe", L"origin.exe",
                                             L"eadesktop.exe", L"upc.exe", L"uplay.exe", L"ubisoftconnect.exe", L"battle.net.exe",
                                             L"battle.net launcher.exe", L"rockstarservice.exe"};
    for (const wchar_t* m : magazin)
        if (n == m) return TipExe::ClientMagazin;
    // programs that keep a list of other stores' games: like a store's, neither they nor what lies beside them (Playnite's "Toolbox.exe", and SDL2.dll) is a game. "itch.exe" is not
    // here: games are called so
    if (Incepe(n, L"playnite.") || n == L"launchbox.exe" || n == L"bigbox.exe") return TipExe::ClientMagazin;
    // the Unreal Engine's own: its editor, and the empty game it makes the others from
    for (const wchar_t* u : {L"ue4game", L"unrealgame", L"ue4editor", L"unrealeditor"})
        if (Incepe(n, u)) return TipExe::Utilitar;
    // Epic's services (their folder: DosarExclus)
    if (Incepe(n, L"eosoverlay") || Incepe(n, L"epiconlineservices")) return TipExe::Utilitar;
    return NumeDeUnealta(numeFisier, dosar) ? TipExe::Utilitar : TipExe::Joc;
}

bool EDeJoc(const std::wstring& program) {
    const std::wstring dosar = Parinte(program), n = NumeFisier(program);
    if (Mic(n) == kAjutorXbox) return fs::Raspunde(Uneste(dosar, L"MicrosoftGame.config"));  // by its name a tool, but it is what starts the game
    std::wstring sus = dosar;  // the first folder above it that is no "bin": "Gopher Cleanup\bin\GopherCleanup.exe". Only to know a tool by its name, so it may climb higher than Scaner::Sus
    while (DosarGeneric(NumeFisier(sus)) && Parinte(sus).size() > 2) sus = Parinte(sus);
    const TipExe t = ClasificaNume(n, NumeDinDosar(sus));
    std::vector<Intrare> langa;
    if (t == TipExe::Utilitar && EProiectUnreal(program)) return true;
    return t == TipExe::Joc || (t == TipExe::ClientMagazin && Listeaza(dosar, langa) && !EClient(n, langa));
}

bool PusDeOm(const std::wstring& program) {
    const std::wstring n = NumeFisier(program), m = Mic(n);
    const TipExe t = ClasificaNume(n, NumeDinDosar(Parinte(program)));
    if (m == L"autorun.exe" || m == L"autoplay.exe") return true;  // the menu of a disc or of a collection
    return t != TipExe::Instalator && t != TipExe::Dezinstalator && t != TipExe::Redistribuibil;
}

bool TintaDeInstalator(std::wstring_view tinta) { return Are(Mic(tinta), L"\\installer\\{"); }

std::wstring TintaScurtaturii(const std::wstring& lnk) {
    std::wstring t;
    return TintaScurtatura(lnk, t) ? t : std::wstring();
}

bool DosarExclus(std::wstring_view numeDosar) {
    const std::wstring n = Mic(numeDosar);
    static const wchar_t* const k[] = {L"redist", L"redistributable", L"redistributables", L"_commonredist", L"commonredist",
                                       L"directx", L"dxredist", L"__installer", L"_installer", L"installer", L"installers",
                                       L"prereqs", L"prerequisites", L"support", L"dotnet", L"physx", L"$pluginsdir",
                                       L"uninstall", L"crashreport", L"crashreporter", L"vcredist", L"_redist", L"msvc", L"setup",
                                       // not one game of it, but the store's own folder beside its programs, three times (.egstore: Scaner)
                                       L"epic online services"};
    for (const wchar_t* x : k)
        if (n == x) return true;
    return Incepe(n, L"vcredist") || Incepe(n, L"ue4prereq");
}

bool DosarSistem(std::wstring_view numeDosar) {
    const std::wstring n = Mic(numeDosar);
    static const wchar_t* const k[] = {L"windows", L"$recycle.bin", L"system volume information", L"programdata", L"recovery",
                                       L"perflogs", L"msocache", L"config.msi", L"$windows.~bt", L"$windows.~ws", L"$winreagent",
                                       L"windows.old", L"boot", L"documents and settings", L"intel", L"amd", L"nvidia", L"drivers",
                                       L"appdata", L"common files", L"windowsapps", L"windows defender", L"windows kits",
                                       L"microsoft", L"microsoft.net", L"reference assemblies", L"windowspowershell",
                                       L"internet explorer", L"windows mail", L"windows media player", L"windows nt",
                                       L"windows photo viewer", L"windows portable devices", L"windows sidebar", L"msbuild",
                                       L"node_modules", L".git", L"temp", L"tmp", L"$getcurrent", L"$sysreset", L"onedrivetemp"};
    for (const wchar_t* x : k)
        if (n == x) return true;
    return false;
}

bool SemnDeJoc(std::wstring_view numeFisier) { return (Semn(numeFisier) & ~kBrowser) != 0; }

bool AreMarcajInstalator(const std::wstring& exe) {
    HANDLE h = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER m{};
    GetFileSizeEx(h, &m);
    static const char* const marcaje[] = {"Inno Setup Setup Data", "Nullsoft.NSIS.exehead", "NullsoftInst", "InstallShield",
                                          "Wise Installation", "WiseMain", "Smart Install Maker", "Setup Factory", "Inno Setup Messages",
                                          "Clickteam Install Creator"};
    auto cauta = [&](std::int64_t de, DWORD cat) {
        std::vector<char> buf(cat);
        LARGE_INTEGER p;
        p.QuadPart = de;
        DWORD citit = 0;
        if (!SetFilePointerEx(h, p, nullptr, FILE_BEGIN) || !ReadFile(h, buf.data(), cat, &citit, nullptr)) return false;
        const std::string_view s(buf.data(), citit);
        for (const char* k : marcaje)
            if (s.find(k) != std::string_view::npos) return true;
        return false;
    };
    const std::int64_t marime = m.QuadPart;
    bool da = cauta(0, static_cast<DWORD>(std::min<std::int64_t>(marime, 1024 * 1024)));
    if (!da && marime > 1024 * 1024) da = cauta(std::max<std::int64_t>(1024 * 1024, marime - 64 * 1024), 64 * 1024);
    CloseHandle(h);
    return da;
}

// these fields of a program's version resource, in its first language; "" = it has none
std::vector<std::wstring> DinVersiune(const std::wstring& exe, std::initializer_list<const wchar_t*> campuri) {
    std::vector<std::wstring> r(campuri.size());
    const FunctiiVersiuneDll* ver = FunctiiVersiune();  // version.dll from System32, never imported
    if (!ver) return r;
    DWORD zero = 0;
    const DWORD n = ver->marime(exe.c_str(), &zero);
    if (n == 0 || n > 4 * 1024 * 1024) return r;
    std::vector<std::uint8_t> buf(n);
    if (!ver->citeste(exe.c_str(), 0, n, buf.data())) return r;
    struct Limba {
        WORD limba, pagina;
    }* tr = nullptr;
    UINT lung = 0;
    if (!ver->cauta(buf.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&tr), &lung) || lung < sizeof(Limba)) return r;
    std::size_t i = 0;
    for (const wchar_t* camp : campuri) {
        std::wstring& s = r[i++];
        wchar_t q[96];
        swprintf_s(q, L"\\StringFileInfo\\%04x%04x\\%ls", tr->limba, tr->pagina, camp);
        wchar_t* v = nullptr;
        UINT l = 0;
        if (!ver->cauta(buf.data(), q, reinterpret_cast<void**>(&v), &l) || !v || l == 0) continue;
        s.assign(v, wcsnlen(v, l));
        while (!s.empty() && (s.back() == L' ' || s.back() == L'\t')) s.pop_back();
        while (!s.empty() && (s.front() == L' ' || s.front() == L'\t')) s.erase(0, 1);
    }
    return r;
}

std::wstring NumeDinVersiune(const std::wstring& exe) {
    for (const std::wstring& s : DinVersiune(exe, {L"FileDescription", L"ProductName"})) {
        const std::wstring m = Mic(s);
        if (s.size() < 2 || s.size() > 64 || m == L"game" || m == L"launcher" || m == L"application" || m == L"app" || m == L"main" ||
            m == L"client" || Are(m, L"setup") || Are(m, L"install") || EsteExe(m))
            continue;
        if (Are(m, L"todo:") || m == L"bootstrappackagedgame" || m == L"godot engine" || m == L"nwjs") continue;  // what the tools and the engines put there when nobody wrote a name
        return s;
    }
    return L"";
}

int ScorPrincipal(std::wstring_view numeDosarJoc, std::wstring_view relativ, std::uint64_t marime, const pe::Rezultat& p, std::optional<bool> windows64) {
    int s = 0;
    const std::wstring fisier = NumeFisier(relativ);
    const std::wstring a = Normal(Tulpina(fisier)), b = Normal(numeDosarJoc);
    if (!a.empty() && a == b) s += 60;
    else if (a.size() >= 3 && b.size() >= 3 && (Are(a, b) || Are(b, a))) s += 35;
    else {
        std::size_t k = 0;
        while (k < a.size() && k < b.size() && a[k] == b[k]) ++k;
        if (k >= 4) s += 15;
    }
    const std::size_t nivele = static_cast<std::size_t>(std::count(relativ.begin(), relativ.end(), L'\\'));
    if (nivele == 0) s += 20;
    else {
        const std::wstring prim = Mic(relativ.substr(0, relativ.find(L'\\')));
        if (DosarGeneric(prim)) s += 10;
        s -= 5 * static_cast<int>(nivele - 1);
    }
    if (marime > 64 * 1024) {
        int b2 = 0;
        for (std::uint64_t m = marime / (64 * 1024); m > 1 && b2 < 10; m >>= 1) ++b2;
        s += b2 * 3;
    }
    if (p.subsistem == 2) s += 10;
    if (p.subsistem == 3) s -= 15;
    if (p.tip == pe::Tip::Biti64) s += 2;
    if (!PornesteAici(p.tip, windows64)) s -= kNuPorneste;  // only when there is nothing else (Scaner::Alege)
    const std::wstring m = Mic(fisier);
    if (Are(m, L"launcher")) s -= 10;
    if (Are(m, L"mod manager") || Are(m, L"modmanager")) s -= 60;  // it has the game's name in its own, and two games are called so: only when there is nothing else
    if (NumeDeLanga(m, numeDosarJoc)) s -= 30;
    return s;
}

std::wstring NumeDinDosar(const std::wstring& dosar) {
    const std::wstring n = NumeFisier(dosar);
    return DosarTehnic(n) || LocDe(dosar) == Mic(dosar) + L"\\" ? std::wstring() : n;
}

std::vector<Joc> Scaneaza(const OptiuniScanare& o, StatScanare* stat) {
    StatScanare local;
    StatScanare& s = stat ? *stat : local;
    s = StatScanare{};
    std::size_t intrebate = 0;
    const auto Stop = [&] {
        s.neintrebate = Opreste(o, intrebate >= o.opresteDupaIntrebari, s);
        if (s.neintrebate) s.cai.Completeaza(o.stiute);
        return s.neintrebate;
    };
    if (Stop()) return {};
    std::set<std::wstring> raspund;
    for (const auto* v : {&o.dosare, &o.excluse, &o.discuri})
        for (const std::wstring& d : *v) {
            if (d.empty()) continue;
            // its drive or its server first: when that is gone, nothing more is asked about any of its folders
            const std::wstring loc = LocDe(d);
            if (!raspund.count(loc) && !s.tacute.count(loc)) (fs::Raspunde(loc) ? raspund : s.tacute).insert(loc);
            if (!s.tacute.count(loc)) s.cai.Afla(d);
            else if (v != &o.excluse) s.nevazute.insert(loc);
            ++intrebate;
            if (Stop()) return {};
        }
    const fs::FaraFerestre f;  // a shortcut to a drive with no disc in it: Windows would ask for the disc, and the search wait for an answer
    Scaner sc(o, s);
    int unde = 0;
    const auto Aici = [&] {
        if (o.progres) o.progres->unde.store(unde, std::memory_order_relaxed);
        ++unde;
    };
    if (o.desktopGames) {
        Aici();
        const std::wstring dg = o.desktopGamesCale.empty() ? DesktopGames() : o.desktopGamesCale;
        sc.Loc(dg);
        if (!dg.empty()) sc.Desktop(dg, 0);
        sc.GataLoc(dg);
    }
    for (const std::wstring& d : o.dosare) {
        if (s.oprita) break;
        Aici();
        if (d.empty() || s.tacute.count(LocDe(d))) continue;
        sc.Loc(d);
        sc.Radacina(d);
        sc.GataLoc(d);
    }
    const int primulDisc = unde;
    for (const std::size_t i : OrdineDiscuri(o.discuri, s.cai)) {
        if (s.oprita) break;
        const std::wstring& d = o.discuri[i];
        unde = primulDisc + static_cast<int>(i);
        Aici();
        if (s.tacute.count(LocDe(d))) continue;
        const std::size_t inainte = s.dosare;
        const ULONGLONG t0 = GetTickCount64();
        sc.Loc(d);
        sc.Disc(d);
        sc.GataLoc(d);
        s.discuri.push_back({d, s.dosare - inainte, GetTickCount64() - t0});
    }
    if (!s.discuri.empty()) sc.BiblioteciSteam();
    if (o.desktopGames) sc.ScurtaturaCastiga();
    sc.CumSeScrie();
    sc.Clientii();
    s.aleJocurilor = sc.AleJocurilor();
    std::vector<Joc> r = std::move(sc.Jocuri());
    Sorteaza(r);
    return r;
}

bool CerutaOprirea(const OptiuniScanare& o) { return Da(o.opreste) || Da(o.opresteOmul); }

std::vector<std::size_t> OrdineDiscuri(const std::vector<std::wstring>& discuri, const CaiReale& cai) {
    std::vector<std::size_t> r;
    for (std::size_t i = 0; i < discuri.size(); ++i)
        if (!discuri[i].empty() && std::none_of(r.begin(), r.end(), [&](std::size_t x) { return cai.Aceeasi(discuri[x], discuri[i]); })) r.push_back(i);
    // a folder's name is longer than that of the one above it
    std::stable_sort(r.begin(), r.end(), [&](std::size_t a, std::size_t b) { return cai.Stiuta(discuri[a]).size() < cai.Stiuta(discuri[b]).size(); });
    return r;
}

std::vector<std::wstring> LocuriScanare(const OptiuniScanare& o) {
    std::vector<std::wstring> r;
    if (o.desktopGames) r.push_back(o.desktopGamesCale.empty() ? L"Desktop\\Games" : o.desktopGamesCale);
    r.insert(r.end(), o.dosare.begin(), o.dosare.end());
    r.insert(r.end(), o.discuri.begin(), o.discuri.end());
    return r;
}

std::wstring MesajLimita(const std::vector<std::wstring>& limite, const std::function<bool(const std::wstring&)>& incape) {
    if (limite.empty()) return {};
    const auto EDisc = [](const std::wstring& x) { return x.size() <= 3 && x.size() >= 2 && x[1] == L':'; };
    const bool disc = std::any_of(limite.begin(), limite.end(), EDisc);
    std::wstring m;
    for (std::size_t litere = 24; litere >= 2; --litere) {
        std::wstring unde;
        for (std::size_t i = 0; i < limite.size() && i < 3; ++i) {
            std::wstring n = i == 2 ? std::wstring(L"…") : EDisc(limite[i]) ? limite[i] : NumeFisier(limite[i]);
            if (n.size() > litere && !EDisc(n)) {
                n.resize(litere - 1);
                if (!n.empty() && IS_HIGH_SURROGATE(n.back())) n.pop_back();  // never half of a character
                n += L"…";
            }
            unde += (i ? L", " : L"") + n;
        }
        m = disc ? i18n::F(i18n::Text::LibraryScanLimit, {{L"drives", unde}}) : i18n::F(i18n::Text::LibraryScanLimitFolder, {{L"folder", unde}});
        if (incape(m)) break;
    }
    return m;
}

bool EsteExclus(const std::wstring& cale, const OptiuniScanare& o, const CaiReale& cai) {
    return !o.excluse.empty() && Reguli(o, cai).Exclus(cai.Stiuta(cale), cale);
}

void TineMinteClientii(StatScanare& acum, const StatScanare& inainte) {
    if (acum.clientSteam.empty() && !acum.steamPlecat) acum.clientSteam = inainte.clientSteam;
    if (acum.clientEpic.empty() && !acum.epicPlecat) acum.clientEpic = inainte.clientEpic;
}

void Improspateaza(std::vector<Joc>& aratate, const StatScanare& stat, const OptiuniScanare& o) {
    const bool limita = !stat.limite.empty();
    if (stat.neintrebate || (!limita && !stat.opritaDeUtilizator && !o.cheiVechi)) return;
    const fs::FaraFerestre f;
    std::map<std::wstring, bool> raspunde;  // a drive, or a server's share: does it answer?
    std::vector<Joc> r;
    for (Joc& j : aratate) {
        if (Da(o.opreste)) return;
        const std::wstring loc = LocDe(j.exe);
        const auto [i, nou] = raspunde.try_emplace(loc, false);
        if (nou && !stat.tacute.count(loc)) i->second = fs::Raspunde(loc);
        const bool aici = i->second && fs::Raspunde(j.exe);
        if (aici) j.cheie = Mic(fs::CaleReala(j.exe)) + j.cheie.substr(ExeCheii(j.cheie).size());  // the key a search would give it now; what its shortcut says is as it was
        if (aici || !limita || stat.nevazute.count(loc)) r.push_back(j);
    }
    aratate = std::move(r);
}

std::vector<Joc> DupaScanare(std::vector<Joc> gasite, const std::vector<Joc>& aratate, bool cuDiscuri, const StatScanare& stat,
                             const OptiuniScanare& o) {
    const bool partiala = stat.opritaDeUtilizator || !stat.limite.empty();
    if (cuDiscuri && !partiala && stat.nevazute.empty()) return gasite;
    const auto Cheie = [](const Joc& j) { return j.cheie.empty() ? Mic(j.exe) : j.cheie; };
    if (stat.opritaDeUtilizator) {  // the person's shortcuts were not read, or not all of them (Scaner::CumSeScrie): a name that was written better before stays so
        std::map<std::wstring, const Joc*> dinainte;
        for (const Joc& a : aratate) dinainte.emplace(Cheie(a), &a);
        for (Joc& j : gasite)
            if (const auto a = dinainte.find(Cheie(j)); a != dinainte.end() && Normal(a->second->nume) == Normal(j.nume) && Scris(a->second->nume) > Scris(j.nume)) j.nume = a->second->nume;
    }
    const Reguli r(o, stat.cai);
    std::unordered_set<std::wstring> vazute, aleOmului, umblate;  // the keys; the programs of the person's own rows; those that a walk found
    const auto Noteaza = [&](const Joc& j) {
        (AleOmului(j.sursa) ? aleOmului : umblate).insert(ExeCheii(Cheie(j)));
        return vazute.insert(Cheie(j)).second;
    };
    std::unordered_set<std::wstring> aleMagazinului, lnk;  // the folders whose program a store's file has named now, and the shortcuts that were read now: their old rows go,
                                                           // whatever they started
    // a search that did not reach its end, or that was not to look on the drives, or one of them was silent, may not have come to the store's program: what was known of it before
    // still is, unless it was seen that it has gone
    const bool nevazut = partiala || !cuDiscuri || !stat.tacute.empty();
    const auto Plecat = [&](const Joc& j) { return (j.magazin == magazine::Magazin::Steam && stat.steamPlecat) || (j.magazin == magazine::Magazin::Epic && stat.epicPlecat); };
    for (Joc& j : gasite)
        j.clientAici = j.clientAici || (nevazut && !Plecat(j) && j.magazin != magazine::Magazin::Niciunul && std::any_of(aratate.begin(), aratate.end(), [&](const Joc& a) { return a.clientAici && a.magazin == j.magazin; }));
    for (const Joc& j : gasite) {
        (void)Noteaza(j);
        if (j.spusDeMagazin) aleMagazinului.insert(Mic(FaraBara(j.dosar)));
        if (j.sursa == Sursa::Scurtatura) lnk.insert(Mic(j.gasitPrin));
    }
    for (const Joc& j : aratate) {
        const bool tace = stat.nevazute.count(LocDe(j.exe)) > 0;  // nobody has seen that it is gone
        if (!partiala && !tace && (cuDiscuri || j.sursa != Sursa::Disc)) continue;
        if (AleOmului(j.sursa) ? lnk.count(Mic(j.gasitPrin)) > 0 : aleMagazinului.count(Mic(FaraBara(j.dosar))) > 0) continue;
        const std::wstring cheie = Cheie(j);
        if ((j.sursa == Sursa::Disc || j.sursa == Sursa::Dosar) && r.Exclus(cheie, j.exe)) continue;
        if (j.sursa == Sursa::Dosar && !r.InDosare(cheie, j.exe)) continue;
        // in the person's own folder, a walk of the drives chose another program of a game that has its row now, or took the folder above it for the game
        if (const std::wstring exe = ExeCheii(cheie); !partiala && j.sursa == Sursa::Disc && r.InDosare(exe, j.exe)) {
            const std::size_t rest = j.exe.size() - std::min(j.exe.size(), FaraBara(j.dosar).size());  // what is below its folder is written the same in both
            const std::wstring dosar = exe.substr(0, exe.size() - std::min(exe.size(), rest));
            if (std::any_of(stat.aleJocurilor.begin(), stat.aleJocurilor.end(), [&](const std::wstring& d) { return fs::Acopera(d, exe) > 0 || fs::Acopera(dosar, d) > 0; })) continue;
        }
        // a program has one row from a walk or, instead of it, those that the person made
        if ((AleOmului(j.sursa) ? umblate : aleOmului).count(ExeCheii(cheie)) || !Noteaza(j)) continue;
        gasite.push_back(j);
        if (Plecat(j)) gasite.back().clientAici = false;
    }
    Sorteaza(gasite);
    return gasite;
}

void Scurtaturi(const std::wstring& dosar, std::vector<DinLista>& out, int adancime) {
    std::vector<Intrare> v;
    if (adancime > 4 || !Listeaza(dosar, v)) return;
    for (const Intrare& e : v) {
        const std::wstring m = Mic(e.nume), cale = Uneste(dosar, e.nume);
        DinLista s{Tulpina(e.nume), L"", L"", FelLista::Scurtatura};
        if (e.dosar) {
            Scurtaturi(cale, out, adancime + 1);
            continue;
        }
        if (Termina(m, L".lnk")) TintaScurtatura(cale, s.tinta, &s.argumente, &s.pornire);
        else if (Termina(m, L".url")) s.fel = FelLista::Adresa;
        else if (EsteExe(m)) {
            s.fel = FelLista::Program;
            s.tinta = cale;
        } else if (PornesteUnJoc(m) || Termina(m, L".pif")) {  // not read, but said: it may start a game (on a Windows of 32 bits a shortcut to a DOS program is a .pif)
            s.fel = FelLista::Program;
            s.tinta = cale;
        } else continue;
        out.push_back(std::move(s));
    }
}

Potrivire Potriveste(const std::vector<DinLista>& lista, const std::vector<Joc>& gasite, const std::vector<std::wstring>& discuri) {
    struct Rand {
        std::wstring dosar, exe;  // as they are, whatever the way to them
        bool loc = false;         // the folder is a place with games (a program left right in "D:\Games"): only what lies right in it belongs to this row, and what
                                  // lies in the game's own folder below it ("D:\Games\Game", also when its exe is in "D:\Games\Game\bin")
        std::wstring alExe;       // that folder: the first one below `dosar`, on the way to its exe
        bool numele = false;      // the row is called as its folder: a program right in it is this game's launcher, wherever below the exe is
        bool gasit = false, folosit = false;  // its first shortcut was met; any was
    };
    const fs::FaraFerestre f;
    // the first folder on the way from a folder to a file below it; "" = the file lies right in it
    const auto Ramura = [](const std::wstring& dosar, const std::wstring& cale) {
        const std::size_t n = dosar.size() + 1, p = cale.find(L'\\', n);
        return p == std::wstring::npos ? std::wstring() : cale.substr(n, p - n);
    };
    std::vector<Rand> r;
    for (const Joc& j : gasite) {
        Rand x;
        x.dosar = Mic(fs::CaleReala(Uneste(j.dosar, L"")));  // "E:" alone means wherever that drive was left
        x.exe = Mic(fs::CaleReala(j.exe));
        const std::wstring sus = Ramura(x.dosar, x.exe);
        x.alExe = sus.empty() ? x.dosar : x.dosar + L"\\" + sus;
        x.numele = !Normal(j.nume).empty() && Normal(j.nume) == Normal(NumeFisier(x.dosar));
        r.push_back(std::move(x));
    }
    // a game whose exe is called as its folder keeps the folder, also with another game in it
    const auto NumitCaDosarul = [](const Rand& x) {
        const std::wstring a = Normal(NumeFisier(x.dosar)), b = Normal(Tulpina(NumeFisier(x.exe)));
        return !a.empty() && !b.empty() && (Are(a, b) || Are(b, a));
    };
    for (Rand& x : r)
        x.loc = LocDe(x.dosar) == x.dosar + L"\\" ||
                (!NumitCaDosarul(x) && std::any_of(r.begin(), r.end(), [&](const Rand& y) { return y.dosar != x.dosar && fs::Acopera(x.dosar, y.dosar) > 0; }));
    std::vector<std::wstring> d;
    for (const std::wstring& x : discuri) d.push_back(fs::CaleReala(x));
    const auto Document = [](const std::wstring& tinta) {
        const std::wstring n = Mic(NumeFisier(tinta));
        for (const wchar_t* e : {L".exe", L".com", L".bat", L".cmd", L".pif", L".scr", L".jar", L".vbs"})
            if (Termina(n, e)) return false;
        return true;
    };
    struct Spre {
        std::wstring rand;
        std::size_t al;
        int cum;  // 0 = to the row's exe, 1 = to a program beside it, or to the launcher in the folder of its name; 2 = to one in another part of the folder
    };
    Potrivire p;
    std::vector<Spre> spre;
    std::set<std::wstring> vazute, meniuri;
    for (const DinLista& s : lista) {
        const DWORD a = s.tinta.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(s.tinta.c_str());
        const std::wstring t = a == INVALID_FILE_ATTRIBUTES ? std::wstring() : Mic(fs::CaleReala(s.tinta));
        // "Start in" is part of what a shortcut starts: one DOSBox, and a dosbox.conf in each game's folder. The exe's own folder is what an empty one means
        std::wstring din = s.pornire;
        while (din.size() > 3 && din.back() == L'\\') din.pop_back();
        // a folder that is not there says nothing either: Windows starts such a shortcut all the same
        const DWORD aici = t.empty() || din.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(din.c_str());
        din = aici == INVALID_FILE_ATTRIBUTES || !(aici & FILE_ATTRIBUTE_DIRECTORY) ? std::wstring() : Mic(fs::CaleReala(din));
        if (din == Parinte(t)) din.clear();
        const std::wstring rand = s.nume + L" -> " + s.tinta + (s.argumente.empty() ? L"" : L" " + s.argumente) + (din.empty() ? L"" : L" | " + s.pornire);
        const auto Nu = [&](Nesocotit x) { p.nesocotite.push_back({x, rand}); };
        if (s.fel == FelLista::Adresa) Nu(Nesocotit::Adresa);
        else if (s.fel == FelLista::Program) Nu(Nesocotit::InLista);
        else if (TintaDeInstalator(s.tinta)) Nu(Nesocotit::Instalator);
        else if (t.empty()) Nu(Nesocotit::FaraTinta);
        else if (std::none_of(d.begin(), d.end(), [&](const std::wstring& x) { return fs::Acopera(x, t) > 0; })) Nu(Nesocotit::AltDisc);
        else if (a & FILE_ATTRIBUTE_DIRECTORY) Nu(Nesocotit::Dosar);
        else if (Document(s.tinta)) Nu(Nesocotit::Document);
        else if (ClasificaNume(NumeFisier(s.tinta), NumeDinDosar(Parinte(s.tinta))) != TipExe::Joc) Nu(Nesocotit::Program);
        else if (!vazute.insert(t + L"\n" + Mic(s.argumente) + L"\n" + din).second) Nu(Nesocotit::Dublura);
        else {
            std::size_t al = r.size(), lung = 0;  // the row with this exe, else the one with the closest folder
            for (std::size_t i = 0; i < r.size(); ++i) {
                if (r[i].exe == t) {
                    al = i;
                    break;
                }
                const std::size_t n = fs::Acopera(r[i].dosar, t);
                const bool alLui = r[i].alExe != r[i].dosar && fs::Acopera(r[i].alExe, t) > 0;
                if (n <= lung || (r[i].loc && !alLui && t.find(L'\\', n + 1) != std::wstring::npos)) continue;
                al = i;
                lung = n;
            }
            if (al == r.size()) {
                // the menu of a collection: it is no game, and has no row when the drives alone are searched. Two games below it are what was looked for
                const std::wstring alMeniului = Parinte(t);
                std::set<std::wstring> sub;
                for (const Rand& x : r)
                    if (x.dosar != alMeniului && fs::Acopera(alMeniului, x.dosar) > 0) sub.insert(x.dosar);
                // one menu for each: twenty small games right in a folder that has two others below it are twenty that were missed
                const bool colectie = sub.size() >= 2 && !Scaner::AlNimanui(alMeniului) && meniuri.insert(alMeniului).second;
                p.gasite += colectie;
                (colectie ? p.colectii : p.ratate).push_back(rand);
            } else {
                const Rand& x = r[al];
                const std::wstring unde = Ramura(x.dosar, t);
                spre.push_back({rand, al, x.exe == t ? 0 : unde == Ramura(x.dosar, x.exe) || (unde.empty() && x.numele && !x.loc) ? 1 : 2});
            }
        }
    }
    std::stable_sort(spre.begin(), spre.end(), [](const Spre& a, const Spre& b) { return a.cum < b.cum; });
    for (const Spre& s : spre) {
        Rand& x = r[s.al];
        x.folosit = true;
        if (s.cum == 2 || x.gasit) p.deVazut.push_back(s.rand + L" (" + gasite[s.al].nume + L")");
        else {
            x.gasit = true;
            ++p.gasite;
        }
    }
    for (std::size_t i = 0; i < r.size(); ++i)
        if (!r[i].folosit) p.inPlus.push_back(gasite[i].nume + L" -> " + gasite[i].exe);
    return p;
}

std::vector<std::wstring> Dubluri(const std::vector<Joc>& jocuri) {
    std::vector<std::wstring> r;
    const auto DinCautare = [](const Joc& j) { return j.sursa == Sursa::Disc || j.sursa == Sursa::Dosar; };
    // a folder that is no game's: nobody's own, or with two games below it, each in its own
    const auto Loc = [&](const std::wstring& d) {
        if (Scaner::AlNimanui(d)) return true;
        std::set<std::wstring> sub;
        for (const Joc& j : jocuri)
            if (const std::wstring x = Mic(FaraBara(j.dosar)); x != d && fs::Acopera(d, x) > 0) sub.insert(x);
        return sub.size() >= 2;
    };
    for (const Joc& a : jocuri) {
        if (!DinCautare(a)) continue;
        const std::wstring da = Mic(FaraBara(a.dosar)), ea = Mic(Parinte(a.exe));
        const Joc* alta = nullptr;
        for (const Joc& b : jocuri) {
            if (&a == &b || alta || (!DinCautare(b) && Scaner::AltcevaDecatJocul(b.exe))) continue;
            const std::wstring db = Mic(FaraBara(b.dosar)), eb = Mic(Parinte(b.exe));
            // in "Games", or on a drive, each program is a row of its own; so is each one right in a folder that the person added. Of two that a walk found the first one says it
            const bool libere = a.sursa == Sursa::Dosar && b.sursa == Sursa::Dosar && da == ea && db == eb;
            if ((da == db || ea == eb) && !libere && !(DinCautare(b) && &b < &a) && !Loc(da == db ? da : ea)) alta = &b;
        }
        if (alta) r.push_back(a.nume + L" -> " + a.exe + L" | " + alta->nume + L" -> " + alta->exe);
    }
    return r;
}

// What a program says about itself, in its version resource, and not what its file is called: "Uninstall", "Setup", "Trainer". A game may have such a word in its own name: then its
// folder has it too. Not "Patch": that is also what the game's own exe says when a patch has replaced it
bool SpuneCaNuEJoc(const std::wstring& exe) {
    const std::wstring dosare = Normal(NumeFisier(Parinte(Parinte(exe)))) + L" " + Normal(NumeFisier(Parinte(exe)));
    for (const std::wstring& s : DinVersiune(exe, {L"FileDescription", L"ProductName"})) {
        const std::wstring m = Mic(s);
        for (const std::wstring_view k : {L"uninstall", L"uninstaller", L"uninst", L"setup", L"install", L"installer", L"installation", L"trainer", L"self-extractor", L"self-extracting", L"sfx",
                                         L"instalare", L"dezinstalare", L"instalador", L"deinstallation"})
            for (std::size_t p = m.find(k); p != std::wstring::npos; p = m.find(k, p + 1)) {
                const bool cuvant = (p == 0 || !IsCharAlphaW(m[p - 1])) && (p + k.size() == m.size() || !IsCharAlphaW(m[p + k.size()]));
                if (cuvant && !Are(dosare, k)) return true;
            }
    }
    return false;
}

std::vector<std::wstring> AltProgram(const std::vector<DinLista>& lista, const std::vector<Joc>& gasite) {
    const fs::FaraFerestre f;
    std::vector<std::pair<std::wstring, std::wstring>> g;  // the folder and the exe of each row
    for (const Joc& j : gasite) g.push_back({Mic(FaraBara(j.dosar)), Mic(j.exe)});
    std::vector<std::vector<std::wstring>> tinte(g.size());
    for (const DinLista& x : lista) {
        const std::wstring t = Mic(x.tinta);
        std::size_t al = g.size(), lung = 0;
        for (std::size_t i = 0; i < g.size() && (al == g.size() || g[al].second != t); ++i)
            if (const std::size_t n = g[i].second == t ? t.size() + 1 : fs::Acopera(g[i].first, t); n > lung) {
                al = i;
                lung = n;
            }
        if (al < g.size() && GetFileAttributesW(x.tinta.c_str()) != INVALID_FILE_ATTRIBUTES) tinte[al].push_back(x.tinta);
    }
    std::vector<std::wstring> r;
    for (std::size_t i = 0; i < g.size(); ++i) {
        if (tinte[i].empty() || std::any_of(tinte[i].begin(), tinte[i].end(), [&](const std::wstring& t) { return Mic(t) == g[i].second; })) continue;
        std::wstring s = gasite[i].nume + L" -> " + gasite[i].exe + L" | ";
        for (std::size_t k = 0; k < tinte[i].size(); ++k) s += (k ? L", " : L"") + NumeFisier(tinte[i][k]);
        r.push_back(std::move(s));
    }
    return r;
}

bool InlocuitDeMagazin(const std::vector<Joc>& jocuri, const std::wstring& exe) {
    return std::any_of(jocuri.begin(), jocuri.end(), [&](const Joc& j) { return j.spusDeMagazin && !Scaner::AlNimanui(j.dosar) && fs::Acopera(Mic(FaraBara(j.dosar)), Mic(exe)) > 0; });
}

std::vector<std::wstring> Unelte(const std::vector<Joc>& jocuri) {
    std::vector<std::wstring> r;
    for (const Joc& j : jocuri) {
        if (j.sursa == Sursa::Scurtatura && PornesteUnJoc(j.exe)) continue;  // what a .bat starts is what the person wrote in it
        const bool dinCautare = j.sursa == Sursa::Disc || j.sursa == Sursa::Dosar;
        // What a store's own file says that starts the game is believed, whatever it is called ("javaw.exe") and whatever marks are in it (a launcher that knows where its uninstaller is).
        // Only an uninstaller never is
        const bool bun = !dinCautare ? PusDeOm(j.exe) : j.spusDeMagazin ? ClasificaNume(NumeFisier(j.exe)) != TipExe::Dezinstalator : EDeJoc(j.exe);
        if (!EsteExe(j.exe) || !TipBun(j.tip) || !bun || (dinCautare && !j.spusDeMagazin && (AreMarcajInstalator(j.exe) || SpuneCaNuEJoc(j.exe)))) r.push_back(j.nume + L" -> " + j.exe);
    }
    return r;
}

Pornire CePorneste(const Joc& j, const std::function<bool(const std::wstring&)>& exista) {
    const fs::FaraFerestre f;  // a drive with no disc in it answers, without a window about it
    if (j.prinMagazin)
        if (std::wstring a = magazine::AdresaPornire(j.magazin, j.idMagazin); !a.empty()) return {std::move(a), L"", L""};
    if (j.sursa == Sursa::Scurtatura && !j.gasitPrin.empty()) return {j.gasitPrin, L"", L""};
    std::wstring d = Parinte(j.exe);
    const std::wstring sus = Parinte(d);
    if (!j.pornire.empty()) d = j.pornire;
    else if (!sus.empty() && exista(Uneste(sus, L"fsgame.ltx")) && !exista(Uneste(d, L"fsgame.ltx"))) d = sus;
    if (d.size() == 2 && d[1] == L':') d += L'\\';  // "E:" alone means wherever that drive was left
    return {j.exe, d, j.argumente};
}

SHELLEXECUTEINFOW DePornit(const Joc& j, HWND fereastra, const std::function<bool(const std::wstring&)>& exista, Pornire& p) {
    p = CePorneste(j, exista);
    SHELLEXECUTEINFOW si{};
    si.cbSize = sizeof si;
    si.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    si.hwnd = fereastra;
    si.lpVerb = L"open";
    si.lpFile = p.fisier.c_str();
    si.lpParameters = p.argumente.empty() ? nullptr : p.argumente.c_str();
    si.lpDirectory = p.dosar.empty() ? nullptr : p.dosar.c_str();
    si.nShow = SW_SHOWNORMAL;
    return si;
}

void ArataMagazinele(std::vector<Joc>& jocuri) {
    // the same name for whoever reads the list: "Old Quest" and "OLD QUEST(TM)" too
    const auto Numele = [](const Joc& j) {
        const std::wstring n = Normal(j.nume);
        return n.empty() ? Mic(j.nume) : n;
    };
    std::map<std::wstring, int> cate;
    for (const Joc& j : jocuri) ++cate[Numele(j)];
    for (Joc& j : jocuri) j.cuMagazin = j.magazin != magazine::Magazin::Niciunul && cate[Numele(j)] > 1;
}

std::string CheieMagazin(const Joc& j) {
    return !j.clientAici || magazine::AdresaPornire(j.magazin, j.idMagazin).empty() ? std::string() : std::string(magazine::Cod(j.magazin)) + ":" + j.idMagazin;
}

void AlegePornirea(std::vector<Joc>& jocuri, const std::vector<std::string>& alese) {
    for (Joc& j : jocuri) {
        const std::string k = CheieMagazin(j);
        j.prinMagazin = !k.empty() && std::find(alese.begin(), alese.end(), k) != alese.end();
    }
}

std::string InJson(const std::vector<Joc>& jocuri) {
    json::Valoare v = json::Valoare::Obiect();
    v.Pune("v", json::Valoare::Intreg(1));
    json::Valoare l = json::Valoare::Lista();
    for (const Joc& j : jocuri) {
        json::Valoare g = json::Valoare::Obiect();
        g.Pune("name", json::Valoare::Text(json::Utf8(j.nume)));
        g.Pune("exe", json::Valoare::Text(json::Utf8(j.exe)));
        g.Pune("folder", json::Valoare::Text(json::Utf8(j.dosar)));
        g.Pune("kind", json::Valoare::Text(pe::Nume(j.tip)));
        g.Pune("source", json::Valoare::Text(Cod(j.sursa)));
        g.Pune("found", json::Valoare::Text(json::Utf8(j.gasitPrin)));
        g.Pune("confidence", json::Valoare::Intreg(j.incredere));
        if (!j.cheie.empty()) g.Pune("key", json::Valoare::Text(json::Utf8(j.cheie)));
        if (!j.argumente.empty()) g.Pune("arguments", json::Valoare::Text(json::Utf8(j.argumente)));
        if (!j.pornire.empty()) g.Pune("start_in", json::Valoare::Text(json::Utf8(j.pornire)));
        if (j.magazin != magazine::Magazin::Niciunul) g.Pune("store", json::Valoare::Text(magazine::Cod(j.magazin)));
        if (!j.idMagazin.empty()) g.Pune("store_id", json::Valoare::Text(j.idMagazin));
        if (j.clientAici) g.Pune("store_here", json::Valoare::Bool(true));
        l.Adauga(std::move(g));
    }
    v.Pune("games", std::move(l));
    return json::Scrie(v, true) + "\n";
}

bool DinJson(std::string_view text, std::vector<Joc>& out) {
    out.clear();
    json::Valoare v;
    if (!json::Parseaza(text, v) || !v.EsteObiect()) return false;
    const json::Valoare* l = v.Cauta("games");
    if (!l || !l->EsteLista()) return false;
    for (std::size_t i = 0; i < l->Marime(); ++i) {
        const json::Valoare& g = (*l)[i];
        std::string nume, exe, dosar, tip, sursa, gasit;
        std::int64_t inc = 0;
        if (!g.Text("name", nume) || !g.Text("exe", exe) || !g.Text("folder", dosar) || !g.Text("kind", tip) || !g.Text("source", sursa) ||
            !g.Text("found", gasit) || !g.Intreg("confidence", inc) || nume.empty() || exe.empty())
            continue;
        Joc j;
        j.nume = json::Utf16(nume);
        j.exe = json::Utf16(exe);
        j.dosar = json::Utf16(dosar);
        j.gasitPrin = json::Utf16(gasit);
        if (std::string cheie; g.Text("key", cheie)) j.cheie = json::Utf16(cheie);
        if (std::string a; g.Text("arguments", a)) j.argumente = json::Utf16(a);
        if (std::string d; g.Text("start_in", d)) j.pornire = json::Utf16(d);
        if (std::string m; g.Text("store", m)) j.magazin = magazine::DinCod(m);
        if (std::string id; g.Text("store_id", id) && !magazine::AdresaPornire(j.magazin, id).empty()) j.idMagazin = std::move(id);
        if (const json::Valoare* const c = g.Cauta("store_here"); c && c->EsteBool()) j.clientAici = c->CaBool();
        j.incredere = static_cast<int>(std::max<std::int64_t>(0, std::min<std::int64_t>(100, inc)));
        bool tipGasit = false;
        for (pe::Tip t : {pe::Tip::NuEExe, pe::Tip::Biti16, pe::Tip::Biti32, pe::Tip::Biti64, pe::Tip::Arm64, pe::Tip::NetAnyCpu,
                          pe::Tip::Net32Preferat, pe::Tip::MsDos, pe::Tip::Altul, pe::Tip::Eroare})
            if (tip == pe::Nume(t)) {
                j.tip = t;
                tipGasit = true;
            }
        bool sursaGasita = false;
        for (Sursa s : {Sursa::Dosar, Sursa::Desktop, Sursa::Scurtatura, Sursa::Disc})
            if (sursa == Cod(s)) {
                j.sursa = s;
                sursaGasita = true;
            }
        // a list written before a name was known as an uninstaller's: it does not wait for the next search to be gone
        if (tipGasit && sursaGasita && ClasificaNume(NumeFisier(j.exe)) != TipExe::Dezinstalator) out.push_back(std::move(j));
    }
    return true;
}

}  // namespace aero::app
