// Aero Game Launcher - see RulareCerinte.h.
#include "launcher/RulareCerinte.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "app/Cerinte.h"
#include "app/Cifre.h"
#include "app/Ecran.h"
#include "app/Masurator.h"
#include "app/Setari.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "launcher/Proces.h"
#include "launcher/SelftestExe.h"

namespace aero::launcher {
namespace {

namespace cerinte = app::cerinte;
using cerinte::Piedica;
using cerinte::Rulare;

bool Citeste(const std::wstring& cale, std::string& text) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(cale, b, 4u << 20, &e)) return false;
    text.assign(b.begin(), b.end());
    return true;
}

std::uint64_t Folosit(const std::optional<app::cifre::Citire>& a, const std::optional<app::cifre::Citire>& b) {
    return a && b ? b->kernel + b->utilizator - a->kernel - a->utilizator : 0;
}

unsigned Nuclee() { return GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }

constexpr DWORD kIntreabaIarMs = 5;  // ProbaCerinte::primulRaspunsMs: how often it is asked meanwhile

// A program with windows has no console of its own: the one it was started from, if there is one
void PeConsola(const std::string& text) {
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    const HANDLE h = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD n = 0;
    const std::string t = "\r\n" + text;
    if (h != INVALID_HANDLE_VALUE) {
        WriteConsoleA(h, t.data(), static_cast<DWORD>(t.size()), &n, nullptr);  // ASCII only (cerinte::Text)
        CloseHandle(h);
    }
    FreeConsole();
}

// The console this was started from would stand over the window that is measured. As long as one of these lives it is down, and nothing gets the focus for it; then it is put back as it was,
// whatever way out is taken. One that nobody sees (Windows Terminal shows it in a window of its own), or that is down already, is left alone
class ConsolaJos {
public:
    explicit ConsolaJos(bool da) {
        if (!da || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
        const HWND h = GetConsoleWindow();
        FreeConsole();
        if (!h || !IsWindowVisible(h) || IsIconic(h)) return;
        fereastra_ = h;
        peTotEcranul_ = IsZoomed(h) != FALSE;
        ShowWindowAsync(h, SW_SHOWMINNOACTIVE);
        for (int i = 0; i < 50 && !IsIconic(h); ++i) Sleep(20);  // it is another program's: it does it when it gets to it. A second at most
    }
    ~ConsolaJos() {
        // not when the person has brought it back meanwhile. SW_SHOWNOACTIVATE would forget that it was maximized
        if (fereastra_ && IsIconic(fereastra_)) ShowWindowAsync(fereastra_, peTotEcranul_ ? SW_RESTORE : SW_SHOWNOACTIVATE);
    }
    ConsolaJos(const ConsolaJos&) = delete;
    ConsolaJos& operator=(const ConsolaJos&) = delete;

private:
    HWND fereastra_ = nullptr;
    bool peTotEcranul_ = false;
};

class Unealta {
public:
    Unealta(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& w, bool folosit, const ProbaCerinte& proba)
        : a_(a), loc_(loc), folosit_(folosit), proba_(proba), dosar_(loc.date + L"\\" + app::kDosarCerinte) {
        r_.doarVerifica = a.doarVerifica;
        r_.eticheta = build::LabelA();
        r_.arch = json::Utf8(build::Arch());
        r_.rol = json::Utf8(a.rol);
        r_.os = NumeOs(w);
        raport_ = a.raport.empty() ? AleNoastre() : fs::CaleCompleta(a.raport);  // "D:\Reports\" without its last sign: it has a name to be told by
        fisiere_ = cerinte::FisierelePentru(raport_, a.doarVerifica);
    }

    int Ruleaza() {
        // First everything is looked at, then something is written. A folder of ours that leads somewhere else is not ours: nothing is written in there, not even why
        if (!cerinte::DateleLaLocul(loc_)) {
            r_.oprit = Piedica::DateInAltaParte;
            const std::wstring dus = cerinte::DusInAltaParte(loc_);
            const auto Dincolo = [&] { return dus.empty() || fs::Acopera(dus, fisiere_.json) > 0; };
            if (Dincolo() || !cerinte::SePotScrie(fisiere_, true)) fisiere_ = cerinte::FisierelePentru(AleNoastre(), a_.doarVerifica);
            seScrie_ = !Dincolo() && cerinte::SePotScrie(fisiere_, true);
            return Scrie();
        }
        // Nowhere to put it: known now, not after a quarter of an hour. The short check asks for the measurement's files as well: it is there to say whether that can begin.
        // Why is written beside them, or, when not even that can be, in the data folder
        if (!cerinte::SePotScrie(fisiere_, false, &r_.situatie) || (a_.doarVerifica && !cerinte::SePotScrie(cerinte::FisierelePentru(raport_, false), false, &r_.situatie))) {
            r_.oprit = a_.raport.empty() ? Piedica::NuSeScrie : Piedica::RaportNescris;
            if (!cerinte::SePotScrie(fisiere_, true)) fisiere_ = cerinte::FisierelePentru(AleNoastre(), a_.doarVerifica);
            seScrie_ = cerinte::SePotScrie(fisiere_, true);
            return Scrie();
        }
        r_.situatie.varfVechiMb = cerinte::VarfulDinainte(fisiere_);
        r_.protectie = proba_.pc.protectie();
        r_.exeSha256 = ShaFisier(loc_.exe);
        std::vector<app::NumeMod> niveluri;
        for (const app::NumeMod& x : app::NiveluriGrafice())
            if (a_.nivel.empty() || json::Utf8(a_.nivel) == x.cod) niveluri.push_back(x);
        std::vector<app::Marime> marimi{app::kFullHd};
        if (a_.rol == L"recommended") marimi.push_back(app::k4K);
        r_.secunde = static_cast<unsigned>(niveluri.size() * marimi.size()) * app::SecundePeNivel();
        const app::Scenariu* inFereastra = nullptr;  // the probe (cerinte::ProbaFereastra): only with everything that a recommended PC is asked for
        if (a_.rol == L"recommended" && a_.nivel.empty())
            for (const app::Scenariu& s : proba_.scenarii)
                if (std::wstring(s.nume) == L"use") inFereastra = &s;
        if (inFereastra) r_.secunde += inFereastra->secunde;

        unsigned minut = cerinte::kAsteaptaSecunde;
        r_.oprit = Liber(&minut);
        if (r_.oprit != Piedica::Niciuna) return Scrie();
        if (r_.doarVerifica) {
            // a measurement leaves out the levels that have no room on this screen: known now, not after somebody has let it run
            const app::Marime ecran = proba_.pc.marime();
            r_.situatie.ecranW = ecran.w;
            r_.situatie.ecranH = ecran.h;
            if (ecran.w < app::kFullHd.w || ecran.h < app::kFullHd.h) r_.oprit = Piedica::EcranMic;
            return Scrie();
        }
        r_.inainte = {};  // that look was before none of the starts
        r_.oprit = Masoara(niveluri, marimi, inFereastra);
        return Scrie();
    }

private:
    std::wstring AleNoastre() const { return loc_.date + L"\\requirements.json"; }

    // The video card now. The quick answers first and the slow one, dwm.exe's, after them; at the end of a stretch (`laCapat`) the other way round, so the stretch of
    // everybody has the others in it whole
    cerinte::ClipaPlaca Placa(const std::optional<app::TimpiPc::Dwm>& dwm, HANDLE launcher = nullptr, HANDLE joc = nullptr, bool laCapat = false) const {
        cerinte::ClipaPlaca c;
        if (laCapat && dwm) c.dwm = proba_.pc.placaDwm(dwm->pid);
        if (!laCapat) c.tot = proba_.pc.placa();
        if (launcher) c.launcher = proba_.pc.placaUnuia(launcher);
        if (joc) c.joc = proba_.pc.placaUnuia(joc);
        if (laCapat) c.tot = proba_.pc.placa();
        if (!laCapat && dwm) c.dwm = proba_.pc.placaDwm(dwm->pid);
        return c;
    }

    Piedica Liber(unsigned* minut) {
        app::TimpiPc inainte = proba_.pc.procesor();
        cerinte::ClipaPlaca placaInainte = Placa(inainte.dwm);
        Sleep(proba_.clipaMs);
        const std::optional<double> vechi = r_.situatie.varfVechiMb;
        const auto citeste = [&] {
            cerinte::Situatie s;
            s.steag = GetFileAttributesW((loc_.dosarExe + L"\\portable.flag").c_str()) != INVALID_FILE_ATTRIBUTES;
            s.altLauncher = folosit_;
            s.ecran = proba_.pc.ecran();
            if (cerinte::CeImpiedica(s) == Piedica::Joc) s.program = proba_.pc.program();
            s.liberMb = proba_.pc.memorieLiberaMb();
            s.varfVechiMb = vechi;
            const app::TimpiPc acum = proba_.pc.procesor();
            s.altiiProcent = app::AltiiProcent(inainte, acum, 0).value_or(100);  // nobody can say it: the PC counts as busy
            s.dwmProcent = app::DwmProcent(inainte, acum);  // nothing of ours is on the screen now
            inainte = acum;
            // ... nor drawn: but for dwm.exe, all of it is the others'
            const cerinte::ClipaPlaca placa = Placa(acum.dwm);
            s.placaProcent = cerinte::PlacaInainte(placaInainte, placa, &s.placaCelMult);
            placaInainte = placa;
            if (proba_.situatie) proba_.situatie(s);
            return s;
        };
        const Piedica p = cerinte::AsteaptaLiber(citeste, proba_.pc.dormi, minut, &r_.situatie);
        r_.inainte.Adauga(r_.situatie, Nuclee());  // as it was at the last look: the one after which it starts, or does not
        return p;
    }

    // `inFereastra` = what the probe runs after all the levels; nullptr = nobody asked for it
    Piedica Masoara(const std::vector<app::NumeMod>& niveluri, const std::vector<app::Marime>& marimi, const app::Scenariu* inFereastra) {
        // the screen and the PC stay on until this process ends: nobody touches them meanwhile
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED);
        const ConsolaJos consola(proba_.consolaJos);
        if (inFereastra) r_.proba = cerinte::ProbaFereastra{"", std::nullopt, std::nullopt, "not_measured"};  // until it is done
        const app::NumeMod* ultimul = nullptr;  // the last level that was not left out
        std::string e;
        if (!cerinte::StergeCerinte(loc_, &e) || !exe::ScrieBibliotecaTest(dosar_ + L"\\" + exe::kDosarBiblioteca, &e)) return Piedica::NuSeScrie;
        r_.frecventa = proba_.pc.frecventa();
        r_.memorieInstalataMb = proba_.pc.memorieInstalataMb();

        for (const app::NumeMod& nivel : niveluri) {
            for (const app::Marime& marime : marimi) {
                cerinte::NivelMasurat n;
                n.nume = nivel.cod;
                n.marime = marime;
                if (const app::Marime ecran = proba_.pc.marime(); !marime.inAfaraEcranului && (ecran.w < marime.w || ecran.h < marime.h)) {
                    n.sarit = "small_screen";
                    r_.niveluri.push_back(n);
                    continue;
                }
                // Its first start also says what draws. A level made for a real video card is left out without one
                std::optional<Rulare> prima = RuleazaUna(proba_.scenarii[0], nivel, marime);
                if (prima->opreste != Piedica::Niciuna) return prima->opreste;
                if (nivel.cerePlaca && prima->picata == "wrong_level") {
                    n.sarit = "no_video_card";
                    r_.niveluri.push_back(n);
                    continue;
                }
                Piedica opreste = Piedica::Niciuna;
                n = cerinte::MasoaraNivel(nivel.cod, marime, proba_.scenarii, [&](const app::Scenariu& s) {
                    if (prima && &s == &proba_.scenarii[0]) return *std::exchange(prima, std::nullopt);
                    return RuleazaUna(s, nivel, marime);
                }, &opreste);
                if (opreste != Piedica::Niciuna) return opreste;
                r_.niveluri.push_back(n);
                ultimul = &nivel;
            }
        }
        r_.instalat = cerinte::SpatiulDosarului(loc_.dosarExe, loc_.date);
        r_.date = cerinte::SpatiulDosarului(dosar_ + L"\\use", L"");
        if (r_.exeSha256.empty() || ShaFisier(loc_.exe) != r_.exeSha256) return Piedica::ExeSchimbat;
        if (inFereastra && ultimul) IncearcaInFereastra(*inFereastra, *ultimul);  // the last thing: what it leaves behind is in none of the figures above
        return Piedica::Niciuna;
    }

    // Whatever becomes of the probe, and whatever is read for it, the report stays as the levels have left it: their measurement is done, and good without it
    void IncearcaInFereastra(const app::Scenariu& s, const app::NumeMod& nivel) {
        cerinte::ProbaFereastra x;
        x.nivel = nivel.cod;
        if (const app::Marime ecran = proba_.pc.marime(); ecran.w < app::kProba.w || ecran.h < app::kProba.h) {
            x.deCe = "small_screen";
        } else {
            const cerinte::Raport dinainte = r_;
            const Rulare r = RuleazaUna(s, nivel, app::kProba);
            r_ = dinainte;
            if (r.opreste != Piedica::Niciuna) x.deCe = cerinte::Cod(r.opreste);
            else if (!r.picata.empty()) x.deCe = "run_" + r.picata;
            else if (ShaFisier(loc_.exe) != r_.exeSha256) x.deCe = cerinte::Cod(Piedica::ExeSchimbat);
            else {
                x.numarat = r.videoMb;
                x.windows = r.videoWindowsMb;
                x.varf = r.varfMb;
                x.nucleu = r.nucleu;
            }
        }
        r_.proba = x;
    }

    // One start of the launcher. A run in which the others were busy says nothing: once more, when the PC is free again. One minute of waiting for both
    Rulare RuleazaUna(const app::Scenariu& s, const app::NumeMod& nivel, const app::Marime& marime) {
        unsigned minut = cerinte::kAsteaptaSecunde;
        for (int data = 0;; ++data) {
            Rulare r;
            r.opreste = Liber(&minut);
            if (r.opreste != Piedica::Niciuna) return r;
            std::optional<cerinte::InTimpul> altii;  // nothing = the run did not get that far
            r = Incearca(s, nivel, marime, &altii);
            const Piedica stricat = altii ? cerinte::CeAStricat(*altii) : Piedica::Niciuna;
            if (stricat == Piedica::Niciuna || r.opreste != Piedica::Niciuna) return r;
            if (data == 1) {
                r_.situatie.altiiProcent = altii->altiiProcent;
                r_.situatie.placaProcent = altii->placaAltii;
                r_.situatie.placaLimita = cerinte::kPlacaInTimpul;
                if (altii->ecranBlocat) r_.situatie.ecran = 1;
                r.opreste = stricat;
                return r;
            }
        }
    }

    Rulare Incearca(const app::Scenariu& s, const app::NumeMod& nivel, const app::Marime& marime, std::optional<cerinte::InTimpul>* altii) {
        Rulare r;
        const std::wstring date = dosar_ + L"\\" + s.nume, pornit = date + L"\\" + cerinte::kFisierPornit, masurat = date + L"\\" + cerinte::kFisierMasurat;
        std::string e, text;
        if (!fs::StergeFisier(pornit, &e) || !fs::StergeFisier(masurat, &e)) {
            r.opreste = Piedica::NuSeScrie;
            return r;
        }
        const auto Picat = [&](const char* deCe) {
            r.picata = deCe;
            return r;
        };
        // The game first: it is ours, not the launcher's, and what was started before it is not taken for its child (Masurator::ACreatCopii)
        std::unique_ptr<app::Masurator> joc;
        if (std::wstring(s.nume) == L"game") {
            joc = std::make_unique<app::Masurator>(app::CerereMasurare{loc_.exe, L"--dummy-game 300"});
            Sleep(2 * proba_.clipaMs);
            if (!*joc || !joc->Citeste()) return Picat("no_game");
        }
        const bool inFereastra = !marime.inAfaraEcranului && marime.w == app::kProba.w && marime.h == app::kProba.h;
        const app::Masurator m({loc_.exe, L"--portable --scenario " + std::wstring(s.nume) + L" --level " + json::Utf16(nivel.cod) +
                                              (marime.inAfaraEcranului ? L" --offscreen" : inFereastra ? L" --window-probe" : L""), proba_.faraJob});
        if (!m) {
            r.opreste = Piedica::NuPorneste;
            return r;
        }
        r_.copiiNumarati = r_.copiiNumarati.value_or(true) && m.CopiiNumarati();

        for (int i = 0; !Citeste(pornit, text); ++i) {  // its first image, for a minute at most
            if (WaitForSingleObject(m.Proces(), 20) != WAIT_TIMEOUT) return Picat("exit_code");
            if (i >= 3000) return Picat("no_answer");
        }
        const ULONGLONG primaImagine = GetTickCount64();
        cerinte::Pornit p;
        if (!cerinte::DinJson(text, p)) return Picat("no_answer");
        if (motor_.empty()) {  // the report has the engine of its first good run; until there is one, what was seen last: a level that is left out for want of a card still says what drew
            r_.motor = p.motor;
            r_.nivelD3D = p.nivelD3D;
            r_.memoriePlacaMb.reset();
            if (p.memoriePlaca) r_.memoriePlacaMb = p.memoriePlaca >> 20;  // only Direct3D 11 says it
            r_.placaCelPutin = cerinte::PlacaCelPutin(r_.memoriePlacaMb.value_or(0));
        }
        r.startMs = p.startMs;
        r.software = p.software;
        r.acoperita = p.acoperita;
        if (p.nivel != nivel.cod || (nivel.cerePlaca && p.software)) return Picat("wrong_level");
        if (p.latime != marime.w || p.inaltime != marime.h) return Picat("wrong_size");
        // Figures of two engines do not go in one report. The same engine on the card and then on the processor is not the same: only its name is
        const std::string deseneaza = p.motor + (p.software ? ", the processor" : ", the card");
        if (motor_.empty()) motor_ = deseneaza;
        if (deseneaza != motor_) return Picat("engine_changed");

        // The video card from here: as long as the frames are timed, where they are (that ends before the seconds the processor is counted in), else to the end
        const CitirePc& pc = proba_.pc;
        const std::optional<app::TimpiPc::Dwm> dwm = pc.procesor().dwm;
        const HANDLE alJocului = joc ? joc->Proces() : nullptr;
        const DWORD cadreMs = app::CadreMs(s), dela = s.dela * 1000;
        // Right after its first image Windows often says nothing at all about the launcher yet, and a part that is not known at the beginning is not known for the whole run: its frames
        // had no figures then. Asked again until it answers, and only then is the card read; and read again when it answered, and had nothing to say a moment later (2 starts of 17).
        // When it never does (the processor draws), it stays not known
        cerinte::ClipaPlaca placa0;
        const ULONGLONG intrebat = GetTickCount64();
        const auto MaiAre = [&] { return GetTickCount64() - intrebat < proba_.primulRaspunsMs && WaitForSingleObject(m.Proces(), kIntreabaIarMs) == WAIT_TIMEOUT; };
        do {
            while (!pc.placaRaspunde(m.Proces()) && MaiAre()) {}
            placa0 = Placa(dwm, m.Proces(), alJocului);
        } while (!placa0.launcher && MaiAre());
        // Every moment is reckoned from the first image, by the clock: a reading of the card that takes long is taken out of the wait after it, and does not push the seconds that
        // are counted towards the launcher's answer, which it writes at the end (app::kPauzaLaCapatMs)
        const auto Raman = [primaImagine](DWORD pana) {
            const ULONGLONG t = GetTickCount64() - primaImagine;
            return t >= pana ? DWORD{0} : pana - static_cast<DWORD>(t);
        };
        cerinte::ClipaPlaca placa1;
        std::vector<app::cifre::Citire> inainte;
        if (cadreMs) {
            const app::TimpiPc c0 = pc.procesor();
            inainte = m.Urmareste(Raman(cadreMs));
            if (!inainte.empty()) r.procesorAltii = app::AltiiProcent(c0, pc.procesor(), Folosit(inainte.front(), inainte.back()));
            placa1 = Placa(dwm, m.Proces(), alJocului, true);
        }
        if (dela > cadreMs) {
            const std::vector<app::cifre::Citire> x = m.Urmareste(Raman(dela));
            inainte.insert(inainte.end(), x.begin(), x.end());
        }
        const auto jocInainte = joc ? joc->Citeste() : std::nullopt;
        const app::TimpiPc t0 = pc.procesor();
        const std::vector<app::cifre::Citire> dupa = m.Urmareste((s.secunde - s.dela) * 1000);
        const app::TimpiPc t1 = pc.procesor();
        const auto jocDupa = joc ? joc->Citeste() : std::nullopt;
        if (!cadreMs) placa1 = Placa(dwm, m.Proces(), alJocului, true);
        if (joc && !jocDupa) return Picat("no_game");
        const bool intreg = cerinte::DinCitiri(inainte, dupa, s, Nuclee(), r);
        if (intreg) {
            cerinte::InTimpul x;
            x.masurate = Folosit(dupa.front(), dupa.back()) + Folosit(jocInainte, jocDupa);
            x.altiiProcent = app::AltiiProcent(t0, t1, x.masurate).value_or(100);
            x.dwmProcent = app::DwmProcent(t0, t1);
            cerinte::DinPlaca(placa0, placa1, x);
            x.ecranBlocat = pc.ecran() == 1;  // locked, and nothing else: a window over the whole screen by now may be the launcher's own
            if (proba_.inTimpul) proba_.inTimpul(s, x);
            *altii = x;
            // what dwm.exe did meanwhile was for us: said beside the launcher's figure, and it does not make the PC a busy one
            if (x.dwmProcent) r.dwm = *x.dwmProcent * Nuclee();
            r.placaAltii = x.placaAltii;
            r.placaDwm = x.placaDwm;
            r.altiiCelMult = x.altiiCelMult;
            r.dwmCelPutin = x.dwmCelPutin;
            r.altiiNehotarati = x.altiiNehotarati;
            for (cerinte::MotorMut& y : x.mute) {
                y.fel = pc.felulMotorului(y.placa, y.nod);
                // the same engine of the same program, whatever its kind: Windows may not have said that the first time
                const auto z = std::find_if(r_.mute.begin(), r_.mute.end(), [&](const cerinte::MotorMut& q) { return q.program == y.program && q.placa == y.placa && q.nod == y.nod; });
                if (z == r_.mute.end()) r_.mute.push_back(y);
                else if (z->fel.empty()) z->fel = y.fel;
            }
        }

        DWORD cod = 9;
        if (WaitForSingleObject(m.Proces(), 30000) != WAIT_OBJECT_0) return Picat("did_not_end");
        if (!GetExitCodeProcess(m.Proces(), &cod) || cod != 0) return Picat("exit_code");
        if (!intreg) return Picat("ended_early");
        if (!m.CopiiNumarati() && m.ACreatCopii() != std::optional(false)) return Picat("uncounted_child");
        if (const auto v = m.Varf()) r.varfMb = app::cifre::Mb(*v);
        cerinte::Masurat x;
        if (!Citeste(masurat, text) || !cerinte::DinJson(text, x)) return Picat("no_answer");
        r.acoperita = r.acoperita || x.acoperita;
        if (x.motor != p.motor) return Picat("engine_changed");  // it began with one, and another one has drawn
        if (std::wstring(s.nume) == L"use") cerinte::DinRaspuns(x, r);
        fs::StergeFisier(pornit, &e);  // ours, not a part of its data
        fs::StergeFisier(masurat, &e);
        return r;
    }

    int Scrie() {
        std::string e, text;
        // In a folder that leads somewhere else there is nothing of this tool: it deletes nothing there, and asks nobody to do it. Nor while somebody else has the data folder: what
        // is in it may be of another one that is measuring now
        if (!folosit_ && cerinte::DateleLaLocul(loc_)) r_.curat = cerinte::StergeCerinte(loc_, &e);
        std::vector<std::string> nume;
        wchar_t b[256] = {};
        DWORD n = 256;
        if (GetComputerNameW(b, &n)) nume.push_back(json::Utf8(b));
        n = 256;
        if (GetUserNameW(b, &n)) nume.push_back(json::Utf8(b));
        int cod = 2;
        r_.scris = seScrie_;
        if (seScrie_) cod = cerinte::Scrie(fisiere_, r_, nume, &text);
        else text = cerinte::Text(cerinte::DeScris(r_, nume));
        if (cod == 2) proba_.peEcran ? proba_.peEcran(text) : PeConsola(text);
        return cod;
    }

    const app::Argumente& a_;
    const app::Locuri& loc_;
    const bool folosit_;
    const ProbaCerinte& proba_;
    const std::wstring dosar_;  // data\cerinte
    std::wstring raport_;       // the measurement's, also when only the short check runs
    cerinte::Fisiere fisiere_;
    bool seScrie_ = true;  // false = there is no place for a file, not even for the one that says why
    std::string motor_;    // what has drawn in the first run that was at its level and of its size, and on what; "" = none was yet. Never written
    cerinte::Raport r_;
};

}  // namespace

CitirePc::CitirePc()
    : ecran(app::StareaEcranului),
      program([] { return json::Utf8(app::CineTineEcranul()); }),
      marime([] { return app::Marime{GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), false, 100}; }),
      protectie(app::ProtectiaEcranului),
      memorieLiberaMb([]() -> std::uint64_t {
          MEMORYSTATUSEX m{};
          m.dwLength = sizeof m;
          return GlobalMemoryStatusEx(&m) ? m.ullAvailPhys >> 20 : 0;
      }),
      memorieInstalataMb([]() -> std::optional<std::uint64_t> {
          ULONGLONG kb = 0;
          if (!GetPhysicallyInstalledSystemMemory(&kb)) return std::nullopt;
          return kb >> 10;
      }),
      frecventa(cerinte::MasoaraFrecventa),
      procesor(app::TimpiAcum),
      placa([] { return app::PlacaAcum(); }),
      placaUnuia([](HANDLE p) { return app::PlacaAcum(p); }),
      placaRaspunde([](HANDLE p) { return app::PlacaAcum(p).has_value(); }),
      placaDwm(app::PlacaProgram),
      felulMotorului([](int placa, std::uint32_t nod) {
          const std::vector<std::uint64_t> placi = app::PlacilePc();
          return placa >= 1 && static_cast<std::size_t>(placa) <= placi.size() ? app::FelulMotorului(placi[static_cast<std::size_t>(placa) - 1], nod) : std::string();
      }),
      dormi([](unsigned ms) { Sleep(ms); }) {}

int RuleazaCerinte(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, bool folosit, const ProbaCerinte& proba) {
    return Unealta(a, loc, windows, folosit, proba).Ruleaza();
}

}  // namespace aero::launcher
