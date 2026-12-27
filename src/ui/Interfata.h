// Aero Game Launcher - the launcher's interface, as one draw list per frame (immediate mode): the top bar with the pages and the
// "Graphics mode" button, the library, the settings, the version card, the status line with the
// version label in the corner. It knows nothing about the window: the window (src/launcher) gives it the size, the DPI scale, the
// mouse and the keys, and does what the returned Actiune asks. So the selftest and AeroTests can build every page off-screen,
// in both modes, at every DPI and in every language, and check that no interface text is clipped (ui.no_clipped_text).
// Aero Classic: painted glass, no animations. Aero Modern: deeper glass, soft shadows, animated hover, menus and pages.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "app/Biblioteca.h"
#include "app/Setari.h"
#include "common/I18n.h"
#include "common/WindowsVersion.h"
#include "gfx/Desen.h"
#include "gfx/DirectX.h"
#include "gfx/Motor.h"
#include "gfx/Text.h"
#include "update/UltimaVerificare.h"

namespace aero::ui {

// What the video card allows. Aero Modern draws with Direct3D 11 at feature level 11_0 (that is a hard need: the menu
// shows it disabled otherwise). Auto picks Modern only on a real card with about 2 GB of its own memory (the minimum: GTX 660 /
// HD 7850); anything less, the software renderers included, gets Aero Classic. Pure: the tests try every card.
struct Placa {
    gfx::TipMotor motor = gfx::TipMotor::Software;
    int nivel = 0;                   // Direct3D 11 feature level (0xb000 = 11_0)
    unsigned long long memorie = 0;  // the card's own memory, bytes
    bool software = true;            // Microsoft Basic Render Driver / WARP / our software engine
};
bool ModernPermis(const Placa& p);
bool ModernRecomandat(const Placa& p);
bool EsteModern(app::ModGrafic ales, const Placa& p);  // what is drawn: Auto -> recommended; Modern without 11_0 -> Classic

enum class Pagina { Biblioteca, Setari, Fisa };

enum class Ce {
    Nimic,
    Pagina,           // pagina
    ModGrafic,        // mod (saved by the window, drawn at once: no restart)
    Joaca,            // index in date().jocuri
    PrinMagazin,      // index in date().jocuri: "Play through Steam", on or off again
    AdaugaDosar,      // the window opens the folder picker
    StergeDosar,      // index in date().dosare
    OpresteScanarea,  // Stop, while games are looked for
    Limba,           // limba
    Updateuri,        // updateuri
    CautaUpdate,
    UpdateDinFisier,  // the window opens the file picker (*.agupdate)
    CopiazaTot,       // the window puts TextFisa() on the clipboard
    CopiazaSha,
    Deschide,         // url: one of app/Legaturi.h
    InstaleazaUpdate,  // Install in the update window (the window closes it already)
    InchideDialog,     // OK / Not now / Esc in the update window
    StergeVerificare,  // Delete on the version card: the last online check's file (update_check.json)
};

// The update window: over everything, until Install / Not now / OK. The launcher's
// window fills it in (the verified package, a refusal, the result after the restart).
struct Dialog {
    bool bun = true;          // the green check (verified, installed) or the warning sign (refused, restored)
    bool instaleaza = false;  // Install + Not now; otherwise only OK
    std::wstring titlu;       // "Verified: V1.0 Build 1 (ALEXANDRIA)"
    std::wstring text;        // the message, or the test version's note (plain text; may be empty)
    struct Sectiune {
        std::wstring titlu;   // the changelog's own section titles ("New", "Nou": in the launcher's language)
        std::vector<std::wstring> randuri;
    };
    std::vector<Sectiune> sectiuni;  // the changelog of the version (empty: no list)
};

struct Actiune {
    Ce ce = Ce::Nimic;
    int index = -1;
    Pagina pagina = Pagina::Biblioteca;
    app::ModGrafic mod = app::ModGrafic::Auto;
    app::ModUpdate updateuri = app::ModUpdate::Automat;
    i18n::Limba limba = i18n::Limba::En;
    std::wstring url;
};

// everything the interface shows; the window fills it in and draws again
struct Date {
    std::wstring eticheta;          // build::Label()
    std::wstring versiuneCompleta;  // "0.9.0.0 · x64 · Release · commit a1b2c3d · 2026-12-05 14:32 UTC · MSVC 14.44"
    os::Decizie windows;
    unsigned ubr = 0;        // the Windows revision ("build 26300.7171"): installed only, 0 = not read (portable: no registry)
    bool windows64 = true;
    bool build64 = true;     // this program is the 64-bit build
    app::ModGrafic modAles = app::ModGrafic::Auto;
    Placa placa;
    std::wstring numePlaca;
    gfx::DirectX directx;      // asked once, when the version card is first opened (Aplicatie::IntreabaDirectX)
    bool directxGata = false;  // the answer is here
    std::vector<app::Joc> jocuri;
    bool magazinePornesc = false;  // Windows 10 and newer: Steam's and Epic's programs run here, so a game may be started through them
    bool scaneaza = false;
    std::vector<std::wstring> scanareLocuri;  // app::LocuriScanare(); scanareUnde = the one being searched
    int scanareUnde = 0;
    std::size_t scanareDosare = 0;            // folders visited so far
    std::vector<std::wstring> dosare;
    bool portabil = false;  // a portable copy never walks the drives: its empty library offers "Add a folder" right there
    app::ModUpdate updateuri = app::ModUpdate::Automat;
    std::string canal = "stable";  // build::Canal(): the version card's "Channel"
    std::wstring sha256;  // "" while it is computed, and when it could not be
    bool shaGata = false;  // no longer computed: "" now means that the file could not be read
    int potrivire = -1;   // -1 not known yet, 0 does not match, 1 matches the official release, 2 unofficial build
    std::wstring mesaj;   // the status line
    bool areVerificare = false;           // the last online check's record exists (<data>\update_check.json)
    update::UltimaVerificare verificare;  // shown on the version card, with Delete
};

// How updates come: the rows of the settings page, in their order, each choice beside its own words. Drawn and clicked from this one list
struct RandUpdate {
    app::ModUpdate mod;
    i18n::Text text;
};
inline constexpr RandUpdate kModuriUpdate[] = {{app::ModUpdate::Automat, i18n::Text::UpdatesAutomatic},
                                               {app::ModUpdate::Notifica, i18n::Text::UpdatesNotifyOnly},
                                               {app::ModUpdate::Oprit, i18n::Text::UpdatesOff}};

// A press that comes `trecut` ms after a double click, `dx`, `dy` pixels away from it: still that fast series, not a new click. `timp`, `cx`, `cy` = what the
// person has set in Windows for a double click (its place is a rectangle around the first press)
constexpr bool TineDeDublu(unsigned long trecut, unsigned timp, long dx, long dy, int cx, int cy) {
    return trecut < timp && 2 * (dx < 0 ? -dx : dx) <= cx && 2 * (dy < 0 ? -dy : dy) <= cy;
}

class Interfata {
public:
    explicit Interfata(gfx::Text& text) : text_(text) {}

    Date& date() { return date_; }
    const Date& date() const { return date_; }

    void ArataPagina(Pagina p);
    Pagina PaginaCurenta() const { return pagina_; }
    bool Modern() const { return EsteModern(date_.modAles, date_.placa); }
    // "Windows 7 SP1" / "Windows 7" (os::Decide's names): the version card shows the Windows 7 help for updates over the internet
    bool Windows7() const { return date_.windows.nume.rfind(L"Windows 7", 0) == 0; }
    // the selftest's screenshots: every animation at its end, so two runs give the same picture
    void FaraAnimatii(bool da) { faraAnimatii_ = da; }
    bool MeniuDeschis() const { return meniu_; }
    // the update window: shown over the page (scrolled to its top), closed by its buttons, Esc or InchideDialog()
    void ArataDialog(Dialog d);
    void InchideDialog();
    bool DialogDeschis() const { return dialogDeschis_; }
    // The update window has only just come up, by itself maybe: what is pressed now was meant for what stood there before it (Enter for a game would be
    // "Install"). `timp` = the clock of Construieste
    static constexpr double kDialogCitit = 0.6;
    bool DialogNecitit(double timp) const { return dialogDeschis_ && (dialogT0_ == kLaCadru || timp - dialogT0_ < kDialogCitit); }
    const Dialog& DialogCurent() const { return dialog_; }

    // One frame of w x h physical pixels at `scara` = DPI / 96. `timp` in seconds (any clock that only goes forward).
    // Returns true while something still moves: the window draws again; false = still picture, nothing to do until an event.
    bool Construieste(gfx::ListaDesen& l, int w, int h, float scara, double timp);

    // input, in physical pixels; true = the picture changes (draw again)
    bool Misca(float x, float y);
    bool Iese();
    bool Jos(float x, float y);
    Actiune Sus(float x, float y);
    // the second press of a fast pair: only on what the first one was on, never on what has come under the mouse since, and what would be done twice is not
    Actiune DubluClick(float x, float y);
    bool Roata(float crestaturi);  // +1 = one notch up
    // tinuta = the key was down already and repeats: Enter and Esc answer once. shift: only with Ctrl+Tab, the page before
    Actiune Tasta(unsigned vk, bool ctrl, bool tinuta = false, bool shift = false);
    bool TineMouse() const { return trage_; }  // the scrollbar is dragged: the window keeps the mouse capture
    bool PesteLegatura() const;                // the hand cursor
    int Selectat() const { return selectat_; }
    void Selecteaza(int index);  // < 0 = none: the first game is never chosen by itself
    // The library's list, from a search that has ended. With other rows than those that are drawn, a press belongs to none of them until the next frame, and a click that
    // began on one of them does not end on what has come into its place: another game would start
    void PuneJocurile(std::vector<app::Joc> jocuri);

    // the version card as plain text, in the current language ("Copy all", for bug reports)
    std::wstring TextFisa() const;
    // "Looking for games… D:\ · 1234 folders" while a scan runs, else ""
    std::wstring TextScanare() const;
    // does the status line show all of it, in the smallest window (kLatimeMin, or the one on a small screen), at this scale and beside this version's label?
    static constexpr int kLatimeMin = 800;
    bool IncapeMesaj(std::wstring_view s) {
        const float minim = static_cast<float>(kLatimeMin) * s_;
        return Lat(s, {11.0f * s_, false}) <= LocMesaj(w_ > 1 ? std::min(static_cast<float>(w_), minim) : minim);
    }

    // The status line, by what the message is about: `al` is the caller's own copy of the last one it said about that. Said: the line shows it, or, when it
    // does not fit there (its end says what to do), a window with OK, called `titlu`. Taken back (Taci): only when the line still shows it
    void Spune(const std::wstring& m, std::wstring& al, const std::wstring& titlu);
    void Taci(std::wstring& al);

    enum class Id : std::uint8_t {
        Nimic, Fundal, Tab, ButonMod, OptiuneMeniu, Joc, Joaca, AdaugaDosar, StergeDosar, Limba, ModOpt, UpdOpt, CautaUpd,
        DinFisier, CopiazaTot, CopiazaSha, Legatura, Pista, Degetar,  // Pista / Degetar: index 0 page, 1 dialog
        DialogFundal, DialogInstaleaza, DialogInchide, StergeVerificare,
        OpresteScanarea,  // (AdaugaDosar: index 0 the page's button, 1 the one in a portable copy's empty library)
        PrinMagazin,
    };
    // where a zone of the last frame is (the tests click there; the selftest too)
    bool GasesteZona(Id id, int index, gfx::Drept* r) const;

private:
    struct Zona {
        gfx::Drept r;
        Id id = Id::Nimic;
        int index = -1;
        bool activ = true;
    };

    // drawing helpers
    gfx::Culoare C(gfx::Culoare c) const { return alfa_ >= 1.0f ? c : gfx::Opacitate(c, alfa_); }
    void Adauga(Id id, int index, const gfx::Drept& r, bool activ = true);
    void Decupeaza(gfx::ListaDesen& l, const gfx::Drept& r);
    void GataDecupaj(gfx::ListaDesen& l);
    float Hover(Id id, int index) const;
    bool Apasat(Id id, int index) const;
    float Lat(std::wstring_view s, const gfx::Font& f);
    float LocMesaj(float latimeFereastra);  // the status line's width, without the version label
    bool Scrie(gfx::ListaDesen& l, std::wstring_view s, const gfx::Font& f, const gfx::Drept& r, gfx::Culoare c,
               gfx::ModText mod = gfx::ModText::Eticheta, gfx::Aliniere a = gfx::Aliniere::Stanga, bool centruV = true);
    void Umbra(gfx::ListaDesen& l, const gfx::Drept& r, float raza);
    void Panou(gfx::ListaDesen& l, const gfx::Drept& r);
    float Buton(gfx::ListaDesen& l, Id id, int index, float x, float y, std::wstring_view s, bool principal, bool activ = true,
                float latimeMinima = 0);
    float LatimeButon(std::wstring_view s, float latimeMinima = 0);
    void Bifa(gfx::ListaDesen& l, float x, float y, float m, gfx::Culoare c);
    float LatimeCasuta(std::wstring_view s);
    void Casuta(gfx::ListaDesen& l, Id id, int index, float x, float y, std::wstring_view s, bool bifata);  // a box to tick, with its text
    bool SePoatePrinMagazin(int joc) const;  // is there such a box for this game?
    void Avertisment(gfx::ListaDesen& l, float x, float y, float m, gfx::Culoare c);
    float Radio(gfx::ListaDesen& l, Id id, int index, float x, float y, float latime, std::wstring_view s, std::wstring_view indiciu,
                bool ales, bool activ = true);

    // the parts of the frame
    float BaraSus(gfx::ListaDesen& l);
    void BaraJos(gfx::ListaDesen& l);
    void PaginaBiblioteca(gfx::ListaDesen& l, const gfx::Drept& r);
    void PaginaSetari(gfx::ListaDesen& l, const gfx::Drept& r);
    void PaginaFisa(gfx::ListaDesen& l, const gfx::Drept& r);
    void Meniu(gfx::ListaDesen& l);
    void DeseneazaDialog(gfx::ListaDesen& l);
    float Paragraf(gfx::ListaDesen& l, std::wstring_view markdown, float x, float y, float latime);
    // p = what scrolls: 0-2 the pages, kDialog the update window
    void BaraDerulare(gfx::ListaDesen& l, const gfx::Drept& r, float continut, int p);
    int Derulabil() const { return dialogDeschis_ ? kDialog : static_cast<int>(pagina_); }
    static constexpr int kDialog = 3;

    void Rotita(gfx::ListaDesen& l, float cx, float cy, float raza);
    std::wstring EtichetaMod() const;  // "Aero Classic", "Auto: Aero Modern"
    std::wstring TextMotor() const;    // "Direct3D 11": what the launcher draws with
    std::wstring TextDirectX() const;  // "DirectX 12 (Feature Level 12_2)": what the PC has
    // the 32-bit build on a 64-bit Windows: the installer refuses it, so "supported" is replaced by Text::X86OnX64
    bool X86PeX64() const { return !date_.build64 && date_.windows64; }
    std::wstring TextWindows() const;  // "Windows 11 26H2 · build 26300 · x64 · supported" (X86PeX64: without the last part)
    std::wstring TextPotrivire() const;
    std::wstring TextSha() const;
    std::wstring TextCanal() const;    // "Pre-release", as the label says; without a word there: "Stable", "Beta", "Alpha"
    // the last online check's rows (key, value) on the version card and in Copy all; empty when there is none
    std::vector<std::pair<std::wstring, std::wstring>> RanduriVerificare() const;
    float Px() const;                  // one line, in physical pixels (1 at 100%, 2 at 200%)

    const Zona* Gaseste(float x, float y) const;
    void Anima(double timp);
    void Limiteaza();
    Actiune Activeaza(const Zona& z);

    gfx::Text& text_;
    Date date_;
    Pagina pagina_ = Pagina::Biblioteca;
    bool faraAnimatii_ = false;

    // the frame being built
    int w_ = 0, h_ = 0;
    float s_ = 1.0f;
    bool modern_ = false;
    float alfa_ = 1.0f;
    std::vector<Zona> zone_;
    std::vector<gfx::Drept> decupaje_;
    std::vector<std::wstring> url_;  // Legatura zones: index -> address
    gfx::Drept butonMod_, lista_, continut_, pista_, degetar_;

    // state
    float mx_ = -1, my_ = -1;
    bool inauntru_ = false;
    Id jos_ = Id::Nimic;
    int josIndex_ = -1;
    Id clic_ = Id::Nimic;  // what the last press was on, kept after the button is let go (DubluClick)
    int clicIndex_ = -1;
    bool meniu_ = false;
    // when the menu, the page, the update window came up. kLaCadru = the next frame says it: a still picture may be minutes old, and its time with it
    static constexpr double kLaCadru = -2;
    double meniuT0_ = -1;
    double paginaT0_ = -1;
    int selectat_ = -1;
    Dialog dialog_;
    bool dialogDeschis_ = false;
    double dialogT0_ = -1;
    float derulare_[4] = {0, 0, 0, 0}, tinta_[4] = {0, 0, 0, 0};  // the 3 pages, then the update window
    float continutH_[4] = {0, 0, 0, 0}, vizibilH_[4] = {0, 0, 0, 0};
    float randH_ = 48;
    bool trage_ = false;
    float trageDy_ = 0;
    double timp_ = 0, timpAnterior_ = -1;
    bool seMisca_ = false;
    std::unordered_map<std::uint64_t, float> hover_;
    std::uint64_t subMouse_ = 0;
};

// "**bold**" and "[text](#/page)" -> plain text + styles + the link addresses (the site's paragraphs, kept word for word)
void Markdown(std::wstring_view in, std::wstring& text, std::vector<gfx::Stil>& stiluri, std::vector<std::wstring>& legaturi);

}  // namespace aero::ui
