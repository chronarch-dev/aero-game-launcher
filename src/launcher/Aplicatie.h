// Aero Game Launcher - the launcher's window: the Win32 side of src/ui. It owns the window (per-monitor DPI, the size kept in the
// settings), the graphics engine (Direct3D 11 -> Direct3D 9 -> software, made again if the device is lost), the text layer, the
// library scan and the SHA-256 of its own file (each on its own thread, so the window never waits), and does what the interface
// asks (play, add a folder, change the graphics mode or the language without a restart, copy, open a link).
#pragma once
#include <windows.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "app/Argumente.h"
#include "app/Biblioteca.h"
#include "app/Cautari.h"
#include "app/Locuri.h"
#include "app/Setari.h"
#include "common/Iconita.h"
#include "common/WindowsVersion.h"
#include "gfx/Atlas.h"
#include "gfx/Desen.h"
#include "gfx/Motor.h"
#include "gfx/Text.h"
#include "ui/DialogUpdate.h"
#include "ui/Interfata.h"
#include "update/Http.h"
#include "update/Online.h"
#include "update/Tranzactie.h"

namespace aero::launcher {

inline constexpr const wchar_t* kClasa = L"AeroGameLauncher.Fereastra";
inline constexpr const wchar_t* kProprietate = L"AeroGameLauncher.Cheie";  // which data folder a window belongs to
inline constexpr ULONG_PTR kCopiereFisier = 0xAE01;                        // WM_COPYDATA: a file given to a second start
inline constexpr UINT kMesajArata = WM_APP + 3;                            // a second start: come to the front
class Aplicatie {
public:
    Aplicatie(const app::Argumente& a, const app::Locuri& l, const os::Decizie& w, std::uint32_t cheie);
    ~Aplicatie();
    Aplicatie(const Aplicatie&) = delete;
    Aplicatie& operator=(const Aplicatie&) = delete;

    int Ruleaza();  // Porneste() + the message loop; 0 = closed by the user, 2 = could not start
    void SpuneReluareaPicata() { reluarePicata_ = true; }  // before Ruleaza (Reluare::NuPorneste)

    // --- the selftest (Selftest.cpp) drives this same window through these. With --selftest the settings and the library cache go into files of its
    // own, the saved settings are not read (the same start every time) and no message box waits for a click.
    bool Porneste();                    // settings, language, window, engine, library scan; false = could not start (see Eroare())
    const std::string& Eroare() const { return eroare_; }
    void Pompeaza();                    // the waiting messages (the scan and the SHA-256 come back this way)
    bool Captura(gfx::Imagine& img);    // lays a frame out now, draws it in the window and reads it back
    bool Cadru() { return Deseneaza(); }  // lays a frame out and draws it in the window, nothing read back (perf.frames)
    // perf.frames measures what a frame really costs: the window's engine made again without waiting for the screen's refresh,
    // then again with it (as the launcher always runs). false = no engine could start.
    bool FaraVsync(bool fara);
    // gfx.fallback: from now on no engine of this kind draws, whatever it says when it starts; nullopt = as before
    void ProbaMotor(std::optional<gfx::TipMotor> t) { nuDeseneaza_ = t; }
    // --- the launcher that is measured (Scenariu.cpp). With --scenario its window has no frame and exactly the size the report says, or there is none on the
    // screen and it draws at that size all the same (--offscreen)
    void RuleazaPentru(DWORD ms);  // the message loop of Ruleaza, for so long
    bool CronometreazaPlaca(bool da);  // gfx::Motor's, also for the engines made from now on; false = only those are without it (FaraVsync makes one)
    std::vector<double> TimpiPlaca(bool toate) { return motor_ ? motor_->TimpiPlaca(toate) : std::vector<double>(); }
    SIZE Zona() const;  // what is drawn, in pixels
    void Executa(const ui::Actiune& a); // what a click asked for (the selftest uses only what stays inside the launcher)
    void SchimbaLimba(i18n::Limba l);
    void Inchide();                     // closes the window and stops the threads (as the user closing it)
    ui::Interfata& Ui() { return ui_; }
    gfx::Text& TextUi() { return text_; }
    gfx::Atlas& AtlasUi() { return atlas_; }
    gfx::ListaDesen& Lista() { return lista_; }
    const gfx::Motor* MotorActiv() const { return motor_.get(); }
    float Scara() const { return scara_; }
    HWND Fereastra() const { return hwnd_; }
    UINT Dpi() const { return dpi_; }  // the monitor's, whatever --dpi says
    bool ScanareInCurs() const { return scaneaza_; }
    const app::StatScanare& UltimaScanare() const { return statUltima_; }
    int Scanari() const { return scanari_; }  // finished scans
    void CautaIar();                          // the folders again: after one is added or removed (and lib.stop)
    void AdaugaDosar(const std::wstring& cale);  // "Add a folder", after the person chose it
    // lib.wiring: these folders are walked as if they were drives, with this limit, and --library is left out; empty = as before, no folders
    // `opresteDupaIntrebari` = as if Stop were pressed once so many places were asked which folder they are; npos = never
    void ProbaCautare(const std::vector<std::wstring>& discuri, std::size_t maxDosare, std::size_t opresteDupaIntrebari = std::string::npos);
    void CautaTot() { Scaneaza(true); }
    void ProbaInchidere(bool da) { opreste_ = da; }  // lib.wiring: what the threads are told when the launcher closes, and then taken back
    // lib.play: "Play" gives this what Windows would get, and nothing is started; empty = Windows gets it
    void ProbaPornire(std::function<bool(const SHELLEXECUTEINFOW&)> f) { porneste_ = std::move(f); }
    bool OprireCeruta() const { return opresteScanare_; }  // the search that runs was told to stop
    std::wstring FisierCache() const;   // data\library.json; the selftest's own, never the person's
    std::wstring FisierSetari() const;  // data\settings.json; the same
    int Aratari() const { return aratari_; }  // times a second start asked this window to come to the front (kMesajArata)

private:
    static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT Mesaj(UINT m, WPARAM w, LPARAM l);

    void Bucla();  // messages and frames, until the window is closed or `capat_`
    bool CreeazaFereastra();
    bool PornesteMotor();
    void CompleteazaDate();
    bool Deseneaza(gfx::Imagine* captura = nullptr);
    void Invalideaza();
    double Timp() const;
    void SeteazaScara(UINT dpi);
    void Esec(const std::string& e);  // remembered for Eroare(); a message box too, unless this is the selftest

    void Joaca(int index);
    void AlegePornirea(std::vector<app::Joc>& jocuri) const;  // which of them are started through their store
    void AdaugaDosar();
    // updates from a file: the picker, the check and the window, Install (the updater takes over, the launcher
    // closes), and at the next start what the updater left
    update::Loc LocUpdate() const { return {loc_.dosarExe, loc_.date}; }
    void AlegePachet();
    void DeschidePachet(const std::wstring& cale);
    // a verified package's window: its signed changelog, Install + Not now ("ready" at start, "Verified" otherwise)
    void OferaPachet(const std::wstring& cale, const update::Manifest& m, ui::SursaPachet sursa, bool laPornire);
    void InstaleazaPachet();
    void ArataRezultatUpdate();
    void SpuneUrmatorul();            // deSpus_, once no window is shown
    void DeschideCeAsteapta();        // deDeschis_, after them
    void ImprospateazaWindows();      // installed: "Apps & features" shows this version after an update (app/Integrare.h)
    // the online check: at start, every 6 hours and on Check for updates, on its own thread. At start it also
    // offers a package an earlier automatic check downloaded. Never in the selftest.
    enum class FelVerificare { Pornire, Periodic, Buton };
    void PornesteVerificarea(FelVerificare f);
    void PeVerificare(WPARAM ce, LPARAM online);
    bool FeedLocal() const;  // the UpdateTest build's --update-feed http://127.0.0.1:... (official builds: never)
    void Copiaza(const std::wstring& s);
    void SalveazaSetari();
    void PastreazaPozitia();

    void IncarcaCache();
    // `cuDiscuri` = the whole search, at start: the folders, then the drives (app/Discuri.h: an installed copy). After a folder is
    // added or removed only the folders are searched again, not the drives; drives still being walked are interrupted for it, and walked
    // again after it (app/Cautari.h).
    void Scaneaza(bool cuDiscuri);
    app::OptiuniScanare Dosarele() const;  // the folders to search and the removed ones, as they are now
    void PeScanareGata();
    void CalculeazaSha();
    void Opreste();

    app::Argumente a_;
    app::Locuri loc_;
    os::Decizie windows_;
    std::uint32_t cheie_;
    app::Setari setari_;
    // What the status line says, by what it is about: it goes when that is not true any more, and never takes away what somebody else has written there since
    std::wstring mesajSetari_;     // "The settings could not be saved": gone when they are
    std::wstring mesajUpdate_;     // the online check: gone at the next one that ends well, or when the person changes how updates come
    std::wstring mesajTrecator_;   // "Copied", "could not start": gone with the next thing the person does
    // `al` = one of these (and mesajCautare_). `text` says it in the language of that moment: it is asked again when the language changes (SchimbaLimba).
    // `inFereastra` = false: nobody asked, so one that is too long is cut and opens no window
    void Spune(std::function<std::wstring()> text, std::wstring& al, i18n::Text titlu, bool inFereastra = true);
    void SpuneCeNuIncape();
    void Taci(std::wstring& al) { ui_.Taci(al); }
    std::function<std::wstring()> refaMesajul_;  // the last one said, whose it is, and the title of its window when it does not fit the line
    std::wstring* alMesajului_ = nullptr;
    i18n::Text titlulMesajului_ = i18n::Text::AppName;
    bool mesajInFereastra_ = false;
    std::string shaRefuzat_, windowsRefuzat_;  // the downloaded package that does not fit this launcher (update::CerereOnline)
    update::Problema problemaRefuzat_ = update::Problema::Niciuna;
    // the game started last, and when (Timp): a fast second press does not start it twice. Windows may take a while to start it, and gives this window its
    // messages meanwhile: sePorneste_ = the one it is starting now
    std::wstring pornit_, sePorneste_;
    double pornitLa_ = -1;
    DWORD dubluLa_ = 0;  // the last double click, and where: a third press right after it is a part of it (WM_LBUTTONDOWN)
    POINT dubluUnde_{-1000, -1000};
    std::string eroare_;
    HRESULT com_ = E_FAIL;
    std::wstring pachet_;  // the verified package the update window offers to install
    std::vector<ui::Dialog> deSpus_;  // what there is to say at start, after the window that is shown
    std::wstring deDeschis_;      // the file given at start or by a second start, while another message is shown first
    bool reluarePicata_ = false;  // an unfinished update, and no updater to finish it

    HWND hwnd_ = nullptr;
    iconita::Fereastra iconita_;
    UINT dpi_ = 96;
    float scara_ = 1.0f;
    bool minimizata_ = false;
    bool animeaza_ = false;
    bool urmarireMouse_ = false;
    LARGE_INTEGER frecventa_{}, start_{};

    gfx::Atlas atlas_;
    gfx::ListaDesen lista_{atlas_};
    gfx::Text text_;
    ui::Interfata ui_{text_};
    std::unique_ptr<gfx::Motor> motor_;
    gfx::RandulMotoarelor randul_;
    bool maiIncearca_ = false;    // at the next frame, if it draws with a weaker engine than it had
    bool ecranSchimbat_ = false;  // ... or than the best there is
    std::optional<gfx::TipMotor> nuDeseneaza_;  // ProbaMotor
    bool vsync_ = true;
    bool cronometru_ = false;  // CronometreazaPlaca
    bool capat_ = false;       // RuleazaPentru: its time is over

    // the library scan (its own thread; the result comes back with kMesajScanare)
    std::thread scanare_;
    std::atomic<bool> opreste_{false};         // the launcher closes
    std::atomic<bool> opresteScanare_{false};  // the Stop button: this scan only
    app::ProgresScanare progres_;
    std::mutex mutex_;
    std::vector<app::Joc> rezultat_, rezultatVechi_;  // what it found; the games shown before it (app::Improspateaza)
    app::StatScanare statRezultat_, statUltima_;
    // the folders added since the last search began, then those the running one is the first to know: was it in a removed one?
    struct Adaugat {
        std::wstring cale;
        app::OptiuniScanare inainte;  // the lists before it was added
    };
    std::vector<Adaugat> adaugate_, inCautare_;
    bool scaneaza_ = false, cuDiscuri_ = false;
    bool areDiscuri_ = false;     // this scan walks drives (cuDiscuri_, and the copy is one that does)
    app::OrdineCautari ordine_;   // what is searched after it
    int scanari_ = 0;
    std::wstring mesajCautare_;  // what the last search wrote in the status line: gone when another one is asked for
    bool proba_ = false;         // ProbaCautare
    std::function<bool(const SHELLEXECUTEINFOW&)> porneste_;  // ProbaPornire
    std::vector<std::wstring> probaDiscuri_;
    std::size_t probaMax_ = 0, probaIntrebari_ = std::string::npos;
    int aratari_ = 0;

    // the SHA-256 of the running exe (the version card)
    std::thread sha_;
    std::wstring shaRezultat_;

    // which DirectX the PC has (the version card): asked when that page is first seen, not at start, and again only if the card is another one since
    void IntreabaDirectX();
    std::thread directx_;
    gfx::DirectX directxRezultat_;
    std::optional<std::uint64_t> directxPentru_;  // the card it was asked about

    // the online check (the results come back with kMesajUpdate; rezPornire_ and rezOnline_ under mutex_)
    std::thread online_;
    update::Anulare anulare_;
    bool verifica_ = false;
    FelVerificare fel_ = FelVerificare::Pornire;
    bool butonAsteapta_ = false;  // Check for updates was pressed while an automatic check ran
    update::RezultatOnline rezPornire_, rezOnline_;
    std::wstring pachetPornire_;  // the package offered at start (the automatic check finding it again says nothing)
};

}  // namespace aero::launcher
