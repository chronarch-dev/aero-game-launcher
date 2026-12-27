// Aero Game Launcher - see Cerinte.h.
#include "app/Cerinte.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdio>

#include "app/Argumente.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"

namespace aero::app::cerinte {
namespace {

using cifre::Rezumat;
using json::Valoare;

std::string F(const char* format, ...) {
    char b[512];
    va_list v;
    va_start(v, format);
    const int n = std::vsnprintf(b, sizeof b, format, v);
    va_end(v);
    return n < 0 ? std::string() : std::string(b, std::min<std::size_t>(static_cast<std::size_t>(n), sizeof b - 1));
}

double Rotund(double x, int zecimale) {
    const double p = std::pow(10.0, zecimale);
    const double r = std::round(x * p) / p;
    return r == 0 ? 0 : r;  // never "-0", which is what a hair under 0 is rounded to
}
Valoare Numar(double x, int zecimale) { return zecimale == 0 ? Valoare::Intreg(std::llround(x)) : Valoare::Real(Rotund(x, zecimale)); }
// ... never less than it was: the page of requirements is made of the biggest ones, and may not say less than what was used
double RotundSus(double x, int zecimale) {
    const double p = std::pow(10.0, zecimale);
    return std::ceil(x * p - 1e-6) / p;
}
Valoare NumarSus(double x, int zecimale) { return Numar(RotundSus(x, zecimale), zecimale); }
Valoare FaraCifra(const char* deCe) {
    Valoare v = Valoare::Obiect();
    v.Pune("value", Valoare());
    v.Pune("why", Valoare::Text(deCe));
    return v;
}
const char* Motiv(DeCe d) {
    switch (d) {
        case DeCe::Nemasurat: break;
        case DeCe::Sarit: return "skipped";
        case DeCe::Instabil: return "unstable";
        case DeCe::InAfara: return "offscreen";
        case DeCe::Acoperita: return "covered";
    }
    return "not_measured";
}
Valoare InValoare(const Cifra& c, int zecimale) {
    if (!c.cifra) return FaraCifra(Motiv(c.deCe));
    Valoare v = Valoare::Obiect();
    v.Pune("median", Numar(c.cifra->mediana, zecimale));
    v.Pune("min", Numar(c.cifra->minim, zecimale));
    v.Pune("max", NumarSus(c.cifra->maxim, zecimale));
    return v;
}

std::string NivelD3D(int n) { return n ? F("%d_%d", (n >> 12) & 0xF, (n >> 8) & 0xF) : std::string(); }

void PuneOptional(Valoare& v, const char* cheie, const std::optional<double>& x) { v.Pune(cheie, x ? Valoare::Real(*x) : Valoare()); }
void PuneOptional(Valoare& v, const char* cheie, const std::optional<std::uint64_t>& x) { v.Pune(cheie, x ? Valoare::Intreg(static_cast<std::int64_t>(*x)) : Valoare()); }
bool Citeste(const Valoare& v, const char* cheie, std::uint64_t& x) {
    std::int64_t n = 0;
    if (!v.Intreg(cheie, n) || n < 0) return false;
    x = static_cast<std::uint64_t>(n);
    return true;
}
bool Citeste(const Valoare& v, const char* cheie, int& x) {
    std::int64_t n = 0;
    if (!v.Intreg(cheie, n) || n < 0 || n > 1000000) return false;
    x = static_cast<int>(n);
    return true;
}
bool Citeste(const Valoare& v, const char* cheie, double& x) {
    const Valoare* p = v.Cauta(cheie);
    if (!p || !p->EsteNumar()) return false;
    x = p->CaReal();
    return true;
}
bool Citeste(const Valoare& v, const char* cheie, bool& x) {
    const Valoare* p = v.Cauta(cheie);
    if (!p || !p->EsteBool()) return false;
    x = p->CaBool();
    return true;
}
// there, and either a number or null
template <class T>
bool CitesteOptional(const Valoare& v, const char* cheie, std::optional<T>& x) {
    x.reset();
    const Valoare* p = v.Cauta(cheie);
    if (!p) return false;
    if (p->EsteNul()) return true;
    T t{};
    if (!Citeste(v, cheie, t)) return false;
    x = t;
    return true;
}

std::string Scurt(const std::wstring& w) { return json::Utf8(w); }

}  // namespace

// ------------------------------------------------------------------------------------------------------------------------------

std::string InJson(const Pornit& p) {
    Valoare v = Valoare::Obiect();
    v.Pune("start_ms", Valoare::Real(p.startMs));
    v.Pune("engine", Valoare::Text(p.motor));
    v.Pune("level", Valoare::Text(p.nivel));
    v.Pune("feature_level", Valoare::Intreg(p.nivelD3D));
    v.Pune("card_memory", Valoare::Intreg(static_cast<std::int64_t>(p.memoriePlaca)));
    v.Pune("software", Valoare::Bool(p.software));
    v.Pune("width", Valoare::Intreg(p.latime));
    v.Pune("height", Valoare::Intreg(p.inaltime));
    v.Pune("covered", Valoare::Bool(p.acoperita));
    return json::Scrie(v);
}
bool DinJson(std::string_view text, Pornit& p) {
    Valoare v;
    return json::Parseaza(text, v) && Citeste(v, "start_ms", p.startMs) && v.Text("engine", p.motor) && v.Text("level", p.nivel) && Citeste(v, "feature_level", p.nivelD3D) &&
           Citeste(v, "card_memory", p.memoriePlaca) && Citeste(v, "software", p.software) && Citeste(v, "width", p.latime) && Citeste(v, "height", p.inaltime) &&
           Citeste(v, "covered", p.acoperita);
}
std::string InJson(const Masurat& m) {
    Valoare v = Valoare::Obiect();
    PuneOptional(v, "video_peak", m.videoVarf);
    v.Pune("video_now", Valoare::Intreg(static_cast<std::int64_t>(m.videoAcum)));
    PuneOptional(v, "video_windows", m.videoWindows);
    PuneOptional(v, "gpu_ms", m.placaMs);
    PuneOptional(v, "frame_ms", m.cadruMs);
    PuneOptional(v, "lost_pct", m.cadrePierdute);
    v.Pune("engine", Valoare::Text(m.motor));
    v.Pune("covered", Valoare::Bool(m.acoperita));
    return json::Scrie(v);
}
bool DinJson(std::string_view text, Masurat& m) {
    Valoare v;
    return json::Parseaza(text, v) && Citeste(v, "video_now", m.videoAcum) && CitesteOptional(v, "video_peak", m.videoVarf) && CitesteOptional(v, "video_windows", m.videoWindows) &&
           CitesteOptional(v, "gpu_ms", m.placaMs) && CitesteOptional(v, "frame_ms", m.cadruMs) && CitesteOptional(v, "lost_pct", m.cadrePierdute) && v.Text("engine", m.motor) &&
           Citeste(v, "covered", m.acoperita);
}

// ------------------------------------------------------------------------------------------------------------------------------

double LiberCeruta(std::optional<double> varfVechiMb) { return std::max(kLiberMinimMb, 2 * varfVechiMb.value_or(0)); }

Piedica CeImpiedica(const Situatie& s) {
    if (!s.steag) return Piedica::FaraSteag;
    if (s.altLauncher) return Piedica::AltLauncher;
    if (s.ecran == 2 || s.ecran == 3) return Piedica::Joc;  // QUNS_BUSY, QUNS_RUNNING_D3D_FULL_SCREEN: something has the whole screen, a game in a window without a frame too
    if (s.ecran < 2) return Piedica::EcranBlocat;           // QUNS_NOT_PRESENT: locked, a screen saver, another person's session; 0 = Windows did not say
    if (static_cast<double>(s.liberMb) < LiberCeruta(s.varfVechiMb)) return Piedica::PutinaMemorie;
    if (s.altiiProcent >= kAltiiProcent) return Piedica::Ocupat;
    if (s.dwmProcent.value_or(0) >= kAltiiProcent) return Piedica::EcranOcupat;
    if (s.placaProcent.value_or(0) >= kPlacaProcent) return Piedica::PlacaOcupata;
    return Piedica::Niciuna;
}

Piedica CeAStricat(const InTimpul& x) {
    if (x.ecranBlocat) return Piedica::EcranBlocat;
    if (x.altiiProcent >= kAltiiProcent) return Piedica::Ocupat;
    if (x.placaAltii.value_or(0) >= kPlacaInTimpul) return Piedica::PlacaOcupata;
    return Piedica::Niciuna;
}

void DinPlaca(const ClipaPlaca& a, const ClipaPlaca& b, InTimpul& x) {
    x.placaTot = x.placaAltii = x.placaDwm = std::nullopt;
    x.altiiCelMult = x.dwmCelPutin = x.altiiNehotarati = false;
    x.mute.clear();
    if (!a.tot || !b.tot) return;
    x.placaTot = AltiiPlaca(*a.tot, *b.tot);
    bool tot = true;  // the part of everybody that is counted is known, to the last engine
    std::vector<std::pair<TimpiPlaca, TimpiPlaca>> cunoscute;
    const auto Parte = [&](const char* program, const std::optional<TimpiPlaca>& inainte, const std::optional<TimpiPlaca>& dupa) {
        const std::optional<double> r = inainte && dupa ? AltiiPlaca(*inainte, *dupa) : std::nullopt;
        if (!r) {
            tot = false;
            return r;
        }
        cunoscute.push_back({*inainte, *dupa});
        for (const MotorPlaca& m : MotoareMute(*inainte, *dupa)) {
            tot = false;
            std::vector<std::uint64_t> placi;  // the cards, in the order in which Windows names them
            for (const MotorPlaca& y : a.tot->motoare)
                if (placi.empty() || placi.back() != y.placa) placi.push_back(y.placa);
            x.mute.push_back({program, static_cast<int>(std::find(placi.begin(), placi.end(), m.placa) - placi.begin()) + 1, m.nod, ""});
        }
        return r;
    };
    x.placaDwm = Parte("dwm.exe", a.dwm, b.dwm);
    x.dwmCelPutin = !x.mute.empty();
    // the launcher is asked after its first image, so it has used the card by then: no answer is not "nothing used"
    if (!Parte("launcher", a.launcher, b.launcher)) return;
    if (a.joc || b.joc) Parte("game", a.joc, b.joc);
    x.placaAltii = AltiiPlaca(*a.tot, *b.tot, cunoscute);
    if (tot || !x.placaAltii) return;
    x.altiiCelMult = *x.placaAltii < kPlacaInTimpul;
    x.altiiNehotarati = !x.altiiCelMult;
    if (x.altiiNehotarati) x.placaAltii.reset();
}

std::optional<double> PlacaInainte(const ClipaPlaca& a, const ClipaPlaca& b, bool* celMult) {
    if (celMult) *celMult = false;
    if (!a.tot || !b.tot) return std::nullopt;
    std::vector<std::pair<TimpiPlaca, TimpiPlaca>> dwm;
    if (a.dwm && b.dwm && AltiiPlaca(*a.dwm, *b.dwm)) dwm.push_back({*a.dwm, *b.dwm});
    const bool tot = !dwm.empty() && MotoareMute(*a.dwm, *b.dwm).empty();
    const std::optional<double> altii = AltiiPlaca(*a.tot, *b.tot, dwm);
    if (!tot && altii.value_or(0) >= kPlacaProcent) return std::nullopt;
    if (celMult) *celMult = !tot && altii;
    return altii;
}

void InaintePorniri::Adauga(const Situatie& s, unsigned nuclee) {
    ++porniri;
    if (s.dwmProcent) dwm = std::max(dwm.value_or(0), *s.dwmProcent * nuclee);
    if (!s.placaProcent) {
        ++faraRaspuns;
        return;
    }
    if (altii && *altii > *s.placaProcent) return;
    celMult = s.placaCelMult && (!altii || *altii < *s.placaProcent || celMult);  // as much as before, and this time for certain: it is for certain
    altii = s.placaProcent;
}

Piedica AsteaptaLiber(const std::function<Situatie()>& citeste, const std::function<void(unsigned)>& dormi, unsigned* secunde, Situatie* ultima) {
    for (;; --*secunde) {
        const Situatie s = citeste();
        if (ultima) *ultima = s;
        const Piedica p = CeImpiedica(s);
        const bool trece = p == Piedica::Ocupat || p == Piedica::EcranOcupat || p == Piedica::PlacaOcupata || p == Piedica::Joc;
        if (!trece || *secunde == 0) return p;
        dormi(1000);
    }
}

const char* Cod(Piedica p) {
    switch (p) {
        case Piedica::Niciuna: return "";
        case Piedica::FaraSteag: return "no_portable_flag";
        case Piedica::AltLauncher: return "launcher_open";
        case Piedica::Joc: return "full_screen_program";
        case Piedica::EcranBlocat: return "screen_locked";
        case Piedica::PutinaMemorie: return "not_enough_free_memory";
        case Piedica::Ocupat: return "pc_busy";
        case Piedica::EcranOcupat: return "screen_busy";
        case Piedica::PlacaOcupata: return "video_card_busy";
        case Piedica::ExeSchimbat: return "exe_changed";
        case Piedica::NuPorneste: return "launcher_did_not_start";
        case Piedica::NuSeScrie: return "cannot_write";
        case Piedica::DateInAltaParte: return "data_is_elsewhere";
        case Piedica::RaportNescris: return "report_cannot_be_written";
        case Piedica::EcranMic: return "screen_too_small";
        case Piedica::DatePersonale: return "personal_data";
    }
    return "?";
}

namespace {
// what the person has to do away with, for the short version and for the report
struct AlFisierului {
    const char *text, *cod;
};
AlFisierului CeAre(Situatie::Fisier f) {
    switch (f) {
        case Situatie::Fisier::Bun: break;
        case Situatie::Fisier::EDosar: return {"e un dosar", "is_a_folder"};
        case Situatie::Fisier::DoarCitire: return {"e doar pentru citire", "read_only"};
        case Situatie::Fisier::Deschis: return {"e deschis in alt program", "open_in_another_program"};
        case Situatie::Fisier::Altceva: return {"nu se lasa inlocuit", "cannot_be_replaced"};
    }
    return {"", ""};
}
}  // namespace

std::string Explica(Piedica p, const Situatie& s, const std::string& camp) {
    if ((p == Piedica::RaportNescris || p == Piedica::NuSeScrie) && s.ceAre != Situatie::Fisier::Bun)
        return "Raportul nu se poate scrie: " + (s.fisier.empty() ? "un fisier vechi (numele, campul " + camp + ", nu se scrie)" : s.fisier.substr(0, 40)) + " " + CeAre(s.ceAre).text + ".";
    switch (p) {
        case Piedica::Niciuna: return "PC-ul e liber.";
        case Piedica::FaraSteag: return "Lipseste portable.flag de langa " AERO_EXE ": se masoara doar copia portabila.";
        case Piedica::AltLauncher: return "Launcherul din dosarul acesta e deschis. Inchide-l si porneste din nou.";
        case Piedica::Joc:
            if (!camp.empty()) return "Un program tine tot ecranul; numele lui, campul " + camp + ", nu se scrie. Inchide-l.";
            return (s.program.empty() ? std::string("Un program (nu se stie care)") : s.program.substr(0, 40)) + " tine tot ecranul. Inchide-l si porneste din nou.";
        case Piedica::EcranBlocat:
            return s.ecran == 1 ? "Ecranul e blocat sau are protectia pornita. Deblocheaza-l si porneste din nou." : "Windows nu spune daca ecranul e liber.";
        case Piedica::PutinaMemorie:
            return F("Prea putina memorie libera: %llu MB, trebuie cel putin %.0f MB. Inchide din programe.", static_cast<unsigned long long>(s.liberMb), LiberCeruta(s.varfVechiMb));
        case Piedica::Ocupat: return F("PC-ul e ocupat: alte programe folosesc %.0f%% din procesor (limita %.0f%%).", s.altiiProcent, kAltiiProcent);
        case Piedica::EcranOcupat:
            return F("PC-ul e ocupat: altcineva deseneaza, dwm.exe foloseste %.0f%% din procesor (limita %.0f%%).", s.dwmProcent.value_or(0), kAltiiProcent);
        case Piedica::PlacaOcupata:
            return F("Placa video e ocupata: altcineva o foloseste %.0f%% din timp (limita %.0f%%).", s.placaProcent.value_or(0), s.placaLimita);
        case Piedica::ExeSchimbat: return "Launcherul s-a schimbat in timpul masuratorii.";
        case Piedica::NuPorneste: return "Launcherul nu a pornit.";
        case Piedica::NuSeScrie: return "Nu se poate scrie in dosarul data de langa launcher.";
        case Piedica::DateInAltaParte: return "Dosarul data de langa launcher duce in alt loc (o legatura): aici nu se masoara.";
        case Piedica::RaportNescris: return "Raportul nu se poate scrie unde s-a cerut (--report). Alege un dosar care exista.";
        case Piedica::EcranMic: return F("Ecranul are %d x %d; trebuie cel putin %d x %d.", s.ecranW, s.ecranH, kFullHd.w, kFullHd.h);
        case Piedica::DatePersonale: return "Numele contului sau al PC-ului, ori o cale, era in campul " + camp + ": nu s-a scris.";
    }
    return "";
}

// ------------------------------------------------------------------------------------------------------------------------------

bool DinCitiri(const std::vector<cifre::Citire>& inainte, const std::vector<cifre::Citire>& dupa, const Scenariu& s, unsigned nuclee, Rulare& r) {
    const std::uint64_t cerut = std::uint64_t{s.secunde - s.dela} * 10000000;
    if (dupa.size() < 2 || dupa.back().ceas - dupa.front().ceas + 2500000 < cerut) return false;  // the last reading may come a step (250 ms) before the end
    std::vector<cifre::Citire> toate = inainte;
    toate.insert(toate.end(), dupa.begin(), dupa.end());
    if (const std::optional<Rezumat> m = cifre::MemorieMb(toate)) r.memorieMb = m->mediana;
    r.nucleu = cifre::ProcentNucleu(dupa.front(), dupa.back());
    if (r.nucleu) r.procesor = cifre::ProcentProcesor(*r.nucleu, nuclee);
    r.scrieri = static_cast<double>(dupa.back().scrieri - dupa.front().scrieri);
    r.scrisi = static_cast<double>(dupa.back().scrisi - dupa.front().scrisi);
    return true;
}

void DinRaspuns(const Masurat& m, Rulare& r) {
    if (m.videoVarf) r.videoMb = cifre::Mb(*m.videoVarf);
    if (m.videoWindows) {
        r.videoWindowsMb = cifre::Mb(*m.videoWindows);
        r.videoSePotriveste = cifre::SePotrivescVideo(cifre::Mb(m.videoAcum), *r.videoWindowsMb);
    }
    // when nobody can say it, somebody else may have had the card, and then these times are his too
    if (r.placaAltii) r.placaMs = m.placaMs;
    if (!r.placaAltii && !r.software) return;
    r.cadruMs = m.cadruMs;
    r.cadrePierdute = m.cadrePierdute;
}

void DinCadre(const std::vector<double>& cadre, const std::vector<double>& placa, Masurat& m) {
    if (const auto c = cifre::SocotesteCadre(cadre)) {
        m.cadruMs = c->p95;
        m.cadrePierdute = c->pierdute;
    }
    m.placaMs = cifre::P95(placa);
}

NivelMasurat MasoaraNivel(const std::string& nume, const Marime& marime, const std::vector<Scenariu>& scenarii, const std::function<Rulare(const Scenariu&)>& ruleaza, Piedica* opreste) {
    NivelMasurat n;
    n.nume = nume;
    n.marime = marime;
    std::vector<double> varfuri(kRulari, 0.0);  // of each round of scenarios, the biggest
    DeCe faraVarf = DeCe::Nemasurat;
    bool toate = true;
    for (const Scenariu& s : scenarii) {
        const std::string scenariu = Scurt(s.nume);
        std::vector<Rulare> r;
        bool stabil = false, picat = false;
        for (int data = 0; data < 2 && !stabil && !picat; ++data) {
            r.clear();
            std::vector<double> memoria;
            while (r.size() < kRulari && !picat) {
                r.push_back(ruleaza(s));
                const Rulare& x = r.back();
                if (x.opreste != Piedica::Niciuna) {
                    *opreste = x.opreste;
                    return n;
                }
                const std::string deCe = !x.picata.empty() ? x.picata : !x.memorieMb ? "memory_not_read" : !x.varfMb ? "peak_not_read"
                                         : !cifre::VarfulSePotriveste(*x.varfMb, *x.memorieMb) ? "peak_below_memory" : "";
                if (!deCe.empty()) {
                    picat = true;
                    n.picate.push_back("run_" + scenariu + "_" + deCe);
                } else {
                    memoria.push_back(*x.memorieMb);
                }
            }
            stabil = !picat && cifre::Stabil(memoria);
        }
        if (!stabil && !picat) n.stabil = false;
        if (!stabil) toate = false;
        if (!stabil && !picat) faraVarf = DeCe::Instabil;
        for (std::size_t i = 0; stabil && i < r.size(); ++i) varfuri[i] = std::max(varfuri[i], *r[i].varfMb);
        // one figure of the three runs; missing in one of them = missing
        const auto Cifra3 = [&](std::optional<double> Rulare::*ce) {
            Cifra c;
            if (!stabil) {
                c.deCe = picat ? DeCe::Nemasurat : DeCe::Instabil;
                return c;
            }
            std::vector<double> v;
            for (const Rulare& x : r)
                if (x.*ce) v.push_back(*(x.*ce));
            if (v.size() == r.size()) c.cifra = cifre::Rezuma(v);
            return c;
        };
        // ... of a window that is seen: the times of its frames, and what dwm.exe used to put it on the screen. Under somebody else's it is not seen
        const bool acoperita = !marime.inAfaraEcranului && std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.acoperita; });
        if (acoperita && scenariu != "start") n.acoperita = true;  // "start" has neither of the two: nothing is lost with it
        const auto AFerestrei = [&](std::optional<double> Rulare::*ce) { return acoperita ? Cifra{std::nullopt, DeCe::Acoperita} : Cifra3(ce); };
        if (scenariu == "start") {
            n.start = Cifra3(&Rulare::startMs);
        } else if (scenariu == "rest") {
            n.memRepaus = Cifra3(&Rulare::memorieMb);
            n.nucleuRepaus = Cifra3(&Rulare::nucleu);
            n.procRepaus = Cifra3(&Rulare::procesor);
            n.dwmRepaus = AFerestrei(&Rulare::dwm);
            n.scrieri = Cifra3(&Rulare::scrieri);
            n.scrisi = Cifra3(&Rulare::scrisi);
            if (n.scrieri.cifra && n.scrieri.cifra->maxim > 0) n.picate.push_back("idle_writes");
        } else if (scenariu == "use") {
            n.memFolosit = Cifra3(&Rulare::memorieMb);
            n.nucleuFolosit = Cifra3(&Rulare::nucleu);
            n.procFolosit = Cifra3(&Rulare::procesor);
            n.dwmFolosit = AFerestrei(&Rulare::dwm);
            n.video = Cifra3(&Rulare::videoMb);
            n.videoWindows = Cifra3(&Rulare::videoWindowsMb);
            n.placa = Cifra3(&Rulare::placaMs);
            n.cadru = AFerestrei(&Rulare::cadruMs);
            n.cadrePierdute = AFerestrei(&Rulare::cadrePierdute);
            n.placaAltii = Cifra3(&Rulare::placaAltii);
            n.placaDwm = Cifra3(&Rulare::placaDwm);
            if (stabil) n.software = std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.software; });
            n.altiiCelMult = n.placaAltii.cifra && std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.altiiCelMult; });
            n.dwmCelPutin = n.placaDwm.cifra && std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.dwmCelPutin; });
            n.altiiNehotarati = stabil && std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.altiiNehotarati; });
            const bool multi = n.placaAltii.cifra && n.placaAltii.cifra->maxim > kVecini;
            if (n.software == std::optional(true)) n.cuVecini = false;  // frames that wait for no card
            else if (n.software && n.placaAltii.cifra && !(multi && n.altiiCelMult)) n.cuVecini = multi;
            n.procesorAltii = Cifra3(&Rulare::procesorAltii);
            if (n.procesorAltii.cifra && n.procesorAltii.cifra->maxim >= kAltiiProcent) n.cuVecini = true;  // whoever draws them, they waited for the processor too
            if (stabil && std::any_of(r.begin(), r.end(), [](const Rulare& x) { return x.videoSePotriveste == std::optional(false); })) n.picate.push_back("video_memory");
        } else if (scenariu == "game") {
            n.nucleuJoc = Cifra3(&Rulare::nucleu);
            n.procJoc = Cifra3(&Rulare::procesor);
            n.dwmJoc = AFerestrei(&Rulare::dwm);
        }
    }
    n.memVarf.deCe = faraVarf;
    if (toate) n.memVarf.cifra = cifre::Rezuma(varfuri);
    if (toate) n.varfulRularilor = n.memVarf.cifra->maxim;
    // Off the screen there is no window, and none of these is what one costs: what was read was only to know that the runs are good. Its start and the video memory that was counted are
    if (marime.inAfaraEcranului)
        for (Cifra* c : {&n.memRepaus, &n.memFolosit, &n.memVarf, &n.nucleuRepaus, &n.nucleuFolosit, &n.nucleuJoc, &n.procRepaus, &n.procFolosit, &n.procJoc, &n.dwmRepaus, &n.dwmFolosit, &n.dwmJoc,
                         &n.placa, &n.cadru, &n.cadrePierdute})
            *c = {std::nullopt, DeCe::InAfara};
    return n;
}

// ------------------------------------------------------------------------------------------------------------------------------

Frecventa AlegeFrecventa(const std::vector<double>& probe) {
    const std::optional<Rezumat> r = cifre::Rezuma(probe);
    if (!r || probe.size() < 5 || r->minim <= 0) return {std::nullopt, "fewer than five probes"};
    const double dif = (r->maxim - r->minim) / r->minim * 100;
    if (dif > 2) return {std::nullopt, F("the five probes differ by %.1f%%", dif)};
    return {r->mediana, ""};
}

double ProbaFrecventa(bool alta) {
    static volatile std::uint32_t kA = 0x9E3779B1u, kB = 0x85EBCA77u, iesire = 0;  // volatile: the compiler must not know them, or it would do the chain beforehand
    const std::uint32_t a = kA, b = kB;
    std::uint32_t x = a;
    constexpr int kTure = 20000;
    LARGE_INTEGER f{}, inceput{}, t0{}, t1{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&inceput);
    long long celMaiScurt = 0;  // the shortest of them: whatever interrupts it only makes it longer
    do {
        QueryPerformanceCounter(&t0);
        if (alta) {
            for (int i = 0; i < kTure; ++i) {
                x = (x + a) ^ b;
                x = (x + b) ^ a;
                x = (x + a) ^ b;
                x = (x + b) ^ a;
                x = (x + a) ^ b;
            }
        } else {
            // the exclusive or, 1 cycle, keeps the multiplications apart: without it the compiler multiplies the factors first, and the chain is shorter than it looks
            for (int i = 0; i < kTure * 10; ++i) x = (x * a) ^ b;
        }
        QueryPerformanceCounter(&t1);
        const long long d = t1.QuadPart - t0.QuadPart;
        if (d > 0 && (celMaiScurt == 0 || d < celMaiScurt)) celMaiScurt = d;
    } while ((t1.QuadPart - inceput.QuadPart) * 20 < f.QuadPart);  // 50 ms
    iesire = x;
    const double tacte = kTure * (alta ? 10.0 : 10.0 * (3 + 1));
    return celMaiScurt ? tacte * static_cast<double>(f.QuadPart) / static_cast<double>(celMaiScurt) / 1e6 : 0;
}

Frecventa MasoaraFrecventa() {
    const DWORD_PTR inainte = SetThreadAffinityMask(GetCurrentThread(), 1);  // one core, the first
    if (!inainte) return {std::nullopt, "the thread could not be kept on one core"};
    for (int i = 0; i < 4; ++i) ProbaFrecventa();  // 200 ms, until the processor has woken up
    std::vector<double> probe;
    for (int i = 0; i < 5; ++i) probe.push_back(ProbaFrecventa());
    SetThreadAffinityMask(GetCurrentThread(), inainte);
    return AlegeFrecventa(probe);
}

std::optional<Spatiu> SpatiulDosarului(const std::wstring& dosar, const std::wstring& fara) {
    Spatiu s;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return std::nullopt;
    bool tot = true;
    do {
        const std::wstring nume = f.cFileName, cale = dosar + L"\\" + nume;
        if (nume == L"." || nume == L".." || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (!fara.empty() && fs::Acopera(fara, cale) > 0) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            const std::optional<Spatiu> x = SpatiulDosarului(cale, fara);
            tot = x.has_value();
            s.marime += x.value_or(Spatiu{}).marime;
            s.peDisc += x.value_or(Spatiu{}).peDisc;
            continue;
        }
        const std::uint64_t marime = static_cast<std::uint64_t>(f.nFileSizeHigh) << 32 | f.nFileSizeLow;
        s.marime += marime;
        FILE_STANDARD_INFO i{};
        const HANDLE x = CreateFileW(cale.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        tot = x != INVALID_HANDLE_VALUE && GetFileInformationByHandleEx(x, FileStandardInfo, &i, sizeof i);
        s.peDisc += static_cast<std::uint64_t>(i.AllocationSize.QuadPart);
        if (x != INVALID_HANDLE_VALUE) CloseHandle(x);
    } while (tot && FindNextFileW(h, &f));
    const DWORD e = tot ? GetLastError() : ERROR_SUCCESS;
    FindClose(h);
    return tot && e == ERROR_NO_MORE_FILES ? std::optional(s) : std::nullopt;
}

bool DateleLaLocul(const Locuri& loc) { return !loc.dosarExe.empty() && DusInAltaParte(loc).empty(); }

std::wstring DusInAltaParte(const Locuri& loc) {
    const std::wstring exe = fs::CaleReala(loc.dosarExe);
    for (const std::wstring& dupaExe : {std::wstring(L"\\data"), std::wstring(L"\\data\\") + kDosarCerinte}) {
        const std::wstring d = loc.dosarExe + dupaExe, real = fs::CaleReala(d), asteptat = exe + dupaExe;
        const DWORD a = GetFileAttributesW(d.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) return {};  // not there yet: it is made here
        if (!(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT) || real.size() != asteptat.size() || fs::Acopera(asteptat, real) <= 0) return d;
    }
    return {};
}

bool StergeCerinte(const Locuri& loc, std::string* eroare) {
    const std::wstring dupaExe = std::wstring(L"\\data\\") + kDosarCerinte, d = loc.dosarExe + dupaExe;
    const DWORD a = GetFileAttributesW(d.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        const DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return true;
        *eroare = "data\\cerinte cannot be looked at (error " + std::to_string(e) + ")";
        return false;
    }
    const std::wstring real = fs::CaleReala(d), asteptat = fs::CaleReala(loc.dosarExe) + dupaExe;
    const bool laLocul = !loc.dosarExe.empty() && real.size() == asteptat.size() && fs::Acopera(asteptat, real) > 0;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT) || !laLocul) {
        *eroare = "data\\cerinte leads to another folder: nothing was deleted";
        return false;
    }
    return fs::StergeArbore(d, eroare);
}

// ------------------------------------------------------------------------------------------------------------------------------

bool EBun(const Raport& r) {
    if (r.oprit != Piedica::Niciuna) return false;
    if (r.doarVerifica) return true;
    const bool masurat = std::any_of(r.niveluri.begin(), r.niveluri.end(), [](const NivelMasurat& n) { return n.sarit.empty(); });
    return masurat && r.lipsesc.empty() && std::all_of(r.niveluri.begin(), r.niveluri.end(), [](const NivelMasurat& n) { return n.stabil && n.picate.empty(); });
}
int CodIesire(const Raport& r) { return r.oprit != Piedica::Niciuna ? 2 : EBun(r) ? 0 : 1; }
bool AreToateCifrele(const Raport& r) {
    const auto Intreg = [](const NivelMasurat& n) {
        return n.stabil && (n.memVarf.cifra || n.memVarf.deCe == DeCe::InAfara) && std::none_of(n.picate.begin(), n.picate.end(), [](const std::string& p) { return p.rfind("run_", 0) == 0; });
    };
    return r.oprit == Piedica::Niciuna && std::any_of(r.niveluri.begin(), r.niveluri.end(), [](const NivelMasurat& n) { return n.sarit.empty(); }) &&
           std::all_of(r.niveluri.begin(), r.niveluri.end(), [&](const NivelMasurat& n) { return !n.sarit.empty() || Intreg(n); });
}

namespace {
bool ECifra(const Valoare& v) { return v.EsteNumar() || v.Cauta("median"); }
// what `dinainte` has a figure for and `nou`, the same thing in the newer report, has not. `unde` = how it is called so far. "offscreen": earlier versions gave a figure there, and it
// was not one of a window: nothing is lost with it
void Lipsuri(const Valoare& dinainte, const Valoare& nou, const std::string& unde, std::vector<std::string>& r) {
    if (ECifra(dinainte)) {
        if (ECifra(nou)) return;
        std::string deCe;
        if (!nou.Text("why", deCe)) deCe = "not_measured";
        if (deCe != Motiv(DeCe::InAfara)) r.push_back(unde + ": " + deCe);
        return;
    }
    for (std::size_t i = 0; dinainte.EsteObiect() && i < dinainte.Marime(); ++i)
        if (const Valoare* x = nou.Cauta(dinainte.Cheie(i))) Lipsuri(dinainte.ValoareLa(i), *x, unde + (unde.back() == ' ' ? "" : ".") + dinainte.Cheie(i), r);
}
// A level that was measured with nobody beside it, and now with somebody, or nobody can decide: every figure is there, and they are worth less. A report without that field does not say
void Vecini(const Valoare& dinainte, const Valoare& nou, const std::string& nume, std::vector<std::string>& r) {
    const Valoare *atunci = dinainte.Cauta("neighbours"), *acum = nou.Cauta("neighbours");
    if (!atunci || !atunci->EsteBool() || atunci->CaBool() || !acum) return;
    std::string deCe;
    if (acum->EsteBool() && acum->CaBool()) r.push_back(nume + " neighbours: with_neighbours");
    else if (acum->Text("why", deCe) && deCe == "cannot_be_decided") r.push_back(nume + " neighbours: " + deCe);
}
// "classic 1920x1080"; "" = not one of our levels
std::string NumeleNivelului(const Valoare& n) {
    std::string nume;
    int w = 0, h = 0;
    if (!n.Text("name", nume) || !Citeste(n, "width", w) || !Citeste(n, "height", h)) return {};
    for (const NumeMod& x : NiveluriGrafice())
        if (nume == x.cod) return nume + F(" %dx%d", w, h);
    return {};
}
}  // namespace

std::vector<std::string> CeLipseste(std::string_view dinainte, std::string_view nou) {
    std::vector<std::string> r;
    Valoare a, b;
    if (!json::Parseaza(dinainte, a) || !json::Parseaza(nou, b)) return r;
    const Valoare *vechi = a.Cauta("levels"), *noi = b.Cauta("levels");
    for (std::size_t i = 0; vechi && vechi->EsteLista() && i < vechi->Marime(); ++i) {
        const Valoare& n = (*vechi)[i];
        const std::string nume = NumeleNivelului(n);
        if (nume.empty() || n.Cauta("skipped")) continue;
        const Valoare* acelasi = nullptr;
        for (std::size_t k = 0; noi && noi->EsteLista() && k < noi->Marime() && !acelasi; ++k)
            if (NumeleNivelului((*noi)[k]) == nume) acelasi = &(*noi)[k];
        std::string sarit;
        if (!acelasi || acelasi->Text("skipped", sarit)) {
            r.push_back(nume + ": " + (acelasi ? sarit : "not_asked"));  // all of it: said once
            continue;
        }
        Lipsuri(n, *acelasi, nume + " ", r);
        Vecini(n, *acelasi, nume, r);
    }
    if (const Valoare *d = a.Cauta("disk_mb"), *x = b.Cauta("disk_mb"); d && x) Lipsuri(*d, *x, "disk_mb", r);
    return r;
}

namespace {
// It has measured, and only then could it not be written where it was asked to: the figures are still said
bool Nescris(const Raport& r) { return r.oprit == Piedica::RaportNescris && !r.niveluri.empty(); }
}  // namespace

std::string InJson(const Raport& r) {
    Valoare v = Valoare::Obiect();
    v.Pune("schema", Valoare::Text("aero-requirements-1"));
    v.Pune("ok", Valoare::Bool(EBun(r)));
    if (r.oprit != Piedica::Niciuna) v.Pune("why", Valoare::Text(Cod(r.oprit)));
    // always: a free PC and three runs that do not agree give no peak of their own either, and this report may be the only one that is left
    if (r.situatie.varfVechiMb) v.Pune("earlier_peak_mb", NumarSus(*r.situatie.varfVechiMb, 1));
    double varful = 0;
    for (const NivelMasurat& n : r.niveluri)
        if (n.sarit.empty()) varful = std::max(varful, n.varfulRularilor.value_or(0));
    if (varful > 0) v.Pune("runs_peak_mb", NumarSus(varful, 1));  // the peak of a level that is drawn off the screen too: of no use for anything but VarfulDinRaport
    if (!r.camp.empty()) v.Pune("field", Valoare::Text(r.camp));
    if (r.doarVerifica) v.Pune("only_check", Valoare::Bool(true));
    const auto Scris = [](const std::string& s) { return s.empty() ? FaraCifra("not_measured") : Valoare::Text(s); };
    const auto Mb = [](const std::optional<std::uint64_t>& x) { return x ? Valoare::Intreg(static_cast<std::int64_t>(*x)) : FaraCifra("not_measured"); };
    if (r.oprit == Piedica::Joc) v.Pune("program", Scris(r.situatie.program));
    if (r.oprit == Piedica::EcranMic) v.Pune("screen", Scris(r.situatie.ecranW > 0 && r.situatie.ecranH > 0 ? F("%dx%d", r.situatie.ecranW, r.situatie.ecranH) : std::string()));
    if ((r.oprit == Piedica::RaportNescris || r.oprit == Piedica::NuSeScrie) && r.situatie.ceAre != Situatie::Fisier::Bun) {
        v.Pune("file", Scris(r.situatie.fisier));
        v.Pune("file_is", Valoare::Text(CeAre(r.situatie.ceAre).cod));
    }
    if (!r.lipsesc.empty()) {
        Valoare lista = Valoare::Lista();
        for (const std::string& x : r.lipsesc) lista.Adauga(Valoare::Text(x));
        v.Pune("fewer_than_before", std::move(lista));
    }
    // for the others, the most of what was seen before each start; in a run it is in the level
    v.Pune("video_card_before_pct", r.inainte.altii ? NumarSus(*r.inainte.altii, 1) : FaraCifra("not_measured"));
    v.Pune("dwm_before_core_pct", r.inainte.dwm ? NumarSus(*r.inainte.dwm, 2) : FaraCifra("not_measured"));  // of one core, as "dwm_core_pct" of the levels
    v.Pune("video_card_before_at_most", Valoare::Bool(r.inainte.celMult));
    v.Pune("video_card_before_unknown_starts", r.inainte.porniri ? Valoare::Intreg(r.inainte.faraRaspuns) : FaraCifra("not_measured"));
    v.Pune("label", Scris(r.eticheta));
    v.Pune("exe_sha256", Scris(r.exeSha256));
    v.Pune("arch", Scris(r.arch));
    v.Pune("role", Scris(r.rol));
    v.Pune("os", Scris(r.os));
    v.Pune("engine", Scris(r.motor));
    v.Pune("feature_level", Scris(NivelD3D(r.nivelD3D)));  // Direct3D 9 and the processor have none
    v.Pune("video_memory_card_mb", Mb(r.memoriePlacaMb));
    v.Pune("video_memory_card_at_least", Valoare::Bool(r.memoriePlacaMb && r.placaCelPutin));
    if (r.frecventa.mhz) {
        v.Pune("processor_mhz_measured", Numar(*r.frecventa.mhz, 0));
    } else {
        Valoare f = FaraCifra("not_measured");
        f.Pune("detail", Scris(r.frecventa.deCe));
        v.Pune("processor_mhz_measured", std::move(f));
    }
    v.Pune("memory_installed_mb", Mb(r.memorieInstalataMb));
    v.Pune("screen_saver_after_s", !r.protectie ? FaraCifra("not_measured") : *r.protectie == 0 ? FaraCifra("off") : Valoare::Intreg(*r.protectie));
    v.Pune("children", Scris(!r.copiiNumarati ? "" : *r.copiiNumarati ? "counted" : "not_counted"));
    Valoare mute = Valoare::Lista();
    for (const MotorMut& m : r.mute) {
        Valoare x = Valoare::Obiect();
        x.Pune("program", Valoare::Text(m.program));
        x.Pune("card", Valoare::Intreg(m.placa));
        x.Pune("engine", Valoare::Intreg(m.nod));
        x.Pune("kind", Scris(m.fel));
        mute.Adauga(std::move(x));
    }
    v.Pune("silent_engines", std::move(mute));
    Valoare niveluri = Valoare::Lista();
    for (const NivelMasurat& n : r.niveluri) {
        Valoare x = Valoare::Obiect();
        x.Pune("name", Valoare::Text(n.nume));
        x.Pune("width", Valoare::Intreg(n.marime.w));
        x.Pune("height", Valoare::Intreg(n.marime.h));
        x.Pune("offscreen", Valoare::Bool(n.marime.inAfaraEcranului));
        const bool facut = n.sarit.empty();  // a level that was left out says so in every field
        if (!facut) x.Pune("skipped", Valoare::Text(n.sarit));
        x.Pune("covered", Valoare::Bool(facut && n.acoperita));
        const auto C = [&](const Cifra& c, int zecimale) { return InValoare(facut ? c : Cifra{std::nullopt, DeCe::Sarit}, zecimale); };
        const auto Trei = [&](std::initializer_list<std::pair<const char*, const Cifra*>> lista, int zecimale) {
            Valoare o = Valoare::Obiect();
            for (const auto& [nume, c] : lista) o.Pune(nume, C(*c, zecimale));
            return o;
        };
        x.Pune("start_ms", C(n.start, 0));
        x.Pune("memory_mb", Trei({{"rest", &n.memRepaus}, {"use", &n.memFolosit}, {"peak", &n.memVarf}}, 1));
        x.Pune("processor_core_pct", Trei({{"rest", &n.nucleuRepaus}, {"use", &n.nucleuFolosit}, {"game", &n.nucleuJoc}}, 2));
        x.Pune("processor_pct", Trei({{"rest", &n.procRepaus}, {"use", &n.procFolosit}, {"game", &n.procJoc}}, 2));
        x.Pune("dwm_core_pct", Trei({{"rest", &n.dwmRepaus}, {"use", &n.dwmFolosit}, {"game", &n.dwmJoc}}, 2));  // of one core, as processor_core_pct
        x.Pune("video_memory_mb", Trei({{"counted", &n.video}, {"dxgi", &n.videoWindows}}, 1));
        x.Pune("video_memory_without_window_images", Valoare::Bool(facut && n.marime.inAfaraEcranului));  // those of a window as big would come on top ("window_probe")
        x.Pune("gpu_ms_p95", C(n.placa, 3));
        x.Pune("frame_ms_p95", C(n.cadru, 2));
        x.Pune("frames_lost_pct", C(n.cadrePierdute, 2));
        // while those frames were timed
        x.Pune("video_card_others_pct", C(n.placaAltii, 1));
        x.Pune("video_card_dwm_pct", C(n.placaDwm, 1));
        x.Pune("processor_others_pct", C(n.procesorAltii, 1));
        x.Pune("video_card_others_at_most", Valoare::Bool(facut && n.altiiCelMult));  // "silent_engines", at the top, says why
        x.Pune("video_card_dwm_at_least", Valoare::Bool(facut && n.dwmCelPutin));
        x.Pune("frames_drawn_by", facut && n.software ? Valoare::Text(*n.software ? "processor" : "video_card") : C(Cifra{}, 0));
        x.Pune("neighbours", facut && n.cuVecini ? Valoare::Bool(*n.cuVecini) : facut && (n.altiiCelMult || n.altiiNehotarati) ? FaraCifra("cannot_be_decided") : C(Cifra{}, 0));
        x.Pune("idle_writes", C(n.scrieri, 0));
        x.Pune("idle_writes_bytes", C(n.scrisi, 0));
        x.Pune("stable", Valoare::Bool(n.stabil));
        Valoare picate = Valoare::Lista();
        for (const std::string& p : n.picate) picate.Adauga(Valoare::Text(p));
        x.Pune("failed", std::move(picate));
        niveluri.Adauga(std::move(x));
    }
    v.Pune("levels", std::move(niveluri));
    if (r.proba) {
        const ProbaFereastra& p = *r.proba;
        const auto Una = [](const std::optional<double>& x, int zecimale) { return x ? NumarSus(*x, zecimale) : FaraCifra("not_measured"); };
        Valoare x = FaraCifra(p.deCe.c_str());
        if (p.deCe.empty()) {
            x = Valoare::Obiect();
            x.Pune("level", Scris(p.nivel));
            x.Pune("width", Valoare::Intreg(kProba.w));
            x.Pune("height", Valoare::Intreg(kProba.h));
            x.Pune("counted", Una(p.numarat, 1));
            x.Pune("dxgi", Una(p.windows, 1));
            x.Pune("memory_peak_mb", Una(p.varf, 1));
            x.Pune("processor_core_pct", Una(p.nucleu, 2));  // one run, not the middle one of three
        }
        v.Pune("window_probe", std::move(x));
    }
    Valoare d = Valoare::Obiect();
    const bool masurat = !r.doarVerifica && (r.oprit == Piedica::Niciuna || Nescris(r));
    const auto Loc = [&](const char* nume, const std::optional<Spatiu>& s, std::uint64_t Spatiu::*ce) { d.Pune(nume, masurat && s ? NumarSus(cifre::Mb((*s).*ce), 2) : FaraCifra("not_measured")); };
    Loc("installed", r.instalat, &Spatiu::marime);
    Loc("installed_on_disk", r.instalat, &Spatiu::peDisc);
    Loc("data", r.date, &Spatiu::marime);
    Loc("data_on_disk", r.date, &Spatiu::peDisc);
    d.Pune("update_peak", FaraCifra("not_measured"));  // only the live test of an update sees the package and the safety copy together
    v.Pune("disk_mb", std::move(d));
    return json::Scrie(v, true) + "\n";
}

std::string Text(const Raport& r) {
    constexpr std::size_t kLat = 144, kRanduri = 30, kAleNivelurilor = 12, kPicate = 5;
    std::vector<std::string> l;
    std::vector<std::vector<std::string>> niveluri;  // the lines of each level; which of them have room is known when all the others are there
    std::size_t loculLor = 0;
    // a line that is too long goes on under itself, from the last comma that has room: no figure of a level is cut
    const auto Pune = [](std::vector<std::string>& unde, std::string x) {
        while (x.size() > kLat) {
            const std::size_t p = x.rfind(", ", kLat - 1);
            if (p == std::string::npos || p < 3) break;
            unde.push_back(x.substr(0, p + 1));
            x = "  " + x.substr(p + 2);
        }
        unde.push_back(std::move(x));
    };
    const int cod = CodIesire(r);
    const std::string minute = F("%u", (r.secunde + 59) / 60);
    if (Nescris(r)) l.push_back("NU: masurat, dar raportul nu s-a putut scrie nicaieri. Cifrele sunt doar mai jos.");
    else if (!r.nou.empty()) l.insert(l.end(), {"NU: masurat, dar raportul vechi nu s-a putut inlocui. Cel nou e langa el, cu numele:", r.nou});
    else if (r.oprit != Piedica::Niciuna) l.push_back("NU: nu s-a putut masura. " + Explica(r.oprit, r.situatie, r.camp));
    else if (r.doarVerifica) l.push_back("DA: PC-ul e liber.");
    else if (!r.lipsesc.empty()) l.push_back("NU: masurat, dar cu mai putine cifre decat raportul dinainte, care ramane. Acesta e in fisierele cu _refuz in nume.");
    else l.push_back(cod == 0 ? "DA: masurat." : "NU: ceva nu a trecut sau cifrele nu sunt stabile. Mai jos scrie ce.");
    l.push_back("Aero Game Launcher - ce foloseste launcherul");
    l.push_back("Versiunea: " + r.eticheta + " - " + r.arch + ", rolul acestui PC: " + r.rol);
    if (r.doarVerifica && r.oprit == Piedica::Niciuna) l.push_back("Masuratoarea intreaga tine cam " + minute + " minute. In timpul ei nu atingi PC-ul.");
    // Nobody touches the PC meanwhile, so it does begin. The measurement takes longer than what is reckoned: there is a pause at each start, a tenth more or so. A fifth, to be safe:
    // a warning too many costs less than a screen that is gone near the end
    if (r.doarVerifica && r.oprit == Piedica::Niciuna && r.protectie.value_or(0) > 0 && *r.protectie < r.secunde + r.secunde / 5) {
        const unsigned m = std::max(1u, *r.protectie / 60);
        const std::string dupa = m == 1 ? std::string("1 minut") : std::to_string(m) + (m % 100 == 0 || m % 100 >= 20 ? " de minute" : " minute");
        l.push_back("ATENTIE: protectia ecranului pare pornita (dupa " + dupa + ") si ar strica masuratoarea. Pune-o pe Fara; daca ai pus-o deja, mergi mai departe.");  // Windows 7: Ecran.h
    }
    if (r.doarVerifica && r.oprit == Piedica::Niciuna && !r.inainte.altii) l.push_back("Windows nu spune cat lucreaza placa video: timpii ei nu se vor scrie.");
    if (!r.doarVerifica && (r.oprit == Piedica::Niciuna || Nescris(r))) {
        const auto Mb = [](const std::optional<std::uint64_t>& x) { return x ? std::to_string(*x) + " MB" : std::string("nemasurat"); };
        l.push_back("PC: " + r.os + " | " + r.motor + (r.nivelD3D ? " " + NivelD3D(r.nivelD3D) : "") + " | placa " + (r.memoriePlacaMb && r.placaCelPutin ? "cel putin " : "") +
                    Mb(r.memoriePlacaMb) + " | memorie " + Mb(r.memorieInstalataMb) + " | procesor " +
                    (r.frecventa.mhz ? F("%.0f MHz", *r.frecventa.mhz) : std::string("nemasurat")));
        if (!r.mute.empty()) {  // each engine once, with the programs about which it says nothing: "3 VideoDecode: dwm.exe, launcher, joc; 5: dwm.exe"
            struct Motor {
                int placa;
                std::uint32_t nod;
                std::string fel, programe;
            };
            std::vector<Motor> motoare;
            for (const MotorMut& m : r.mute) {
                auto x = std::find_if(motoare.begin(), motoare.end(), [&](const Motor& y) { return y.placa == m.placa && y.nod == m.nod; });
                if (x == motoare.end()) x = motoare.insert(x, Motor{m.placa, m.nod, "", ""});
                if (x->fel.empty()) x->fel = m.fel;
                x->programe += (x->programe.empty() ? "" : ", ") + (m.program == "game" ? std::string("joc") : m.program);
            }
            std::string toate = "Motoare ale placii video de care Windows nu spune: ";
            for (std::size_t i = 0; i < motoare.size(); ++i) {
                const Motor& m = motoare[i];
                const std::string una = (i ? "; " : "") + (m.placa > 1 ? F("placa %d ", m.placa) : std::string()) + std::to_string(m.nod) + (m.fel.empty() ? "" : " " + m.fel) + ": " + m.programe;
                const std::string restul = F("; +%zu, in raport", motoare.size() - i);
                if (i > 0 && toate.size() + una.size() + (i + 1 < motoare.size() ? restul.size() : 0) > kLat) {  // what has no room is counted, not cut
                    toate += restul;
                    break;
                }
                toate += una;
            }
            l.push_back(toate);
        }
        if (!r.inainte.altii) l.push_back("Cat lucra placa video pentru altii inainte de pornire: nu se stie.");
        else if (r.inainte.faraRaspuns) l.push_back(F("Cat lucra placa video pentru altii inainte de pornire: la %u din %u porniri nu se stie.", r.inainte.faraRaspuns, r.inainte.porniri));
        if (r.copiiNumarati == std::optional(false)) l.push_back("Ce porneste launcherul nu s-a putut numara (Windows 7, dintr-un alt program).");
        const auto Med = [](const Cifra& c, const char* f) { return c.cifra ? F(f, c.cifra->mediana) : std::string(c.deCe == DeCe::Instabil ? "instabil" : "nemasurat"); };
        const auto SubAltul = [](const Cifra& c) { return !c.cifra && c.deCe == DeCe::Acoperita; };
        loculLor = l.size();
        for (const NivelMasurat& n : r.niveluri) {
            std::vector<std::string>& ale = niveluri.emplace_back();
            const bool inAfara = n.marime.inAfaraEcranului;
            const std::string cap = n.nume + F(" %dx%d", n.marime.w, n.marime.h) + (inAfara ? " (in afara ecranului): " : ": ");
            if (!n.sarit.empty()) {
                Pune(ale, cap + "sarit, " + (n.sarit == "small_screen" ? "ecranul e mai mic" : "nivelul cere o placa video adevarata"));
                continue;
            }
            // under somebody else's window the frames and dwm.exe have no figures: they are not in the first line, and one of their own says why
            const bool faraFereastra = SubAltul(n.cadru) || SubAltul(n.dwmFolosit), procente = n.nucleuFolosit.cifra || (!faraFereastra && n.dwmFolosit.cifra);
            const std::string nucleu = "CPU " + Med(n.nucleuFolosit, "%.1f%%") + (faraFereastra ? "" : " + dwm " + Med(n.dwmFolosit, "%.1f%%")) + (procente ? " dintr-un nucleu" : "");
            // the peak is the biggest of the three. One that is missing is not said here: there is none only when one of the runs is, and that has a line of its own below
            const std::string varf = n.memVarf.cifra ? F(" (varf %.0f MB)", RotundSus(n.memVarf.cifra->maxim, 0)) : std::string();
            Pune(ale, cap + "pornire " + Med(n.start, "%.0f ms") + (inAfara ? "" : ", memorie " + Med(n.memFolosit, "%.0f MB") + varf + ", " + nucleu) + ", video " + Med(n.video, "%.0f MB") +
                          (inAfara || faraFereastra ? "" : ", cadru " + Med(n.cadru, "%.1f ms")));
            if (inAfara) {
                Pune(ale, "  video: fara imaginile ferestrei; restul: nemasurat, nu e o fereastra pe ecran");
            } else if (faraFereastra || n.acoperita) {  // while it was used; or only at rest or beside the game, and then the first line has all its figures
                const bool repaus = !faraFereastra && SubAltul(n.dwmRepaus), langaJoc = !faraFereastra && SubAltul(n.dwmJoc);
                Pune(ale, std::string("  fereastra altui program statea peste launcher: ") +
                              (repaus && langaJoc ? "dwm in repaus si langa joc" : repaus ? "dwm in repaus" : langaJoc ? "dwm langa joc" : "cadrul si dwm") + ", nemasurat");
            }
            const auto Placa = [](const Cifra& c, const char* cum) { return c.cifra ? cum + F("%.1f%%", c.cifra->maxim) : std::string("nu se stie"); };
            const std::string procesorul = n.procesorAltii.cifra && n.procesorAltii.cifra->maxim >= kAltiiProcent ? F(" (procesorul: %.0f%%)", RotundSus(n.procesorAltii.cifra->maxim, 0)) : std::string();
            if (n.software)
                Pune(ale, std::string("  cadre: le deseneaza ") + (*n.software ? "procesorul" : "placa video") + "; din placa, in timpul lor: altii " + Placa(n.placaAltii, n.altiiCelMult ? "cel mult " : "") +
                              ", dwm " + Placa(n.placaDwm, n.dwmCelPutin ? "cel putin " : "") +
                              (n.cuVecini.value_or(false) ? "; cu vecini" + procesorul + ", nu pe site" : !n.cuVecini && (n.altiiCelMult || n.altiiNehotarati) ? "; vecini: nu se poate hotari" : ""));
        }
        if (r.proba) {
            const ProbaFereastra& p = *r.proba;
            const std::string fereastra = F("fereastra %dx%d", kProba.w, kProba.h);
            if (p.deCe.empty())
                l.push_back("Proba, nu e nivel: " + fereastra + ", " + p.nivel + ": video " + (p.numarat ? F("%.1f MB numarat", RotundSus(*p.numarat, 1)) : "numarat nu se stie") + ", " +
                            (p.windows ? F("%.1f MB dupa Windows", RotundSus(*p.windows, 1)) : "dupa Windows nu se stie") + ", " +
                            (p.varf ? F("varf %.0f MB", RotundSus(*p.varf, 0)) : "varful nu se stie") + ", " +
                            (p.nucleu ? F("CPU %.1f%% dintr-un nucleu", RotundSus(*p.nucleu, 1)) : "CPU nu se stie"));
            else l.push_back("Proba in " + fereastra + ": nemasurat (" + (p.deCe == "small_screen" ? "ecranul e mai mic" : p.deCe) + ")");
        }
        std::vector<std::string> picate;
        for (const NivelMasurat& n : r.niveluri) {
            const std::string cap = "PICAT, " + n.nume + F(" %dx%d: ", n.marime.w, n.marime.h);
            if (!n.stabil) picate.push_back(cap + "cele trei rulari nu seamana intre ele");
            for (const std::string& p : n.picate)
                picate.push_back(cap + (p == "idle_writes" ? "scrie pe disc cand nu face nimic" : p == "video_memory" ? "memoria video numarata nu se potriveste cu a Windows-ului" : p));
        }
        for (std::size_t i = 0; i < picate.size() && i < kPicate; ++i) l.push_back(picate[i]);
        if (picate.size() > kPicate) l.push_back(F("+%zu, in raport", picate.size() - kPicate));
        const auto Loc = [](const std::optional<Spatiu>& s) { return s ? F("%.1f MB", cifre::Mb(s->peDisc)) : std::string("nemasurat"); };
        l.push_back("Pe disc: programul " + Loc(r.instalat) + ", datele " + Loc(r.date));
    }
    if (!r.curat) l.push_back("Dosarul cerinte din data nu s-a putut sterge: sterge-l tu.");
    if (cod == 1 && r.nou.empty() && !AreToateCifrele(r)) l.push_back("Nu are toate cifrele: raportul dinainte nu e atins, acesta e in fisierele cu _refuz in nume.");
    if (!r.lipsesc.empty()) l.push_back("Lipsesc, fata de cel dinainte: " + r.lipsesc[0] + (r.lipsesc.size() > 1 ? F("; +%zu, in raport", r.lipsesc.size() - 1) : ""));
    if (r.scris) l.push_back("Raportul intreg: fisierul .json cu acelasi nume");
    // now the levels, each with all its lines or not at all; the ones that have no room are counted, and that is a line too
    std::vector<std::string> incap;
    std::size_t cate = 0;
    for (; cate < niveluri.size(); ++cate) {
        const std::size_t cu = incap.size() + niveluri[cate].size(), restul = cate + 1 < niveluri.size() ? 1 : 0;
        if (cu > kAleNivelurilor || l.size() + cu + restul > kRanduri) break;
        incap.insert(incap.end(), niveluri[cate].begin(), niveluri[cate].end());
    }
    if (cate < niveluri.size()) incap.push_back(F("+%zu niveluri, in raport", niveluri.size() - cate));
    l.insert(l.begin() + static_cast<std::ptrdiff_t>(loculLor), incap.begin(), incap.end());
    std::string s;
    for (std::string& x : l) {
        for (char& c : x)
            if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E) c = '?';
        s += (x.size() > kLat ? x.substr(0, kLat - 3) + "..." : x) + "\r\n";
    }
    return s;
}

std::optional<double> VarfulDinRaport(std::string_view text) {
    Valoare v;
    if (!json::Parseaza(text, v)) return std::nullopt;
    const Valoare* niveluri = v.Cauta("levels");
    std::optional<double> r;
    for (std::size_t i = 0; niveluri && niveluri->EsteLista() && i < niveluri->Marime(); ++i) {
        const Valoare *m = (*niveluri)[i].Cauta("memory_mb"), *p = m ? m->Cauta("peak") : nullptr, *x = p ? p->Cauta("max") : nullptr;
        if (x && x->EsteNumar() && x->CaReal() > r.value_or(0)) r = x->CaReal();
    }
    if (const Valoare* x = v.Cauta("runs_peak_mb"); x && x->EsteNumar() && x->CaReal() > r.value_or(0)) r = x->CaReal();
    const Valoare* vechi = v.Cauta("earlier_peak_mb");
    if (!r && vechi && vechi->EsteNumar() && vechi->CaReal() > 0) r = vechi->CaReal();
    return r;
}

namespace {

std::wstring Mic(const std::string& s) {
    std::wstring w = json::Utf16(s);
    CharLowerBuffW(w.data(), static_cast<DWORD>(w.size()));
    return w;
}
bool AreCuvantul(const std::wstring& text, const std::wstring& ce) {
    const auto Litera = [&](std::size_t i) { return i < text.size() && IsCharAlphaNumericW(text[i]); };
    for (std::size_t p = text.find(ce); p != std::wstring::npos; p = text.find(ce, p + 1))
        if (!(p > 0 && Litera(p - 1)) && !Litera(p + ce.size())) return true;
    return false;
}

// Everything the report can say without knowing anything about the PC. Made of an empty one: a field that is added later and brings a name in is not in here
const std::wstring& CuvinteleNoastre() {
    static const std::wstring gata = [] {
        std::string t = "run exit code no answer game did not end ended early uncounted child wrong level size small screen video card memory not read peak below "
                        "fewer than five probes the thread could not be kept on one core differ by engine changed with neighbours cannot be decided offscreen covered ";
        Raport r;
        r.eticheta = build::LabelA();
        r.arch = "x64 x86";
        r.rol = "minimum recommended";
        r.os = "Windows SP1";
        r.motor = "Direct3D software";
        r.camp = "text";
        r.situatie.varfVechiMb = 1;
        r.copiiNumarati = r.curat = false;
        for (const NumeMod& x : NiveluriGrafice())
            for (const char* sarit : {"", "no_video_card", "small_screen"}) {
                NivelMasurat n;
                n.nume = x.cod;
                n.sarit = sarit;
                n.stabil = false;
                n.start.deCe = DeCe::Instabil;
                n.picate = {"idle_writes", "video_memory"};
                r.niveluri.push_back(n);
            }
        for (NivelMasurat& n : r.niveluri) {  // who drew, and beside whom
            n.software = !n.sarit.empty();
            n.cuVecini = n.sarit.empty();
        }
        NivelMasurat nehotarat;  // ... or nobody can decide
        nehotarat.software = false;
        nehotarat.altiiCelMult = nehotarat.dwmCelPutin = true;
        nehotarat.placaAltii.cifra = nehotarat.placaDwm.cifra = Rezumat{};
        nehotarat.varfulRularilor = 1;
        r.niveluri.insert(r.niveluri.begin(), nehotarat);
        for (const char* fel : kFeluriMotoare)  // one at a time in the short version: a long line is cut
            for (const char* program : {"dwm.exe", "launcher", "game"}) {
                r.mute = {{program, 2, 0, fel}};
                t += InJson(r) + Text(r);
            }
        r.niveluri[0].altiiCelMult = false;
        r.niveluri[0].altiiNehotarati = true;
        t += InJson(r) + Text(r);
        for (const char* deCe : {"not_measured", "not_asked", "unstable", "small_screen", "no_video_card"}) {  // fewer figures than the report before it
            r.lipsesc = {std::string("classic 1920x1080 frame_ms_p95: ") + deCe, std::string("modern 3840x2160 frame_ms_p95: ") + deCe, "disk_mb.installed: not_measured"};
            r.inainte.altii = 1;  // ... and one start about which nothing is known
            r.inainte.porniri = 2;
            r.inainte.faraRaspuns = 1;
            t += InJson(r) + Text(r);
        }
        r.lipsesc.clear();
        r.inainte = {};
        for (const char* camp : {"text", ""}) {  // with and without a field that was refused: not the same words
            r.camp = camp;
            r.situatie.ecran = *camp ? 1 : 0;
            for (int p = 1; p <= static_cast<int>(Piedica::DatePersonale); ++p) {
                r.oprit = static_cast<Piedica>(p);
                t += InJson(r) + Text(r);
            }
        }
        r.doarVerifica = true;
        r.oprit = Piedica::Niciuna;
        r.secunde = 600;
        for (const unsigned dupa : {60u, 120u}) {  // a screen saver that begins too soon: in one minute, in more
            r.protectie = dupa;
            t += Text(r);
        }
        // Levels without a window that is seen: off the screen, under somebody else's while it was used, then only at rest and beside the game. The card that has at least so much,
        // the screen saver that is off, and the probe: done, done with nothing known, not done
        Raport ferestre;
        ferestre.memoriePlacaMb = 1;
        ferestre.placaCelPutin = true;
        ferestre.protectie = 0u;
        ferestre.niveluri.resize(3);
        ferestre.niveluri[0].marime = k4K;
        ferestre.niveluri[1].cadru.deCe = DeCe::Acoperita;
        ferestre.niveluri[2].dwmRepaus.deCe = ferestre.niveluri[2].dwmJoc.deCe = DeCe::Acoperita;
        ferestre.niveluri[1].acoperita = ferestre.niveluri[2].acoperita = true;
        for (const ProbaFereastra& p : {ProbaFereastra{"modern", 1.0, 1.0, ""}, ProbaFereastra{}, ProbaFereastra{"", std::nullopt, std::nullopt, "small_screen"}}) {
            ferestre.proba = p;
            t += InJson(ferestre) + Text(ferestre);
        }
        ferestre.niveluri.resize(20);  // more than have room: they are counted
        t += Text(ferestre);
        Raport masurat;  // one that is good, with a figure in it
        masurat.niveluri.resize(1);
        masurat.niveluri[0].start.cifra = masurat.niveluri[0].memVarf.cifra = masurat.niveluri[0].nucleuFolosit.cifra = Rezumat{};
        masurat.niveluri[0].software = true;
        masurat.copiiNumarati = true;
        t += InJson(masurat) + Text(masurat);
        masurat.nou = "json";  // it could not take the place of the old one
        t += Text(masurat);
        Raport faraLoc;  // stopped before anything was measured: not the words of one that has measured
        faraLoc.oprit = Piedica::RaportNescris;
        faraLoc.camp = "file";
        t += Text(faraLoc);
        for (const Situatie::Fisier ce : {Situatie::Fisier::EDosar, Situatie::Fisier::DoarCitire, Situatie::Fisier::Deschis, Situatie::Fisier::Altceva}) {
            faraLoc.situatie.ceAre = ce;
            t += InJson(faraLoc) + Text(faraLoc);
        }
        return Mic(t + InJson(r) + Text(r) + Text(Raport{}));
    }();
    return gata;
}

}  // namespace

namespace {
// The first field of the report that may not be written, by its place in it: "os", "levels[0].name". Only the names of the fields, and those are ours
std::string CampulCu(const Valoare& v, const std::string& unde, const std::vector<std::string>& nume) {
    if (v.EsteText()) return FaraDatePersonale(v.CaText(), nume) ? std::string() : unde;
    if (v.EsteLista())
        for (std::size_t i = 0; i < v.Marime(); ++i)
            if (const std::string c = CampulCu(v[i], unde + "[" + std::to_string(i) + "]", nume); !c.empty()) return c;
    if (v.EsteObiect())
        for (std::size_t i = 0; i < v.Marime(); ++i)
            if (const std::string c = CampulCu(v.ValoareLa(i), (unde.empty() ? "" : unde + ".") + v.Cheie(i), nume); !c.empty()) return c;
    return {};
}
}  // namespace

bool FaraDatePersonale(const std::string& text, const std::vector<std::string>& nume) {
    const std::wstring t = Mic(text);
    return t.find(L'\\') == std::wstring::npos && std::none_of(nume.begin(), nume.end(), [&](const std::string& x) {
               const std::wstring n = Mic(x);
               return n.size() >= 3 && std::any_of(n.begin(), n.end(), [](wchar_t c) { return IsCharAlphaW(c); }) && AreCuvantul(t, n) && !AreCuvantul(CuvinteleNoastre(), n);
           });
}

Raport DeScris(const Raport& cum, const std::vector<std::string>& nume) {
    Raport r = cum;
    if (r.oprit == Piedica::Joc && !FaraDatePersonale(r.situatie.program, nume)) {
        r.situatie.program.clear();
        r.camp = "program";
    }
    if (!FaraDatePersonale(r.situatie.fisier, nume)) {  // the person chose that name: the same
        r.situatie.fisier.clear();
        r.camp = "file";
    }
    const std::string j = InJson(r);
    if (FaraDatePersonale(j + Text(r), nume)) return r;
    Raport x;
    x.oprit = Piedica::DatePersonale;
    Valoare v;
    if (json::Parseaza(j, v)) x.camp = CampulCu(v, "", nume);
    if (x.camp.empty()) x.camp = "text";  // it is only in the short version, or in two fields together
    x.doarVerifica = r.doarVerifica;
    x.eticheta = build::LabelA();
    x.arch = json::Utf8(build::Arch());
    for (const wchar_t* rol : kRoluri)  // taken over only when they are what they should be
        if (r.rol == json::Utf8(rol)) x.rol = r.rol;
    if (r.exeSha256.size() == 64 && r.exeSha256.find_first_not_of("0123456789abcdef") == std::string::npos) x.exeSha256 = r.exeSha256;
    x.curat = r.curat;
    x.scris = r.scris;
    x.situatie.varfVechiMb = VarfulDinRaport(j);
    return x;
}

namespace {
// "D:\a\r.json" = "D:\a\r" and ".json"
std::pair<std::wstring, std::wstring> NumeSiTip(const std::wstring& cale) {
    const std::size_t p = cale.find_last_of(L'.');
    const bool cuTip = p != std::wstring::npos && cale.find(L'\\', p) == std::wstring::npos;
    return {cale.substr(0, cuTip ? p : cale.size()), cuTip ? cale.substr(p) : L""};
}
std::wstring CelScurt(const std::wstring& nume, const std::wstring& tip) {  // --report x.txt: two files all the same
    return nume + (CompareStringOrdinal(tip.c_str(), -1, L".txt", -1, TRUE) == CSTR_EQUAL ? L"_summary.txt" : L".txt");
}
}  // namespace

Fisiere FisierelePentru(const std::wstring& raport, bool doarVerifica) {
    if (raport.empty()) return {};
    const auto [nume, tip] = NumeSiTip(raport);
    const std::wstring verificat = nume + L"_check", refuzat = nume + L"_refuz";
    const std::wstring &ales = doarVerifica ? verificat : nume, &refuz = doarVerifica ? verificat : refuzat;
    return {ales + tip, CelScurt(ales, tip), refuz + tip, CelScurt(refuz, tip), {raport, verificat + tip, refuzat + tip}};
}

namespace {
// Can a new file take the place of this one (fs::ScrieFisier: MoveFileExW)? Asked for as it will be, and nothing is done to it. Windows 7 replaces no file that somebody has
// open, however it was opened; one that looks through new files (an antivirus) lets go of it soon
Situatie::Fisier SePoateInlocui(const std::wstring& cale) {
    using F = Situatie::Fisier;
    const DWORD a = GetFileAttributesW(cale.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? F::Bun : F::Altceva;  // the folder is tried by SePotScrie
    }
    if (a & FILE_ATTRIBUTE_DIRECTORY) return F::EDosar;
    if (a & FILE_ATTRIBUTE_READONLY) return F::DoarCitire;
    for (int i = 0; i < 10; ++i, Sleep(100)) {
        const HANDLE h = CreateFileW(cale.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return F::Bun;
        }
        if (GetLastError() != ERROR_SHARING_VIOLATION) return F::Altceva;
    }
    return F::Deschis;
}
std::string DoarNumele(const std::wstring& cale) { return Scurt(cale.substr(cale.find_last_of(L'\\') + 1)); }
}  // namespace

bool SePotScrie(const Fisiere& f, bool doarRefuzul, Situatie* cine) {
    const std::wstring proba = (doarRefuzul ? f.refuzJson : f.json) + L".try";
    std::vector<const std::wstring*> ale{&f.json, &f.text, &f.refuzJson, &f.refuzText};
    if (doarRefuzul) ale.erase(ale.begin(), ale.begin() + 2);
    for (const std::wstring* x : ale) {
        if (!fs::PermiteFisier(*x)) return false;
        const Situatie::Fisier ce = SePoateInlocui(*x);
        if (ce == Situatie::Fisier::Bun) continue;
        if (cine) {
            cine->fisier = DoarNumele(*x);
            cine->ceAre = ce;
        }
        return false;
    }
    std::string e;
    return fs::PermiteFisier(proba) && fs::ScrieFisier(proba, "", 0, &e) && fs::StergeFisier(proba, &e);
}

std::optional<double> VarfulDinainte(const Fisiere& f) {
    std::string e;
    for (const std::wstring& x : f.vechi) {
        std::vector<std::uint8_t> b;
        if (!fs::CitesteFisier(x, b, 4u << 20, &e)) continue;
        if (const std::optional<double> varf = VarfulDinRaport(std::string(b.begin(), b.end()))) return varf;
    }
    return std::nullopt;
}

int Scrie(const Fisiere& f, const Raport& r, const std::vector<std::string>& nume, std::string* text) {
    std::string e;
    Raport masurat = r;
    std::vector<std::uint8_t> dinainte;
    if (!r.doarVerifica && AreToateCifrele(r) && fs::CitesteFisier(f.json, dinainte, 4u << 20, &e)) masurat.lipsesc = CeLipseste(std::string(dinainte.begin(), dinainte.end()), InJson(r));
    Raport x = DeScris(masurat, nume);
    const int cod = CodIesire(x);
    const bool alaturi = cod == 2 || (!x.doarVerifica && (!AreToateCifrele(x) || !x.lipsesc.empty()));
    // Each of them is written aside and put in the place of the old one in one step (fs::ScrieFisier): a cut leaves the old one, whole. First the one that the other sends to,
    // and neither when one of them cannot be: they are always of the same run
    const auto Pune = [&](const std::wstring& intreg, const std::wstring& scurt) {
        const std::string j = InJson(x), t = Text(x);
        if (text) *text = t;
        return fs::PermiteFisier(intreg) && fs::PermiteFisier(scurt) && SePoateInlocui(intreg) == Situatie::Fisier::Bun && SePoateInlocui(scurt) == Situatie::Fisier::Bun &&
               fs::ScrieFisier(intreg, j.data(), j.size(), &e) && fs::ScrieFisier(scurt, t.data(), t.size(), &e);
    };
    if (Pune(alaturi ? f.refuzJson : f.json, alaturi ? f.refuzText : f.text)) {
        if (!alaturi && f.refuzJson != f.json) {
            fs::StergeFisier(f.refuzText, &e);
            fs::StergeFisier(f.refuzJson, &e);
        }
        return cod;
    }
    // it could be written when it began (SePotScrie), and now it cannot
    if (cod != 2 && !x.doarVerifica) {
        SYSTEMTIME ora{};
        GetLocalTime(&ora);
        const auto [baza, tip] = NumeSiTip(f.json);
        const std::string cand = F("_%02u-%02u-%02u", unsigned{ora.wHour}, unsigned{ora.wMinute}, unsigned{ora.wSecond});
        const std::wstring ales = baza + json::Utf16(cand);
        x.nou = DoarNumele(ales + tip);
        if (!FaraDatePersonale(x.nou, nume)) x.nou = "acelasi nume, plus " + cand;
        if (Pune(ales + tip, CelScurt(ales, tip))) return 2;
        x.nou.clear();
    }
    if (cod != 2) x.oprit = Piedica::RaportNescris;
    x.scris = false;
    if (text) *text = Text(x);
    return 2;
}

}  // namespace aero::app::cerinte
