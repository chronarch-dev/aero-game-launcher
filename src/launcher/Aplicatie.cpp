// Aero Game Launcher - see Aplicatie.h.
#include "launcher/Aplicatie.h"
#include "launcher/Pornire.h"
#include "launcher/Selftest.h"

#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <windowsx.h>

#include <algorithm>
#include <cstring>
#include <cwchar>

#include "app/DialogFisier.h"
#include "app/DirectXAparte.h"
#include "app/Discuri.h"
#include "app/Integrare.h"
#include "app/Legaturi.h"
#include "app/Scenarii.h"
#include "app/Zona.h"
#include "common/BuildInfo.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/Reg.h"
#include "common/Sha256.h"
#include "ui/DialogUpdate.h"
#include "update/AgUpdate.h"
#include "update/Changelog.h"
#include "update/LimiteCai.h"
#include "update/PublicKey.h"
#include "update/UltimaVerificare.h"
#include "update/Updater.h"

namespace aero::launcher {
namespace {

using i18n::T;
using i18n::Text;

constexpr UINT kMesajScanare = WM_APP + 1;
constexpr UINT kMesajSha = WM_APP + 2;
constexpr UINT kMesajUpdate = WM_APP + 4;  // the online check: wParam 0 = the package found at start, 1 = done, 2 = downloading
constexpr UINT kMesajDirectX = WM_APP + 6;
constexpr UINT kMesajDeschide = WM_APP + 5;  // a second start has given a file (deDeschis_): opened after that one has its answer
constexpr double kPornitAcum = 1.5;          // seconds: the same game, asked for again so soon, is the same press
constexpr UINT_PTR kTimerUpdate = 1, kTimerScanare = 2, kTimerCapat = 3, kTimerDinNou = 4;
// the window's client area in 96-DPI pixels: the usual size and the smallest (the interface is checked at both: ui.no_clipped_text)
constexpr int kLatime = 1100, kInaltime = 700, kLatimeMin = ui::Interfata::kLatimeMin, kInaltimeMin = 540;

using PGetDpiForWindow = UINT(WINAPI*)(HWND);
using PDwmSet = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

// user32.dll is a KnownDLL and already loaded: GetModuleHandle is enough. The function exists only on Windows 10 1607+.
UINT AlFerestrei(HWND h) {
    static const auto f = Functie<PGetDpiForWindow>(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    return f && h ? f(h) : 0;
}
// a monitor's own scale (Windows 8.1 and newer; before, there is one for all)
UINT AlMonitorului(HMONITOR m) {
    using PGetDpiForMonitor = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static const auto f = Functie<PGetDpiForMonitor>(IncarcaDllSistem(L"shcore.dll"), "GetDpiForMonitor");
    UINT x = 0, y = 0;
    return f && m && SUCCEEDED(f(m, 0 /* MDT_EFFECTIVE_DPI */, &x, &y)) ? x : 0;
}
UINT AlTuturor() {
    const HDC dc = GetDC(nullptr);
    const int d = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 0;
    if (dc) ReleaseDC(nullptr, dc);
    return d > 0 ? static_cast<UINT>(d) : 0;
}
UINT DpiFereastra(HWND h) { return app::DpiDin(AlFerestrei(h), h ? AlMonitorului(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST)) : 0, AlTuturor()); }
UINT DpiMonitor(HMONITOR m) { return app::DpiDin(AlMonitorului(m), 0, AlTuturor()); }

// the work area (without the taskbar) of a monitor
RECT ZonaDeLucru(HMONITOR m) {
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (m && GetMonitorInfoW(m, &mi)) return mi.rcWork;
    RECT r{0, 0, 1024, 768};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    return r;
}

const wchar_t* Locale(i18n::Limba l) { return l == i18n::Limba::Ro ? L"ro-RO" : L"en-US"; }

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool AcelasiDosar(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()), b.c_str(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

// where Epic's launchers, the old one and that of 2026, keep their lists of the games they installed: only read, and they may not be there
void ListeleEpic(app::OptiuniScanare& o) {
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &p)) && p) o.epic = std::wstring(p) + L"\\Epic\\EpicGamesLauncher\\Data\\Manifests";
    if (p) CoTaskMemFree(p);
    p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p)) && p) {
        o.epicNou = std::wstring(p) + L"\\com.epicgames.eglv2";
        o.programEpicNou = std::wstring(p) + L"\\Epic Games\\Launcher\\EpicGamesLauncher.exe";
    }
    if (p) CoTaskMemFree(p);
}

// where the person's shortcuts lie, theirs and those of everybody on this PC: only read, for how they write the games' names
void Scurtaturile(app::OptiuniScanare& o) {
    const auto Pune = [](const KNOWNFOLDERID& id, std::vector<std::wstring>& unde) {
        PWSTR p = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &p)) && p) unde.push_back(p);
        if (p) CoTaskMemFree(p);
    };
    Pune(FOLDERID_Desktop, o.scurtaturiDesktop);
    Pune(FOLDERID_PublicDesktop, o.scurtaturiDesktop);
    Pune(FOLDERID_Programs, o.scurtaturiStart);
    Pune(FOLDERID_CommonPrograms, o.scurtaturiStart);
}

bool Windows64() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow = FALSE;
    return IsWow64Process(GetCurrentProcess(), &wow) && wow;
#endif
}

// "0.9.0.0 · x64 · Release · commit 1a2b3c4 · 2026-12-05 10:00 UTC · MSVC 14.44", for the version card
std::wstring VersiuneCompleta() {
    const build::Version v = build::Ver();
    wchar_t b[64];
    swprintf_s(b, L"%u.%u.%u.%u", v.major, v.minor, v.build, v.rev);
    std::wstring s = b;
    s += L" · ";
    s += build::Arch();
#if defined(AERO_UPDATE_TEST)
    s += L" · UpdateTest";
#elif defined(_DEBUG)
    s += L" · Debug";
#else
    s += L" · Release";
#endif
    s += L" · commit ";
    s += build::Commit();
    const std::int64_t t = build::CommitTime();
    if (t > 0) {
        ULARGE_INTEGER u;
        u.QuadPart = static_cast<ULONGLONG>(t + 11644473600LL) * 10000000ULL;
        FILETIME ft{u.LowPart, u.HighPart};
        SYSTEMTIME st{};
        if (FileTimeToSystemTime(&ft, &st)) {
            swprintf_s(b, L" · %04u-%02u-%02u %02u:%02u UTC", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
            s += b;
        }
    }
    swprintf_s(b, L" · MSVC 14.%d", _MSC_VER % 100);  // the toolset (v143: 14.3x / 14.4x)
    s += b;
    return s;
}

}  // namespace

Aplicatie::Aplicatie(const app::Argumente& a, const app::Locuri& l, const os::Decizie& w, std::uint32_t cheie)
    : a_(a), loc_(l), windows_(w), cheie_(cheie) {
    QueryPerformanceFrequency(&frecventa_);
    QueryPerformanceCounter(&start_);
}

Aplicatie::~Aplicatie() {
    Opreste();
    if (hwnd_) DestroyWindow(hwnd_);
    if (SUCCEEDED(com_)) CoUninitialize();
}

void Aplicatie::Esec(const std::string& e) {
    eroare_ = e;
    if (!a_.FaraOm()) MessageBoxW(hwnd_, json::Utf16(e).c_str(), T(Text::AppName), MB_ICONERROR | MB_OK);
}

double Aplicatie::Timp() const {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart - start_.QuadPart) / static_cast<double>(frecventa_.QuadPart ? frecventa_.QuadPart : 1);
}

void Aplicatie::SeteazaScara(UINT dpi) {
    dpi_ = dpi ? dpi : 96;
    scara_ = a_.dpi > 0 ? static_cast<float>(a_.dpi) / 100.0f : static_cast<float>(dpi_) / 96.0f;
    if (hwnd_) iconita_.Pune(hwnd_, MulDiv(32, static_cast<int>(dpi_), 96), MulDiv(16, static_cast<int>(dpi_), 96));
}

bool Aplicatie::Porneste() {
    com_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    // the selftest starts from the defaults every time (and never saves): the same run on every PC
    app::StareSetari stare = app::StareSetari::Citite;
    std::string deCe;
    if (!a_.FaraOm()) stare = app::Incarca(loc_.setari, setari_, nullptr, &deCe);
    if (!a_.scenariu.empty()) app::DinCod(json::Utf8(a_.nivel), setari_.modGrafic);  // measured at this level from its first image

    // the language: --lang, else the one chosen in Settings, else the Windows display language (the selftest: English)
    i18n::Limba limba = a_.FaraOm() ? i18n::Limba::En : i18n::DinSistem(), x = i18n::Limba::En;
    if (!a_.limba.empty() && i18n::DinCod(json::Utf8(a_.limba), x)) limba = x;
    else if (!setari_.limba.empty() && i18n::DinCod(setari_.limba, x)) limba = x;
    i18n::Seteaza(limba);

    std::string e;
    if (!text_.Porneste(&e)) {
        Esec(json::Utf8(i18n::F(Text::StartNoText, {{L"error", json::Utf16(e)}})));
        return false;
    }
    text_.SeteazaLimba(Locale(limba));
    if (!CreeazaFereastra()) {
        Esec(json::Utf8(i18n::F(Text::StartNoWindow, {{L"error", TextEroare(GetLastError())}})));
        return false;
    }
    if (!PornesteMotor()) return false;
    CompleteazaDate();
    if (!a_.FaraOm()) IncarcaCache();
    Scaneaza(true);
    CalculeazaSha();
    // The selftest's window appears under every other one, in one call. Shown on top (SW_SHOWNOACTIVATE), it did not take the keyboard, and a
    // full-screen game still lost the screen: 6 starts of 6, measured with one; from below, none of 6
    if (a_.FaraOm()) {
        if (!a_.inAfaraEcranului) SetWindowPos(hwnd_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else ShowWindow(hwnd_, setari_.fereastra.maximizata ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    if (!a_.FaraOm()) {  // the selftest never touches updates (its own group checks them, in a folder of its own)
        fs::StergeTemporare(loc_.date);  // what a power cut left of a save
        ImprospateazaWindows();
        ArataRezultatUpdate();
        // one after another: the next is shown when the one before it is closed (Ce::InchideDialog)
        if (reluarePicata_ && !ui_.DialogDeschis()) {  // the program folder may be a mix, and nothing here can finish it
            update::RezultatUpdater r;
            r.problema = "rollback_failed";
            deSpus_.push_back(ui::DialogDupaUpdate(r, {}, build::Label()));
        }
        if (stare != app::StareSetari::Citite)
            deSpus_.push_back(setari_.necitite ? ui::DialogSetariNecitite(deCe) : ui::DialogSetariDeteriorate(loc_.setari + L".damaged"));
        const update::VerdictCale cale = update::VerificaCaile(update::Loc{loc_.dosarExe, loc_.date});
        if (!cale.ok) deSpus_.push_back(ui::DialogCalePreaLunga(cale));
        SpuneUrmatorul();
        // an .agupdate opened from Explorer; what the window already says is read first (it opens when that is closed)
        if (ui_.DialogDeschis()) deDeschis_ = a_.fisier;
        else if (!a_.fisier.empty()) DeschidePachet(a_.fisier);
        PornesteVerificarea(FelVerificare::Pornire);
        if (!FeedLocal()) SetTimer(hwnd_, kTimerUpdate, update::kLaFiecareMs, nullptr);  // the local test feed waits for the button
    }
    Invalideaza();
    return true;
}

void Aplicatie::Pompeaza() {
    MSG m{};
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) continue;  // the window is gone: nothing left to do with it
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

bool Aplicatie::Captura(gfx::Imagine& img) { return Deseneaza(&img); }

bool Aplicatie::FaraVsync(bool fara) {
    if (!hwnd_) return false;
    vsync_ = !fara;
    motor_.reset();  // the old swap chain goes before the new one takes the window
    return PornesteMotor();
}

void Aplicatie::Inchide() {
    if (hwnd_) SendMessageW(hwnd_, WM_CLOSE, 0, 0);
    Pompeaza();
    Opreste();
}

int Aplicatie::Ruleaza() {
    if (!Porneste()) return 2;
    Bucla();
    Opreste();
    return 0;
}

void Aplicatie::RuleazaPentru(DWORD ms) {
    capat_ = false;
    SetTimer(hwnd_, kTimerCapat, ms, nullptr);
    Bucla();
    if (hwnd_) KillTimer(hwnd_, kTimerCapat);
}

void Aplicatie::Bucla() {
    MSG m{};
    bool gata = false;
    while (!gata && !capat_) {
        if (animeaza_ && !minimizata_) {
            // something moves: draw every frame (the engine waits for the screen's refresh), messages in between
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) {
                    gata = true;
                    break;
                }
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            if (gata) break;
            const double t0 = Timp();
            Deseneaza();
            if (Timp() - t0 < 0.004) Sleep(12);  // no vsync (software engine, a hidden window): do not spin
        } else {
            // a still picture: nothing to do until an event (0% processor)
            const BOOL r = GetMessageW(&m, nullptr, 0, 0);
            if (r <= 0) break;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
}

bool Aplicatie::CreeazaFereastra() {
    const HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = &Aplicatie::Proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(iconita::kResursa));  // until SeteazaScara gives the window its own, for its scale
    wc.lpszClassName = kClasa;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    // where: the saved place, brought whole onto the nearest monitor (it may have been on one that is gone), else centred on the
    // main monitor's work area
    const UINT dpi = a_.dpi > 0 ? static_cast<UINT>(MulDiv(a_.dpi, 96, 100)) : DpiFereastra(nullptr);
    RECT r{};
    const auto& f = setari_.fereastra;
    if (f.w >= 200 && f.h >= 200) {
        r = {f.x, f.y, f.x + f.w, f.y + f.h};
        const HMONITOR m = MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
        const UINT acolo = a_.dpi > 0 ? dpi : DpiMonitor(m);
        const RECT zona = app::ZonaFerestrei(ZonaDeLucru(m), windows_.build >= 10240, acolo);
        r = app::LoculSalvat(r, static_cast<UINT>(f.dpi), acolo, zona, app::MarimeMinima(kLatimeMin, kInaltimeMin, acolo, zona));
    } else {
        const RECT lucru = ZonaDeLucru(nullptr);
        const RECT m = app::MarimeFereastra(kLatime, kInaltime, dpi);
        const int w = std::min<int>(m.right, lucru.right - lucru.left);
        const int h = std::min<int>(m.bottom, lucru.bottom - lucru.top);
        r.left = lucru.left + (lucru.right - lucru.left - w) / 2;
        r.top = lucru.top + (lucru.bottom - lucru.top - h) / 2;
        r.right = r.left + w;
        r.bottom = r.top + h;
    }
    DWORD stil = WS_OVERLAPPEDWINDOW;
    if (!a_.scenariu.empty()) {  // the area that is drawn is exactly the one the report speaks of: no frame, in the corner of the main screen
        stil = WS_POPUP;
        const app::Marime& marime = a_.probaFereastra ? app::kProba : app::kFullHd;
        r = a_.inAfaraEcranului ? RECT{0, 0, 1, 1} : RECT{0, 0, marime.w, marime.h};
    }
    hwnd_ = CreateWindowExW(0, kClasa, T(Text::AppName), stil, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr,
                            nullptr, inst, this);
    if (!hwnd_) return false;
    SetPropW(hwnd_, kProprietate, reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(cheie_)));
    SeteazaScara(DpiFereastra(hwnd_));

    // Windows 11 22H2 and newer: Mica in the title bar; Windows 7 and 10 keep their own frame (Aero glass on 7)
    if (windows_.build >= 22621) {
        if (const auto set = Functie<PDwmSet>(IncarcaDllSistem(L"dwmapi.dll"), "DwmSetWindowAttribute")) {
            const DWORD mica = 2;  // DWMSBT_MAINWINDOW
            set(hwnd_, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &mica, sizeof mica);
        }
    }
    return true;
}

SIZE Aplicatie::Zona() const {
    if (a_.inAfaraEcranului) return {app::k4K.w, app::k4K.h};
    RECT c{};
    GetClientRect(hwnd_, &c);
    return {c.right, c.bottom};
}

bool Aplicatie::CronometreazaPlaca(bool da) {
    cronometru_ = da;
    return da && motor_ && motor_->CronometreazaPlaca();
}

bool Aplicatie::PornesteMotor() {
    const SIZE c = Zona();
    gfx::OptiuniMotor o;
    o.fereastra = a_.inAfaraEcranului ? nullptr : hwnd_;
    o.latime = std::max<int>(1, c.cx);
    o.inaltime = std::max<int>(1, c.cy);
    o.vsync = vsync_;
    std::string jurnal;
    motor_ = gfx::CreeazaPrimulMotor(o, &jurnal, randul_.Fara());
    randul_.Pornit();
    if (!motor_) {
        Esec(json::Utf8(i18n::F(Text::StartNoEngine, {{L"log", json::Utf16(jurnal)}})));
        return false;
    }
    if (cronometru_) motor_->CronometreazaPlaca();
    ui::Placa p;
    p.motor = motor_->Tip();
    p.nivel = motor_->Nivel();
    p.memorie = motor_->MemorieVideo();
    p.software = motor_->PlacaSoftware();
    ui_.date().placa = p;
    ui_.date().numePlaca = motor_->Placa();
    return true;
}

void Aplicatie::CompleteazaDate() {
    ui::Date& d = ui_.date();
    d.eticheta = build::Label();
    d.versiuneCompleta = VersiuneCompleta();
    d.windows = windows_;
    d.magazinePornesc = windows_.build >= 10240;
    // the revision is shown, never used for a decision; portable mode reads nothing from the registry (reg.zero)
    std::uint32_t ubr = 0;
    if (!loc_.portabil && reg::CitesteUbr(ubr)) d.ubr = ubr;
    d.windows64 = Windows64();
    d.build64 = sizeof(void*) == 8;
    d.modAles = setari_.modGrafic;
    d.dosare = setari_.dosare;
    d.portabil = loc_.portabil;
    d.updateuri = setari_.updateuri;
    d.canal = build::Canal();
    d.potrivire = -1;
    d.areVerificare = update::Incarca(loc_.date, d.verificare);  // the last online check, if one was recorded
}

void Aplicatie::Invalideaza() {
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

bool Aplicatie::Deseneaza(gfx::Imagine* captura) {
    if (!motor_ || minimizata_) {
        animeaza_ = false;
        return false;
    }
    const SIZE c = Zona();
    const int w = c.cx, h = c.cy;
    if (w <= 0 || h <= 0) return false;
    const bool ecranSchimbat = std::exchange(ecranSchimbat_, false);
    if ((std::exchange(maiIncearca_, false) || ecranSchimbat) && randul_.MaiSlab(motor_->Tip(), motor_->PlacaSoftware(), ecranSchimbat)) {
        motor_.reset();
        if (!PornesteMotor()) {
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            return false;
        }
    }
    if (motor_->Latime() != w || motor_->Inaltime() != h) motor_->Redimensioneaza(w, h);
    if (scaneaza_) {
        ui_.date().scanareUnde = progres_.unde.load(std::memory_order_relaxed);
        ui_.date().scanareDosare = progres_.dosare.load(std::memory_order_relaxed);
    }
    // Not while the requirements tool measures: a driver's memory, in another process and for a moment, is not the launcher's; and where a program's children cannot be
    // counted, a run with one is refused (Masurator::ACreatCopii)
    if (ui_.PaginaCurenta() == ui::Pagina::Fisa && a_.scenariu.empty()) IntreabaDirectX();
    animeaza_ = ui_.Construieste(lista_, w, h, scara_, Timp());
    if (text_.AtlasPlin()) {  // too many new glyphs for one frame: empty the atlas and lay the frame out again
        atlas_.Goleste();
        text_.ResetAtlasPlin();
        animeaza_ = ui_.Construieste(lista_, w, h, scara_, Timp());
    }
    const auto Desenat = [&] {
        const bool da = nuDeseneaza_ != motor_->Tip() && motor_->Deseneaza(lista_, captura) && !motor_->Pierdut();
        if (!da || !motor_->Amanat()) randul_.Cadru(motor_->Tip(), motor_->PlacaSoftware(), da);  // put off (a full-screen game has the card): it says nothing about the engine yet
        return da;
    };
    if (Desenat()) {
        if (!motor_->Amanat()) return true;
        SetTimer(hwnd_, kTimerDinNou, 250, nullptr);  // after a full-screen game nothing else would draw the window until the mouse moves
        return !captura;                              // and what was read back is an older frame
    }
    // the device is gone (driver updated or reset), or it cannot draw: a new engine, the same order (Direct3D 11 -> 9 -> software), without one that has not drawn at all
    motor_.reset();
    if (PornesteMotor()) {
        Invalideaza();  // one more frame: it may be another card, and the version card asks about it there
        animeaza_ = ui_.Construieste(lista_, w, h, scara_, Timp());
        return Desenat();
    }
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    return false;
}

LRESULT CALLBACK Aplicatie::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Aplicatie* a = nullptr;
    if (m == WM_NCCREATE) {
        a = static_cast<Aplicatie*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(a));
        if (a) a->hwnd_ = h;
    } else {
        a = reinterpret_cast<Aplicatie*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    const LRESULT r = a ? a->Mesaj(m, w, l) : DefWindowProcW(h, m, w, l);
    if (m == WM_NCDESTROY && a) {  // the window is gone: nothing may use it again (the destructor, Inchide)
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        a->hwnd_ = nullptr;
    }
    return r;
}

LRESULT Aplicatie::Mesaj(UINT m, WPARAM w, LPARAM l) {
    const float x = static_cast<float>(GET_X_LPARAM(l)), y = static_cast<float>(GET_Y_LPARAM(l));
    // the selftest drives the interface itself: the real mouse and keyboard must not change its frames (a cursor resting over
    // the window would light a row up) nor start anything (Play) while it runs
    if (a_.FaraOm() && ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST) || m == WM_MOUSELEAVE))
        return DefWindowProcW(hwnd_, m, w, l);
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd_, &ps);
            EndPaint(hwnd_, &ps);
            Deseneaza();
            return 0;
        }
        case WM_SIZE:
            if (a_.inAfaraEcranului) return 0;  // what is drawn has nothing to do with this window
            minimizata_ = w == SIZE_MINIMIZED;
            if (motor_) motor_->Redimensioneaza(minimizata_ ? 0 : LOWORD(l), minimizata_ ? 0 : HIWORD(l));
            if (!minimizata_) Deseneaza();  // live while the edge is dragged
            return 0;
        case WM_DPICHANGED: {
            SeteazaScara(HIWORD(w));
            const RECT* r = reinterpret_cast<const RECT*>(l);
            SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            Invalideaza();
            return 0;
        }
        case WM_GETMINMAXINFO: {
            const UINT dpi = a_.dpi > 0 ? static_cast<UINT>(MulDiv(a_.dpi, 96, 100)) : dpi_;
            const RECT lucru = ZonaDeLucru(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST));
            const SIZE s = app::MarimeMinima(kLatimeMin, kInaltimeMin, dpi, app::ZonaFerestrei(lucru, windows_.build >= 10240, dpi));
            reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize = {s.cx, s.cy};
            return 0;
        }
        // the screen has changed, or the person has come back to this window: a better engine than the one it has fallen to may work again
        case WM_DISPLAYCHANGE:
            ecranSchimbat_ = true;
            Invalideaza();
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(w) != WA_INACTIVE) {
                maiIncearca_ = true;
                Invalideaza();
            }
            break;
        case WM_MOUSEMOVE:
            if (!urmarireMouse_) {
                TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, hwnd_, 0};
                urmarireMouse_ = TrackMouseEvent(&t) != FALSE;
            }
            if (ui_.Misca(x, y)) Invalideaza();
            return 0;
        case WM_MOUSELEAVE:
            urmarireMouse_ = false;
            if (ui_.Iese()) Invalideaza();
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            if (ui_.DialogNecitit(Timp())) return 0;
            SetCapture(hwnd_);
            // Windows sends the third press of a fast series as a first one again: in the same place, right after a double click, it still belongs to that
            const POINT aici{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            const DWORD acum = static_cast<DWORD>(GetMessageTime());
            if (m == WM_LBUTTONDBLCLK || ui::TineDeDublu(acum - dubluLa_, GetDoubleClickTime(), aici.x - dubluUnde_.x, aici.y - dubluUnde_.y,
                                                         GetSystemMetrics(SM_CXDOUBLECLK), GetSystemMetrics(SM_CYDOUBLECLK))) {
                if (m == WM_LBUTTONDBLCLK) {  // a third one that was left out does not make the series longer
                    dubluLa_ = acum;
                    dubluUnde_ = aici;
                }
                Executa(ui_.DubluClick(x, y));
            } else {
                ui_.Jos(x, y);
                Invalideaza();
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd_) ReleaseCapture();
            Executa(ui_.Sus(x, y));
            return 0;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(l) != hwnd_ && ui_.TineMouse()) {
                ui_.Sus(-1.0e6f, -1.0e6f);  // the drag was taken away (Alt+Tab, a dialog): let go
                Invalideaza();
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (ui_.Roata(static_cast<float>(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA)) Invalideaza();
            return 0;
        case WM_KEYDOWN:  // bit 30: the key was already down, this is its repeat
            if (ui_.DialogNecitit(Timp())) return 0;
            Executa(ui_.Tasta(static_cast<unsigned>(w), GetKeyState(VK_CONTROL) < 0, (l & (LPARAM{1} << 30)) != 0, GetKeyState(VK_SHIFT) < 0));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(l) == HTCLIENT) {
                SetCursor(LoadCursorW(nullptr, ui_.PesteLegatura() ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_COPYDATA: {
            // a second start of the same launcher hands over the file it was given (an .agupdate opened from Explorer)
            const auto* cd = reinterpret_cast<const COPYDATASTRUCT*>(l);
            if (!cd || cd->dwData != kCopiereFisier || !cd->lpData || cd->cbData % sizeof(wchar_t) || cd->cbData > 65534) return FALSE;
            std::wstring fisier(static_cast<const wchar_t*>(cd->lpData), cd->cbData / sizeof(wchar_t));
            fisier = fisier.c_str();  // up to the first NUL
            if (fisier.empty()) return FALSE;
            deDeschis_ = fisier;  // the answer now: checking a big package on an old disk takes longer than the other one waits
            PostMessageW(hwnd_, kMesajDeschide, 0, 0);
            return TRUE;
        }
        case kMesajDeschide: DeschideCeAsteapta(); return 0;
        case kMesajArata:
            ++aratari_;
            if (a_.FaraOm()) return 0;  // app.single only counts it: the test window never takes the keyboard from anyone
            if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
            SetForegroundWindow(hwnd_);
            return 0;
        case kMesajScanare: PeScanareGata(); return 0;
        case kMesajUpdate: PeVerificare(w, l); return 0;
        case WM_TIMER:
            if (w == kTimerUpdate) PornesteVerificarea(FelVerificare::Periodic);
            if (w == kTimerScanare) Invalideaza();  // the spinner's next step and the new count
            if (w == kTimerCapat) capat_ = true;
            if (w == kTimerDinNou) {
                KillTimer(hwnd_, kTimerDinNou);
                Invalideaza();
            }
            return 0;
        case kMesajSha: {
            std::wstring s;
            {
                std::lock_guard<std::mutex> g(mutex_);
                s = shaRezultat_;
            }
            if (sha_.joinable()) sha_.join();
            ui_.date().sha256 = s;
            ui_.date().shaGata = true;
            // "Matches the official release": the signed manifest of the installed version (kept by every install and update)
            // lists this exe with this SHA-256; a build nobody installed from an official package says it is unofficial
            ui_.date().potrivire = s.empty() ? -1 : update::PotrivireOficiala(LocUpdate(), json::Utf8(s), update::CheiaDeIncredere());
            Invalideaza();
            return 0;
        }
        case kMesajDirectX:
            if (directx_.joinable()) directx_.join();  // after this nobody else writes the answer
            ui_.date().directx = directxRezultat_;
            ui_.date().directxGata = true;
            Invalideaza();
            return 0;
        case WM_CLOSE:
            SalveazaSetari();
            DestroyWindow(hwnd_);
            return 0;
        case WM_ENDSESSION:  // Windows closes: no WM_CLOSE comes, and the process may end right after this
            if (w) SalveazaSetari();
            return 0;
        case WM_DESTROY:
            RemovePropW(hwnd_, kProprietate);
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

void Aplicatie::SpuneUrmatorul() {
    if (deSpus_.empty() || ui_.DialogDeschis()) return;
    ui_.ArataDialog(std::move(deSpus_.front()));
    deSpus_.erase(deSpus_.begin());
}

void Aplicatie::DeschideCeAsteapta() {
    if (deDeschis_.empty() || ui_.DialogDeschis()) return;  // what the window says is read first: it is opened when that is closed
    const std::wstring f = std::move(deDeschis_);
    deDeschis_.clear();
    DeschidePachet(f);
    Invalideaza();
}

void Aplicatie::Executa(const ui::Actiune& a) {
    if (a.ce != ui::Ce::Nimic && a.ce != ui::Ce::Pagina) Taci(mesajTrecator_);
    switch (a.ce) {
        case ui::Ce::Nimic: break;
        case ui::Ce::ModGrafic:  // drawn at once, no restart
            setari_.modGrafic = a.mod;
            ui_.date().modAles = a.mod;
            SalveazaSetari();
            break;
        case ui::Ce::Joaca: Joaca(a.index); break;
        case ui::Ce::PrinMagazin:
            if (a.index >= 0 && a.index < static_cast<int>(ui_.date().jocuri.size())) {
                app::SchimbaPrinMagazin(setari_, app::CheieMagazin(ui_.date().jocuri[static_cast<std::size_t>(a.index)]));
                AlegePornirea(ui_.date().jocuri);
                SalveazaSetari();
            }
            break;
        case ui::Ce::AdaugaDosar: AdaugaDosar(); break;
        case ui::Ce::StergeDosar:
            if (a.index >= 0 && app::EliminaDosar(setari_, static_cast<std::size_t>(a.index))) {
                ui_.date().dosare = setari_.dosare;
                CautaIar();
                SalveazaSetari();
            }
            break;
        case ui::Ce::OpresteScanarea:
            ordine_.Oprit(scaneaza_);
            opresteScanare_ = true;  // the scan says so itself, at its next folder
            break;
        case ui::Ce::Limba: SchimbaLimba(a.limba); break;
        case ui::Ce::Updateuri:
            setari_.updateuri = a.updateuri;
            ui_.date().updateuri = a.updateuri;
            if (!verifica_) Taci(mesajUpdate_);  // "offered at the next start" is not true with updates off
            SalveazaSetari();
            break;
        case ui::Ce::CautaUpdate: PornesteVerificarea(FelVerificare::Buton); break;
        case ui::Ce::UpdateDinFisier: AlegePachet(); break;
        case ui::Ce::InstaleazaUpdate: InstaleazaPachet(); break;
        case ui::Ce::InchideDialog:
            pachet_.clear();
            SpuneUrmatorul();
            DeschideCeAsteapta();
            SpuneCeNuIncape();
            break;
        case ui::Ce::CopiazaTot: Copiaza(ui_.TextFisa()); break;
        case ui::Ce::CopiazaSha: Copiaza(ui_.date().sha256); break;
        case ui::Ce::StergeVerificare: {
            std::string e;
            if (update::StergeUltimaVerificare(loc_.date, &e)) {
                ui_.date().areVerificare = false;
                ui_.date().verificare = {};
            }
            break;
        }
        case ui::Ce::Deschide:
            // only the addresses of app/Legaturi.h (the interface builds them; never from data)
            if (a.url.rfind(L"https://", 0) == 0 && reinterpret_cast<INT_PTR>(ShellExecuteW(hwnd_, L"open", a.url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
                const DWORD e = GetLastError();  // no browser: said, with the address
                Spune([url = a.url, e] { return i18n::F(Text::PlayFailed, {{L"name", url}, {L"error", TextEroare(e)}}); }, mesajTrecator_, Text::AppName);
            }
            break;
        case ui::Ce::Pagina: break;
    }
    Invalideaza();
}

void Aplicatie::Spune(std::function<std::wstring()> text, std::wstring& al, Text titlu, bool inFereastra) {
    const std::wstring m = text();
    std::wstring& mesaj = ui_.date().mesaj;
    if (inFereastra) ui_.Spune(m, al, T(titlu));
    else {
        Taci(al);
        mesaj = al = m;
    }
    if (!al.empty() && mesaj == al) {
        refaMesajul_ = std::move(text);
        alMesajului_ = &al;
        titlulMesajului_ = titlu;
        mesajInFereastra_ = inFereastra;
    }
}

// a long one that came while a window was open is cut in the line: its own window now, when that one is closed
void Aplicatie::SpuneCeNuIncape() {
    const std::wstring& mesaj = ui_.date().mesaj;
    if (ui_.DialogDeschis() || !mesajInFereastra_ || mesaj.empty() || !alMesajului_ || mesaj != *alMesajului_ || ui_.IncapeMesaj(mesaj)) return;
    Spune(std::function<std::wstring()>(refaMesajul_), *alMesajului_, titlulMesajului_);
}

// on an older Windows neither store's program runs: a copy of the launcher that was carried there starts every game by itself
void Aplicatie::AlegePornirea(std::vector<app::Joc>& jocuri) const {
    app::AlegePornirea(jocuri, ui_.date().magazinePornesc ? setari_.prinMagazin : std::vector<std::string>());
}

void Aplicatie::Joaca(int index) {
    if (index < 0 || index >= static_cast<int>(ui_.date().jocuri.size())) return;
    const app::Joc j = ui_.date().jocuri[static_cast<std::size_t>(index)];  // its own: a search that ends while Windows starts the game puts another list there
    const std::wstring care = j.cheie.empty() ? j.exe : j.cheie;  // two games in one DOSBox are two
    if (care == sePorneste_ || (care == pornit_ && Timp() - pornitLa_ < kPornitAcum)) return;  // many old games do not look whether they already run: there would be two
    // ShellExecuteEx also asks for administrator rights when a game's manifest needs them (CreateProcess would just fail).
    app::Pornire p;
    SHELLEXECUTEINFOW si = app::DePornit(j, hwnd_, Exista, p);
    sePorneste_ = care;
    const bool a_pornit = porneste_ ? porneste_(si) : ShellExecuteExW(&si) != FALSE;
    const DWORD e = GetLastError();
    sePorneste_.clear();
    if (a_pornit) {
        pornit_ = care;
        pornitLa_ = Timp();
    } else if (e != ERROR_CANCELLED) {  // "No" to Windows' question about administrator rights is an answer, not an error
        Spune([nume = j.nume, e] { return i18n::F(Text::PlayFailed, {{L"name", nume}, {L"error", TextEroare(e)}}); }, mesajTrecator_, Text::AppName);
    }
}

void Aplicatie::AdaugaDosar() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))) || !d) return;
    DWORD opt = 0;
    d->GetOptions(&opt);
    d->SetOptions(app::OptiuniDosar(opt));
    d->SetTitle(T(Text::AddFolderTitle));
    std::wstring cale;
    if (SUCCEEDED(d->Show(hwnd_))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(d->GetResult(&it)) && it) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) cale = p;
            if (p) CoTaskMemFree(p);
            it->Release();
        }
    }
    d->Release();
    if (!cale.empty()) AdaugaDosar(cale);
}

void Aplicatie::AdaugaDosar(const std::wstring& cale) {
    // nothing here opens a folder: one of them may be on a disk that sleeps, and the window would wait for it. What only the disk knows (is it one of
    // the others by another way? was it inside a removed one?) the search finds out, and PeScanareGata decides
    Adaugat nou{cale, Dosarele()};
    if (!app::AdaugaDosar(setari_, cale)) {  // already in the library: the person has put something new in it, so it is searched again
        CautaIar();
        return;
    }
    adaugate_.push_back(std::move(nou));
    ui_.date().dosare = setari_.dosare;
    CautaIar();
    SalveazaSetari();
}

void Aplicatie::AlegePachet() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))) || !d) return;
    DWORD opt = 0;
    d->GetOptions(&opt);
    d->SetOptions(app::OptiuniFisier(opt));
    d->SetTitle(T(Text::InstallFromFile));
    const COMDLG_FILTERSPEC filtru[] = {{T(Text::UpdateFileFilter), L"*.agupdate"}};
    d->SetFileTypes(1, filtru);
    std::wstring cale;
    if (SUCCEEDED(d->Show(hwnd_))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(d->GetResult(&it)) && it) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) cale = p;
            if (p) CoTaskMemFree(p);
            it->Release();
        }
    }
    d->Release();
    if (!cale.empty()) DeschidePachet(cale);
}

// The same checks the updater makes again before it installs: the signature with the key this build trusts, the product, the
// architecture, newer than this launcher, the minimum build; then the signed changelog for the window.
void Aplicatie::DeschidePachet(const std::wstring& cale) {
    pachet_.clear();
    const HCURSOR vechi = SetCursor(LoadCursorW(nullptr, IDC_WAIT));  // a big package on an old disk: a second or two
    const std::uint8_t* cheie = update::CheiaDeIncredere();
    const update::Rezultat v = update::Verifica(fs::CaleCompleta(cale), cheie);
    SetCursor(vechi);
    if (!v.Ok()) {
        ui_.ArataDialog(ui::DialogRefuzat(v.problema, v.motiv));
        return;
    }
    const build::Version b = build::Ver();
    const update::Problema p = update::Potrivire(v.manifest, json::Utf8(build::Arch()).c_str(), b.build, b.rev);
    if (p != update::Problema::Niciuna) {
        ui_.ArataDialog(ui::DialogRefuzat(p, update::Motiv::Niciunul, ui::SursaPachet::Fisier, v.manifest.minWindows));
        return;
    }
    OferaPachet(fs::CaleCompleta(cale), v.manifest, ui::SursaPachet::Fisier, false);
}

void Aplicatie::OferaPachet(const std::wstring& cale, const update::Manifest& m, ui::SursaPachet sursa, bool laPornire) {
    pachet_.clear();
    std::vector<std::uint8_t> mb, sig, cl;
    std::string e;
    update::Changelog c;
    update::Motiv motiv = update::Motiv::Niciunul;
    if (!update::CitesteSemnat(cale, m, update::CheiaDeIncredere(), mb, sig, cl, &e, &motiv)) {
        // it changed since it was verified, or the disk could not read it now: then nothing is deleted
        if (sursa == ui::SursaPachet::Descarcat && !update::EDinDisc(motiv)) fs::StergeFisier(cale, &e);
        ui_.ArataDialog(ui::DialogRefuzat(update::Problema::Deteriorat, motiv, sursa));
        return;
    }
    if (!cl.empty())  // in the launcher's language (its "i18n" translation)
        update::CitesteChangelog(std::string_view(reinterpret_cast<const char*>(cl.data()), cl.size()), c, i18n::Cod(i18n::Curenta()));
    pachet_ = cale;
    const std::string eticheta = c.eticheta.empty() ? ui::EtichetaManifest(m) : c.eticheta;
    ui_.ArataDialog(laPornire ? ui::DialogGata(eticheta, c) : ui::DialogVerificat(eticheta, c));
}

bool Aplicatie::FeedLocal() const {
#if defined(AERO_UPDATE_TEST)
    return a_.updateFeed.rfind(L"http://127.0.0.1:", 0) == 0 && update::AdresaPermisa(a_.updateFeed, true);
#else
    return false;  // the official builds ignore --update-feed
#endif
}

void Aplicatie::PornesteVerificarea(FelVerificare f) {
    if (verifica_) {  // one at a time: the button waits for the automatic one and takes its result
        if (f == FelVerificare::Buton) {
            butonAsteapta_ = true;
            Spune([] { return std::wstring(T(Text::UpdateChecking)); }, mesajUpdate_, Text::Updates);
        }
        return;
    }
    if (online_.joinable()) online_.join();
    const bool local = FeedLocal();
    const app::ModUpdate mod = setari_.updateuri;
    const bool online = f == FelVerificare::Buton || (!local && mod != app::ModUpdate::Oprit);
    // at start the download folder is always tidied, also with updates off (else the package installed with the button would stay
    // in download\ forever); the offer of a package downloaded before ("<label> is ready") only when updates are not off
    const bool laPornire = f == FelVerificare::Pornire;
    const bool descarcatInainte = laPornire && mod != app::ModUpdate::Oprit;
    if (!online && !laPornire) return;

    update::CerereOnline c;
    c.feed = local ? a_.updateFeed : update::AdresaFeed(build::Canal());
    c.prefix = local ? update::OrigineLocala(json::Utf8(a_.updateFeed)) : update::PrefixOficial();
    c.httpLocal = local;
    c.descarca = f == FelVerificare::Buton || mod == app::ModUpdate::Automat;
    c.arch = json::Utf8(build::Arch());
    const build::Version v = build::Ver();
    c.build = v.build;
    c.rev = v.rev;
    c.loc = LocUpdate();
    c.cheie = update::CheiaDeIncredere();
    c.anulare = &anulare_;
    if (f != FelVerificare::Buton) {  // asked for by the person: really looked at again
        c.shaRefuzat = shaRefuzat_;
        c.problemaRefuzat = problemaRefuzat_;
        c.windowsRefuzat = windowsRefuzat_;
    }
    wchar_t agent[64];
    swprintf_s(agent, L"AeroGameLauncher/%u.%u.%u.%u", v.major, v.minor, v.build, v.rev);  // the program, nothing about the person
    c.agent = agent;
    const HWND h = hwnd_;
    c.laDescarcare = [h]() { PostMessageW(h, kMesajUpdate, 2, 0); };
    fel_ = f;
    verifica_ = true;
    if (f == FelVerificare::Buton) Spune([] { return std::wstring(T(Text::UpdateChecking)); }, mesajUpdate_, Text::Updates);
    online_ = std::thread([this, c, online, laPornire, descarcatInainte, h]() {
        if (laPornire) {
            // deletes every package that is not newer than this launcher (and any piece of one); keeps a newer, whole one
            update::RezultatOnline p;
            p.stare = update::StareOnline::LaZi;
            try {
                p = update::PachetDescarcat(c.loc, c.arch, c.build, c.rev, c.cheie);
            } catch (...) {  // out of memory: nothing is offered now, the next start looks again
            }
            if (descarcatInainte) {
                {
                    std::lock_guard<std::mutex> g(mutex_);
                    rezPornire_ = std::move(p);
                }
                PostMessageW(h, kMesajUpdate, 0, 0);
            }
        }
        if (online) {
            update::RezultatOnline r;
            try {
                r = update::VerificaOnline(c);
            } catch (...) {
                r.stare = update::StareOnline::Oprita;  // out of memory: this check says nothing, the next one tries again
            }
            std::lock_guard<std::mutex> g(mutex_);
            rezOnline_ = std::move(r);
        }
        PostMessageW(h, kMesajUpdate, 1, online ? 1 : 0);
    });
}

void Aplicatie::PeVerificare(WPARAM ce, LPARAM online) {
    if (ce == 2) {  // the package started downloading
        if (fel_ == FelVerificare::Buton || butonAsteapta_) Spune([] { return std::wstring(T(Text::UpdateDownloading)); }, mesajUpdate_, Text::Updates);
        Invalideaza();
        return;
    }
    if (ce == 0) {  // at start: a package an earlier automatic check downloaded ("<label> is ready. Install it now?")
        update::RezultatOnline p;
        {
            std::lock_guard<std::mutex> g(mutex_);
            p = std::move(rezPornire_);
            rezPornire_ = {};
        }
        if (p.stare == update::StareOnline::Gata && !ui_.DialogDeschis()) {
            OferaPachet(p.pachet, p.manifest, ui::SursaPachet::Descarcat, true);
            pachetPornire_ = p.pachet;
        }
        Invalideaza();
        return;
    }
    if (online_.joinable()) online_.join();
    verifica_ = false;
    update::RezultatOnline r;
    {
        std::lock_guard<std::mutex> g(mutex_);
        r = std::move(rezOnline_);
        rezOnline_ = {};
    }
    // the last online check, kept only on this PC (<data>\update_check.json): every
    // check that ran to its end replaces it (a stopped one says nothing new); the version card shows it at once
    if (online && update::SeInregistreaza(r.stare)) {
        const std::string win = json::Utf8(windows_.nume) + (windows_.build ? ", build " + std::to_string(windows_.build) : std::string());
        update::UltimaVerificare u = update::Inregistrare(r, update::OraLocala(), win, json::Utf8(VersiuneDllSistem(L"winhttp.dll")),
                                                          json::Utf8(build::Label()), std::string(build::Canal()));
        std::string e;
        update::Salveaza(loc_.date, u, &e);  // not saved (a full disk): the card still shows it until the launcher closes
        ui_.date().verificare = std::move(u);
        ui_.date().areVerificare = true;
    }
    const bool asteptat = butonAsteapta_;
    butonAsteapta_ = false;
    // the button came while the start found only the old package, or while "Notify me only" just looked: now the real check
    if (asteptat && (!online || (fel_ != FelVerificare::Buton && r.stare == update::StareOnline::Disponibil))) {
        PornesteVerificarea(FelVerificare::Buton);
        Invalideaza();
        return;
    }
    if (!online) return;
    if (r.stare == update::StareOnline::Refuzat) {
        shaRefuzat_ = r.sha256;
        problemaRefuzat_ = r.problema;
        windowsRefuzat_ = r.minWindows;
    }
    const bool gata = r.stare == update::StareOnline::Gata, apasat = fel_ == FelVerificare::Buton || asteptat, buton = apasat && !(gata && ui_.DialogDeschis());
    const auto spune = [r, buton, winhttp = json::Utf8(VersiuneDllSistem(L"winhttp.dll"))] { return ui::MesajOnline(r, buton, winhttp); };  // Windows 7: KB3140245
    const bool acelasi = gata && !pachetPornire_.empty() && AcelasiDosar(r.pachet, pachetPornire_);
    switch (ui::CeUrmeaza(r.stare, apasat, ui_.DialogDeschis(), acelasi, !spune().empty(), setari_.updateuri == app::ModUpdate::Oprit)) {
        case ui::DupaCautare::Ofera:
            Taci(mesajUpdate_);
            OferaPachet(r.pachet, r.manifest, ui::SursaPachet::Descarcat, false);  // "Verified: <label>", the changelog, Install
            break;
        case ui::DupaCautare::Spune: Spune(spune, mesajUpdate_, Text::Updates, buton); break;
        case ui::DupaCautare::Taci: Taci(mesajUpdate_); break;
        case ui::DupaCautare::Nimic: break;
    }
    Invalideaza();
}

void Aplicatie::InstaleazaPachet() {
    if (pachet_.empty()) return;
    std::wstring e;
    if (!PornesteUpdater(loc_, pachet_, &e, FeedLocal() ? a_.updateFeed : std::wstring())) {
        ui_.ArataDialog(ui::DialogNuPorneste(e));
        pachet_.clear();
        return;
    }
    pachet_.clear();
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);  // the updater waits for this window to close, installs, and starts the launcher again
}

void Aplicatie::ImprospateazaWindows() {
    if (loc_.portabil) return;
    // the signed list the last install or update left; not of this build (one copied by hand): nothing is told
    const std::wstring upd = update::DosarUpdate(LocUpdate());
    std::vector<std::uint8_t> mb, sig;
    std::string e;
    if (!fs::CitesteFisier(upd + L"\\installed.json", mb, 16u << 20, &e) || !fs::CitesteFisier(upd + L"\\installed.sig", sig, 1u << 20, &e)) return;
    const update::Rezultat v = update::VerificaManifest(mb, sig, update::CheiaDeIncredere());
    const build::Version b = build::Ver();
    if (v.Ok() && v.manifest.build == b.build && v.manifest.rev == b.rev) app::ImprospateazaIntrarea(app::DatePentru(v.manifest, build::Label(), LocUpdate()));
}

void Aplicatie::ArataRezultatUpdate() {
    const update::Loc u = LocUpdate();
    if (!Exista(update::FisierRezultat(u))) return;
    update::RezultatUpdater r;
    const bool citit = update::CitesteRezultat(u, r);
    std::string e;
    fs::StergeFisier(update::FisierRezultat(u), &e);  // shown once
    if (!citit || r.problema == "cleanup") return;  // "cleanup": that update was announced already (update/Updater.h)
    update::Changelog c;
    std::vector<std::uint8_t> b;
    if (r.ok && fs::CitesteFisier(update::FisierChangelog(u), b, 16u << 20, &e))
        update::CitesteChangelog(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), c, i18n::Cod(i18n::Curenta()));
    ui_.ArataDialog(ui::DialogDupaUpdate(r, c, build::Label()));
}

void Aplicatie::Copiaza(const std::wstring& s) {
    if (s.empty() || !OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    bool pus = false;
    const std::size_t n = (s.size() + 1) * sizeof(wchar_t);
    if (const HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n)) {
        if (void* p = GlobalLock(g)) {
            std::memcpy(p, s.c_str(), n);
            GlobalUnlock(g);
            pus = SetClipboardData(CF_UNICODETEXT, g) != nullptr;
            if (!pus) GlobalFree(g);
        } else {
            GlobalFree(g);
        }
    }
    CloseClipboard();
    if (pus) Spune([] { return std::wstring(T(Text::Copied)); }, mesajTrecator_, Text::AppName);
}

void Aplicatie::SchimbaLimba(i18n::Limba l) {
    i18n::Seteaza(l);
    text_.SeteazaLimba(Locale(l));
    setari_.limba = i18n::Cod(l);
    // the status line was in the other language: said again in this one, because it may still be true
    std::wstring& mesaj = ui_.date().mesaj;
    std::wstring* const al = !mesaj.empty() && alMesajului_ && mesaj == *alMesajului_ ? alMesajului_ : nullptr;
    for (std::wstring* m : {&mesajSetari_, &mesajUpdate_, &mesajTrecator_, &mesajCautare_}) m->clear();
    mesaj.clear();
    if (al) mesaj = *al = refaMesajul_();
    SetWindowTextW(hwnd_, T(Text::AppName));
    SpuneCeNuIncape();  // it may be longer in this language
    SalveazaSetari();
}

void Aplicatie::PastreazaPozitia() {
    RECT r{};
    bool maximizata = false;
    if (!hwnd_ || !app::LoculNormal(hwnd_, r, maximizata)) return;
    auto& f = setari_.fereastra;
    f.maximizata = maximizata;
    f.x = r.left;
    f.y = r.top;
    f.w = r.right - r.left;
    f.h = r.bottom - r.top;
    f.dpi = a_.dpi > 0 ? MulDiv(a_.dpi, 96, 100) : static_cast<int>(dpi_);
}

void Aplicatie::SalveazaSetari() {
    if (a_.doar == L"perf.start") return;  // a measured start writes only its report
    PastreazaPozitia();
    std::string e;
    if (app::Salveaza(FisierSetari(), setari_, &e)) Taci(mesajSetari_);  // what was said about the last time is not true any more
    else Spune([e] { return i18n::F(Text::SettingsNotSaved, {{L"error", i18n::DeCe(e)}}); }, mesajSetari_, Text::Settings);
}

std::wstring Aplicatie::FisierCache() const { return a_.selftest ? loc_.date + L"\\" + kCacheSelftest : loc_.biblioteca; }
std::wstring Aplicatie::FisierSetari() const { return a_.selftest ? loc_.date + L"\\" + kSetariSelftest : loc_.setari; }

void Aplicatie::IncarcaCache() {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(loc_.biblioteca, b, 64u << 20, &e)) return;  // none yet: the scan fills it
    std::vector<app::Joc> j;
    if (!app::DinJson(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), j)) return;
    app::ArataMagazinele(j);
    AlegePornirea(j);
    ui_.PuneJocurile(std::move(j));
}

app::OptiuniScanare Aplicatie::Dosarele() const {
    app::OptiuniScanare o;
    o.dosare = setari_.dosare;
    o.excluse = setari_.excluse;
    if (!a_.biblioteca.empty() && !proba_) o.dosare.push_back(fs::CaleCompleta(a_.biblioteca));
    return o;
}

void Aplicatie::CautaIar() {
    // what the last search said ("stopped", "limit reached") is about the last one
    Taci(mesajCautare_);
    Scaneaza(false);
}

void Aplicatie::ProbaCautare(const std::vector<std::wstring>& discuri, std::size_t maxDosare, std::size_t opresteDupaIntrebari) {
    proba_ = !discuri.empty();
    probaDiscuri_ = discuri;
    probaMax_ = maxDosare;
    probaIntrebari_ = opresteDupaIntrebari;
    if (proba_) return;
    setari_.dosare.clear();  // the selftest starts from the defaults: no folders of its own
    setari_.excluse.clear();
    ui_.date().dosare.clear();
}

void Aplicatie::Scaneaza(bool cuDiscuri) {
    if (scaneaza_) {  // one at a time: the newest folder list is scanned right after, and drives still being walked wait for it
        if (ordine_.CerutInTimp(areDiscuri_)) opresteScanare_ = true;
        return;
    }
    if (scanare_.joinable()) scanare_.join();
    app::OptiuniScanare o = Dosarele();
    o.desktopGames = a_.scanReal && !proba_;
    std::vector<app::InfoDisc> litere;
    if (proba_) {
        o.maxDosare = probaMax_;
        o.opresteDupaIntrebari = probaIntrebari_;
        if (cuDiscuri) o.discuri = probaDiscuri_;
    } else if (cuDiscuri && app::CautaPeDiscuri(loc_.portabil, a_.scanReal)) {  // read only
        app::CititorWindows cititor;
        litere = app::Litere(cititor);
        for (const app::InfoDisc& d : litere)
            if (d.tip == DRIVE_FIXED) o.discuri.push_back(d.radacina);
        if (!reg::Portabil()) (void)reg::CitesteSteam(o.steam);  // a portable copy asks the registry for nothing: it finds Steam on the drives
    }
    if (!proba_ && app::CautaPeDiscuri(loc_.portabil, a_.scanReal)) {  // also when only the person's folders are searched: a game keeps its name
        ListeleEpic(o);
        Scurtaturile(o);
    }
    o.opreste = &opreste_;
    o.opresteOmul = &opresteScanare_;
    o.clientSteam = statUltima_.clientSteam;
    o.clientEpic = statUltima_.clientEpic;
    o.cheiVechi = statUltima_.neintrebate;
    o.stiute = statUltima_.cai;
    o.progres = &progres_;
    opresteScanare_ = false;
    progres_.dosare = 0;
    progres_.unde = 0;
    scaneaza_ = true;
    cuDiscuri_ = cuDiscuri;
    areDiscuri_ = !o.discuri.empty();
    inCautare_ = std::move(adaugate_);
    adaugate_.clear();
    ui_.date().scaneaza = true;
    ui_.date().scanareLocuri = app::LocuriScanare(o);
    // the window is drawn again for the count and the spinner only this often, not at every refresh of the screen: walking the drives
    // can take minutes
    SetTimer(hwnd_, kTimerScanare, ui_.Modern() ? 100 : 500, nullptr);
    Invalideaza();
    const HWND h = hwnd_;
    scanare_ = std::thread([this, o, litere, h, aratate = ui_.date().jocuri]() mutable {
        const HRESULT c = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        // the drives: after everything else that needs the disk or the processor (a game that starts meanwhile)
        const bool fundal = !o.discuri.empty() && SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        app::StatScanare st;
        std::vector<app::Joc> j;
        try {
            app::CititorWindows cititor;
            j = app::Cauta(cititor, litere, o, &st);  // here, not in the window: a disk may have to wake up
            app::Improspateaza(aratate, st, o);
        } catch (...) {
            st.oprita = true;  // out of memory: keep the list that is shown
            st.opritaDeUtilizator = false;
        }
        if (fundal) SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
        if (SUCCEEDED(c)) CoUninitialize();
        {
            std::lock_guard<std::mutex> g(mutex_);
            rezultat_ = std::move(j);
            rezultatVechi_ = std::move(aratate);
            statRezultat_ = std::move(st);
        }
        PostMessageW(h, kMesajScanare, 0, 0);
    });
}

void Aplicatie::PeScanareGata() {
    std::vector<app::Joc> j, vechi;
    app::StatScanare st;
    {
        std::lock_guard<std::mutex> g(mutex_);
        j.swap(rezultat_);
        vechi.swap(rezultatVechi_);
        st = statRezultat_;
    }
    if (scanare_.joinable()) scanare_.join();
    KillTimer(hwnd_, kTimerScanare);
    scaneaza_ = false;
    app::TineMinteClientii(st, statUltima_);
    statUltima_ = st;
    ++scanari_;
    ui::Date& d = ui_.date();
    const auto limita = [this, limite = st.limite] { return app::MesajLimita(limite, [this](const std::wstring& m) { return ui_.IncapeMesaj(m); }); };
    const bool oprita = st.opritaDeUtilizator && !ordine_.Intrerupta();
    if (!limita().empty()) Spune(limita, mesajCautare_, Text::AppName, false);
    // a folder of a removed one came back: the games only a drive's walk finds went away with it, so they come back too, after the folder's own
    const auto Intors = [&](const Adaugat& x) {
        return std::find(setari_.dosare.begin(), setari_.dosare.end(), x.cale) != setari_.dosare.end() &&
               app::EsteExclus(x.cale, x.inainte, st.cai);
    };
    if (!areDiscuri_ && std::any_of(inCautare_.begin(), inCautare_.end(), Intors)) ordine_.SiDiscuri();
    inCautare_.clear();
    if (!st.oprita || st.opritaDeUtilizator) {
        if (app::ScoateReadaugate(setari_, st.cai)) SalveazaSetari();  // two ways to one folder: the disks have only now told
        // the same game stays selected
        const int sel = ui_.Selectat();
        const bool era = sel >= 0 && sel < static_cast<int>(d.jocuri.size());
        const std::wstring exe = era ? d.jocuri[static_cast<std::size_t>(sel)].exe : L"", cheie = era ? d.jocuri[static_cast<std::size_t>(sel)].cheie : L"";
        // the folders as they are now: one may have been removed while the drives were walked
        std::vector<app::Joc> noi = app::DupaScanare(std::move(j), vechi, cuDiscuri_, st, Dosarele());
        app::ArataMagazinele(noi);
        AlegePornirea(noi);
        ui_.PuneJocurile(std::move(noi));
        int nou = -1;
        for (std::size_t i = 0; !exe.empty() && i < d.jocuri.size(); ++i)
            if (AcelasiDosar(d.jocuri[i].exe, exe) && (nou < 0 || d.jocuri[i].cheie == cheie)) nou = static_cast<int>(i);  // one program may have more rows
        ui_.Selecteaza(nou);
        // a search that was stopped is not kept: the next start looks everywhere again. A measured start (perf.start) writes only its report
        // Nor is one without the person's folders (Setari::necitite): a portable copy has no others, and its library would be written empty
        if (!st.oprita && a_.doar != L"perf.start" && !setari_.necitite) {
            const std::string s = app::InJson(d.jocuri);
            std::string e;
            fs::ScrieFisier(FisierCache(), s.data(), s.size(), &e);
        }
    }
    // as many as are shown: the ones from before the search too
    if (oprita && limita().empty()) Spune([n = std::to_wstring(d.jocuri.size())] { return i18n::F(Text::LibraryStopped, {{L"n", n}}); }, mesajCautare_, Text::AppName, false);
    d.scaneaza = false;
    if (const auto u = ordine_.Gata(areDiscuri_, st); u != app::OrdineCautari::Urmeaza::Nimic) Scaneaza(u == app::OrdineCautari::Urmeaza::Discuri);
    Invalideaza();
}

void Aplicatie::CalculeazaSha() {
    const std::wstring exe = loc_.exe;
    const HWND h = hwnd_;
    sha_ = std::thread([this, exe, h]() {
        std::wstring rez;
        const HANDLE f = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            try {
                sha256::Hash hh;
                std::vector<std::uint8_t> buf(1u << 20);
                DWORD n = 0;
                BOOL ok = FALSE;
                while ((ok = ReadFile(f, buf.data(), static_cast<DWORD>(buf.size()), &n, nullptr)) != FALSE && n > 0 && !opreste_)
                    hh.Adauga(buf.data(), n);
                if (ok && n == 0) rez = json::Utf16(sha256::Hex(hh.Final()));  // read to the end, nothing failed
            } catch (...) {
                rez.clear();
            }
            CloseHandle(f);
        }
        {
            std::lock_guard<std::mutex> g(mutex_);
            shaRezultat_ = rez;
        }
        PostMessageW(h, kMesajSha, 0, 0);
    });
}

void Aplicatie::IntreabaDirectX() {
    const LUID l = motor_->PlacaLuid();
    const std::uint64_t placa = std::uint64_t{static_cast<std::uint32_t>(l.HighPart)} << 32 | l.LowPart;
    if (directx_.joinable() || directxPentru_ == placa) return;
    directxPentru_ = placa;
    ui_.date().directxGata = false;
    directx_ = std::thread([this, placa, h = hwnd_]() {
        directxRezultat_ = app::IntreabaAparte(loc_.exe, placa, [this] { return opreste_.load(); });
        PostMessageW(h, kMesajDirectX, 0, 0);
    });
}

void Aplicatie::Opreste() {
    opreste_ = true;
    if (directx_.joinable()) directx_.join();
    anulare_.Opreste();  // a request that waits for the network returns at once
    if (scanare_.joinable()) scanare_.join();
    if (sha_.joinable()) sha_.join();
    if (online_.joinable()) online_.join();
}

}  // namespace aero::launcher
