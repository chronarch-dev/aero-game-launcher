// Aero Game Launcher - see Selftest.h. The groups: os, start, lib, ui, gfx, mem, exe (SelftestExe.h), upd,
// upd.over (SelftestUpdate.h), upd.live (SelftestLive.h: only with --only upd.live, after the live update test), net, reg, fs, games,
// perf, perf.start. Nothing is ever taken out.
#include "launcher/Selftest.h"

#include <windows.h>
#include <knownfolders.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cwctype>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "app/Cifre.h"
#include "app/Discuri.h"
#include "common/BuildInfo.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Reg.h"
#include "common/Sha256.h"
#include "gfx/Motor.h"
#include "gfx/Png.h"
#include "gfx/Raster.h"
#include "common/PeProbe.h"
#include "launcher/Aplicatie.h"
#include "launcher/Drum.h"
#include "launcher/Proces.h"
#include "launcher/SelftestExe.h"
#include "launcher/SelftestGfx.h"
#include "launcher/SelftestLive.h"
#include "launcher/SelftestMem.h"
#include "launcher/SelftestUpdate.h"
#include "launcher/SelftestWin7.h"
#include "ui/DialogUpdate.h"
#include "ui/Interfata.h"
#include "update/Changelog.h"
#include "update/Http.h"
#include "update/LimiteCai.h"
#include "update/Online.h"
#include "update/PublicKey.h"
#include "update/UltimaVerificare.h"
#include "update/Updater.h"

namespace aero::launcher {
namespace {

using json::Valoare;
using Id = ui::Interfata::Id;

// how long a walk of the real drives is waited for (lib.scan, games.disk_match): a big old disk, cold, takes minutes, and slow is not broken
constexpr int kDiscuriSec = 900;

struct Verificare {
    std::string nume;
    bool ok = false;
    std::int64_t ms = 0;
    std::string detaliu;  // English (the JSON report)
    bool sarit = false;   // it had nothing to check on this PC (`detaliu` = why): ok, but never counted as passed
    std::string ro;       // the same in Romanian, for the Windows 7 test PC's summary ("" = the English one)
};

std::string F(const char* format, ...) {
    char b[1024];
    va_list v;
    va_start(v, format);
    const int n = std::vsnprintf(b, sizeof b, format, v);
    va_end(v);
    return n < 0 ? std::string() : std::string(b, static_cast<std::size_t>(n) < sizeof b ? static_cast<std::size_t>(n) : sizeof b - 1);
}

class Ceas {
public:
    Ceas() {
        QueryPerformanceFrequency(&f_);
        QueryPerformanceCounter(&t_);
    }
    std::int64_t Ms() const {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return f_.QuadPart ? (t.QuadPart - t_.QuadPart) * 1000 / f_.QuadPart : 0;
    }

private:
    LARGE_INTEGER f_{}, t_{};
};

// private memory of the process (what it really holds), and its peak, in MB
double MemorieMb(bool varf) {
    PROCESS_MEMORY_COUNTERS_EX p{};
    p.cb = sizeof p;
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&p), sizeof p)) return 0;
    const double b = static_cast<double>(varf ? p.PeakPagefileUsage : p.PrivateUsage);
    return std::round(b / 1048576.0 * 10.0) / 10.0;
}

std::string IsoUtc(const FILETIME& t) {
    SYSTEMTIME s{};
    if (!FileTimeToSystemTime(&t, &s)) return "";
    return F("%04u-%02u-%02uT%02u:%02u:%02uZ", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond);
}

bool Windows64() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow = FALSE;
    return IsWow64Process(GetCurrentProcess(), &wow) && wow;
#endif
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

// any file inside (subfolders too, links not followed): the net check must leave nothing behind
bool AreFisiere(const std::wstring& dosar, int adancime = 4) {
    WIN32_FIND_DATAW d;
    const HANDLE h = FindFirstFileW((dosar + L"\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool are = false;
    do {
        const std::wstring n = d.cFileName;
        if (n == L"." || n == L"..") continue;
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) are = true;
        else if (!(d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && adancime > 0) are = AreFisiere(dosar + L"\\" + n, adancime - 1);
    } while (!are && FindNextFileW(h, &d));
    FindClose(h);
    return are;
}

// a path for comparing: lower case, as Windows compares names
std::wstring Mic(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}

bool Copiaza(const std::wstring& din, const std::wstring& la) {
    std::vector<std::uint8_t> b;
    std::string e;
    return fs::CitesteFisier(din, b, 64u << 20, &e) && fs::ScrieFisier(la, b.data(), b.size(), &e);
}

// the files of a folder (not its subfolders) into another
int CopiazaDosar(const std::wstring& din, const std::wstring& la) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((din + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return 0;
    std::string e;
    fs::CreeazaDosare(la, &e);
    int n = 0;
    do {
        if (!(f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) && Copiaza(din + L"\\" + f.cFileName, la + L"\\" + f.cFileName))
            ++n;
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return n;
}

// a shortcut for lib.disk_match, in the data folder (Windows writes it, so the place is checked here)
bool FaScurtatura(const std::wstring& lnk, const std::wstring& tinta) {
    IShellLinkW* s = nullptr;
    if (!fs::EsteInauntru(lnk) || FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&s))) || !s) return false;
    IPersistFile* f = nullptr;
    const bool ok = SUCCEEDED(s->SetPath(tinta.c_str())) && SUCCEEDED(s->QueryInterface(IID_PPV_ARGS(&f))) && f && SUCCEEDED(f->Save(lnk.c_str(), TRUE));
    if (f) f->Release();
    s->Release();
    return ok;
}

// Desktop\Games: every .exe and every .lnk, in its subfolders too (at most 4 deep, 5000 entries)
void FisiereJocuri(const std::wstring& dosar, int adancime, std::vector<std::wstring>& out) {
    if (adancime > 4 || out.size() >= 5000) return;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;  // never through a junction
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            FisiereJocuri(dosar + L"\\" + n, adancime + 1, out);
            continue;
        }
        const std::wstring ext = n.size() > 4 ? Mic(n.substr(n.size() - 4)) : L"";
        if (ext == L".exe" || ext == L".lnk") out.push_back(dosar + L"\\" + n);
    } while (FindNextFileW(h, &f) && out.size() < 5000);
    FindClose(h);
}

// the update window as big as it gets (the longest label shape, a note, a changelog that scrolls), a refusal, and the warning about a
// folder with too long a path: the screenshots and ui.no_clipped_text see them in the real window, in both languages
ui::Dialog DialogMostra(int fel) {
    if (fel == 1) return ui::DialogRefuzat(update::Problema::Deteriorat);
    if (fel == 3) return ui::DialogCalePreaLunga({false, false, 201, update::Limite().radacina});
    if (fel == 2) {
        update::RezultatUpdater r;
        r.problema = "journal";  // the longest message
        return ui::DialogDupaUpdate(r, {}, build::Label());
    }
    // read like a package's own changelog, in the launcher's language: the screenshots show the translated titles and lines too
    const auto sectiuni = [](std::initializer_list<const char*> titluri, const std::string& rand) {
        std::string s = "[";
        for (const char* titlu : titluri) {
            if (s.size() > 1) s += ",";
            s += std::string("{\"title\":\"") + titlu + "\",\"lines\":[";
            for (int i = 1; i <= 8; ++i) s += (i > 1 ? ",\"" : "\"") + rand + F(" (%d)\"", i);
            s += "]}";
        }
        return s + "]";
    };
    const std::string json =
        "{\"label\":\"V1.0 Build 149 (VALLUM_ANTONINI_SECUNDUM) AeroPack 3 Beta update\",\"type\":\"beta\",\"note\":\"Selftest: a note about this version, long enough to wrap in a small window\",\"sections\":" +
        sectiuni({"New", "Improved", "Squashed bugs"}, "Selftest: a sample line of the changelog, long enough to wrap in a small window") +
        ",\"i18n\":{\"ro\":{\"note\":\"Selftest: o notă despre versiunea asta, destul de lungă ca să treacă pe rândul al doilea\",\"sections\":" +
        sectiuni({"Nou", "Îmbunătățit", "Bug-uri reparate"},
                 "Selftest: un rând de probă din changelog, destul de lung ca să treacă pe rândul al doilea într-o fereastră mică") +
        "}}}";
    update::Changelog cl;
    update::CitesteChangelog(json, cl, i18n::Cod(i18n::Curenta()));
    return ui::DialogVerificat(cl.eticheta, cl);
}

// A window of ours, outside the screen, already at the very bottom: the launcher's window must appear below it. Above the others it would take
// the screen from a full-screen game
class Reper {
public:
    Reper()
        : h_(CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, -32000, -32000, 1, 1, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr)) {
        if (h_) SetWindowPos(h_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    ~Reper() {
        if (h_) DestroyWindow(h_);
    }
    Reper(const Reper&) = delete;
    Reper& operator=(const Reper&) = delete;
    bool EDeasupra(HWND f) const {
        for (HWND w = h_ ? GetWindow(h_, GW_HWNDNEXT) : nullptr; w; w = GetWindow(w, GW_HWNDNEXT))
            if (w == f) return true;
        return false;
    }

private:
    HWND h_;
};

// the full path of every DLL a process has now, and of its exe (none = it has just started, or ended)
std::vector<std::wstring> DlluriProces(HANDLE proces) {
    std::vector<HMODULE> m(1024);
    DWORD n = 0;
    std::vector<std::wstring> r;
    if (!EnumProcessModules(proces, m.data(), static_cast<DWORD>(m.size() * sizeof(HMODULE)), &n)) return r;
    m.resize(std::min<std::size_t>(m.size(), n / sizeof(HMODULE)));
    for (const HMODULE x : m) {
        wchar_t c[1024] = {};
        if (const DWORD k = GetModuleFileNameExW(proces, x, c, 1024)) r.emplace_back(c, k);
    }
    return r;
}

constexpr const char* kFaraStrat = "no compatibility layer was on this program before its first line";  // start.layer, read by start.shim

class Selftest {
public:
    // bibliotecaTest: the folder exe::ScrieBibliotecaTest wrote (already a's --library), or empty; eroare: why it could not be written
    Selftest(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& w, std::uint32_t cheie, std::wstring bibliotecaTest,
             std::string eroareBiblioteca)
        : a_(a), loc_(loc), w_(w), app_(a, loc, w, cheie), bibliotecaTest_(std::move(bibliotecaTest)),
          eroareBiblioteca_(std::move(eroareBiblioteca)) {}

    int Ruleaza();

private:
    bool Grup(const char* g) const { return a_.doar.empty() || json::Utf8(a_.doar) == g; }
    void Adauga(std::string nume, bool ok, std::int64_t ms, std::string detaliu) {
        verificari_.push_back({std::move(nume), ok, ms, std::move(detaliu)});
    }
    void Adauga(std::string nume, bool ok, std::int64_t ms, win7::Text d) {
        verificari_.push_back({std::move(nume), ok, ms, std::move(d.en), false, std::move(d.ro)});
    }
    void Sari(std::string nume, win7::Text motiv) {
        verificari_.push_back({std::move(nume), true, 0, std::move(motiv.en), true, std::move(motiv.ro)});
    }
    const std::string& ShaExe() {
        if (shaExe_.empty()) shaExe_ = ShaFisier(loc_.exe);
        return shaExe_;
    }
    bool Locuri();
    bool ScrieRaport(double memStart, bool* toateOk);  // false = the report could not be written

    // drives the window as a user would, without the mouse
    bool Cadru() {
        app_.Pompeaza();
        return app_.Captura(img_);
    }
    bool Click(Id id, int index) { return drum::Click(app_, id, index); }
    void Tasta(unsigned vk) { drum::Tasta(app_, vk); }
    void Mod(app::ModGrafic m) {
        ui::Actiune a;
        a.ce = ui::Ce::ModGrafic;
        a.mod = m;
        app_.Executa(a);
    }
    void Limba(i18n::Limba l) {
        if (i18n::Curenta() != l) app_.SchimbaLimba(l);
    }
    // waits (handling the window's messages) until `gata` or the time is up
    template <class Gata>
    bool Asteapta(Gata gata, std::int64_t ms) {
        Ceas c;
        while (!gata()) {
            if (c.Ms() > ms) return false;
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
            app_.Pompeaza();
        }
        return true;
    }
    // lays a frame out without drawing it (the ui checks at other sizes and scales)
    void Aseaza(int w, int h, float s) {
        app_.Ui().Construieste(app_.Lista(), w, h, s, 0.0);
        if (app_.TextUi().AtlasPlin()) {
            app_.AtlasUi().Goleste();
            app_.TextUi().ResetAtlasPlin();
            app_.Ui().Construieste(app_.Lista(), w, h, s, 0.0);
        }
    }
    bool SalveazaCaptura(const std::wstring& nume, std::string* e);

    void Os();
    void Start(std::int64_t msPornire);
    void OSinguraCopie();
    bool RuleazaCopia(const std::wstring& dosar, const std::wstring& exe, std::set<std::wstring>* vazute, DWORD& cod, win7::Text& d);
    void DlluriAlaturi();
    void StratulWindows();
    bool Windows7() const { return w_.build != 0 && w_.build < 10000; }
    void Biblioteca();
    void OprireScanare();
    void Legaturi();
    void Joaca();
    void Fisa();
    void FisaDirectX();
    void Capturi();
    void ModGrafic();
    void TextTaiat();
    void Iconita();
    void Gfx();
    void Memorie();
    void Exe();
    void Net();
    void UpdLive();
    void Iesire();
    void Curatenie();
    // the person's own files in the data folder, as they are now: their size and last write, or that there is none
    std::string FisiereleOmului() const {
        std::string r;
        for (const std::wstring& f : {loc_.biblioteca, loc_.setari}) {
            WIN32_FILE_ATTRIBUTE_DATA a{};
            if (!GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a)) r += "none;";
            else r += F("%lu %lu %lu;", a.nFileSizeLow, a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime);
        }
        return r;
    }

    // --- the Windows 7 test PC's run: --sysinfo/--history, --perf, --games, --expect, the verdict, the
    // summary, the history line, RAPORT\ ---
    bool Win7() const { return !a_.asteptat.empty() || !a_.rezumat.empty(); }
    // jocuri_win7.txt, jocuri_de_verificat.txt and performanta_win7.txt are that PC's own files: --games and --perf alone do not write them
    bool FisiereWin7() const { return !a_.asteptat.empty(); }
    bool DoarPornire() const { return a_.doar == L"perf.start"; }
    void Istoric();
    void Perf();
    void PerfPornire();
    void PerfCadre();
    void PerfBlocat();
    void Jocuri();
    struct CautareSingura {
        std::vector<std::wstring> discuri;
        std::atomic<bool> stop{false}, terminat{false};
        bool laTimp = false, eroare = false;
        std::vector<app::Joc> gasite;  // these two only when it ended (`laTimp`)
        app::StatScanare st;
    };
    struct DespreDiscuri {
        bool ok = false, sarita = false;
        std::size_t deCitit = 0;  // so many games are not sure: a person reads the file, also after a yes
        win7::Text text;
        std::string linie, fisier;  // for the line about the games; the file with the names
    };
    std::shared_ptr<CautareSingura> DoarPeDiscuri(std::vector<std::wstring> discuri, std::int64_t rabdare);
    static DespreDiscuri SpuneDespreDiscuri(const CautareSingura& c, const std::vector<app::DinLista>& lista);
    std::string DoarDiscurile(const std::wstring& desktopGames);  // what it adds to the line about the games
    std::vector<std::wstring> uneltePeDisc_;                      // of what the drives alone gave, for games.tools
    void ProbaDiscuri();
    void Asteptari();
    const Verificare* Gaseste(const std::string& nume) const;
    // worse than the last DA run on this PC by more than `prag` (0.15 = 15%): the text of the comparison ("" = not worse)
    win7::Text MaiRau(const char* cheie, double acum, double prag, double minim, win7::Text* comparatie);
    void ScrieWin7(int cod, std::int64_t msTotal);

    const app::Argumente& a_;
    const app::Locuri& loc_;
    os::Decizie w_;
    Aplicatie app_;
    std::wstring bibliotecaTest_;  // data\sl when the test wrote its own library (no --library, no --scan-real)
    std::string eroareBiblioteca_;
    std::string shaExe_;
    std::vector<std::wstring> facute_;  // the folders this run made for itself in the data folder: none may be left (fs.cleanup)
    std::string aleOmului_;             // FisiereleOmului() before the window was made
    bool aleOmuluiLaFel_ = true;        // still so whenever this run has just written its own (fs.user_files)
    gfx::Imagine img_;
    std::wstring raport_, capturi_;
    std::vector<Verificare> verificari_;
    std::vector<std::string> fisiereCapturi_;
    std::vector<std::string> taiate_;  // clipped texts seen in the window's own frames
    int cadreFereastra_ = 0;

    std::int64_t msScanare_ = -1, msPorneste_ = 0;
    app::StatScanare statPornire_;  // the scan at start (lib.stop runs others after it)
    std::wstring dosarPerf_, fisierIstoric_, fisierJocuri_, fisierVerificat_, fisierPerf_;
    win7::Pc pc_;
    std::vector<win7::Rulare> istoric_;
    bool istoricNecitit_ = false;  // the file is there and could not be read: it stays as it is
    const win7::Rulare* baza_ = nullptr;        // the last DA run on this PC: the performance is compared with it
    const win7::Rulare* bazaJocuri_ = nullptr;  // the last DA run on any PC: the games are compared with it
    std::string pcSchimbat_;
    std::map<std::string, double> perf_;
    std::vector<std::string> perfText_;  // performanta_win7.txt
    std::string perfLinie_, jocuriLinie_, dlluriLinie_, stratLinie_;
    win7::Text modernLinie_;
    std::vector<win7::JocIstoric> jocuriAcum_;
    std::vector<std::string> manualeAzi_;  // "Biblioteca -> <name>: e joc sau program?"
    // test_win7.json
    std::string etichetaAsteptata_;
    int manuale_ = 0, minuteManuale_ = 0;
    std::vector<std::string> manualMereu_;
    win7::Cerute cerute_;
    std::map<std::string, std::string> ceInseamna_;  // a check's name -> what it means, in Romanian
};

// where the report and the screenshots go; they are allowed for writing (fs.inside), nothing else is
bool Selftest::Locuri() {
    raport_ = fs::CaleCompleta(a_.raport.empty() ? loc_.date + L"\\selftest.json" : a_.raport);
    capturi_ = fs::CaleCompleta(a_.capturi.empty() ? loc_.date + L"\\capturi" : a_.capturi);
    if (raport_.empty() || capturi_.empty()) return false;
    std::string e;
    // an earlier run's report and summary are not this run's: whatever stops this one from here on, they are gone. (One that does not even begin, because another launcher uses
    // the folder, ends with 2 before this, and touches nothing: they may be that one's)
    const auto DeAzi = [&](const std::wstring& f) { return fs::PermiteFisier(f) && fs::StergeFisier(f, &e); };
    bool ok = DeAzi(raport_);
    ok = fs::PermiteDosar(capturi_) && ok;
    // the Windows 7 run: the summary, the history, RAPORT\ (what it was told), and its own files in the data folder
    if (!a_.rezumat.empty()) ok = DeAzi(fs::CaleCompleta(a_.rezumat)) && ok;
    if (!a_.istoric.empty()) {
        ok = fs::PermiteDosar(fs::CaleCompleta(a_.istoric)) && ok;
        fisierIstoric_ = fs::CaleCompleta(a_.istoric) + L"\\istoric.jsonl";
    }
    if (!a_.rezultat.empty()) ok = fs::PermiteDosar(fs::CaleCompleta(a_.rezultat)) && ok;
    if (!ok) return false;  // a path that cannot be used (too long): nothing could be written there, so the test does not start
    dosarPerf_ = loc_.date + L"\\" + kDosarPerf;
    fisierJocuri_ = loc_.date + L"\\jocuri_win7.txt";
    fisierVerificat_ = loc_.date + L"\\jocuri_de_verificat.txt";
    fisierPerf_ = loc_.date + L"\\performanta_win7.txt";
    if (FisiereWin7()) {  // an earlier run's are not this run's results
        fs::StergeFisier(fisierJocuri_, &e);
        fs::StergeFisier(fisierVerificat_, &e);
        fs::StergeFisier(fisierPerf_, &e);
    }
    return fs::CreeazaDosare(capturi_, &e);
}

bool Selftest::SalveazaCaptura(const std::wstring& nume, std::string* e) {
    std::vector<std::uint8_t> png;
    const std::wstring cale = capturi_ + L"\\" + nume;
    if (!gfx::CodificaPng(img_, png, e) || !fs::ScrieFisier(cale, png.data(), png.size(), e)) return false;
    // in the report: relative to the report's folder when the screenshots are below it ("capturi/classic_100_en_library.png")
    const std::size_t taie = raport_.find_last_of(L'\\');
    const std::wstring dosarRaport = taie == std::wstring::npos ? L"" : raport_.substr(0, taie + 1);
    std::wstring arata = cale;
    if (!dosarRaport.empty() && cale.size() > dosarRaport.size() &&
        CompareStringOrdinal(cale.c_str(), static_cast<int>(dosarRaport.size()), dosarRaport.c_str(), static_cast<int>(dosarRaport.size()),
                             TRUE) == CSTR_EQUAL)
        arata = cale.substr(dosarRaport.size());
    for (wchar_t& c : arata)
        if (c == L'\\') c = L'/';
    fisiereCapturi_.push_back(json::Utf8(arata));
    return true;
}

// os: the decision (official on both test PCs)
void Selftest::Os() {
    Ceas c;
    std::string d = json::Utf8(w_.nume) + F(" · build %u", w_.build);
    if (w_.compat) d += " · compatibility mode on (not needed)";
    Adauga("os.decision", w_.stare == os::Stare::Oficial, c.Ms(), d);

    // the sources of that decision, each read again on its own: they must agree with each other, not only with it
    c = Ceas();
    const os::Surse s = os::CitesteSurse();
    bool compat = false;
    const bool ok = os::SePotrivesc(s, compat);
    d = s.kMajor >= 10 ? F("KUSER %u.%u.%u · ntdll: not read (6.1 only)", s.kMajor, s.kMinor, s.kBuild)
                       : F("KUSER %u.%u · ntdll %u.%u.%u", s.kMajor, s.kMinor, s.ntMajor, s.ntMinor, s.ntBuild);
    d += F(" · RtlGetVersion %u.%u.%u · compat: %s", s.rtlMajor, s.rtlMinor, s.rtlBuild, compat ? "yes" : "no");
    Adauga("os.sources", ok && compat == w_.compat, c.Ms(), d);
}

// start: a second start on the same data folder. It must find this window, ask it to come to the front, and exit by itself with 0. One that
// does not exit would be a whole second launcher, with its internet and its writes: it is stopped (our own child, by its handle)
void Selftest::OSinguraCopie() {
    Ceas c;
    const int inainte = app_.Aratari();
    std::wstring linie = update::Argument(loc_.exe) + L" --portable";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(loc_.exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, loc_.dosarExe.c_str(), &si, &pi)) {
        Adauga("app.single", false, c.Ms(), F("the second copy could not be started (error %lu)", GetLastError()));
        return;
    }
    CloseHandle(pi.hThread);
    std::string d;
    DWORD cod = 0;
    const bool iesit = Asteapta([&] { return WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0; }, 5000);
    if (iesit) {
        GetExitCodeProcess(pi.hProcess, &cod);
        app_.Pompeaza();
        d = F("the second copy exited with %lu in %lld ms and asked this window %d time(s) to come to the front", cod, c.Ms(), app_.Aratari() - inainte);
    } else {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        d = F("the second copy did not exit in 5 s: stopped (pid %lu)", pi.dwProcessId);
    }
    CloseHandle(pi.hProcess);
    Adauga("app.single", iesit && cod == 0 && app_.Aratari() - inainte == 1, c.Ms(), d);
}

// a copy of this launcher, `exe` in `dosar`, started as perf.start starts it: it draws its first frame, writes dosar\r.json and exits. `vazute` = every DLL it was seen
// with. false = it did not start or did not end, and `d` says so
bool Selftest::RuleazaCopia(const std::wstring& dosar, const std::wstring& exe, std::set<std::wstring>* vazute, DWORD& cod, win7::Text& d) {
    std::wstring linie = update::Argument(exe) + L" --portable --selftest --only perf.start --library " + update::Argument(dosar + L"\\gol") + L" --report " +
                         update::Argument(dosar + L"\\r.json") + L" --shots " + update::Argument(dosar + L"\\c");
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, dosar.c_str(), &si, &pi)) {
        const DWORD er = GetLastError();
        d = {F("the copy could not be started (error %lu)", er), F("copia nu a putut porni (eroarea %lu)", er)};
        return false;
    }
    CloseHandle(pi.hThread);
    const bool gata = Asteapta([&] {
        if (vazute)
            for (std::wstring& m : DlluriProces(pi.hProcess)) vazute->insert(std::move(m));
        return WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0;
    }, 120000);
    cod = 9;
    if (!gata) {
        TerminateProcess(pi.hProcess, 1);  // our own child, by its handle
        d = {"the copy did not end in 2 minutes", "copia nu s-a terminat în 2 minute"};
    }
    WaitForSingleObject(pi.hProcess, 5000);
    GetExitCodeProcess(pi.hProcess, &cod);
    CloseHandle(pi.hProcess);
    return gata;
}

// start.shim: Windows has put no compatibility layer on us (common/NumeExe.h). Windows 7 goes by the file name, so this launcher is started under the name of each of
// our other programs too, and each copy says what was there before its first line. What is not seen here: a rule for something else that the updater or the installer is
void Selftest::StratulWindows() {
    Ceas c;
    const std::wstring dosar = loc_.date + L"\\ss";
    facute_.push_back(dosar);
    std::string e;
    std::vector<std::uint8_t> b;
    bool ok = win7::FaraStrat(Windows7(), PazaDlluriAcum().strat, loc_.exe.substr(loc_.exe.find_last_of(L'\\') + 1));
    std::string cu = PazaDlluriAcum().strat ? " " + json::Utf8(loc_.exe.substr(loc_.exe.find_last_of(L'\\') + 1)) : "";
    win7::Text rau;
    int cate = 1;
    if (!fs::CreeazaDosare(dosar + L"\\gol", &e) || !fs::CitesteFisier(loc_.exe, b, 64u << 20, &e)) rau = {"the copy could not be written: " + e, "copia nu a putut fi scrisă: " + e};
    for (const std::wstring& nume : {std::wstring(L"AeroUpdater.exe"), L"" AERO_EXE_INSTALATOR L"1.0_Build1_ALEXANDRIA_" + std::wstring(build::Arch()) + L".exe"}) {
        if (!rau.en.empty()) break;
        const std::wstring exe = dosar + L"\\" + nume;
        DWORD cod = 0;
        if (!fs::ScrieFisier(exe, b.data(), b.size(), &e)) {
            rau = {"the copy could not be written: " + e, "copia nu a putut fi scrisă: " + e};
            break;
        }
        if (!RuleazaCopia(dosar, exe, nullptr, cod, rau)) break;
        Valoare r;
        int spus = -1;  // what the copy wrote: 1 = a layer was on it
        if (json::Parseaza(win7::CitesteText(dosar + L"\\r.json"), r))
            if (const Valoare* v = r.Cauta("checks"); v && v->EsteLista())
                for (std::size_t k = 0; k < v->Marime(); ++k) {
                    std::string n, d;
                    if ((*v)[k].Text("name", n) && n == "start.layer" && (*v)[k].Text("detail", d)) spus = d == kFaraStrat ? 0 : 1;
                }
        fs::StergeFisier(dosar + L"\\r.json", &e);  // the next copy's answer must be its own
        if (spus < 0) rau = {F("%s did not say (exit code %lu)", json::Utf8(nume).c_str(), cod), F("%s nu a spus (cod %lu)", json::Utf8(nume).c_str(), cod)};
        else {
            ++cate;
            ok = ok && win7::FaraStrat(Windows7(), spus == 1, nume);
            if (spus == 1) cu += " " + json::Utf8(nume);
        }
    }
    fs::StergeArbore(dosar, &e);
    ok = ok && rau.en.empty() && cate == 3;
    win7::Text d{F("a Windows compatibility layer before our first line, under %d names:%s%s", cate, cu.empty() ? " none" : cu.c_str(), Windows7() || cu.empty() ? "" : " (only Windows 7 goes by the name)"),
                 F("stratul de compatibilitate al Windows-ului, sub %d nume:%s", cate, cu.empty() ? " niciunul" : cu.c_str())};
    if (!rau.en.empty()) d += {" · " + rau.en, " · " + rau.ro};
    stratLinie_ = win7::Ascii("Stratul de compatibilitate al Windows-ului (AcLayers): " + (!rau.ro.empty() ? rau.ro : cu.empty() ? "nu, sub toate cele 3 nume" : "DA, la" + cu));
    Adauga("start.shim", ok, c.Ms(), d);
}

// start.dlls: a file with the name of a Windows DLL, next to our exe, is not taken for it (Dll.h, DoarDllurileSistemului). A copy of this launcher is started in
// a folder of its own, with a copy of every DLL that Windows has loaded for this one, and where each of its DLLs came from is read while it runs. So what comes
// before the first line of ours is seen too: an imported function that Windows passes on to another DLL
void Selftest::DlluriAlaturi() {
    Ceas c;
    const std::wstring dosar = loc_.date + L"\\sd", exe = dosar + L"\\" AERO_EXE;
    facute_.push_back(dosar);
    const auto Dosarul = [](const std::wstring& cale) { return cale.substr(0, cale.find_last_of(L'\\')); };
    const auto Numele = [](const std::wstring& cale) { return cale.substr(cale.find_last_of(L'\\') + 1); };
    const auto LaFel = [](const std::wstring& a, const wchar_t* x) { return CompareStringOrdinal(a.c_str(), -1, x, -1, TRUE) == CSTR_EQUAL; };
    std::string e;
    std::vector<std::uint8_t> b;
    const auto Pune = [&](const std::wstring& de, const std::wstring& la, std::size_t maxim) {
        return fs::CitesteFisier(de, b, maxim, &e) && fs::ScrieFisier(la, b.data(), b.size(), &e);
    };
    win7::Text d;
    bool ok = false;
    if (!fs::CreeazaDosare(dosar + L"\\gol", &e) || !Pune(loc_.exe, exe, 64u << 20)) d = {"the copy could not be written: " + e, "copia nu a putut fi scrisă: " + e};
    else {
        std::size_t puse = 0;
        for (const std::wstring& m : DlluriProces(GetCurrentProcess())) {
            const std::wstring unde = Numele(Dosarul(m));  // a 32-bit launcher on 64-bit Windows has some of them from SysWOW64
            if ((LaFel(unde, L"System32") || LaFel(unde, L"SysWOW64")) && Pune(m, dosar + L"\\" + Numele(m), 8u << 20)) ++puse;  // a bigger one is a video card's
        }
        std::set<std::wstring> vazute;
        DWORD cod = 9;
        if (RuleazaCopia(dosar, exe, &vazute, cod, d)) {
            std::string luate;
            std::size_t cate = 0;
            for (const std::wstring& m : vazute)
                if (LaFel(Dosarul(m), dosar.c_str()) && !LaFel(m, exe.c_str()) && ++cate <= 12) luate += " " + json::Utf8(Numele(m));
            // what this process really did when it started (Dll.h); the copy is the same program on the same Windows
            const PazaDlluri paza = PazaDlluriAcum();
            const bool are = SetDefaultDllDirectoriesDinWindows() != nullptr;
            const win7::Text drum =
                (paza.functia ? win7::Text{"found and used", "găsit și folosit"} : are ? win7::Text{"REFUSED", "A REFUZAT"} : win7::Text{"MISSING (KB2533623)", "LIPSEȘTE (KB2533623)"}) +
                (paza.dinainte ? win7::Text{"; Windows' own, loaded first: yes", "; cele din Windows, luate dinainte: da"} : win7::Text{"; Windows' own, loaded first: NO", "; cele din Windows, luate dinainte: NU"});
            dlluriLinie_ = F("DLL-uri puse langa program: %zu, luate de acolo: %zu; SetDefaultDllDirectories: %s", puse, cate, win7::Ascii(drum.ro).c_str());
            // 1 = a measured start that was slow, or over another window: it has run all the same
            ok = cod <= 1 && puse > 10 && vazute.size() > 10 && cate == 0 && paza.dinainte;
            d = {F("%zu copies of Windows' DLLs next to the exe, %zu loaded, taken from next to it: %zu%s · SetDefaultDllDirectories: %s (exit code %lu)", puse,
                   vazute.size(), cate, luate.c_str(), drum.en.c_str(), cod),
                 F("%zu copii ale DLL-urilor din Windows lângă program, %zu încărcate, luate de lângă el: %zu%s · SetDefaultDllDirectories: %s (cod %lu)", puse,
                   vazute.size(), cate, luate.c_str(), drum.ro.c_str(), cod)};
        }
    }
    fs::StergeArbore(dosar, &e);
    Adauga("start.dlls", ok, c.Ms(), d);
}

// start: the window and its first frame
void Selftest::Start(std::int64_t msPornire) {
    const std::int64_t limita = w_.build != 0 && w_.build < 10000 ? 6000 : 2000;  // Windows 7 (the old PC's profile) : 10 and 11
    Adauga("start.time", msPornire <= limita, msPornire, F("window and first frame in %lld ms (limit %lld)", msPornire, limita));
    const gfx::Motor* m = app_.MotorActiv();
    std::string d = "none";
    if (m) {
        d = gfx::Nume(m->Tip());
        if (m->Tip() == gfx::TipMotor::D3D11) d += F(" · feature level %d_%d", (m->Nivel() >> 12) & 0xF, (m->Nivel() >> 8) & 0xF);
        if (!m->Placa().empty()) d += " · " + json::Utf8(m->Placa());
        if (m->MemorieVideo()) d += F(" · %llu MB%s", m->MemorieVideo() >> 20, sizeof(void*) == 4 ? " (as a 32-bit process sees it: the card may have more)" : "");
        if (m->PlacaSoftware()) d += " · software (no video card)";
    }
    Adauga("start.engine", m != nullptr, 0, d);
}

// lib: the scan finishes, in the background, and nothing stops it
void Selftest::Biblioteca() {
    Ceas c;
    // the real drives are walked at the lowest priority, whatever their size: games.scan_disks says how long it took
    const int limitaSec = a_.scanReal ? kDiscuriSec : 60;
    const bool gata = Asteapta([&] { return app_.Scanari() >= 1 && !app_.ScanareInCurs(); }, limitaSec * 1000);
    const app::StatScanare& s = app_.UltimaScanare();
    const std::vector<app::Joc>& jocuri = app_.Ui().date().jocuri;
    std::string d = F("%zu games", jocuri.size());
    bool ok = gata && !s.oprita && (a_.scanReal || s.discuri.empty());  // no real drive without --scan-real
    bool faraJocuri = false;
    if (!eroareBiblioteca_.empty()) {
        ok = false;
        d += " · " + eroareBiblioteca_;
    } else if (!bibliotecaTest_.empty()) {
        // exactly the test library's games, each with its badge, once; none of its other files
        const std::wstring rad = fs::CaleCompleta(bibliotecaTest_) + L"\\";
        auto sub = [&](const std::wstring& cale) {
            return cale.size() > rad.size() && CompareStringOrdinal(cale.c_str(), static_cast<int>(rad.size()), rad.c_str(),
                                                                    static_cast<int>(rad.size()), TRUE) == CSTR_EQUAL;
        };
        std::vector<std::string> rele;
        int asteptate = 0, gasite = 0;
        for (const exe::FisierTest& f : exe::BibliotecaTest()) {
            const std::wstring cale = rad + f.cale;
            int ori = 0;
            const app::Joc* j = nullptr;
            for (const app::Joc& x : jocuri)
                if (CompareStringOrdinal(x.exe.c_str(), -1, cale.c_str(), -1, TRUE) == CSTR_EQUAL) {
                    ++ori;
                    j = &x;
                }
            const std::string nume = json::Utf8(f.cale);
            if (!f.joc) {
                if (ori) rele.push_back(nume + ": not a game, but in the library");
                continue;
            }
            ++asteptate;
            if (ori == 0) rele.push_back(nume + ": missing");
            else if (ori > 1) rele.push_back(nume + F(": %d times", ori));
            else if (j->nume != f.joc || j->tip != f.tip)
                rele.push_back(nume + ": \"" + json::Utf8(j->nume) + "\" " + pe::Nume(j->tip) + " (expected \"" + json::Utf8(f.joc) + "\" " +
                               pe::Nume(f.tip) + ")");
            else ++gasite;
        }
        for (const app::Joc& x : jocuri) {
            if (!sub(x.exe)) continue;
            bool stiut = false;
            for (const exe::FisierTest& f : exe::BibliotecaTest()) stiut = stiut || CompareStringOrdinal(x.exe.c_str(), -1, (rad + f.cale).c_str(), -1, TRUE) == CSTR_EQUAL;
            if (!stiut) rele.push_back(json::Utf8(x.exe.substr(rad.size())) + ": unexpected");
        }
        ok = ok && rele.empty() && gasite == asteptate;
        d += F(" · the test library (data\\sl): %d of %d games with the right badge", gasite, asteptate);
        if (rele.empty()) d += ", none of its 3 non-games";
        for (std::size_t i = 0; i < rele.size() && i < 4; ++i) d += " · " + rele[i];
        if (jocuri.size() > static_cast<std::size_t>(gasite)) d += F(" · %zu more from this copy's own folders", jocuri.size() - gasite);
    } else {
        d += a_.scanReal ? " (the real disks and Desktop\\Games, read only)" : " in " + json::Utf8(fs::CaleCompleta(a_.biblioteca));
        if (jocuri.empty()) {  // a library to test was given and nothing was found in it: nothing was tested. A PC without games: skipped, below
            ok = faraJocuri = win7::FaraJocuri(s.discuri.size(), s.tacute.size() + s.limite.size(), ok, jocuri.size());
            d += " · no game found: nothing to test";
        }
    }
    d += " · drives walked:";
    for (const app::StatScanare::Disc& x : s.discuri) d += " " + json::Utf8(x.radacina);
    if (s.discuri.empty()) d += " none";
    if (!gata) d += F(" · not finished in %d s", limitaSec);
    if (s.oprita) d += " · stopped";
    for (const std::wstring& x : s.tacute) d += " · no answer from " + json::Utf8(x);
    for (const std::wstring& x : s.limite) d += " · the folder limit was reached on " + json::Utf8(x);
    if (app_.Ui().Selectat() >= 0) {  // nobody chose one: Enter would start a game the person did not pick
        ok = false;
        d += " · a game was chosen by itself";
    }
    msScanare_ = MsDeLaPornire() - msPorneste_;  // the scan starts with the window (Porneste) and runs beside it
    statPornire_ = s;
    if (ok && faraJocuri) Sari("lib.scan", {d, "niciun joc pe discurile acestui PC: căutarea s-a terminat, dar nu e ce verifica"});
    else Adauga("lib.scan", ok, c.Ms(), d);
}

// lib.stop: Stop in the real window. The search ends at once, says so, and no game of the list is lost
void Selftest::OprireScanare() {
    Ceas c;
    ui::Date& date = app_.Ui().date();
    auto exeuri = [&] {
        std::multiset<std::wstring> r;
        for (const app::Joc& j : date.jocuri) r.insert(j.exe);
        return r;
    };
    const std::multiset<std::wstring> inainte = exeuri();
    const std::wstring sablon = i18n::T(i18n::Text::LibraryStopped), inceput = sablon.substr(0, sablon.find(L'{'));
    auto gata = [&](int scanari) { return Asteapta([&] { return app_.Scanari() > scanari && !app_.ScanareInCurs(); }, 60000); };
    // Stop comes right after the start; if the search was faster all the same, once more
    bool oprita = false, spus = false, lista = false, liber = true, pastrata = false;
    int incercari = 0;
    std::string e;
    while (!oprita && liber && incercari < 5) {
        ++incercari;
        const int n = app_.Scanari();
        fs::StergeFisier(app_.FisierCache(), &e);
        app_.CautaIar();
        ui::Actiune a;
        a.ce = ui::Ce::OpresteScanarea;
        app_.Executa(a);
        liber = gata(n);
        oprita = app_.UltimaScanare().opritaDeUtilizator;
        spus = date.mesaj.rfind(inceput, 0) == 0;
        lista = exeuri() == inainte;
        pastrata = Exista(app_.FisierCache());
    }
    // the next one starts afresh, takes the message away and reaches its end
    const int n = app_.Scanari();
    app_.CautaIar();
    const bool dinNou = gata(n) && !app_.UltimaScanare().oprita && date.mesaj.empty() && exeuri() == inainte && Exista(app_.FisierCache());
    std::string d = F("stopped: %s (tries: %d) · the status line says so: %s · the list kept (%zu games): %s · not saved: %s · the next search reached "
                      "its end and was saved: %s",
                      oprita ? "yes" : "no", incercari, spus ? "yes" : "no", inainte.size(), lista ? "yes" : "no", pastrata ? "no" : "yes",
                      dinNou ? "yes" : "no");
    Adauga("lib.stop", oprita && spus && lista && !pastrata && dinNou, c.Ms(), d);
    aleOmuluiLaFel_ = aleOmuluiLaFel_ && FisiereleOmului() == aleOmului_;
}

// lib.play: what "Play" in the real window gives to Windows, for each kind of game. Nothing is started: the test takes it instead of Windows
void Selftest::Joaca() {
    Ceas c;
    ui::Date& date = app_.Ui().date();
    const std::vector<app::Joc> inainte = date.jocuri;
    const std::wstring rad = loc_.date + L"\\play", mesaj = date.mesaj;
    facute_.push_back(rad);
    std::vector<std::string> rele;
    std::string e;
    bool scris = fs::StergeArbore(rad, &e);
    // fsgame.ltx above the exe; beside it too; an exe with nothing of the kind
    for (const wchar_t* f : {L"A\\bin\\a.exe", L"A\\fsgame.ltx", L"B\\bin\\b.exe", L"B\\bin\\fsgame.ltx", L"B\\fsgame.ltx", L"C\\bin\\c.exe"}) {
        const std::wstring cale = rad + L"\\" + f;
        scris = scris && fs::CreeazaDosare(cale.substr(0, cale.find_last_of(L'\\')), &e) && fs::ScrieFisier(cale, "", 0, &e);
    }
    if (!scris) rele.push_back("the test folder could not be written: " + e);
    struct Caz {
        const char* ce;
        std::wstring exe, scurtatura, fisier, dosar;
    };
    const std::vector<Caz> cazuri{{"fsgame.ltx above the exe", rad + L"\\A\\bin\\a.exe", L"", rad + L"\\A\\bin\\a.exe", rad + L"\\A"},
                                  {"fsgame.ltx beside the exe too", rad + L"\\B\\bin\\b.exe", L"", rad + L"\\B\\bin\\b.exe", rad + L"\\B\\bin"},
                                  {"no fsgame.ltx", rad + L"\\C\\bin\\c.exe", L"", rad + L"\\C\\bin\\c.exe", rad + L"\\C\\bin"},
                                  {"a shortcut", rad + L"\\A\\bin\\a.exe", rad + L"\\A.lnk", rad + L"\\A.lnk", L""},
                                  {"through its store", rad + L"\\D\\d.exe", L"", L"steam://rungameid/620", L""}};
    date.jocuri.clear();
    for (const Caz& x : cazuri) {
        app::Joc j;
        j.nume = L"Test";
        j.exe = x.exe;
        j.dosar = rad;
        if (!x.scurtatura.empty()) {
            j.sursa = app::Sursa::Scurtatura;
            j.gasitPrin = x.scurtatura;
        }
        if (x.fisier.rfind(L"steam:", 0) == 0) {
            j.magazin = app::magazine::Magazin::Steam;
            j.idMagazin = "620";
            j.clientAici = j.prinMagazin = true;
        }
        date.jocuri.push_back(std::move(j));
    }
    int chemari = 0;
    std::wstring fisier, dosar, verb;
    ULONG masca = 0;
    int arata = 0;
    HWND fereastra = nullptr;
    bool refuza = true;
    DWORD deCe = ERROR_FILE_NOT_FOUND;
    ui::Actiune a;
    app_.ProbaPornire([&](const SHELLEXECUTEINFOW& si) {
        ++chemari;
        // while Windows starts a game this window goes on: the person presses again, and a search ends, with other games in the places of these
        if (chemari == 1) {
            app_.Executa(a);
            for (app::Joc& j : date.jocuri) j.exe = j.nume = L"another";
        }
        fisier = si.lpFile ? si.lpFile : L"";
        dosar = si.lpDirectory ? si.lpDirectory : L"";
        verb = si.lpVerb ? si.lpVerb : L"";
        masca = si.fMask;
        arata = si.nShow;
        fereastra = si.hwnd;
        if (refuza) SetLastError(deCe);
        return !refuza;
    });
    const std::vector<app::Joc> deProba = date.jocuri;
    // Windows cannot start it: said with the game's own name, and it can be tried again at once
    a.ce = ui::Ce::Joaca;
    a.index = 0;
    app_.Executa(a);
    if (chemari != 1 || date.mesaj.find(L"Test") == std::wstring::npos) rele.push_back("a game that Windows does not start: nothing is said, or not about that game");
    date.jocuri = deProba;
    chemari = 0;
    app_.Executa(a);
    if (chemari != 1) rele.push_back("a game that did not start cannot be tried again");
    // the person said No to Windows' question: nothing to report
    deCe = ERROR_CANCELLED;
    date.jocuri = deProba;
    chemari = 0;
    app_.Executa(a);
    if (chemari != 1 || !date.mesaj.empty()) rele.push_back("No to the question about administrator rights is said as an error");
    refuza = false;
    for (std::size_t i = 0; i < cazuri.size(); ++i) {
        date.jocuri = deProba;
        chemari = 0;
        a.ce = ui::Ce::Joaca;
        a.index = static_cast<int>(i);
        date.mesaj = L"said by somebody else";
        app_.Executa(a);
        const Caz& x = cazuri[i];
        if (date.mesaj != L"said by somebody else") rele.push_back(F("%s: what the status line said about something else is gone", x.ce));
        if (chemari != 1 || fisier != x.fisier || dosar != x.dosar) rele.push_back(F("%s: \"%s\" in \"%s\"", x.ce, json::Utf8(fisier).c_str(), json::Utf8(dosar).c_str()));
        else if (verb != L"open" || arata != SW_SHOWNORMAL || masca != (SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI) || fereastra != app_.Fereastra()) rele.push_back(F("%s: started in another way", x.ce));
        date.jocuri = deProba;
        app_.Executa(a);  // pressed twice: the game is asked for once
        if (chemari != 1) rele.push_back(F("%s: pressed twice, started twice", x.ce));
    }
    // two games in one program, one right after the other: both start
    date.jocuri.assign(2, deProba[2]);
    date.jocuri[0].cheie = L"box\nfirst\n";
    date.jocuri[1].cheie = L"box\nsecond\n";
    chemari = 0;
    for (a.index = 0; a.index < 2; ++a.index) {
        const std::vector<app::Joc> doua = date.jocuri;
        app_.Executa(a);
        date.jocuri = doua;
    }
    if (chemari != 2) rele.push_back("two games in one program: the second does not start");
    app_.ProbaPornire({});
    // the way a person's click goes, with nothing of the test's in between: Windows is asked, and says that there is no such program
    app::Joc lipsa;
    lipsa.nume = L"Test";
    lipsa.exe = rad + L"\\nobody\\x.exe";
    lipsa.dosar = rad;
    date.jocuri.assign(1, lipsa);
    date.mesaj.clear();
    a.index = 0;
    app_.Executa(a);
    if (date.mesaj.find(L"Test") == std::wstring::npos) rele.push_back("Windows is not asked, or its answer is not said");
    date.jocuri = inainte;
    date.mesaj = mesaj;
    fs::StergeArbore(rad, &e);
    std::string d = F("%zu kinds of games, from the window to what Windows gets; none was started", cazuri.size());
    for (const std::string& r : rele) d += " · " + r;
    Adauga("lib.play", rele.empty(), c.Ms(), d);
}

// lib.wiring: what app/Biblioteca and app/Cautari decide (AeroTests checks the decisions) reaches the window that asks for them. A small folder
// stands for a drive: a portable copy walks none, and the real ones take too long
void Selftest::Legaturi() {
    Ceas c;
    ui::Date& date = app_.Ui().date();
    const std::vector<app::Joc> inainte = date.jocuri;
    const std::wstring rad = loc_.date + L"\\" + kDosarDisc;
    facute_.push_back(rad);
    std::vector<std::string> rele;
    std::string e;
    bool scris = fs::StergeArbore(rad, &e);
    std::vector<std::uint8_t> exe;
    for (const exe::Mostra& m : exe::Mostre())
        if (m.asteptat == pe::Tip::Biti64) exe = m.date;
    for (const std::wstring& joc : {std::wstring(L"A"), std::wstring(L"B"), std::wstring(kJocAdanc)}) {
        const std::wstring d = rad + L"\\" + joc;
        scris = scris && fs::CreeazaDosare(d, &e) && fs::ScrieFisier(d + L"\\" + joc.back() + L".exe", exe.data(), exe.size(), &e) &&
                fs::ScrieFisier(d + L"\\main.pak", "", 0, &e);
    }
    if (!scris) rele.push_back("the test folder could not be written: " + e);

    const auto Apar = [&](const wchar_t* asteptate) {  // the games shown, in their order
        std::wstring r;
        for (const app::Joc& j : date.jocuri) r += j.nume;
        return r == asteptate;
    };
    // the searches that follow one another count as one wait: the window starts the next one before it answers again
    const auto Gata = [&](int scanari) { return Asteapta([&] { return app_.Scanari() >= scanari && !app_.ScanareInCurs(); }, 20000); };
    std::wstring altfel = rad;  // a second letter of the same drive
    CharUpperBuffW(altfel.data(), static_cast<DWORD>(altfel.size()));
    const auto DeLaCapat = [&](std::size_t limita) {
        app_.ProbaCautare({}, 0);
        app_.ProbaCautare({rad, altfel}, limita);
    };
    const unsigned intrebari = fs::IntrebariReale();
    const auto Nu = [&](bool ok, const char* ce) {
        if (!ok) rele.push_back(ce);
    };
    ui::Actiune stop, scoate;
    stop.ce = ui::Ce::OpresteScanarea;
    scoate.ce = ui::Ce::StergeDosar;
    scoate.index = 0;

    int n = app_.Scanari();
    DeLaCapat(200000);
    app_.CautaTot();
    Nu(Gata(n + 1) && Apar(L"ABG"), "the drive's games are not all shown");
    Nu(app_.UltimaScanare().discuri.size() == 1, "a drive with two letters is walked twice");
    std::vector<std::uint8_t> b;
    std::vector<app::Joc> scrise;
    Nu(fs::CitesteFisier(app_.FisierCache(), b, 1u << 20, &e) &&
           app::DinJson(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), scrise) && scrise.size() == 3,
       "the list was not saved");

    n = app_.Scanari();
    app_.CautaTot();
    app_.AdaugaDosar(rad + L"\\A");
    Nu(app_.OprireCeruta(), "a folder added while the drives are walked waits for them");
    Nu(Gata(n + 2) && Apar(L"ABG"), "the games are not all shown after a folder was added");

    // Stop, then a folder: the folder is searched, the drives are not walked again. If the walk was faster than Stop, once more
    const std::wstring sablon = i18n::T(i18n::Text::LibraryStopped), inceput = sablon.substr(0, sablon.find(L'{'));
    bool oprit = false;
    for (int i = 0; i < 5 && !oprit; ++i) {
        DeLaCapat(200000);
        date.mesaj.clear();
        n = app_.Scanari();
        app_.CautaTot();
        app_.Executa(stop);
        app_.AdaugaDosar(rad + L"\\B");
        oprit = Gata(n + 2) && date.mesaj.rfind(inceput, 0) == 0 && app_.Scanari() == n + 2;
    }
    Nu(oprit, "Stop does not end everything");
    // what the status line says is still true in the other language, and is said in it
    const i18n::Limba limba = i18n::Curenta();
    ui::Actiune alta;
    alta.ce = ui::Ce::Limba;
    for (const i18n::Limba l : i18n::kLimbi) {
        alta.limba = l;
        app_.Executa(alta);
        const std::wstring in = i18n::T(i18n::Text::LibraryStopped, l);
        Nu(!oprit || date.mesaj.rfind(in.substr(0, in.find(L'{')), 0) == 0, "the status line loses its message with the language");
    }
    alta.limba = limba;
    app_.Executa(alta);

    // a game only the drive's walk finds, in a folder that is added and then removed: it goes with the folder
    DeLaCapat(200000);
    n = app_.Scanari();
    app_.CautaTot();
    Nu(Gata(n + 1) && Apar(L"ABG"), "the drive's games are not all shown the second time");
    // what the next start would read: the folders of the library and the removed ones
    using Dosare = std::vector<std::wstring>;
    const auto Arata = [&](const Dosare& dosare) {  // the folders on the screen, by whose places "Remove" goes
        Dosare r;
        for (const std::wstring& d : date.dosare) r.push_back(fs::CaleCompleta(d));
        return r == dosare;
    };
    const auto Salvate = [&](const Dosare& dosare, const Dosare& excluse) {
        app::Setari s;
        return Exista(app_.FisierSetari()) && app::Incarca(app_.FisierSetari(), s) == app::StareSetari::Citite && s.dosare == dosare && s.excluse == excluse && Arata(dosare);
    };
    const std::wstring adanc = rad + L"\\C";
    app_.AdaugaDosar(adanc);
    Nu(Gata(n + 2) && Apar(L"ABG"), "a game of a drive is lost when its folder is added");
    Nu(app_.Scanari() == n + 2, "the drives are walked again for any folder");
    Nu(Salvate({adanc}, {}), "the added folder was not saved");
    app_.Executa(scoate);
    Nu(Gata(n + 3) && Apar(L"AB"), "a game stays after its folder was removed");
    Nu(Salvate({}, {adanc}), "the removed folder was not saved");
    // removed by mistake: everything comes back, the drives are walked once more for it. By another way to the folder, which only the search can know
    app_.AdaugaDosar(rad + L"\\.\\C");
    Nu(Gata(n + 5) && Apar(L"ABG"), "a game does not come back with its folder");
    Nu(Salvate({adanc}, {}), "the folder added again was not saved, or is still a removed one");
    // the same while the drives are walked without it, however far that walk has come
    app_.Executa(scoate);
    Nu(Gata(n + 6) && Apar(L"AB"), "a game stays after its folder was removed again");
    app_.CautaTot();
    app_.AdaugaDosar(adanc);
    Nu(Gata(n + 9) && Apar(L"ABG"), "a game does not come back with its folder, added while the drives are walked");
    // the same folder a second time, by another way: both stay, and the game is there while one of them is
    const std::wstring altDrum = rad + L"\\.\\C";
    n = app_.Scanari();
    app_.AdaugaDosar(altDrum);
    Nu(Gata(n + 1) && Apar(L"ABG") && Arata({adanc, adanc}), "a folder put twice, by two ways, is taken off by itself");
    // one of the two removed, and Stop before the search knew again that they are the same folder: the last search knew it
    app_.ProbaCautare({rad, altfel}, 200000, 0);
    app_.Executa(scoate);
    Nu(Gata(n + 2) && app_.UltimaScanare().neintrebate && Apar(L"ABG"), "a game goes with one of the two ways to its folder, when the search is stopped at once");
    app_.ProbaCautare({rad, altfel}, 200000);
    app_.CautaIar();
    Nu(Gata(n + 3) && Apar(L"ABG") && Salvate({adanc}, {}), "a game goes with one of the two ways to its folder");
    app_.Executa(scoate);
    Nu(Gata(n + 4) && Apar(L"AB") && Salvate({}, {adanc}), "a game stays after both ways to its folder were removed");
    // added and taken out again before the search has ended: nothing comes back, so the drives are not walked for it
    app_.AdaugaDosar(adanc);
    app_.Executa(scoate);
    Nu(Gata(n + 6) && app_.Scanari() == n + 6 && Apar(L"AB"), "the drives are walked again for a folder that was taken out at once");
    // back for good (its search, then the drives); the next folder is only a folder
    app_.AdaugaDosar(adanc);
    Nu(Gata(n + 8) && Apar(L"ABG"), "a game does not come back with its folder, the second time");
    app_.AdaugaDosar(rad + L"\\A");
    Nu(Gata(n + 9) && app_.Scanari() == n + 9 && Apar(L"ABG"), "the drives are walked again for a folder that has nothing to do with them");
    // the launcher closes while it searches: the search ends at once, and the list it would leave is not taken
    const bool cuSha = Asteapta([&] { return !date.sha256.empty(); }, 15000);  // that thread listens to the same sign
    app_.ProbaInchidere(true);
    app_.CautaTot();
    Nu(cuSha && Gata(n + 10) && app_.UltimaScanare().oprita && !app_.UltimaScanare().opritaDeUtilizator && Apar(L"ABG"), "closing does not end the search");
    app_.ProbaInchidere(false);
    // it ended before it could ask again about the games shown: the next one does, although it is a whole search of the folders
    for (app::Joc& j : date.jocuri) j.cheie = L"before " + j.cheie;
    app_.CautaIar();
    Nu(Gata(n + 11) && Apar(L"ABG") && std::none_of(date.jocuri.begin(), date.jocuri.end(), [](const app::Joc& j) { return j.cheie.rfind(L"before ", 0) == 0; }),
       "the games shown are not asked about after a search that was cut");
    DeLaCapat(200000);
    app_.CautaTot();
    Nu(Gata(n + 12) && Apar(L"ABG"), "the drive's games are not all shown the third time");
    aleOmuluiLaFel_ = aleOmuluiLaFel_ && FisiereleOmului() == aleOmului_;

    // the folder limit, reached after the first game. As if another disk had taken the drive's letter since the launcher last ran: the games shown are
    // asked about again, or the one that is found now would be there twice
    for (app::Joc& j : date.jocuri) j.cheie = L"before " + j.cheie;
    DeLaCapat(4);
    n = app_.Scanari();
    app_.CautaTot();
    Nu(Gata(n + 1) && Apar(L"ABG") && app_.UltimaScanare().exe > 0 && !app_.UltimaScanare().limite.empty(), "a game is there twice after the folder limit");
    // reached at once: said, the list kept, and the message goes with the next search
    DeLaCapat(1);
    n = app_.Scanari();
    app_.CautaTot();
    const auto Incape = [&](const std::wstring& m) { return app_.Ui().IncapeMesaj(m); };
    Nu(Gata(n + 1) && Apar(L"ABG") && !date.mesaj.empty() && date.mesaj == app::MesajLimita({rad}, Incape) && Incape(date.mesaj), "the folder limit is not said");
    app_.ProbaCautare({rad}, 200000);
    app_.CautaIar();
    Nu(Gata(n + 2) && date.mesaj.empty(), "the message about the folder limit stays after a new search");
    // a name too long for the status line is shortened, so that the advice after it is read. (No such folder: a limit of 0 comes before it is looked for)
    const std::wstring lung = rad + L"\\" + std::wstring(60, L'W');
    app_.ProbaCautare({lung}, 0);
    app_.CautaTot();
    Nu(Gata(n + 3) && Apar(L"ABG") && Incape(date.mesaj) && date.mesaj == app::MesajLimita({lung}, Incape) && date.mesaj.find(L'…') != std::wstring::npos,
       "a long name is not shortened");
    // a game put in a folder of the library while the launcher is open: "Add a folder", with the same folder, finds it
    const std::wstring iar = rad + L"\\E";
    const auto EAcolo = [&] { return std::any_of(date.jocuri.begin(), date.jocuri.end(), [](const app::Joc& j) { return j.nume == L"E"; }); };
    DeLaCapat(200000);
    n = app_.Scanari();
    bool pus = fs::CreeazaDosare(iar, &e);
    app_.AdaugaDosar(iar);
    pus = pus && Gata(n + 1) && !EAcolo() && fs::ScrieFisier(iar + L"\\E.exe", exe.data(), exe.size(), &e) && fs::ScrieFisier(iar + L"\\main.pak", "", 0, &e);
    app_.AdaugaDosar(iar);
    Nu(pus && Gata(n + 2) && EAcolo() && Arata({iar}), "a folder added a second time is not searched again");
    Nu(fs::IntrebariReale() == intrebari, "the window's thread opens folders: it would wait for a disk that sleeps");

    app_.ProbaCautare({}, 0);
    date.jocuri = inainte;
    fs::StergeArbore(rad, &e);
    std::string d = "a folder in the place of a drive: added, removed, stopped, and its limit reached, through the window";
    for (const std::string& r : rele) d += " · " + r;
    Adauga("lib.wiring", rele.empty(), c.Ms(), d);
}

// the version card's SHA-256 is the running file's own
void Selftest::Fisa() {
    Ceas c;
    const bool gata = Asteapta([&] { return !app_.Ui().date().sha256.empty(); }, 15000);
    const std::string arata = json::Utf8(app_.Ui().date().sha256), real = ShaFisier(loc_.exe);
    const bool ok = gata && !real.empty() && arata == real;
    Adauga("ui.card_sha256", ok, c.Ms(), ok ? "the version card shows the exe's own SHA-256" : "card: " + arata + " · file: " + real);
}

// The version card's DirectX: asked only once that page is open, an answer comes, it is not under what the window draws at, and it is what dxdiag says, where
// TEST_AUTOMAT.cmd has run it. What the question leaves behind in the memory is written too: it stays for as long as the launcher is open
void Selftest::FisaDirectX() {
    Ceas c;
    const ui::Date& date = app_.Ui().date();
    const bool nuInainte = !date.directxGata;
    const double inainte = MemorieMb(false);
    app_.Ui().ArataPagina(ui::Pagina::Fisa);
    Cadru();
    const bool gata = Asteapta([&] { return date.directxGata; }, 15000);
    const std::int64_t ms = c.Ms();
    const double dupa = MemorieMb(false);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    Cadru();
    const gfx::DirectX d = date.directx;
    const gfx::Motor* const m = app_.MotorActiv();
    const bool ajunge = !m || m->Tip() != gfx::TipMotor::D3D11 || (d.versiune >= 11 && d.nivel >= m->Nivel());
    const std::string text = a_.sysinfo.empty() ? "" : win7::CitesteText(fs::CaleCompleta(a_.sysinfo) + L"\\dxdiag.txt");
    const win7::DxDiag dx = win7::CitesteDxDiag(text, json::Utf8(date.numePlaca));
    const bool laFel = d.versiune == 0 || win7::AcelasiDirectX(d, dx);  // none answered: right only where the window has no Direct3D 11 either (`ajunge`)
    std::string s = F("the card: DirectX %d (%s), asked in %lld ms, %+.1f MB", d.versiune, json::Utf8(gfx::TextNivel(d.nivel)).c_str(), static_cast<long long>(ms), dupa - inainte);
    s += dx.versiune ? F(" · dxdiag: DirectX %d, the driver %d, %s", dx.versiune, dx.ddi, dx.nivel ? json::Utf8(gfx::TextNivel(dx.nivel)).c_str() : "no feature levels")
                     : std::string(" · not compared: there is no dxdiag.txt");
    const bool usor = dupa - inainte < 12;  // asked in the launcher itself it was 23 MB; in a process apart, none of the driver's stays
    if (!nuInainte) s += " · it was asked before the page was open";
    if (!gata) s += " · no answer in 15 s";
    if (!usor) s += " · too much of it stays in the launcher";
    Adauga("ui.card_directx", nuInainte && gata && ajunge && laFel && usor, ms, s);
}

// ui: screenshots of the real window: Classic and Modern (when the card allows it) x English and Romanian x every page
void Selftest::Capturi() {
    Ceas c;
    const ui::Placa& placa = app_.Ui().date().placa;
    const int dpi = static_cast<int>(std::lround(app_.Scara() * 100.0f));
    int bune = 0, total = 0;
    std::string eroare;
    for (const i18n::Limba lb : i18n::kLimbi) {
        Limba(lb);
        for (const bool modern : {false, true}) {
            if (modern && !ui::ModernPermis(placa)) continue;  // Modern needs Direct3D 11 at 11_0: ui.graphics_mode says so
            Mod(modern ? app::ModGrafic::Modern : app::ModGrafic::Classic);
            struct Vedere {
                const wchar_t* nume;
                ui::Pagina pagina;
                int cum;  // 0 as opened, 1 scrolled to the end, 2 the graphics mode menu open, 3 + n DialogMostra(n)
            };
            const Vedere vederi[] = {{L"library", ui::Pagina::Biblioteca, 0}, {L"settings", ui::Pagina::Setari, 0},
                                     {L"card", ui::Pagina::Fisa, 0},          {L"card_end", ui::Pagina::Fisa, 1},
                                     {L"menu", ui::Pagina::Biblioteca, 2},    {L"update", ui::Pagina::Setari, 3},
                                     {L"update_refused", ui::Pagina::Setari, 4}, {L"path_too_long", ui::Pagina::Biblioteca, 6}};
            for (const Vedere& v : vederi) {
                ++total;
                app_.Ui().ArataPagina(v.pagina);
                Tasta(VK_HOME);
                bool ok = Cadru();
                if (v.cum == 1) {
                    Tasta(VK_END);
                    ok = ok && Cadru();
                }
                if (v.cum == 2) ok = ok && Click(Id::ButonMod, 0) && app_.Ui().MeniuDeschis();
                if (v.cum >= 3) app_.Ui().ArataDialog(DialogMostra(v.cum - 3));
                app_.TextUi().GolesteTaiate();
                ok = ok && Cadru();
                ++cadreFereastra_;
                for (const std::wstring& t : app_.TextUi().Taiate())
                    if (taiate_.size() < 8) taiate_.push_back(F("%s %s %d%% %ls: ", modern ? "modern" : "classic", i18n::Cod(lb), dpi, v.nume) + json::Utf8(t));
                const std::wstring nume = std::wstring(modern ? L"modern_" : L"classic_") + std::to_wstring(dpi) + L"_" +
                                          json::Utf16(i18n::Cod(lb)) + L"_" + v.nume + L".png";
                std::string e;
                if (ok && SalveazaCaptura(nume, &e)) ++bune;
                else if (eroare.empty()) eroare = json::Utf8(nume) + (ok ? ": " + e : ": the frame could not be drawn");
                if (v.cum == 2 || v.cum >= 3) Tasta(VK_ESCAPE);  // the menu, the update window
                if (v.cum == 1) Tasta(VK_HOME);
            }
        }
    }
    Limba(i18n::Limba::En);
    Mod(app::ModGrafic::Auto);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    std::string d = F("%d of %d screenshots of the window saved", bune, total);
    if (!ui::ModernPermis(placa)) d += " (Classic only: this card has no Direct3D 11 at 11_0)";
    if (!eroare.empty()) d += " · " + eroare;
    Adauga("ui.shots", bune == total && total > 0, c.Ms(), d);
}

// ui: the graphics mode changes at once, without a restart; Auto follows the rule
void Selftest::ModGrafic() {
    Ceas c;
    const ui::Placa& placa = app_.Ui().date().placa;
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    gfx::Imagine clasic, modern;
    Mod(app::ModGrafic::Classic);
    bool ok = Cadru();
    clasic = img_;
    Mod(app::ModGrafic::Modern);
    ok = ok && Cadru();
    modern = img_;
    const bool eModern = app_.Ui().Modern();
    Mod(app::ModGrafic::Auto);
    ok = ok && Cadru();
    const bool autoModern = app_.Ui().Modern();
    const gfx::Diferenta dif = gfx::Compara(clasic, modern, 8);
    const double procent = clasic.pixeli.empty() ? 0 : 100.0 * static_cast<double>(dif.pixeliPestePrag) / static_cast<double>(clasic.pixeli.size());
    std::string d;
    if (ui::ModernPermis(placa)) {
        ok = ok && eModern && procent > 5.0;  // the two looks really differ, in the same window, without a restart
        d = F("Classic -> Modern without a restart (%.1f%% of the pixels changed)", procent);
    } else {
        ok = ok && !eModern && dif.maxima == 0;  // Modern chosen on a card that cannot: Classic is drawn
        d = "Modern needs Direct3D 11 at 11_0: chosen, it is drawn as Classic (as it should)";
    }
    const bool autoAsteptat = ui::EsteModern(app::ModGrafic::Auto, placa);
    ok = ok && autoModern == autoAsteptat && ui::ModernRecomandat(placa) == autoAsteptat;
    d += F(" · Auto chose Aero %s", autoModern ? "Modern" : "Classic");
    if (!autoModern && ui::ModernPermis(placa)) d += placa.software ? " (software renderer)" : " (less than 2 GB of video memory)";
    Adauga("ui.graphics_mode", ok, c.Ms(), d);
}

// ui.no_clipped_text: the window's own frames, plus every page laid out at 100/125/150/200% in the smallest and the usual size,
// as opened, with the menu open and scrolled to the end, in both looks and both languages, with this PC's real data
void Selftest::TextTaiat() {
    Ceas c;
    const float scari[] = {1.0f, 1.25f, 1.5f, 2.0f};
    const ui::Placa& placa = app_.Ui().date().placa;
    int cadre = 0;
    std::vector<std::string> taiate = taiate_;
    for (const i18n::Limba lb : i18n::kLimbi) {
        Limba(lb);
        for (const bool modern : {false, true}) {
            if (modern && !ui::ModernPermis(placa)) continue;
            Mod(modern ? app::ModGrafic::Modern : app::ModGrafic::Classic);
            for (const float s : scari)
                for (int marime = 0; marime < 2; ++marime)
                    for (int p = 0; p < 3; ++p)
                        // 0 as opened, 1 menu open, 2 scrolled to the end, 3 the update window, 4 the same scrolled to its end,
                        // 5 a message, another one on each page (the damaged package, the interrupted update, the long path)
                        for (int varianta = 0; varianta < 6; ++varianta) {
                            const int w = static_cast<int>((marime ? 1100 : 800) * s), h = static_cast<int>((marime ? 700 : 540) * s);
                            app_.Ui().ArataPagina(static_cast<ui::Pagina>(p));
                            Tasta(VK_HOME);
                            Aseaza(w, h, s);
                            if (varianta == 1) Click(Id::ButonMod, 0);
                            if (varianta >= 3) app_.Ui().ArataDialog(DialogMostra(varianta == 5 ? p + 1 : 0));
                            if (varianta == 2 || varianta == 4) {
                                if (varianta == 4) Aseaza(w, h, s);  // laid out once: now the window knows how tall it is
                                Tasta(VK_END);
                                Aseaza(w, h, s);
                            }
                            app_.TextUi().GolesteTaiate();
                            Aseaza(w, h, s);
                            ++cadre;
                            for (const std::wstring& t : app_.TextUi().Taiate())
                                if (taiate.size() < 8)
                                    taiate.push_back(F("%s %s %d%% %dx%d page %d variant %d: ", modern ? "modern" : "classic", i18n::Cod(lb),
                                                       static_cast<int>(s * 100), w, h, p, varianta) +
                                                     json::Utf8(t));
                            if (app_.Ui().MeniuDeschis() || app_.Ui().DialogDeschis()) Tasta(VK_ESCAPE);
                            Tasta(VK_HOME);
                        }
        }
    }
    app_.TextUi().GolesteTaiate();
    Limba(i18n::Limba::En);
    Mod(app::ModGrafic::Auto);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    Cadru();  // back to the window's own size
    std::string d = F("%d window frames + %d layouts, %zu clipped texts", cadreFereastra_, cadre, taiate.size());
    for (const std::string& t : taiate) d += " · " + t;
    Adauga("ui.no_clipped_text", taiate.empty() && cadre > 0, c.Ms(), d);
}

// ui.icon: the launcher's and the updater's files carry the icon in every size (what Explorer, the shortcut and "<exe>,0" show), and the
// window has it for the title bar and the taskbar, at this monitor's scale
void Selftest::Iconita() {
    Ceas c;
    const std::vector<int> toate = {16, 20, 24, 32, 40, 48, 64, 256};
    const HMODULE u = LoadLibraryExW((loc_.dosarExe + L"\\AeroUpdater.exe").c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    const std::vector<int> lansator = iconita::Marimi(GetModuleHandleW(nullptr)), updater = u ? iconita::Marimi(u) : std::vector<int>();
    if (u) FreeLibrary(u);
    const auto latime = [&](WPARAM care) {
        const auto i = reinterpret_cast<HICON>(SendMessageW(app_.Fereastra(), WM_GETICON, care, 0));
        ICONINFO ii{};
        BITMAP b{};
        if (!i || !GetIconInfo(i, &ii)) return 0;
        if (ii.hbmColor) {
            GetObjectW(ii.hbmColor, sizeof b, &b);
            DeleteObject(ii.hbmColor);
        }
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
        return static_cast<int>(b.bmWidth);
    };
    const int dpi = static_cast<int>(app_.Dpi()), mare = latime(ICON_BIG), mica = latime(ICON_SMALL);
    const bool ok = lansator == toate && updater == toate && mare == MulDiv(32, dpi, 96) && mica == MulDiv(16, dpi, 96);
    Adauga("ui.icon", ok, c.Ms(),
           F("launcher: %zu of %zu sizes · updater: %zu · window at %d dpi: %d and %d px", lansator.size(), toate.size(), updater.size(), dpi, mare, mica));
}

// gfx: the same frame drawn by Direct3D 11, Direct3D 9 and the software engine (off-screen) is the same picture as the
// software rasterizer's (Classic: the look every engine must draw)
void Selftest::Gfx() {
    app_.Ui().ArataPagina(ui::Pagina::Fisa);  // the page with the most text
    Mod(app::ModGrafic::Classic);
    const int w = static_cast<int>(1100 * app_.Scara()), h = static_cast<int>(700 * app_.Scara());
    Aseaza(w, h, app_.Scara());
    gfx::Imagine ref;
    gfx::Rasterizeaza(app_.Lista(), app_.AtlasUi(), ref);
    struct Cand {
        const char* nume;
        gfx::TipMotor tip;
        int prag;
        double procentMax;  // edges may land a pixel apart where a GPU rounds differently: a few pixels, a little
    };
    const Cand motoare[] = {{"gfx.d3d11", gfx::TipMotor::D3D11, 3, 0.2}, {"gfx.d3d9", gfx::TipMotor::D3D9, 3, 0.5},
                            {"gfx.software", gfx::TipMotor::Software, 0, 0.0}};
    std::optional<MotorPornit> d3d11;
    for (const Cand& m : motoare) {
        Ceas c;
        gfx::OptiuniMotor o;  // off-screen: the window keeps its own engine
        o.latime = w;
        o.inaltime = h;
        std::string e;
        std::unique_ptr<gfx::Motor> motor = gfx::CreeazaMotor(m.tip, o, &e);
        if (!motor) {
            QUERY_USER_NOTIFICATION_STATE stare{};
            if (FAILED(SHQueryUserNotificationState(&stare))) stare = {};
            if (EcranulLaUnJoc(m.tip, e, static_cast<int>(stare)))
                Sari(m.nume, {"a full-screen game holds the screen, so Direct3D 9 gives no device (0x88760868): not compared",
                              "un joc pe tot ecranul ține ecranul, deci Direct3D 9 nu dă dispozitiv (0x88760868): necomparat"});
            else Adauga(m.nume, false, c.Ms(), std::string(gfx::Nume(m.tip)) + " did not start: " + e);
            continue;
        }
        if (m.tip == gfx::TipMotor::D3D11) d3d11 = MotorPornit{m.tip, motor->Nivel(), motor->PlacaSoftware()};
        gfx::Imagine img;
        const bool desenat = motor->Deseneaza(app_.Lista(), &img);
        const gfx::Diferenta d = gfx::Compara(img, ref, m.prag);
        const double procent = ref.pixeli.empty() ? 100.0 : 100.0 * static_cast<double>(d.pixeliPestePrag) / static_cast<double>(ref.pixeli.size());
        const bool ok = desenat && d.aceeasiMarime && procent <= m.procentMax && (m.prag > 0 || d.maxima == 0);
        Adauga(m.nume, ok, c.Ms(),
               F("%s vs the software rasterizer, %dx%d: largest channel difference %d, %.3f%% of pixels over %d (limit %.1f%%)",
                 gfx::Nume(m.tip), w, h, d.maxima, procent, m.prag, m.procentMax));
    }
    const Ceas cw;
    const gfx::Motor* al = app_.MotorActiv();
    const MotorPornit fereastra = al ? MotorPornit{al->Tip(), al->Nivel(), al->PlacaSoftware()} : MotorPornit{};
    const auto Spune = [](const MotorPornit& m) { return m.tip == gfx::TipMotor::D3D11 ? F("%s at %x", gfx::Nume(m.tip), static_cast<unsigned>(m.nivel)) : std::string(gfx::Nume(m.tip)); };
    Adauga("gfx.window", al && FereastraPeCelMaiBun(fereastra, d3d11), cw.Ms(),
           "the window: " + Spune(fereastra) + " · off-screen: " + (d3d11 ? Spune(*d3d11) + (d3d11->software ? " (software)" : "") : std::string("no Direct3D 11")));
    // gfx.fallback: the window's engine starts and draws nothing (no video memory left beside a game, a broken driver): within a few frames another one draws it
    if (fereastra.tip == gfx::TipMotor::Software) {
        Sari("gfx.fallback", {"the processor draws the window: there is nothing to fall back to", "procesorul desenează fereastra: nu are pe ce să cadă"});
    } else {
        const Ceas cf;
        app_.ProbaMotor(fereastra.tip);
        int cadre = 1;
        while (!app_.Cadru() && cadre < 6) ++cadre;
        const gfx::Motor* altul = app_.MotorActiv();
        const bool cazut = altul && altul->Tip() != fereastra.tip;
        const std::string pe = altul ? gfx::Nume(altul->Tip()) : "nothing";
        app_.ProbaMotor(std::nullopt);
        SendMessageW(app_.Fereastra(), WM_DISPLAYCHANGE, 32, 0);  // the screen has changed: the card may be back, and the window has its engine again
        const bool desenat = app_.Cadru(), inapoi = desenat && app_.MotorActiv() && app_.MotorActiv()->Tip() == fereastra.tip;
        if (!inapoi) app_.FaraVsync(false);  // for the checks after this one
        Adauga("gfx.fallback", cazut && inapoi, cf.Ms(),
               F("%s that draws nothing: the window was drawn by %s, after %d frames; once the screen has changed, by its own engine again: %s", gfx::Nume(fereastra.tip), pe.c_str(), cadre,
                 inapoi ? "yes" : "NO"));
    }
    Mod(app::ModGrafic::Auto);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    Cadru();
}

// mem: the whole interface, 60 times (pages, both looks, both languages): the memory at the end < the lowest it was before + 5 MB.
// the private memory falls by tens of MB during the first cycles (what the screenshots before left is released), so a start
// taken right after the warm-up let a leak of up to ~57 MB through. Now: 10 warm-up cycles, then a sample every 10; the 60 are counted
// from the last fall, and the end is compared with the lowest sample before it, so a fall cannot hide a rise (a leak of 0.1 MB per cycle already fails).
void Selftest::Memorie() {
    Ceas c;
    int nedesenate = 0, amanate = 0;
    auto ciclu = [&](int i) {
        Mod(i % 2 ? app::ModGrafic::Modern : app::ModGrafic::Classic);
        Limba(i % 2 ? i18n::Limba::Ro : i18n::Limba::En);
        for (int p = 0; p < 3; ++p) {
            app_.Ui().ArataPagina(static_cast<ui::Pagina>(p));
            if (!Cadru()) ++(app_.MotorActiv() && app_.MotorActiv()->Amanat() ? amanate : nedesenate);
        }
    };
    for (int i = 0; i < 10; ++i) ciclu(i);  // warm up: every glyph and layout, both looks, both languages
    std::vector<double> m{MemorieMb(false)};  // after the warm-up, then after every 10 cycles
    int cicluri = 0;
    while (mem::MaiTrebuie(m)) {
        ciclu(cicluri);
        if (++cicluri % 10 == 0) m.push_back(MemorieMb(false));
    }
    double baza = 0;
    const bool faraScurgere = mem::FaraScurgere(m, &baza);
    const mem::Ciclu cum = mem::CumE(faraScurgere, nedesenate, amanate);
    const double dupa = m.back();
    Limba(i18n::Limba::En);
    Mod(app::ModGrafic::Auto);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    Cadru();
    if (cum == mem::Ciclu::Sarit) {
        Sari("mem.cycle", {F("a full-screen game holds the screen: %d frames were put off, so the memory says nothing", amanate),
                           F("un joc pe tot ecranul ține ecranul: %d cadre au fost amânate, deci memoria nu spune nimic", amanate)});
        return;
    }
    std::string d = F("%d cycles after 10 to warm up; MB at the start and after every 10:", cicluri);
    for (const double x : m) d += F(" %.1f", x);
    d += F(" · the end %.1f %s the lowest before it %.1f + 5", dupa, faraScurgere ? "<" : ">=", baza);
    if (nedesenate || amanate) d += F(" · frames that were not drawn: %d, put off by a full-screen game: %d", nedesenate, amanate);
    Adauga("mem.cycle", cum == mem::Ciclu::Bun, c.Ms(), d);
}

// exe: the seven badges on tests\pe's samples (SelftestExe rebuilds the same bytes: there is no tests\ folder on the Windows 7 test
// PC), written to data\selftest_exe\ and read back from the file like a game's exe, then from memory; plus the launcher's own
// file. The folder is removed at the end.
void Selftest::Exe() {
    Ceas c;
    const std::wstring dosar = loc_.date + L"\\" + exe::kDosarMostre;
    std::string e;
    facute_.push_back(dosar);
    fs::StergeArbore(dosar, &e);
    const bool creat = fs::CreeazaDosare(dosar, &e);
    std::vector<std::string> rele;
    std::string bune;
    for (const exe::Mostra& m : exe::Mostre()) {
        const std::wstring f = dosar + L"\\" + json::Utf16(m.nume);
        const bool scris = creat && fs::ScrieFisier(f, m.date.data(), m.date.size(), &e);
        const pe::Rezultat din = scris ? pe::SondeazaFisier(f) : pe::Rezultat{};
        const pe::Rezultat mem = pe::Sondeaza(m.date.data(), m.date.size());
        if (!scris)
            rele.push_back(std::string(m.nume) + ": could not be written (" + e + ")");
        else if (din.tip != m.asteptat || mem.tip != m.asteptat || din.format != mem.format || din.masina != mem.masina ||
                 din.importuri != mem.importuri)
            rele.push_back(F("%s: %s from the file, %s from memory (expected %s)", m.nume, pe::Nume(din.tip), pe::Nume(mem.tip), pe::Nume(m.asteptat)));
        else
            bune += std::string(bune.empty() ? "" : ", ") + pe::Nume(m.asteptat);
    }
    fs::StergeArbore(dosar, &e);
    const bool curat = !Exista(dosar);
    std::string d = rele.empty() ? "the same badges as tools/exe_probe.py: " + bune : "";
    for (const std::string& r : rele) d += (d.empty() ? "" : " · ") + r;
    if (!curat) d += " · data\\selftest_exe was left behind";
    Adauga("exe.badges", rele.empty() && curat, c.Ms(), d);

    // the launcher's own file: 64-bit in the x64 build, 32-bit in the x86 one
    Ceas c2;
    const pe::Rezultat eu = pe::SondeazaFisier(loc_.exe);
    const pe::Tip asteptat = sizeof(void*) == 8 ? pe::Tip::Biti64 : pe::Tip::Biti32;
    Adauga("exe.self", eu.tip == asteptat && !eu.dotnet && eu.subsistemVersiune == "6.1", c2.Ms(),  // 6.1 = Windows 7: a higher one, and it would not start there
           F(AERO_EXE ": %s, %s, needs Windows %s (expected %s)", pe::Nume(eu.tip), eu.format.c_str(), eu.subsistemVersiune.c_str(),
             pe::Nume(asteptat)));
}

// net: no internet (the Windows 7 test PC has none). The real online check, on a thread of its own like the window's, against a
// closed port of this PC (https://127.0.0.1:1/: nothing leaves the PC, on any PC): it gives up in seconds, the window keeps drawing
// meanwhile, the window's words for it are a plain sentence (no error code), and nothing is left in the download folder.
void Selftest::Net() {
    Ceas c;
    const std::wstring dosar = loc_.date + L"\\" + kDosarRetea;
    std::string e;
    facute_.push_back(dosar);
    fs::StergeArbore(dosar, &e);
    update::Anulare anulare;
    update::CerereOnline cer;
    cer.feed = L"https://127.0.0.1:1/latest-stable.json";
    cer.prefix = update::PrefixOficial();
    cer.descarca = true;
    cer.arch = json::Utf8(build::Arch());
    const build::Version v = build::Ver();
    cer.build = v.build;
    cer.rev = v.rev;
    cer.loc = {loc_.dosarExe, dosar};
    cer.cheie = update::CheiaDeIncredere();
    cer.anulare = &anulare;
    std::atomic<bool> gata{false};
    std::atomic<std::int64_t> msVerificare{-1};
    update::RezultatOnline r;
    std::thread t([&] {
        Ceas cv;
        r = update::VerificaOnline(cer);
        msVerificare = cv.Ms();
        gata = true;
    });
    std::int64_t golMax = 0;
    int ture = 0, cadre = 0;
    Ceas ultim;
    do {
        app_.Pompeaza();
        ++ture;
        if (app_.Cadru()) ++cadre;
        golMax = std::max(golMax, ultim.Ms());
        ultim = Ceas();
    } while (!gata && c.Ms() < 40000);
    if (!gata) anulare.Opreste();  // stuck: stop it, so the test ends (and says so)
    t.join();
    const std::int64_t ms = msVerificare.load();

    const bool stare = r.stare == update::StareOnline::FaraConexiune || r.stare == update::StareOnline::FaraTls;
    // where it stopped and Windows' code, and the winhttp.dll that answered (Windows 7: 6.1.7601.23375 or newer has KB3140245's
    // TLS 1.2): "feed:set_option" = TLS 1.2 refused, "feed:send" = TLS 1.2 accepted and the closed port answered.
    // On Windows 7 the window's message says which one it is (update::SuportTlsWin7), exactly as the person would see it.
    const std::string winhttp = json::Utf8(VersiuneDllSistem(L"winhttp.dll"));
    const std::wstring mesaj = ui::MesajOnline(r, true, winhttp);
    const bool clar = !mesaj.empty() && mesaj.find(L"error") == std::wstring::npos && mesaj.find(L"0x") == std::wstring::npos &&
                      (r.detaliu.empty() || mesaj.find(json::Utf16(r.detaliu)) == std::wstring::npos);
    const bool nimic = !AreFisiere(dosar);  // nothing downloaded, nothing half-written
    Adauga("net.offline", stare && update::OpritaDeRetea(r.unde) && ms >= 0 && ms <= 16000 && clar && nimic, c.Ms(),
           F("the check gave up in %lld ms (limit 16000): %s at %s, Windows error %u · winhttp.dll %s · the window says \"%s\"%s", ms,
             r.stare == update::StareOnline::FaraConexiune ? "no connection" : r.stare == update::StareOnline::FaraTls ? "no secure connection" : "UNEXPECTED",
             r.unde.empty() ? "-" : r.unde.c_str(), static_cast<unsigned>(r.cod), winhttp.empty() ? "not read" : winhttp.c_str(),
             json::Utf8(mesaj).c_str(), nimic ? "" : " · a file was left in the download folder"));
    Adauga("net.window", FereastraVie(ture, cadre, golMax), c.Ms(),
           F("the window drew %d frames of %d while the check ran, the longest pause %lld ms (limit 250)", cadre, ture, golMax));

    // net.record: the last online check's record (update_check.json), built as the window builds it, written in this test's own
    // folder (never over a real one), read back, private (no '\' or '/', no user or PC name, under 1 KB), then deleted
    Ceas c3;
    const os::Decizie& dw = app_.Ui().date().windows;
    const std::wstring win = dw.nume + (dw.build ? L", build " + std::to_wstring(dw.build) : std::wstring());
    const update::UltimaVerificare u = update::Inregistrare(r, update::OraLocala(), json::Utf8(win), winhttp, json::Utf8(build::Label()),
                                                            std::string(build::Canal()));
    const std::string jr = update::ScrieJson(u);
    update::UltimaVerificare citit;
    const bool scris = fs::CreeazaDosare(dosar, &e) && update::Salveaza(dosar, u, &e);
    const bool inapoi = scris && update::Incarca(dosar, citit) && citit.ora == u.ora && citit.rezultat == u.rezultat &&
                        citit.pas == u.pas && citit.cod == u.cod && citit.winhttp == u.winhttp && citit.windows == u.windows;
    wchar_t pc[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD npc = MAX_COMPUTERNAME_LENGTH + 1;
    const std::string numePc = GetComputerNameW(pc, &npc) ? json::Utf8(pc) : std::string();
    wchar_t om[256] = {};
    const DWORD nom = GetEnvironmentVariableW(L"USERNAME", om, 256);
    const std::string numeOm = nom > 0 && nom < 256 ? json::Utf8(om) : std::string();
    const auto Contine = [&jr](const std::string& s) {
        if (s.size() < 3) return false;  // too short to tell from a word in the record
        std::string a = jr, b = s;
        for (char& ch : a) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (char& ch : b) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return a.find(b) != std::string::npos;
    };
    const bool privat = jr.find('\\') == std::string::npos && jr.find('/') == std::string::npos && !Contine(numePc) && !Contine(numeOm) &&
                        jr.size() < 1024;
    const bool complet = !u.ora.empty() && !u.rezultat.empty() && !u.pas.empty() && !u.windows.empty() && !u.winhttp.empty();
    const bool sters = scris && update::StergeUltimaVerificare(dosar, &e) &&
                       GetFileAttributesW(update::FisierUltimaVerificare(dosar).c_str()) == INVALID_FILE_ATTRIBUTES;
    fs::StergeArbore(dosar, &e);
    Adauga("net.record", scris && inapoi && privat && complet && sters, c3.Ms(),
           F("update_check.json: %zu bytes, %s, %s, %s, %s · %s | %s", jr.size(), scris ? "written" : "NOT WRITTEN",
             inapoi ? "read back the same" : "NOT READ BACK", privat ? "no path, no user or PC name" : "NOT PRIVATE",
             sters ? "deleted" : "NOT DELETED", complet ? "time, result, step, Windows, winhttp.dll" : "A FIELD IS EMPTY",
             (u.rezultat + " at " + u.pas).c_str()));
}

// upd.live (SelftestLive.h): what the live update test left in this folder. The broken package's check needs the local feed,
// which only the UpdateTest build accepts (the same rule as Aplicatie::FeedLocal); any other build: that check fails and says so.
void Selftest::UpdLive() {
    CerereLive c;
    c.loc = {loc_.dosarExe, loc_.date};
    c.setari = loc_.setari;
    c.biblioteca = loc_.biblioteca;
    c.eticheta = build::LabelA();
    const build::Version v = build::Ver();
    c.build = v.build;
    c.rev = v.rev;
    c.arch = json::Utf8(build::Arch());
    c.shaExe = ShaFisier(loc_.exe);
    c.cheie = update::CheiaDeIncredere();
#if defined(AERO_UPDATE_TEST)
    if (a_.updateFeed.rfind(L"http://127.0.0.1:", 0) == 0 && update::AdresaPermisa(a_.updateFeed, true)) c.feed = a_.updateFeed;
#endif
    for (VerificareUpdate& x : TesteLive(c)) Adauga(std::move(x.nume), x.ok, x.ms, std::move(x.detaliu));
}

// start: the window closes as when the user closes it, and the threads stop
void Selftest::Iesire() {
    Ceas c;
    app_.Inchide();
    const std::int64_t ms = c.Ms();
    Adauga("start.clean_exit", app_.Fereastra() == nullptr && ms <= 3000, ms, F("closed in %lld ms (limit 3000)", ms));
}

// fs.cleanup: the test library goes now (this run wrote it, and the last check that reads it has run); the other groups removed theirs
void Selftest::Curatenie() {
    std::string e, ramase;
    if (!bibliotecaTest_.empty()) {
        facute_.push_back(bibliotecaTest_);
        fs::StergeArbore(bibliotecaTest_, &e);
    }
    aleOmuluiLaFel_ = aleOmuluiLaFel_ && FisiereleOmului() == aleOmului_;  // before anything is deleted
    for (const std::wstring& f : {app_.FisierCache(), app_.FisierSetari()}) {
        facute_.push_back(f);
        if (aleOmuluiLaFel_) fs::StergeFisier(f, &e);
    }
    Adauga("fs.user_files", aleOmuluiLaFel_, 0,
           aleOmuluiLaFel_ ? "library.json and settings.json: not touched" : "library.json or settings.json was changed by the test");
    for (const std::wstring& d : facute_)
        if (Exista(d)) ramase += (ramase.empty() ? "" : ", ") + json::Utf8(d.substr(loc_.date.size() + 1));
    if (!ramase.empty()) ramase = "left behind in the data folder: " + ramase + (e.empty() ? "" : " (" + e + ")");
    Adauga("fs.cleanup", ramase.empty(), 0, ramase.empty() ? F("%zu test folders and files written and removed", facute_.size()) : ramase);
}

bool Selftest::ScrieRaport(double memStart, bool* toateOk) {
    // reg and fs are read last: everything the run did counts
    const reg::Contoare r = reg::Stare();
    Adauga("reg.zero", reg::Portabil() && r.apeluri == 0 && r.refuzate == 0, 0,
           F("portable: %s · launcher registry calls %llu · refused %llu (Windows' own file dialog keeps its last folder by itself; not counted)",
             reg::Portabil() ? "yes" : "NO", static_cast<unsigned long long>(r.apeluri), static_cast<unsigned long long>(r.refuzate)));
    const fs::Contoare f = fs::Stare();
    std::string d = F("%llu writes, %llu refused", static_cast<unsigned long long>(f.scrieri), static_cast<unsigned long long>(f.refuzate));
    if (f.refuzate) d += " · last refused: " + json::Utf8(f.ultimaRefuzata);
    Adauga("fs.inside", f.refuzate == 0, 0, d);
    // the folder this copy runs from: is there room in its path for an update (update/LimiteCai.h)? Longer = red, although the launcher
    // starts: updates cannot be installed there, and the window said so
    const update::LimiteCai lim = update::Limite();
    const update::VerdictCale cale = update::VerificaCaile(update::Loc{loc_.dosarExe, loc_.date});
    Adauga("fs.path_length", cale.ok, 0,
           F("program folder: %zu characters (limit %zu) · data folder: %zu (limit %zu)%s", loc_.dosarExe.size(), lim.radacina, loc_.date.size(),
             lim.date, cale.ok ? "" : " · path too long: updates cannot be installed here"));
    if (!a_.asteptat.empty()) Asteptari();  // last: what test_win7.json asks of every other check

    bool ok = !verificari_.empty();
    Valoare lista = Valoare::Lista();
    for (const Verificare& v : verificari_) {
        ok = ok && v.ok;
        Valoare x = Valoare::Obiect();
        x.Pune("name", Valoare::Text(v.nume));
        x.Pune("ok", Valoare::Bool(v.ok));
        if (v.sarit) x.Pune("skipped", Valoare::Bool(true));
        x.Pune("ms", Valoare::Intreg(v.ms));
        x.Pune("detail", Valoare::Text(v.detaliu));
        lista.Adauga(std::move(x));
    }
    Valoare capturi = Valoare::Lista();
    for (const std::string& s : fisiereCapturi_) capturi.Adauga(Valoare::Text(s));
    Valoare mem = Valoare::Obiect();
    mem.Pune("start", Valoare::Real(memStart));
    mem.Pune("end", Valoare::Real(MemorieMb(false)));
    mem.Pune("peak", Valoare::Real(MemorieMb(true)));

    Valoare v = Valoare::Obiect();
    v.Pune("ok", Valoare::Bool(ok));
    v.Pune("label", Valoare::Text(build::LabelA()));
    v.Pune("exe_sha256", Valoare::Text(ShaExe()));
    v.Pune("os", Valoare::Text(NumeOs(w_)));
    v.Pune("arch", Valoare::Text(json::Utf8(build::Arch())));
    v.Pune("started", Valoare::Text(IsoUtc(PornireProces())));
    v.Pune("duration_ms", Valoare::Intreg(MsDeLaPornire()));
    v.Pune("memory_mb", std::move(mem));
    if (Win7()) v.Pune("pc", Valoare::Text(pc_.Linie()));
    v.Pune("checks", std::move(lista));
    v.Pune("shots", std::move(capturi));
    const std::string s = json::Scrie(v, true) + "\n";
    std::string e;
    if (toateOk) *toateOk = ok;
    return fs::ScrieFisier(raport_, s.data(), s.size(), &e);
}

const Verificare* Selftest::Gaseste(const std::string& nume) const {
    for (const Verificare& v : verificari_)
        if (v.nume == nume) return &v;
    return nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------------
// The Windows 7 test PC's run. Every check has its detail twice (win7::Text): in English in the JSON report, in Romanian in the files read
// on that PC. The summary is shown on its console, so it is ASCII, and must fit in one photo.

// the PC line and the earlier runs: the last DA on this PC (the performance) and the last DA on any PC (the games, the PC change)
void Selftest::Istoric() {
    const gfx::Motor* m = app_.MotorActiv();
    const std::string windows = json::Utf8(w_.nume) + (Windows64() ? " x64" : " x86");
    pc_ = win7::CitestePc(a_.sysinfo.empty() ? L"" : fs::CaleCompleta(a_.sysinfo), m ? m->Placa() : L"", m ? m->MemorieVideo() : 0,
                          m && m->Tip() == gfx::TipMotor::D3D11 ? m->Nivel() : 0, windows);
    if (!fisierIstoric_.empty()) istoric_ = win7::CitesteIstoric(fisierIstoric_, &istoricNecitit_);
    if (istoricNecitit_)  // there are earlier runs, and nothing below can be compared with them
        Adauga("history.read", false, 0,
               win7::Text{"istoric.jsonl is there and could not be read (open in another program, or too big): today's run is compared with nothing",
                          "istoric.jsonl există și nu s-a putut citi (e deschis în alt program sau e prea mare): rularea de azi nu are cu ce se compara"});
    const std::string amprenta = pc_.Amprenta();
    for (auto it = istoric_.rbegin(); it != istoric_.rend(); ++it) {
        if (it->cod != 0 && it->cod != 3) continue;
        if (!bazaJocuri_) bazaJocuri_ = &*it;
        if (!baza_ && !it->perf.empty() && it->pc.Amprenta() == amprenta) baza_ = &*it;
    }
    if (bazaJocuri_ && bazaJocuri_->pc.Amprenta() != amprenta) {
        pcSchimbat_ = pc_.Schimbat(bazaJocuri_->pc);
        if (ui::ModernPermis(app_.Ui().date().placa))
            manualeAzi_.push_back("Launcher -> Mod grafic -> Aero Modern: arata bine pe placa asta, fara palpaieli si fara pete?");
    }
}

// worse than the last DA run on the same PC: more than `prag` (a fraction) AND more than `minim` (the measurement's own unit), so the
// noise of a tiny number (1 ms -> 2 ms is "+100%") never fails the test
win7::Text Selftest::MaiRau(const char* cheie, double acum, double prag, double minim, win7::Text* comparatie) {
    perf_[cheie] = acum;
    if (comparatie) *comparatie = {};
    if (!baza_) return {};
    const auto it = baza_->perf.find(cheie);
    if (it == baza_->perf.end() || it->second < 0) return {};
    const double vechi = it->second, dif = vechi > 0 ? (acum - vechi) / vechi : 0.0;
    const win7::Text b = win7::Baza(baza_, build::LabelA(), ShaExe());
    if (comparatie)
        *comparatie = {F(" (%+.0f%% compared with %s)", dif * 100.0, b.en.c_str()), F(" (%+.0f%% față de %s)", dif * 100.0, b.ro.c_str())};
    if (!(dif > prag && acum - vechi > minim)) return {};
    return {F(" · worse than %s: %.1f -> %.1f (%+.0f%%, limit +%.0f%%)", b.en.c_str(), vechi, acum, dif * 100.0, prag * 100.0),
            F(" · mai rău decât %s: %.1f -> %.1f (%+.0f%%, limita +%.0f%%)", b.ro.c_str(), vechi, acum, dif * 100.0, prag * 100.0)};
}

// perf.start: the launcher started 3 times (each a selftest that only times its start), the median
void Selftest::PerfPornire() {
    Ceas total;
    std::vector<std::int64_t> ms;
    win7::Text eroare;
    for (int i = 0; i < 3 && eroare.en.empty(); ++i) {
        const std::wstring rap = dosarPerf_ + L"\\pornire_" + std::to_wstring(i) + L".json";
        std::wstring linie = update::Argument(loc_.exe) + L" --portable --selftest --only perf.start --library " +
                             update::Argument(dosarPerf_ + L"\\gol") + L" --report " + update::Argument(rap) + L" --shots " +
                             update::Argument(dosarPerf_ + L"\\capturi");
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(loc_.exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, loc_.dosarExe.c_str(), &si, &pi)) {
            const DWORD er = GetLastError();
            eroare = {F("start %d could not begin (error %lu)", i + 1, er), F("pornirea %d nu a putut începe (eroarea %lu)", i + 1, er)};
            break;
        }
        CloseHandle(pi.hThread);
        const bool gata = Asteapta([&] { return WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0; }, 120000);
        DWORD cod = 9;
        GetExitCodeProcess(pi.hProcess, &cod);
        CloseHandle(pi.hProcess);
        Valoare r;
        std::int64_t m = -1;
        if (gata && json::Parseaza(win7::CitesteText(rap), r))
            if (const Valoare* c = r.Cauta("checks"); c && c->EsteLista())
                for (std::size_t k = 0; k < c->Marime(); ++k) {
                    std::string n;
                    if ((*c)[k].Text("name", n) && n == "start.time") (*c)[k].Intreg("ms", m);
                }
        if (m >= 0) ms.push_back(m);
        else if (gata) eroare = {F("start %d did not write its time (code %lu)", i + 1, cod), F("pornirea %d nu a scris timpul (cod %lu)", i + 1, cod)};
        else eroare = {F("start %d did not end in 2 minutes", i + 1), F("pornirea %d nu s-a terminat în 2 minute", i + 1)};
    }
    const std::int64_t limita = w_.build != 0 && w_.build < 10000 ? 6000 : 2000;
    if (ms.size() != 3) {
        Adauga("perf.start", false, total.Ms(), eroare);
        return;
    }
    std::vector<std::int64_t> s = ms;
    std::sort(s.begin(), s.end());
    win7::Text cmp;
    const win7::Text rau = MaiRau("start_ms", static_cast<double>(s[1]), 0.15, 100.0, &cmp);
    const win7::Text d =
        win7::Text{F("start to the first frame: %lld / %lld / %lld ms, median %lld ms (limit %lld)", ms[0], ms[1], ms[2], s[1], limita),
                   F("pornirea până la prima imagine: %lld / %lld / %lld ms, mediana %lld ms (limita %lld)", ms[0], ms[1], ms[2], s[1], limita)} + cmp;
    perfText_.push_back(d.ro);
    Adauga("perf.start", s[1] <= limita && rau.en.empty(), total.Ms(), d + rau);
}

// perf.frames: 20 s of the library, the version card, the graphics menu and the settings, drawn as fast as they can be (no
// waiting for the screen's refresh: what a frame really costs), in Auto's choice, in Aero Classic and, if the card can, Aero Modern
void Selftest::PerfCadre() {
    Ceas total;
    const ui::Placa placa = app_.Ui().date().placa;
    if (!app_.FaraVsync(true)) {
        app_.FaraVsync(false);
        Adauga("perf.frames", false, total.Ms(),
               win7::Text{"the graphics engine did not start without vsync", "motorul grafic nu a pornit fără vsync"});
        return;
    }
    struct ModMasurat {
        std::string nume;
        app::ModGrafic mod;
    };
    const bool autoModern = ui::EsteModern(app::ModGrafic::Auto, placa), modernPoate = ui::ModernRecomandat(placa);
    std::vector<ModMasurat> moduri = {{autoModern ? "Auto (Aero Modern)" : "Auto (Aero Classic)", app::ModGrafic::Auto},
                                      {"Aero Classic", app::ModGrafic::Classic}};
    if (modernPoate && !autoModern) moduri.push_back({"Aero Modern", app::ModGrafic::Modern});
    // "correct" only for the card, not for a window that has fallen to another engine
    const Verificare* const pe11 = Gaseste("gfx.window");
    if (!modernPoate) modernLinie_ = win7::DeCeFaraModern(ui::ModernPermis(placa), !pe11 || pe11->ok);
    const std::int64_t pe = 20000 / static_cast<std::int64_t>(moduri.size());
    LARGE_INTEGER fr{};
    QueryPerformanceFrequency(&fr);
    bool ok = true;
    double p95Auto = 0;
    win7::Text d;
    for (std::size_t i = 0; i < moduri.size(); ++i) {
        Mod(moduri[i].mod);
        app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
        Tasta(VK_HOME);
        std::vector<double> t;
        int deDouaOri = 0;
        Ceas c;
        for (int k = 0; c.Ms() < pe; ++k) {
            drum::Pas(app_, k);
            if (GetUpdateRect(app_.Fereastra(), nullptr, FALSE)) ++deDouaOri;  // Windows would ask for this frame too, and the time of two would be taken for one's
            LARGE_INTEGER a{}, b{};
            QueryPerformanceCounter(&a);
            app_.Pompeaza();
            const bool desenat = app_.Cadru();
            QueryPerformanceCounter(&b);
            if (desenat && fr.QuadPart) t.push_back(static_cast<double>(b.QuadPart - a.QuadPart) * 1000.0 / static_cast<double>(fr.QuadPart));
        }
        if (app_.Ui().MeniuDeschis()) Tasta(VK_ESCAPE);
        const std::optional<app::cifre::Cadre> cadre = app::cifre::SocotesteCadre(t);
        const double p95 = cadre ? cadre->p95 : 1e9, procent = cadre ? cadre->pierdute : 100.0;
        ok = ok && !t.empty() && deDouaOri == 0 && p95 <= 16.7 && procent <= 1.0;
        if (deDouaOri) d += {F("%d frames drawn twice! ", deDouaOri), F("%d cadre desenate de două ori! ", deDouaOri)};
        if (i == 0) p95Auto = p95;
        d += {F("%s: %zu frames, p95 %.1f ms, lost %.1f%%; ", moduri[i].nume.c_str(), t.size(), p95, procent),
              F("%s: %zu cadre, p95 %.1f ms, pierdute %.1f%%; ", moduri[i].nume.c_str(), t.size(), p95, procent)};
    }
    app_.FaraVsync(false);
    Mod(app::ModGrafic::Auto);
    app_.Ui().ArataPagina(ui::Pagina::Biblioteca);
    Tasta(VK_HOME);
    Cadru();
    win7::Text cmp;
    const win7::Text rau = MaiRau("frames_p95_ms", p95Auto, 0.15, 1.0, &cmp);
    d += win7::Text{"limits: p95 16.7 ms, 1% lost (without vsync: what a frame really costs)",
                    "limita p95 16.7 ms și pierdute 1% (fără vsync: cât costă de fapt un cadru)"} + cmp;
    if (!modernLinie_.en.empty()) d += win7::Text{" · ", " · "} + modernLinie_;
    perfText_.push_back(d.ro);
    Adauga("perf.frames", ok && rau.en.empty(), total.Ms(), d + rau);
}

// perf.locked: a "game" (the launcher itself with --dummy-game 20) runs; the launcher's memory and processor meanwhile, and how
// fast it draws again once the game is gone
void Selftest::PerfBlocat() {
    Ceas total;
    std::wstring linie = update::Argument(loc_.exe) + L" --dummy-game 20";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(loc_.exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, loc_.dosarExe.c_str(), &si, &pi)) {
        const DWORD er = GetLastError();
        Adauga("perf.locked", false, 0,
               win7::Text{F("the test game did not start (error %lu)", er), F("jocul de test nu a pornit (eroarea %lu)", er)});
        return;
    }
    CloseHandle(pi.hThread);
    auto timpProcesor = [] {
        FILETIME c{}, e{}, k{}, u{};
        GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
        return (ULARGE_INTEGER{{k.dwLowDateTime, k.dwHighDateTime}}.QuadPart + ULARGE_INTEGER{{u.dwLowDateTime, u.dwHighDateTime}}.QuadPart) / 10000.0;
    };
    const double p0 = timpProcesor();
    Ceas perete;
    double ram = 0;
    const bool gata = Asteapta(
        [&] {
            ram = std::max(ram, MemorieMb(false));
            return WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0;
        },
        60000);
    const double ms = static_cast<double>(std::max<std::int64_t>(1, perete.Ms()));
    SYSTEM_INFO s{};
    GetSystemInfo(&s);
    const double procesor = 100.0 * (timpProcesor() - p0) / (ms * std::max<DWORD>(1, s.dwNumberOfProcessors));
    DWORD cod = 9;
    GetExitCodeProcess(pi.hProcess, &cod);
    CloseHandle(pi.hProcess);
    Ceas inapoi;
    app_.Pompeaza();
    const bool desenat = app_.Cadru();
    const std::int64_t msInapoi = inapoi.Ms();
    perf_["locked_mb"] = ram;
    perf_["locked_cpu"] = procesor;
    perf_["back_ms"] = static_cast<double>(msInapoi);
    win7::Text d{F("while the test game ran (%.0f s): the launcher %.0f MB, %.2f%% processor (limit 1%%); back in %lld ms (limit 2000)", ms / 1000.0,
                   ram, procesor, msInapoi) + " · the 30 MB target begins with the build in which the launcher steps back while a game runs",
                 F("cât a rulat jocul de test (%.0f s): launcherul %.0f MB, %.2f%% procesor (limita 1%%); revine în %lld ms (limita 2000)", ms / 1000.0,
                   ram, procesor, msInapoi) + " · ținta de 30 MB începe cu build-ul care aduce retragerea launcherului cât rulezi un joc"};
    perfText_.push_back(d.ro);
    if (!gata) d = {"the test game did not close in 60 s", "jocul de test nu s-a închis în 60 s"};
    else if (cod != 0) d += {F(" · the test game ended with code %lu", cod), F(" · jocul de test a ieșit cu codul %lu", cod)};
    Adauga("perf.locked", gata && cod == 0 && procesor <= 1.0 && desenat && msInapoi <= 2000, total.Ms(), d);
}

void Selftest::Perf() {
    std::string e;
    fs::PermiteDosar(dosarPerf_);
    facute_.push_back(dosarPerf_);
    fs::StergeArbore(dosarPerf_, &e);
    fs::CreeazaDosare(dosarPerf_ + L"\\gol", &e);
    PerfPornire();

    // perf.library: the library from its cache (the list written and read back as data\library.json holds it)
    {
        Ceas c0;
        const auto& j = app_.Ui().date().jocuri;
        const std::string s = app::InJson(j);
        Ceas c;
        std::vector<app::Joc> inapoi;
        const bool citit = app::DinJson(s, inapoi) && inapoi.size() == j.size();
        const double ms = static_cast<double>(c.Ms()), limita = 1000.0 * std::max(1.0, static_cast<double>(j.size()) / 1000.0);
        win7::Text cmp;
        const win7::Text rau = MaiRau("library_ms", ms, 0.15, 50.0, &cmp);
        const win7::Text d = win7::Text{F("%zu games from the cache in %.0f ms (limit %.0f ms)", j.size(), ms, limita),
                                        F("%zu jocuri din cache în %.0f ms (limita %.0f ms)", j.size(), ms, limita)} + cmp;
        perfText_.push_back(d.ro);
        Adauga("perf.library", citit && ms <= limita && rau.en.empty(), c0.Ms(), d + rau);
    }
    // perf.scan: no fixed target, only compared (the disks vary: +25%)
    if (msScanare_ >= 0) {
        win7::Text cmp;
        const double sec = static_cast<double>(msScanare_) / 1000.0;
        const win7::Text rau = MaiRau("scan_ms", static_cast<double>(msScanare_), 0.25, 1000.0, &cmp);
        const win7::Text d = win7::Text{F("scan of %s: %.1f s", a_.scanReal ? "the real disks and Desktop\\Games (read only)" : "the test library", sec),
                                        F("scanarea %s: %.1f s", a_.scanReal ? "reală (discurile și Desktop\\Games, doar citire)" : "bibliotecii de test", sec)} + cmp;
        perfText_.push_back(d.ro);
        Adauga("perf.scan", rau.en.empty(), msScanare_, d + rau);
    }
    PerfCadre();
    // perf.memory: after a minute with nothing to do
    {
        Ceas c;
        Asteapta([] { return false; }, 60000);
        const double mb = MemorieMb(false);
        const bool modern = app_.Ui().Modern();
        const double limita = modern ? 450.0 : 250.0;
        win7::Text cmp;
        const char* mod = modern ? "Modern" : "Classic";
        const win7::Text rau = MaiRau("memory_mb", mb, 0.15, 10.0, &cmp);
        const win7::Text d = win7::Text{F("%.0f MB after a minute with nothing to do, Aero %s (limit %.0f MB)", mb, mod, limita),
                                        F("%.0f MB după un minut în repaus, Aero %s (limita %.0f MB)", mb, mod, limita)} + cmp;
        perfText_.push_back(d.ro);
        Adauga("perf.memory", mb <= limita && rau.en.empty(), c.Ms(), d + rau);
    }
    PerfBlocat();
    fs::StergeArbore(dosarPerf_, &e);

    auto val = [&](const char* k) { const auto it = perf_.find(k); return it == perf_.end() ? -1.0 : it->second; };
    auto cmp = [&](const char* k) -> std::string {
        if (!baza_) return "";
        const auto it = baza_->perf.find(k);
        const double v = val(k);
        if (it == baza_->perf.end() || it->second <= 0 || v < 0) return "";
        return F(" (%+.0f%%)", (v - it->second) / it->second * 100.0);
    };
    perfLinie_ = baza_ ? "Performanța față de " + win7::Baza(baza_, build::LabelA(), ShaExe()).ro + ":"
                       : std::string("Performanța (prima măsurare pe acest PC):");
    if (val("start_ms") >= 0) perfLinie_ += F(" pornire %.1f s", val("start_ms") / 1000.0) + cmp("start_ms") + ",";
    if (val("frames_p95_ms") >= 0) perfLinie_ += F(" cadre p95 %.1f ms", val("frames_p95_ms")) + cmp("frames_p95_ms") + ",";
    if (val("memory_mb") >= 0) perfLinie_ += F(" memorie %.0f MB", val("memory_mb")) + cmp("memory_mb") + ",";
    if (val("locked_mb") >= 0) perfLinie_ += F(" blocat %.0f MB / %.0f%%", val("locked_mb"), val("locked_cpu"));
    if (!perfLinie_.empty() && perfLinie_.back() == ',') perfLinie_.pop_back();
}

// games.disk_match: a second search, of the drives alone, as an installed copy does it before anybody adds a folder, against the shortcuts of Desktop\Games.
// It has a thread of its own and holds everything that thread needs: a drive that never answers keeps the thread, not the test. `discuri` empty = the PC's own
std::shared_ptr<Selftest::CautareSingura> Selftest::DoarPeDiscuri(std::vector<std::wstring> discuri, std::int64_t rabdare) {
    auto c = std::make_shared<CautareSingura>();
    c->discuri = std::move(discuri);
    std::thread fir([c] {
        try {
            app::CititorWindows cititor;
            app::OptiuniScanare o;  // no folder and no list of the person: only drives
            o.opreste = &c->stop;
            o.discuri = c->discuri;
            std::vector<app::InfoDisc> litere;
            if (o.discuri.empty()) litere = app::Litere(cititor);
            for (const app::InfoDisc& d : litere)
                if (d.tip == DRIVE_FIXED) o.discuri.push_back(d.radacina);
            c->gasite = app::Cauta(cititor, litere, o, &c->st);
        } catch (...) {
            c->eroare = true;
        }
        c->terminat = true;
    });
    const auto Gata = [&] { return c->terminat.load(); };
    c->laTimp = Asteapta(Gata, rabdare);
    c->stop = !c->laTimp;
    if (c->laTimp || Asteapta(Gata, 10 * 1000)) fir.join();
    else fir.detach();
    return c;
}

// What it says. The report and the summary have only numbers; the names go in the file, for a person to read
Selftest::DespreDiscuri Selftest::SpuneDespreDiscuri(const CautareSingura& c, const std::vector<app::DinLista>& lista) {
    using win7::Text;
    DespreDiscuri r;
    if (!c.laTimp) r.text = {"the drives were not walked to their end in time", "discurile nu s-au parcurs până la capăt la timp"};
    else if (c.eroare) r.text = {"the search of the drives ended with an error", "căutarea pe discuri s-a oprit cu o eroare"};
    else if (c.st.oprita || c.st.discuri.empty()) r.text = {"no drive was walked to its end", "niciun disc nu s-a parcurs până la capăt"};
    if (!r.text.en.empty()) return r;
    std::vector<std::wstring> discuri;
    for (const app::StatScanare::Disc& d : c.st.discuri) discuri.push_back(d.radacina);
    const app::Potrivire p = app::Potriveste(lista, c.gasite, discuri);
    if (lista.empty()) {
        r.sarita = true;
        r.text = {"Desktop\\Games is empty", "Desktop\\Games e gol"};
        return r;
    }
    if (p.Comparate() == 0) {
        r.text = {F("nothing of Desktop\\Games could be compared (%zu left out): put shortcuts there that lead to the games' own programs", p.nesocotite.size()),
                  F("nimic din Desktop\\Games nu s-a putut compara (%zu nesocotite): pune acolo scurtături care duc la programele jocurilor", p.nesocotite.size())};
    } else {
        r.ok = p.Trece();
        // always these six, also when nothing is wrong: "296 of 296" alone would hide what nobody is sure of, what came into the list without being asked for, and
        // what could not be compared at all. A row without a shortcut may be a game too, so it is no "no": a person says which
        const std::size_t necomparate = p.Necomparate(), toate = p.Comparate() + necomparate;
        r.text = {F("the drives alone. Shortcuts: %zu. Found: %zu. To look at: %zu. Missed: %zu (at most 1 in 100). Extra: %zu. Not compared: %zu", toate, p.gasite, p.deVazut.size(), p.ratate.size(),
                    p.inPlus.size(), necomparate),
                  F("doar de pe discuri. Scurtături: %zu. Găsite: %zu. De văzut: %zu. Lipsesc: %zu (cel mult 1 la 100). În plus: %zu. Necomparate: %zu", toate, p.gasite, p.deVazut.size(), p.ratate.size(),
                    p.inPlus.size(), necomparate)};
        if (!p.colectii.empty())
            r.text += {F(". Found, and only the menu of a collection: %zu", p.colectii.size()), F(". Găsite, dar doar meniul unei colecții: %zu", p.colectii.size())};
        r.deCitit = p.DeRaspuns();
        r.linie = F(" | Doar de pe discuri. Scurtaturi: %zu. Gasite: %zu. De vazut: %zu. Lipsesc: %zu. In plus: %zu. Necomparate: %zu.", toate, p.gasite, p.deVazut.size(), p.ratate.size(),
                    p.inPlus.size(), necomparate);
    }
    if (!c.st.limite.empty())
        r.text += {F(" · the folder limit was reached on %zu drives", c.st.limite.size()), F(" · limita de dosare atinsă pe %zu discuri", c.st.limite.size())};
    r.fisier = "\xEF\xBB\xBF" + F("Jocurile de verificat, %s: ce găsesc discurile singure, față de scurtăturile din Desktop\\Games\r\n", build::LabelA());
    if (r.deCitit) {
        r.fisier += "La fiecare rând care începe cu [ ] scrii o literă între paranteze, apoi salvezi. Restul rămâne cum e.\r\n";
        r.fisier += "La ÎN PLUS și la NECOMPARATE: [J] dacă e joc, [P] dacă e program. La DE VĂZUT: [D] dacă e același joc cu cel din paranteza de la capăt, [N] dacă nu.\r\n";
    }
    // the rows a person answers come first, each with its empty place, as many as the screen says; none when nothing has to be read. The file is read
    // back only with these places filled in
    const auto Parte = [&](const char* titlu, const std::vector<std::wstring>& v, bool loc = false) {
        r.fisier += F("\r\n%s: %zu\r\n", titlu, v.size());
        for (const std::wstring& x : v) r.fisier += (loc && r.deCitit ? "[ ] " : "  ") + json::Utf8(x) + "\r\n";
    };
    Parte("ÎN PLUS (pe disc, fără o scurtătură care să ducă la el: un joc sau un program luat drept joc)", p.inPlus, true);
    Parte("DE VĂZUT (duc la un joc găsit prin altă scurtătură, sau la alt program din dosarul lui: e același joc?)", p.deVazut, true);
    std::vector<std::wstring> necomparate, dubluri;
    for (const auto& [de, rand] : p.nesocotite) {
        const wchar_t* motiv = L"";
        switch (de) {
            case app::Nesocotit::FaraTinta: motiv = L"ținta nu mai e"; break;
            case app::Nesocotit::AltDisc: motiv = L"pe alt disc"; break;
            case app::Nesocotit::Program: motiv = L"program, după nume"; break;
            case app::Nesocotit::Dosar: motiv = L"dosar"; break;
            case app::Nesocotit::Document: motiv = L"document"; break;
            case app::Nesocotit::Instalator: motiv = L"făcută de Windows Installer, nu spune unde e jocul"; break;
            case app::Nesocotit::Adresa: motiv = L"adresă de magazin"; break;
            case app::Nesocotit::InLista: motiv = L"program pus chiar în Desktop\\Games"; break;
            case app::Nesocotit::Dublura: motiv = L"aceeași scurtătură încă o dată"; break;
        }
        (de == app::Nesocotit::Dublura ? dubluri : necomparate).push_back(rand + L" (" + motiv + L")");
    }
    Parte("NECOMPARATE (nu se știe ce joc e la capătul lor; motivul, la fiecare)", necomparate, true);
    Parte("LIPSESC (scurtătura duce la un joc pe care discurile nu l-au dat)", p.ratate);
    Parte("GĂSITE, COLECȚII (scurtătura duce la meniul unei colecții; jocurile de sub ea s-au găsit, cel puțin două)", p.colectii);
    Parte("NESOCOTITE", dubluri);
    const std::vector<std::wstring> alt = app::AltProgram(lista, c.gasite);
    r.text += {F(". Another program than the shortcut's: %zu", alt.size()), F(". Alt program decât al scurtăturii: %zu", alt.size())};
    Parte("ALT PROGRAM DECÂT AL SCURTĂTURII (ce ar porni cine n-are scurtături; jocul în locul lansatorului e bine)", alt);
    return r;
}

std::string Selftest::DoarDiscurile(const std::wstring& desktopGames) {
    Ceas c;
    const auto cautare = DoarPeDiscuri({}, kDiscuriSec * 1000);
    std::vector<app::DinLista> lista;
    app::Scurtaturi(desktopGames, lista);
    DespreDiscuri d = SpuneDespreDiscuri(*cautare, lista);
    // the person's shortcuts stand over what the search chose in the same folders, so the rows of the drives alone are asked too
    if (cautare->laTimp && !cautare->eroare) uneltePeDisc_ = app::Unelte(cautare->gasite);
    if (d.sarita) Sari("games.disk_match", d.text);
    else Adauga("games.disk_match", d.ok, c.Ms(), d.text);
    if (d.deCitit) manualeAzi_.push_back(F("Deschizi jocuri_de_verificat.txt (dosarul RAPORT): la cele %zu randuri cu [ ] scrii litera ceruta sus, in fisier", d.deCitit));
    std::string e;
    if (FisiereWin7() && !d.fisier.empty()) fs::ScrieFisier(fisierVerificat_, d.fisier.data(), d.fisier.size(), &e);
    return d.linie;
}

// lib.disk_match: the same, on a small folder that stands for a drive, with a list made here: one game found, a second shortcut to it, one game missed
void Selftest::ProbaDiscuri() {
    Ceas c;
    const std::wstring rad = loc_.date + L"\\disk_match", d = rad + L"\\d", lista = rad + L"\\list";
    facute_.push_back(rad);
    std::vector<std::string> rele;
    std::string e;
    bool scris = fs::StergeArbore(rad, &e) && fs::CreeazaDosare(lista, &e);
    std::vector<std::uint8_t> exe;
    for (const exe::Mostra& m : exe::Mostre())
        if (m.asteptat == pe::Tip::Biti64) exe = m.date;
    for (const wchar_t* f : {L"Alfa\\Alfa.exe", L"Alfa\\AlfaSP.exe", L"Beta\\Beta.exe", L"Gama\\Gama.exe"}) {
        const std::wstring cale = d + L"\\" + f;
        scris = scris && fs::CreeazaDosare(cale.substr(0, cale.find_last_of(L'\\')), &e) && fs::ScrieFisier(cale, exe.data(), exe.size(), &e);
    }
    for (const wchar_t* f : {L"Alfa", L"Beta"}) scris = scris && fs::ScrieFisier(d + L"\\" + f + L"\\main.pak", "", 0, &e);  // Gama has no sign of a game: the drive misses it
    for (const auto& [nume, tinta] : {std::pair{L"Alfa", L"Alfa\\Alfa.exe"}, std::pair{L"Alfa SP", L"Alfa\\AlfaSP.exe"}, std::pair{L"Gama", L"Gama\\Gama.exe"}})
        scris = scris && FaScurtatura(lista + L"\\" + nume + L".lnk", d + L"\\" + tinta);
    if (!scris) rele.push_back("the test folder could not be written: " + e);

    const auto Nu = [&](bool ok, const char* ce) {
        if (!ok) rele.push_back(ce);
    };
    std::vector<app::DinLista> l;
    app::Scurtaturi(lista, l);
    const auto cautare = DoarPeDiscuri({d}, 60 * 1000);
    const DespreDiscuri r = SpuneDespreDiscuri(*cautare, l);
    Nu(!r.ok && !r.sarita && r.linie == " | Doar de pe discuri. Scurtaturi: 3. Gasite: 1. De vazut: 1. Lipsesc: 1. In plus: 1. Necomparate: 0." && r.deCitit == 2,
       "one found, one missed, one not sure, one extra: said in another way");
    Nu(r.fisier.find("[J]") != std::string::npos && r.fisier.find("[D]") != std::string::npos, "the file does not say which letter to write");
    const std::string tot = r.text.en + r.text.ro + r.linie;
    Nu(tot.find("Alfa") == std::string::npos && tot.find("Gama") == std::string::npos, "a game's name is outside the file");
    // Beta has no shortcut, as a program taken for a game: it comes first, with an empty place for the answer; then the one that is not sure; then the missed one
    const std::size_t beta = r.fisier.find("\r\n[ ] Beta -> "), sp = r.fisier.find("\r\n[ ] Alfa SP -> "), gama = r.fisier.find("\r\n  Gama -> ");
    Nu(beta != std::string::npos && sp != std::string::npos && gama != std::string::npos && beta < sp && sp < gama, "a name is not in the file, at its place");
    l.erase(std::remove_if(l.begin(), l.end(), [](const app::DinLista& x) { return x.nume != L"Alfa"; }), l.end());
    const DespreDiscuri inPlus = SpuneDespreDiscuri(*cautare, l);
    Nu(inPlus.ok && inPlus.deCitit == 1, "a row nobody asked for is a no, or is not read");
    l.push_back({L"Beta", d + L"\\Beta\\Beta.exe", L""});
    const DespreDiscuri bun = SpuneDespreDiscuri(*cautare, l);
    Nu(bun.ok && !bun.deCitit && !bun.sarita && bun.fisier.find("[ ]") == std::string::npos, "a list with all its games found, and nothing else on the drive, is not a clean yes");
    // two that cannot be compared: on the screen, counted among the shortcuts, each with its reason and its empty place; the same shortcut once more is not one of them
    l.push_back({L"Shop", L"", L"", app::FelLista::Adresa});
    l.push_back({L"Omega", d + L"\\Omega\\Omega.exe", L""});
    l.push_back({L"Beta", d + L"\\Beta\\Beta.exe", L""});
    const DespreDiscuri fara = SpuneDespreDiscuri(*cautare, l);
    Nu(fara.ok && fara.deCitit == 2 && fara.linie.find(" Scurtaturi: 4. Gasite: 2.") != std::string::npos && fara.linie.find(" Necomparate: 2.") != std::string::npos, "what cannot be compared is not on the screen");
    Nu(fara.fisier.find("\r\n[ ] Shop -> (") == std::string::npos && fara.fisier.find("\r\n[ ] Shop ->  (adresă de magazin)") != std::string::npos && fara.fisier.find("Omega.exe (ținta nu mai e)") != std::string::npos &&
           fara.fisier.find("\r\n  Beta -> ") != std::string::npos,
       "what cannot be compared is not in the file, with its reason");
    Nu(SpuneDespreDiscuri(*cautare, {}).sarita, "an empty list is not left out");
    Nu(!SpuneDespreDiscuri(*cautare, {{L"x", L"", L""}}).ok && !SpuneDespreDiscuri(*cautare, {{L"x", L"", L""}}).sarita, "a list with nothing to compare is not a no");
    // one in a hundred that is not sure is only a number: no row asks for a letter. A drive that was read in part is said
    CautareSingura multe;
    multe.laTimp = true;
    multe.st.discuri.push_back({d});
    multe.st.limite = {d};
    std::vector<app::DinLista> oSuta{{L"Shop", L"", L"", app::FelLista::Adresa}};
    bool puse = true;
    for (int i = 0; i < 100; ++i) {
        app::Joc j;
        j.nume = L"Q" + std::to_wstring(i);
        j.dosar = d + L"\\Many\\" + j.nume;
        j.exe = j.dosar + L"\\q.exe";
        puse = puse && fs::CreeazaDosare(j.dosar, &e) && fs::ScrieFisier(j.exe, "", 0, &e);
        oSuta.push_back({j.nume, j.exe, L""});
        multe.gasite.push_back(std::move(j));
    }
    const DespreDiscuri putine = SpuneDespreDiscuri(multe, oSuta);
    Nu(puse && putine.ok && putine.deCitit == 0 && putine.fisier.find("[ ]") == std::string::npos && putine.fisier.find("\r\n  Shop -> ") != std::string::npos, "a row asks for a letter when nothing has to be read");
    Nu(putine.text.en.find("the folder limit was reached") != std::string::npos, "a drive that was read only in part is not said");
    CautareSingura rau;
    Nu(!SpuneDespreDiscuri(rau, l).ok && SpuneDespreDiscuri(rau, l).text.en.find("in time") != std::string::npos, "a search that did not end in time is not a no");
    rau.laTimp = rau.eroare = true;
    Nu(!SpuneDespreDiscuri(rau, l).ok && SpuneDespreDiscuri(rau, l).text.en.find("error") != std::string::npos, "a search that failed is not a no");
    fs::StergeArbore(rad, &e);
    std::string t = "the drives alone against a list of shortcuts: found, missed, not sure; the names only in the file";
    for (const std::string& x : rele) t += " · " + x;
    Adauga("lib.disk_match", rele.empty(), c.Ms(), t);
}

// games.*: the games found (the real disks and Desktop\Games on the Windows 7 test PC), compared with the last DA run
void Selftest::Jocuri() {
    const auto& lista = app_.Ui().date().jocuri;
    std::map<std::wstring, std::size_t> acum;  // lower-case exe -> index in jocuriAcum_
    std::map<wchar_t, int> peDisc;
    std::string text = "\xEF\xBB\xBF" + F("Jocurile găsite de %s: nume · dosar · exe · arhitectura · cum a fost găsit · cât de sigur e că e joc\r\n",
                                          build::LabelA());
    for (const app::Joc& j : lista) {
        win7::JocIstoric g;
        g.nume = json::Utf8(j.nume);
        g.exe = json::Utf8(j.exe);
        g.insigna = pe::Nume(j.tip);
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if (GetFileAttributesExW(j.exe.c_str(), GetFileExInfoStandard, &fa)) {
            g.marime = (static_cast<std::uint64_t>(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow;
            g.data = (static_cast<std::uint64_t>(fa.ftLastWriteTime.dwHighDateTime) << 32) | fa.ftLastWriteTime.dwLowDateTime;
        }
        acum[Mic(j.exe)] = jocuriAcum_.size();
        if (j.exe.size() > 1 && j.exe[1] == L':') ++peDisc[static_cast<wchar_t>(towupper(j.exe[0]))];
        text += g.nume + " · " + json::Utf8(j.dosar) + " · " + g.exe + " · " + g.insigna + " · " + app::Cod(j.sursa) + " · " +
                std::to_string(j.incredere) + "%\r\n";
        jocuriAcum_.push_back(std::move(g));
    }
    std::string e;
    if (FisiereWin7()) fs::ScrieFisier(fisierJocuri_, text.data(), text.size(), &e);

    std::vector<std::string> pierdute, clasa, insigna, noi, nesigure, altExe;  // altExe: the same game, and its store's file names another program for it now
    int dezinstalate = 0;
    if (bazaJocuri_) {
        std::set<std::wstring> vazute;
        for (const win7::JocIstoric& g : bazaJocuri_->jocuri) {
            const std::wstring exe = json::Utf16(g.exe), k = Mic(exe);
            vazute.insert(k);
            const auto it = acum.find(k);
            if (it == acum.end()) {
                if (!Exista(exe)) ++dezinstalate;
                else if (app::InlocuitDeMagazin(lista, exe)) altExe.push_back(g.nume);
                else (app::ClasificaNume(exe.substr(exe.find_last_of(L'\\') + 1)) != app::TipExe::Joc ? clasa : pierdute).push_back(g.nume);
                continue;
            }
            const win7::JocIstoric& n = jocuriAcum_[it->second];
            if (g.marime == n.marime && g.data == n.data && g.insigna != n.insigna) insigna.push_back(g.nume + ": " + g.insigna + " -> " + n.insigna);
        }
        for (std::size_t i = 0; i < lista.size(); ++i)
            if (!vazute.count(Mic(lista[i].exe))) {
                noi.push_back(jocuriAcum_[i].nume);
                if (lista[i].incredere < 60) nesigure.push_back(jocuriAcum_[i].nume);
            }
    }
    for (std::size_t i = 0; i < nesigure.size() && manualeAzi_.size() < 5; ++i)
        manualeAzi_.push_back("Biblioteca -> " + nesigure[i] + ": e joc sau program?");
    using win7::Text;
    auto lista5 = [](const std::vector<std::string>& v) {
        std::string s;
        for (std::size_t i = 0; i < v.size() && i < 5; ++i) s += (i ? ", " : ": ") + v[i];
        Text t{s, s};
        if (v.size() > 5) t += {F(" and %zu more", v.size() - 5), F(" și încă %zu", v.size() - 5)};
        return t;
    };
    const Text prima = bazaJocuri_ || istoricNecitit_ ? Text{} : Text{" (first run: today's list becomes the baseline)", " (prima rulare: lista de azi devine baza)"};
    Adauga("games.lost", pierdute.empty(), 0,
           Text{F("last time's games now missing although their exe is still on the disk: %zu", pierdute.size()),
                F("jocuri de data trecută care lipsesc, deși exe-ul lor e încă pe disc: %zu", pierdute.size())} + lista5(pierdute) +
               (altExe.empty() ? Text{} : Text{F("; started by another program now, as the store's file says: %zu", altExe.size()), F("; pornite acum de alt program, spus de fișierul magazinului: %zu", altExe.size())} + lista5(altExe)) + prima);
    Adauga("games.badge", insigna.empty(), 0,
           Text{F("games with another badge for the same exe: %zu", insigna.size()), F("jocuri cu altă insignă, același exe: %zu", insigna.size())} +
               lista5(insigna) + prima);
    Adauga("games.class", clasa.empty(), 0,
           Text{F("games now taken for programs: %zu", clasa.size()), F("jocuri văzute acum ca programe: %zu", clasa.size())} + lista5(clasa) + prima);
    Adauga("games.new", true, 0,
           Text{F("new: %zu, of which unsure: %zu (today's manual test); uninstalled: %d", noi.size(), nesigure.size(), dezinstalate),
                F("noi: %zu, din care nesigure: %zu (test manual de azi); dezinstalate: %d", noi.size(), nesigure.size(), dezinstalate)} + lista5(noi) + prima);

    // what must never be in the list, however it was made: two rows for one game, one of them from a search; an installer, an uninstaller or no program; a tool that a search found
    const auto Nume = [](const std::vector<std::wstring>& v) {
        std::vector<std::string> r;
        for (const std::wstring& x : v) r.push_back(json::Utf8(x.substr(0, x.find(L" -> "))));
        return r;
    };
    const std::vector<std::string> duble = Nume(app::Dubluri(lista));
    Adauga("games.duplicate", duble.empty(), 0,
           Text{F("games with two rows, one of them from a search: %zu", duble.size()), F("jocuri cu două rânduri, din care unul din căutare: %zu", duble.size())} + lista5(duble));
    const auto SpuneUneltele = [&] {  // after the search of the drives alone, when there is one
        std::vector<std::wstring> v = app::Unelte(lista);
        for (std::wstring& x : uneltePeDisc_)
            if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(std::move(x));
        std::vector<std::string> unelteInLista = Nume(v);
        for (std::size_t i = 0; i < v.size(); ++i) unelteInLista[i] += " (" + json::Utf8(v[i].substr(v[i].find_last_of(L'\\') + 1)) + ")";  // which program it is
        Adauga("games.tools", unelteInLista.empty(), 0,
               Text{F("rows that are a tool, an installer, an uninstaller or no program: %zu", unelteInLista.size()),
                    F("rânduri care sunt o unealtă, un instalator, un dezinstalator sau nu sunt un program: %zu", unelteInLista.size())} + lista5(unelteInLista));
    };

    // games.scan_disks: the real drives are walked to their end, and what that costs on this PC, for each letter: an installed copy does the
    // same at every start, and how often it should is decided with these numbers
    const Text fara{"without --scan-real (no real drive is walked)", "fără --scan-real (niciun disc adevărat nu se parcurge)"};
    const app::StatScanare& sc = statPornire_;
    if (!a_.scanReal) {
        Sari("games.scan_disks", fara);
    } else {
        Text t{F("folders: %zu, in %.1f s", sc.dosare, msScanare_ / 1000.0), F("dosare: %zu, în %.1f s", sc.dosare, msScanare_ / 1000.0)};
        for (const app::StatScanare::Disc& x : sc.discuri) {
            const std::string rad = json::Utf8(x.radacina);
            const double s = static_cast<double>(x.ms) / 1000.0;
            t += {F(" · %s folders: %zu, %.1f s", rad.c_str(), x.dosare, s), F(" · %s dosare: %zu, %.1f s", rad.c_str(), x.dosare, s)};
        }
        if (sc.discuri.empty()) t += {" · no fixed drive found", " · niciun disc fix găsit"};
        for (const std::wstring& x : sc.limite) {
            const std::string unde = json::Utf8(x);
            t += {" · the folder limit was reached on " + unde + ", the rest of it was not searched", " · limita de dosare atinsă pe " + unde + ", restul nu s-a căutat"};
        }
        Adauga("games.scan_disks", !sc.discuri.empty() && sc.limite.empty(), 0, t);
    }

    // games.desktop: every game of Desktop\Games is in the library, as a game, with its badge (only with --scan-real)
    if (!a_.scanReal) Sari("games.disk_match", fara);
    int inBiblioteca = 0, total = 0;
    std::string desktop;
    if (!a_.scanReal) {
        Sari("games.desktop", Text{"without --scan-real (Desktop\\Games is read only on the Windows 7 test PC)",
                                   "fără --scan-real (Desktop\\Games se citește doar pe PC-ul de test cu Windows 7)"});
    } else {
        PWSTR p = nullptr;
        std::wstring dosar;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &p)) && p) dosar = std::wstring(p) + L"\\Games";
        if (p) CoTaskMemFree(p);
        if (dosar.empty() || !Exista(dosar)) {
            Sari("games.desktop", Text{"there is no Desktop\\Games", "Desktop\\Games lipsește"});
            Sari("games.disk_match", Text{"there is no Desktop\\Games", "Desktop\\Games lipsește"});
            desktop = " | Desktop\\Games: lipseste";
        } else {
            std::vector<std::wstring> fisiere;
            FisiereJocuri(dosar, 0, fisiere);
            std::vector<std::string> lipsa, faraInsigna, faraProgram, stricate, nestiute, unelte;
            for (const std::wstring& f : fisiere) {
                const bool lnk = Mic(f.substr(f.size() - 4)) == L".lnk";
                const std::wstring tinta = lnk ? app::TintaScurtaturii(f) : f;  // as the library reads it
                const std::string nume = json::Utf8(f.substr(dosar.size() + 1));
                if (app::TintaDeInstalator(tinta) || tinta.empty() || !Exista(tinta)) {
                    (app::TintaDeInstalator(tinta) ? nestiute : stricate).push_back(nume);
                    continue;
                }
                if (!app::PusDeOm(tinta)) {
                    unelte.push_back(nume);
                    continue;
                }
                ++total;
                const auto it = acum.find(Mic(tinta));
                if (it == acum.end()) {
                    lipsa.push_back(nume);
                    continue;
                }
                const pe::Tip t = lista[it->second].tip;
                if (t != pe::Tip::NuEExe && t != pe::Tip::Eroare) ++inBiblioteca;
                else if (Mic(tinta).rfind(L".exe") == tinta.size() - 4) faraInsigna.push_back(nume);
                else {  // a .bat with no program beside it (it starts DOSBox): there is nothing to take a badge from
                    ++inBiblioteca;
                    faraProgram.push_back(nume);
                }
            }
            Text rupte, d{F("%d of %d in the library, as games, with a badge", inBiblioteca, total),
                          F("%d din %d în bibliotecă, ca jocuri, cu insignă", inBiblioteca, total)};
            if (!stricate.empty())
                rupte = Text{F(" · broken shortcuts (the target is gone: not a bug): %zu", stricate.size()),
                             F(" · scurtături stricate (ținta ștearsă: nu e bug): %zu", stricate.size())} + lista5(stricate);
            // these two are not games of the list, and are said by their names: a person sees whether that is so
            if (!nestiute.empty())
                rupte += Text{F(" · made by Windows Installer, which does not say where the program is: %zu", nestiute.size()),
                              F(" · făcute de Windows Installer, care nu spune unde e programul: %zu", nestiute.size())} + lista5(nestiute);
            if (!unelte.empty())
                rupte += Text{F(" · to an installer or an uninstaller, by its name: %zu", unelte.size()), F(" · spre un instalator sau un dezinstalator, după nume: %zu", unelte.size())} + lista5(unelte);
            if (!faraProgram.empty())
                rupte += Text{F(" · to a .bat with no program beside it, so without a badge: %zu", faraProgram.size()), F(" · spre un .bat fără niciun program lângă el, deci fără insignă: %zu", faraProgram.size())} +
                         lista5(faraProgram);
            if (!lipsa.empty()) d += Text{" · missing", " · lipsesc"} + lista5(lipsa);
            if (!faraInsigna.empty()) d += Text{" · without a badge", " · fără insignă"} + lista5(faraInsigna);
            if (total == 0) Sari("games.desktop", Text{"Desktop\\Games has 0 games", "Desktop\\Games are 0 jocuri"} + rupte);
            else Adauga("games.desktop", lipsa.empty() && faraInsigna.empty(), 0, d + rupte);
            desktop = F(" | Desktop\\Games: %d din %d in biblioteca", inBiblioteca, total) + DoarDiscurile(dosar);
        }
    }
    SpuneUneltele();
    std::string discuri;
    for (const auto& [d, n] : peDisc) discuri += (discuri.empty() ? "" : ", ") + json::Utf8(std::wstring(1, d)) + F(": %d", n);
    jocuriLinie_ = F("Jocuri: %zu", lista.size()) + (discuri.empty() ? "" : " (" + discuri + ")") +
                   (bazaJocuri_ ? F(" - %zu noi, %d dezinstalate, %zu pierdute, %zu cu insigna schimbata", noi.size(), dezinstalate, pierdute.size(), insigna.size())
                                : std::string(istoricNecitit_ ? " - istoricul nu s-a putut citi" : " - prima rulare")) +
                   desktop;
}

// test_win7.json: the label this build must have and the update's own checks, which must exist here and pass
void Selftest::Asteptari() {
    Valoare v;
    // a file that asks for no check at all is not a "yes" either
    const Valoare* a = nullptr;
    if (!json::Parseaza(win7::CitesteText(fs::CaleCompleta(a_.asteptat)), v) || !v.EsteObiect() || !v.Text("eticheta", etichetaAsteptata_) ||
        !(a = v.Cauta("auto")) || !a->EsteLista() || a->Marime() == 0) {
        Adauga("expect.file", false, 0,
               win7::Text{"the --expect file is missing, cannot be read or asks for no check: copy the whole folder again",
                          "test_win7.json lipsește, nu se poate citi sau nu cere nicio verificare: copiază din nou tot dosarul"});
        return;
    }
    std::int64_t n = 0;
    if (v.Intreg("manuale", n)) manuale_ = static_cast<int>(n);
    if (v.Intreg("minute_manuale", n)) minuteManuale_ = static_cast<int>(n);
    if (const Valoare* m = v.Cauta("manual_mereu"); m && m->EsteLista())
        for (std::size_t i = 0; i < m->Marime(); ++i)
            if ((*m)[i].EsteText()) manualMereu_.push_back((*m)[i].CaText());
    const std::string eu = build::LabelA();
    const bool aceeasi = eu == etichetaAsteptata_;
    Adauga("expect.label", aceeasi, 0,
           aceeasi ? win7::Text{"label: " + eu, "eticheta: " + eu}
                   : win7::Text{"running " + eu + ", expected " + etichetaAsteptata_, "rulează " + eu + ", așteptat " + etichetaAsteptata_});
    // the folder was made for one program: another one in it (two folders mixed on the way) says nothing about this update
    if (std::string sha; v.Text("exe_sha256", sha)) {
        const bool acelasi = sha == ShaExe();
        Adauga("expect.exe", acelasi, 0,
               acelasi ? win7::Text{"the program this folder was made with", "programul cu care s-a făcut dosarul"}
                       : win7::Text{"not the program this folder was made with: copy the whole folder again",
                                    "alt program decât cel cu care s-a făcut dosarul: copiază din nou tot dosarul"});
    }
    std::vector<win7::Ceruta> cerute;
    for (std::size_t i = 0; i < a->Marime(); ++i) {
        win7::Ceruta x;
        (*a)[i].Text("test", x.test);
        (*a)[i].Text("ce", x.ce);
        (*a)[i].Text("daca_sarita", x.dacaSarita);
        const Valoare* o = (*a)[i].Cauta("obligatorie");
        x.obligatorie = !o || !o->EsteBool() || o->CaBool();  // only a clear "false" lets it be skipped
        ceInseamna_[x.test] = x.ce;
        if (const Verificare* c = Gaseste(x.test)) {
            x.exista = true;
            x.ok = c->ok;
            x.sarita = c->sarit;
            x.motiv = {c->detaliu, c->ro.empty() ? c->detaliu : c->ro};
        }
        cerute.push_back(std::move(x));
    }
    cerute_ = win7::Judeca(cerute);
    Adauga("expect.auto", cerute_.rele.empty(), 0, cerute_.Detaliu());
}

// the history line, performanta_win7.txt, the summary (ASCII, at most 30 lines) and the RAPORT folder
void Selftest::ScrieWin7(int cod, std::int64_t msTotal) {
    std::string e;
    int bune = 0, sarite = 0;
    std::vector<const Verificare*> rele;
    for (const Verificare& v : verificari_) {
        if (v.sarit) ++sarite;
        else if (v.ok) ++bune;
        else rele.push_back(&v);
    }
    FILETIME acum{};
    GetSystemTimeAsFileTime(&acum);
    bool pastrata = false;  // today's run is in the history
    if (!fisierIstoric_.empty() && !istoricNecitit_) {  // the earlier runs are in it, and nobody has read them: not written over
        win7::Rulare r;
        r.eticheta = build::LabelA();
        r.data = IsoUtc(acum);
        r.exeSha256 = ShaExe();
        r.cod = cod;
        r.pc = pc_;
        r.perf = perf_;
        r.jocuri = jocuriAcum_;
        std::string tot;
        for (std::size_t i = istoric_.size() > 19 ? istoric_.size() - 19 : 0; i < istoric_.size(); ++i) tot += win7::InJson(istoric_[i]) + "\n";
        tot += win7::InJson(r) + "\n";
        fs::CreeazaDosare(fs::CaleCompleta(a_.istoric), &e);
        pastrata = fs::ScrieFisier(fisierIstoric_, tot.data(), tot.size(), &e);
    }
    if (!perfText_.empty() && FisiereWin7()) {
        std::string t = "\xEF\xBB\xBF" + perfLinie_ + "\r\n" + pc_.Linie() + "\r\n\r\n";
        for (const std::string& l : perfText_) t += l + "\r\n";
        fs::ScrieFisier(fisierPerf_, t.data(), t.size(), &e);
    }

    std::vector<std::string> L;
    if (cod == 1 || cod == 2) {
        std::vector<win7::Picata> picate;
        for (const Verificare* v : rele) {
            const auto it = ceInseamna_.find(v->nume);
            picate.push_back({v->nume, it == ceInseamna_.end() ? std::string() : it->second, v->ro});
        }
        L.push_back(win7::DeCe(picate, !cerute_.deFacut.empty()));
    }
    L.push_back("Aero Game Launcher - testul automat pe Windows 7");
    std::string ver = std::string("Versiunea: ") + build::LabelA() + " - " + json::Utf8(build::Arch());
    if (!etichetaAsteptata_.empty()) ver += etichetaAsteptata_ == build::LabelA() ? " (asteptat: aceeasi)" : " (asteptat: " + etichetaAsteptata_ + ")";
    L.push_back(ver);
    L.push_back(pc_.Linie());
    if (!pcSchimbat_.empty()) L.push_back("PC SCHIMBAT: " + pcSchimbat_);
    L.push_back(F("Verificari: %d trecute, %zu picate%s (%02lld:%02lld)", bune, rele.size(), sarite ? F(", %d sarite", sarite).c_str() : "",
                  msTotal / 60000, msTotal / 1000 % 60));
    if (!perfLinie_.empty()) L.push_back(perfLinie_);
    if (!modernLinie_.ro.empty()) L.push_back(modernLinie_.ro);
    if (!jocuriLinie_.empty()) L.push_back(jocuriLinie_);
    if (!dlluriLinie_.empty()) L.push_back(dlluriLinie_);
    if (!stratLinie_.empty()) L.push_back(stratLinie_);
    // after a NO nothing is done by hand: neither CITESTE.txt nor this screen may ask for it
    const bool deMana = !a_.asteptat.empty() && cod != 1 && cod != 2;
    if (deMana && manuale_ == 0 && manualeAzi_.empty())
        L.push_back("Teste manuale: niciunul");
    else if (deMana)
        L.push_back((manuale_ > 0 ? F("Teste manuale: %d in CITESTE.txt, cam %d minut%s", manuale_, minuteManuale_, minuteManuale_ == 1 ? "" : "e")
                                  : std::string("Teste manuale: 0 in CITESTE.txt")) +
                    (manualeAzi_.empty() ? std::string() : F(", plus %zu de azi:", manualeAzi_.size())));
    for (std::size_t i = 0; deMana && i < manualeAzi_.size(); ++i) L.push_back(F("  %d. ", manuale_ + 1 + static_cast<int>(i)) + manualeAzi_[i]);
    if (!cerute_.sarite.empty()) {
        L.push_back(F("SARITE, din cele cerute (%zu):", cerute_.sarite.size()));
        for (std::size_t i = 0; i < cerute_.sarite.size() && i < 4; ++i) {
            std::string d = win7::Ascii(cerute_.sarite[i].ro);
            if (d.size() > 110) d = d.substr(0, 107) + "...";
            L.push_back("  " + d);
        }
        if (cerute_.sarite.size() > 4) L.push_back(F("  +%zu (toate in raport_win7.json)", cerute_.sarite.size() - 4));
    }
    if (!a_.asteptat.empty() && !pastrata) L.push_back("Rularea de azi nu e in istoric: data viitoare nu se compara cu ea.");
    else if (!a_.asteptat.empty() && !bazaJocuri_) L.push_back("Prima rulare pe acest PC: ce s-a masurat azi devine baza pentru data viitoare.");
    if (cod == 1 || cod == 2) {
        for (const std::string& f : cerute_.deFacut) L.push_back("DE FACUT: " + f);
        L.push_back("PICATE:");
        for (std::size_t i = 0; i < rele.size() && i < 4; ++i) {
            std::string d = win7::Ascii(rele[i]->ro.empty() ? rele[i]->detaliu : rele[i]->ro);  // ASCII first, then cut: a cut UTF-8 letter is not a letter
            if (d.size() > 100) d = d.substr(0, 97) + "...";
            L.push_back("  " + rele[i]->nume + ": " + d);
        }
        if (rele.size() > 4) L.push_back(F("  +%zu (toate in raport_win7.json)", rele.size() - 4));
    }
    // the line that is copied by hand (the Windows 7 test PC has no network); a neutral prefix
    std::string ultim = "PENTRU RAPORT: ";
    if (cod == 0) ultim += "DA";
    else if (cod == 3) ultim += F("DA-M %d", manuale_ + static_cast<int>(manualeAzi_.size()));
    else {
        ultim += "NU";
        for (std::size_t i = 0; i < rele.size() && i < 4; ++i) ultim += (i ? ", " : " ") + rele[i]->nume;
        if (rele.size() > 4) ultim += F(" +%zu", rele.size() - 4);
    }
    if (!pcSchimbat_.empty() && cod != 1) ultim += ", PC: " + pc_.placa;
    ultim = win7::Ascii(ultim);
    if (ultim.size() > 70) ultim = ultim.substr(0, 70);
    // the console is 120 columns wide (TEST_AUTOMAT.cmd): a long line goes on, indented, on the next one; 29 lines at most
    std::string s;
    int linii = 0;
    for (std::size_t i = 0; i < L.size() && linii < 29; ++i) {
        std::string a = win7::Ascii(L[i]);
        while (a.size() > 118 && linii < 28) {
            std::size_t t = a.rfind(' ', 118);
            if (t == std::string::npos || t < 40) t = 118;
            s += a.substr(0, t) + "\r\n";
            ++linii;
            a = "    " + a.substr(a[t] == ' ' ? t + 1 : t);
        }
        if (a.size() > 118) a = a.substr(0, 115) + "...";
        s += a + "\r\n";
        ++linii;
    }
    s += ultim + "\r\n";  // always the last line, whatever came before
    if (!a_.rezumat.empty()) fs::ScrieFisier(fs::CaleCompleta(a_.rezumat), s.data(), s.size(), &e);

    if (!a_.rezultat.empty()) {
        const std::wstring r = fs::CaleCompleta(a_.rezultat);
        fs::CreeazaDosare(r, &e);
        fs::ScrieFisier(r + L"\\rezumat_win7.txt", s.data(), s.size(), &e);
        Copiaza(raport_, r + raport_.substr(raport_.find_last_of(L'\\')));
        // only what this run wrote: an older run's file in data\ is not today's result
        if (FisiereWin7() && a_.jocuri && Exista(fisierJocuri_)) Copiaza(fisierJocuri_, r + L"\\jocuri_win7.txt");
        if (FisiereWin7() && a_.jocuri && Exista(fisierVerificat_)) Copiaza(fisierVerificat_, r + L"\\jocuri_de_verificat.txt");
        if (FisiereWin7() && !perfText_.empty() && Exista(fisierPerf_)) Copiaza(fisierPerf_, r + L"\\performanta_win7.txt");
        if (!a_.sysinfo.empty()) CopiazaDosar(fs::CaleCompleta(a_.sysinfo), r + L"\\sistem_win7");
        if (cod == 1) CopiazaDosar(capturi_, r + L"\\capturi_win7");
    }
}

int Selftest::Ruleaza() {
    const double memStart = MemorieMb(false);
    if (!Locuri()) return 2;
    if (a_.doar == L"upd.live") {  // read what the update left before this run can change anything: no window, no scan
        UpdLive();
        bool okLive = false;
        return ScrieRaport(memStart, &okLive) ? (okLive ? 0 : 1) : 2;
    }
    if (Grup("os")) Os();

    aleOmului_ = FisiereleOmului();
    msPorneste_ = MsDeLaPornire();
    const Reper reper;
    const bool pornit = app_.Porneste(), dedesubt = pornit && reper.EDeasupra(app_.Fereastra());
    if (!pornit) {
        Adauga("start.window", false, MsDeLaPornire(), "the launcher could not start: " + app_.Eroare());
        Curatenie();
        ScrieRaport(memStart, nullptr);
        return 2;
    }
    app_.Ui().FaraAnimatii(true);  // the same frame every time: screenshots and comparisons
    const bool primul = Cadru();
    const std::int64_t msPornire = MsDeLaPornire();
    if (!primul) {
        Adauga("start.window", false, msPornire, "the first frame could not be drawn");
        app_.Inchide();
        Curatenie();
        ScrieRaport(memStart, nullptr);
        return 2;
    }
    Start(msPornire);
    Adauga("start.below", dedesubt, 0,
           dedesubt ? "the test's window appeared under the other ones" : "the test's window appeared over the other ones: it would take the screen from a game");
    if (DoarPornire()) {  // one of perf.start's three measured starts, or a copy under another name (RuleazaCopia): nothing else
        Adauga("start.layer", true, 0, PazaDlluriAcum().strat ? "a compatibility layer was on this program before its first line" : kFaraStrat);
        Iesire();
        bool okPornire = false;
        return ScrieRaport(memStart, &okPornire) ? (okPornire ? 0 : 1) : 2;
    }
    Biblioteca();  // always: the screenshots need the library
    if (Grup("lib")) {
        OprireScanare();
        Legaturi();
        Joaca();
        ProbaDiscuri();
    }
    Fisa();
    FisaDirectX();  // always: every page's screenshots come after it
    if (Grup("start")) {
        OSinguraCopie();
        DlluriAlaturi();
        StratulWindows();
    }
    if (Win7()) Istoric();  // the PC line and the earlier runs, before anything is compared
    if (Grup("ui")) {
        Capturi();
        ModGrafic();
        TextTaiat();
        Iconita();
    }
    if (Grup("gfx")) Gfx();
    if (Grup("mem")) Memorie();
    if (Grup("exe")) Exe();
    if (Grup("upd") || Grup("upd.over")) {
        // in data\su (removed at the end): packages the test signs with a key of its own (SelftestUpdate.h)
        facute_.push_back(loc_.date + L"\\" + kDosarUpdate);
        for (VerificareUpdate& v : TesteUpdate(facute_.back(), Grup("upd"), true))
            Adauga(std::move(v.nume), v.ok, v.ms, std::move(v.detaliu));
    }
    if (Grup("net")) Net();
    if (a_.jocuri) Jocuri();
    if (a_.perf) Perf();
    Iesire();
    Curatenie();
    bool ok = false;
    if (!ScrieRaport(memStart, &ok)) return 2;  // no report: the test did not run, as far as anyone can tell
    // the verdict: 1 = NU; on the Windows 7 run, 3 = DA, then the manual tests
    int cod = ok ? 0 : 1;
    if (ok && !a_.asteptat.empty() &&
        (manuale_ > 0 || !manualMereu_.empty() || !pcSchimbat_.empty() || bazaJocuri_ == nullptr || !manualeAzi_.empty()))
        cod = 3;
    if (Win7()) ScrieWin7(cod, MsDeLaPornire());
    return cod;
}

}  // namespace

int RuleazaSelftest(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, std::uint32_t cheie) {
    // the test library is written before the launcher is made: the scan starts with its window and reads --library from its copy
    app::Argumente b = a;
    std::wstring biblioteca;
    std::string eroare;
    // the measured start writes nothing (main.cpp); upd.live reads the updated folder as it is
    if (b.biblioteca.empty() && !b.scanReal && b.doar != L"perf.start" && b.doar != L"upd.live") {
        biblioteca = loc.date + L"\\" + exe::kDosarBiblioteca;
        if (exe::ScrieBibliotecaTest(biblioteca, &eroare)) b.biblioteca = biblioteca;
        else {
            eroare = "the test library could not be written in data\\sl: " + eroare;
            std::string e;
            fs::StergeArbore(biblioteca, &e);  // the part that was written
        }
    }
    Selftest t(b, loc, windows, cheie, b.biblioteca == biblioteca ? biblioteca : std::wstring(), eroare);
    return t.Ruleaza();
}

}  // namespace aero::launcher
