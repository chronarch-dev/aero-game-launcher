// Aero Game Launcher - see Scenariu.h.
#include "launcher/Scenariu.h"

#include <windows.h>

#include <string>
#include <vector>

#include "app/Cerinte.h"
#include "app/Ecran.h"
#include "app/Scenarii.h"
#include "common/Fs.h"
#include "gfx/ContorVideo.h"
#include "launcher/Aplicatie.h"
#include "launcher/Drum.h"
#include "launcher/Proces.h"
#include "launcher/SelftestExe.h"

namespace aero::launcher {
namespace {

namespace cerinte = app::cerinte;

double Ms() {
    LARGE_INTEGER f{}, t{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

bool Scrie(const std::wstring& cale, const std::string& text) {
    std::string e;
    return fs::ScrieFisier(cale, text.data(), text.size(), &e);
}

// What has drawn, for Masurat::motor: the engine of the first image, or the first other one that was seen in its place. "use" starts its engine again before and after the frames
// are timed, and a lost device does it at any frame: at the end the first one may be back, and nothing else remembers who drew those frames
class CeADesenat {
public:
    explicit CeADesenat(const gfx::Motor& m) : tip_(m.Tip()), software_(m.PlacaSoftware()) {}
    void Vede(const gfx::Motor* m) {
        if (!m || altul_) return;
        if (m->Tip() != tip_) altul_ = gfx::Nume(m->Tip());
        else if (m->PlacaSoftware() && !software_) altul_ = gfx::Nume(gfx::TipMotor::Software);  // the card's driver was lost, and Windows goes on with the processor
    }
    const char* Nume() const { return altul_ ? altul_ : gfx::Nume(tip_); }

private:
    gfx::TipMotor tip_;
    bool software_;
    const char* altul_ = nullptr;
};

// "use", in two halves (app/Scenarii.h). false = an engine did not start
bool Foloseste(Aplicatie& app, unsigned jumatate, cerinte::Masurat& m, CeADesenat& desenat) {
    if (!app.FaraVsync(true)) return false;
    const bool placa = app.CronometreazaPlaca(true);
    std::vector<double> cadre, timpi;
    const auto Aduna = [&](bool toate) {
        const std::vector<double> x = app.TimpiPlaca(toate);
        timpi.insert(timpi.end(), x.begin(), x.end());
    };
    double start = Ms();
    for (int k = 0; Ms() - start < jumatate; ++k) {
        drum::Pas(app, k);
        const double t = Ms();
        app.Pompeaza();
        if (app.Cadru()) cadre.push_back(Ms() - t);
        desenat.Vede(app.MotorActiv());
        if (placa) Aduna(false);
    }
    if (placa) Aduna(true);
    cerinte::DinCadre(cadre, timpi, m);

    app.CronometreazaPlaca(false);  // it costs a little, and the processor is counted from here on
    if (app.Ui().MeniuDeschis()) drum::Tasta(app, VK_ESCAPE);
    if (!app.FaraVsync(false)) return false;
    constexpr double kPas = 1000.0 / 60;  // the same pace on every screen, whatever its refresh rate
    start = Ms();
    for (int k = 0; Ms() - start < jumatate; ++k) {
        drum::Pas(app, k);
        app.Pompeaza();
        app.Cadru();
        const double raman = start + (k + 1) * kPas - Ms();
        if (raman > 1) Sleep(static_cast<DWORD>(raman));
    }
    return true;
}

}  // namespace

int RuleazaScenariu(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, std::uint32_t cheie) {
    const app::Scenariu* s = nullptr;
    for (const app::Scenariu& x : app::kScenarii)
        if (a.scenariu == x.nume) s = &x;
    if (!s) return 2;
    app::Argumente b = a;
    b.biblioteca = loc.date.substr(0, loc.date.find_last_of(L'\\') + 1) + exe::kDosarBiblioteca;  // the one library, written before by what measures it
    Aplicatie app(b, loc, windows, cheie);
    if (!app.Porneste() || !app.Cadru() || !app.MotorActiv()) return 3;

    cerinte::Pornit p;
    p.startMs = static_cast<double>(MsDeLaPornire());
    const gfx::Motor& motor = *app.MotorActiv();
    p.motor = gfx::Nume(motor.Tip());
    p.nivel = app.Ui().Modern() ? "modern" : "classic";
    p.nivelD3D = motor.Nivel();
    p.memoriePlaca = motor.MemorieVideo();
    p.software = motor.PlacaSoftware();
    p.latime = app.Zona().cx;
    p.inaltime = app.Zona().cy;
    // asked twice, here and at the end: before anything is counted, and after everything was. One that is drawn off the screen has no window to be seen
    const auto Acoperita = [&] { return !a.inAfaraEcranului && app::Acoperita(app.Fereastra()); };
    p.acoperita = Acoperita();
    CeADesenat desenat(motor);
    if (!Scrie(loc.date + L"\\" + cerinte::kFisierPornit, InJson(p))) return 3;

    cerinte::Masurat m;
    if (a.scenariu != L"use") app.RuleazaPentru(s->secunde * 1000);
    else if (!Foloseste(app, app::CadreMs(*s), m, desenat)) return 3;
    app.RuleazaPentru(app::kPauzaLaCapatMs);
    if (!app.Fereastra() || !app.MotorActiv()) return 3;  // somebody closed it
    desenat.Vede(app.MotorActiv());
    m.motor = desenat.Nume();
    m.acoperita = Acoperita();
    m.videoVarf = gfx::ContorVideo::Varf();
    m.videoAcum = gfx::ContorVideo::Acum();
    m.videoWindows = app.MotorActiv()->MemorieWindows();
    if (!Scrie(loc.date + L"\\" + cerinte::kFisierMasurat, InJson(m))) return 3;
    app.Inchide();
    return 0;
}

}  // namespace aero::launcher
