// Tests: the requirements tool from end to end (src/launcher, --requirements): it starts a program that answers as the launcher does, reads it, and writes the
// report. The program is a copy of this one (FalsLauncher.h), so its figures are known, and it can lie: each lie, and each thing the PC can do meanwhile, must
// be in the report, and must never look like a good figure. What the PC does is told to the tool here: these tests also run on a busy one.
#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "Consum.h"
#include "FalsLauncher.h"
#include "LucruPlaca.h"
#include "PornireLauncher.h"
#include "Test.h"
#include "app/Ecran.h"
#include "app/PlacaPc.h"
#include "app/TimpiPc.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/Json.h"

namespace aero::test {
namespace {

using namespace aero::app;
using namespace aero::app::cerinte;

std::wstring DosarExe() {
    wchar_t b[MAX_PATH] = {};
    const std::wstring s(b, GetModuleFileNameW(nullptr, b, MAX_PATH));
    return s.substr(0, s.find_last_of(L'\\'));
}

// a free PC
void Liber(Situatie& s) {
    s.ecran = 5;
    s.program.clear();
    s.liberMb = 100000;
    s.altiiProcent = 1;
    s.dwmProcent = 1;
    s.placaProcent = 0;
}
void Linistit(const Scenariu&, InTimpul& x) {
    x.altiiProcent = 1;
    x.dwmProcent = 2;
    x.placaAltii = 3;
    x.placaDwm = 4;
    x.ecranBlocat = false;  // this PC may be locked while the tests run
}

// The report, asked for by the way to a field: "levels.0.memory_mb.rest.median". Text as it is, a number as text, "null", "true"; "(none)" = no such field
std::string Spune(const std::string& raport, const std::string& drum) {
    json::Valoare v;
    if (!json::Parseaza(raport, v)) return "(no report)";
    const json::Valoare* x = &v;
    for (std::size_t p = 0; x && p <= drum.size();) {
        const std::size_t q = (std::min)(drum.find('.', p), drum.size());
        const std::string c = drum.substr(p, q - p);
        p = q + 1;
        if (x->EsteLista()) x = std::stoul(c) < x->Marime() ? &(*x)[std::stoul(c)] : nullptr;
        else x = x->Cauta(c.c_str());
    }
    if (!x) return "(none)";
    if (x->EsteNul()) return "null";
    if (x->EsteBool()) return x->CaBool() ? "true" : "false";
    if (x->EsteText()) return x->CaText();
    if (x->EsteLista()) {
        std::string s;
        for (std::size_t i = 0; i < x->Marime(); ++i) s += (i ? "," : "") + (*x)[i].CaText();
        return "[" + s + "]";
    }
    char b[64];
    std::snprintf(b, sizeof b, "%g", x->EsteNumar() ? x->CaReal() : NAN);
    return b;
}
double Cifra(const std::string& raport, const std::string& drum) {
    const std::string s = Spune(raport, drum);
    char* capat = nullptr;
    const double x = std::strtod(s.c_str(), &capat);
    return capat != s.c_str() && *capat == 0 ? x : -1;
}

struct Caz {
    ProbaUnealta p;
    std::function<void(const RaspunsUnealta&)> verifica;
    RaspunsUnealta r;
};

ProbaUnealta Proba(const std::wstring& nume, const std::string& minciuni = {}, std::vector<Scenariu> scenarii = kScurte) {
    ProbaUnealta p;
    p.nume = nume;
    p.minciuni = minciuni;
    p.proba.scenarii = std::move(scenarii);
    p.proba.clipaMs = 200;
    p.proba.situatie = Liber;
    p.proba.inTimpul = Linistit;
    p.proba.pc.marime = [] { return kFullHd; };  // the smallest screen that a level fits on, whatever this PC has: a build server's is smaller
    // the false launcher uses the card only when it is told to: else Windows never says anything about it, and every start would wait for that in vain
    if (minciuni.find("draws") == std::string::npos) p.proba.primulRaspunsMs = 0;
    return p;
}
std::vector<Scenariu> Doar(const wchar_t* nume) {
    for (const Scenariu& s : kScurte)
        if (std::wstring(s.nume) == nume) return {s};
    return {};
}
std::string Continut(const std::wstring& cale) {
    std::vector<std::uint8_t> b;
    std::string e;
    return fs::CitesteFisier(cale, b, 1u << 20, &e) ? std::string(b.begin(), b.end()) : std::string("(none)");
}
void Lasa(const std::wstring& cale, const std::string& text) {
    std::string e;
    AERO_CHECK(fs::ScrieFisier(cale, text.data(), text.size(), &e));
}
// a measurement of the time before, as far as the tool looks into it
const std::string kVechi = "{\"levels\":[{\"memory_mb\":{\"peak\":{\"max\":710}}}]}";

// A PC that is made up, and asked in the place of this one: the tool's own readings go through, and only their figures are known. Between two looks at it a made-up
// three hours go by, so what the programs of these tests really use is lost in them. What somebody uses is in percent of that time: before a start, and while the launcher runs
struct PcInchipuit {
    struct Lucru {
        double inainte = 0, inTimpul = 0;
    };
    Lucru altii{2, 5}, dwm{3, 7}, placa{0, 0}, placaDwm{0, 0};  // of the processor; of the video card, for everybody and for dwm.exe
    std::optional<double> altiiLaCadre;                          // of the processor, as long as "use" times its frames; nullopt = as altii.inTimpul
    std::vector<Scenariu> scenarii;                              // what it is asked for: which of them runs now is known from how many there were
    double launcher = 0, joc = 0;                                // of the video card, while they run
    bool placaSeStie = true, dwmSeStie = true, launcherSeStie = true, launcherSeInchide = false;
    bool dwmUnMotorMut = false;  // the second engine: Windows never says anything about it for dwm.exe
    std::vector<double> laPrivire;  // what everybody uses of the card at each of the first looks before a start, in the place of placa.inainte; the first one is only the beginning. Under 0: Windows does not say it at that look
    std::vector<int> laEcran;       // what the screen says at each of the first times it is asked, in the place of `ecran`: before a start, and at the end of each
    int tace = 0;                   // how many times in each start Windows says nothing of the launcher yet, when it is asked whether it does; under 0: it never does
    int taceLaCitire = 0;           // ... and how many times it says that it does, and then has nothing to say when it is read
    ULONGLONG asteptat = 0;         // the longest it was asked for, ms
    DWORD intarziere = 0;          // ms that the first reading of the card takes in each start, once its time has been written down
    int ecran = 5;
    Marime marime = k4K;
    std::optional<unsigned> protectie = 0u;  // the screen saver: off
    std::uint64_t memorieLibera = 100000;
    // what was asked of it, and when: for each start, the video card and the processor, at the beginning and at the end
    struct Rulare {
        ULONGLONG placa0 = 0, placa1 = 0, procesor0 = 0, procesor1 = 0;
        bool dwmIntai = false;  // at the end dwm.exe was asked about before everybody
    };
    std::vector<Rulare> rulari;
    unsigned dormit = 0;

    launcher::CitirePc Citiri(const std::shared_ptr<PcInchipuit>& eu) {
        launcher::CitirePc c;
        c.ecran = [eu] { return eu->intrebat_ < eu->laEcran.size() ? eu->laEcran[eu->intrebat_++] : eu->ecran; };
        c.program = [] { return std::string("game.exe"); };
        c.marime = [eu] { return eu->marime; };
        c.protectie = [eu] { return eu->protectie; };
        c.memorieLiberaMb = [eu] { return eu->memorieLibera; };
        c.memorieInstalataMb = [] { return std::optional<std::uint64_t>(12345); };
        c.frecventa = [] { return Frecventa{4321.0, ""}; };
        c.dormi = [eu](unsigned) { ++eu->dormit; };
        c.procesor = [eu] { return eu->Procesor(); };
        c.placa = [eu] { return eu->Placa(); };
        c.placaUnuia = [eu](HANDLE p) { return eu->Unuia(p); };
        c.placaRaspunde = [eu](HANDLE p) { return p && eu->Raspunde(); };
        c.placaDwm = [eu](DWORD pid) { return eu->AlDwm(pid); };
        // the first time nobody says what kind it is: the same engine all the same
        c.felulMotorului = [eu](int placa, std::uint32_t nod) { return std::string(placa == 1 && nod == 1 && eu->laFel_++ ? "Copy" : ""); };
        return c;
    }

private:
    static constexpr double kPas = 1e11;  // 100 ns
    static std::uint64_t Din(double procent) { return static_cast<std::uint64_t>(kPas * procent / 100); }
    static TimpiPlaca Raspuns(std::uint64_t& ceas, std::uint64_t timp) {
        ceas += Din(100);
        return {ceas, {{7, 0, timp}, {7, 1, 5}}};
    }
    TimpiPc Procesor() {
        const bool cadre = !rulari.empty() && !scenarii.empty() && CadreMs(scenarii[(rulari.size() - 1) / kRulari % scenarii.size()]) > 0;
        const int al = ++laProcesor_ - (cadre ? 2 : 0);  // "use" asks twice more, before the others: around the frames that are timed
        if (!rulari.empty() && al == 1) rulari.back().procesor0 = GetTickCount64();
        if (!rulari.empty() && al == 2) rulari.back().procesor1 = GetTickCount64();
        const bool laCadre = cadre && laProcesor_ == 2, in = al == 2 || laCadre;  // the first one after the card was looked at is the beginning
        const double a = laCadre ? altiiLaCadre.value_or(altii.inTimpul) : in ? altii.inTimpul : altii.inainte, d = in ? dwm.inTimpul : dwm.inainte;
        pc_.kernelCuLiber += Din(100);
        pc_.liber += Din(100 - a - d);
        dwm_ += Din(d);
        pc_.dwm = TimpiPc::Dwm{77, dwm_};
        return pc_;
    }
    std::optional<TimpiPlaca> Placa() {
        const bool in = ++laPlaca_ == 1;
        ultima_ = GetTickCount64();
        if (in && !rulari.empty()) rulari.back().placa1 = ultima_, rulari.back().dwmIntai = laDwm_ == 2;
        urmeazaLauncherul_ = true;
        const double cat = in ? placa.inTimpul : privit_ < laPrivire.size() ? laPrivire[privit_++] : placa.inainte;
        placa_ += Din((std::max)(cat, 0.0));
        return placaSeStie && cat >= 0 ? std::optional(Raspuns(ceasPlaca_, placa_)) : std::nullopt;
    }
    std::optional<TimpiPlaca> AlDwm(DWORD pid) {
        AERO_CHECK(pid == 77);
        urmeazaLauncherul_ = true;
        placaDwm_ += Din(++laDwm_ == 2 ? placaDwm.inTimpul : placaDwm.inainte);  // the first one is still the beginning
        if (laDwm_ == 1) Sleep(intarziere);
        TimpiPlaca r = Raspuns(ceasDwm_, placaDwm_);
        if (dwmUnMotorMut) r.motoare[1] = {7, 1, 0, false};
        return dwmSeStie ? std::optional(r) : std::nullopt;
    }
    bool Raspunde() {
        const ULONGLONG acum = GetTickCount64();
        if (++intrebari_ == 1) primaIntrebare_ = acum;
        asteptat = (std::max)(asteptat, acum - primaIntrebare_);
        return launcherSeStie && tace >= 0 && intrebari_ > tace;
    }
    // the launcher, then the game, at the beginning and at the end of each start
    std::optional<TimpiPlaca> Unuia(HANDLE p) {
        if (!p) return std::nullopt;
        if (!urmeazaLauncherul_) {
            joc_ += Din(++laJoc_ % 2 ? 0 : joc);
            return Raspuns(ceasJoc_, joc_);
        }
        // read before Windows had anything to say of it, at the beginning of a start: that was not the beginning yet
        if (laLauncher_ % 2 == 0 && ((tace > 0 && intrebari_ <= tace) || citiriMute_ < taceLaCitire)) {
            ++citiriMute_;
            return std::nullopt;
        }
        urmeazaLauncherul_ = false;
        const bool inceput = ++laLauncher_ % 2 == 1;
        if (inceput) {
            rulari.push_back({ultima_});
            laPlaca_ = laDwm_ = laProcesor_ = 0;
            intrebari_ = citiriMute_ = 0;
        } else {
            launcher_ += Din(launcher);
        }
        return !launcherSeStie || tace < 0 || (launcherSeInchide && !inceput) ? std::nullopt : std::optional(Raspuns(ceasLauncher_, launcher_));
    }

    TimpiPc pc_;
    std::uint64_t dwm_ = 0, placa_ = 0, placaDwm_ = 0, launcher_ = 0, joc_ = 0, ceasPlaca_ = 0, ceasDwm_ = 0, ceasLauncher_ = 0, ceasJoc_ = 0;
    int laProcesor_ = 9, laPlaca_ = 9, laDwm_ = 9, laLauncher_ = 0, laJoc_ = 0;  // 9 = no launcher has run yet
    ULONGLONG ultima_ = 0, primaIntrebare_ = 0;
    int intrebari_ = 0, citiriMute_ = 0;
    std::size_t privit_ = 0, intrebat_ = 0;
    int laFel_ = 0;
    bool urmeazaLauncherul_ = true;
};
using Pc = std::shared_ptr<PcInchipuit>;
// The tool on such a PC: nothing of what it reads is changed after that, unless the test does it
ProbaUnealta PePc(const std::wstring& nume, const Pc& pc, std::vector<Scenariu> scenarii, const std::string& minciuni = {}) {
    pc->scenarii = scenarii;
    ProbaUnealta p = Proba(nume, minciuni, std::move(scenarii));
    p.proba.situatie = nullptr;
    p.proba.inTimpul = nullptr;
    p.proba.pc = pc->Citiri(pc);
    p.proba.primulRaspunsMs = 500;
    return p;
}
bool Cam(double x, double asteptat) { return std::fabs(x - asteptat) < 0.06; }

}  // namespace

void TestUnealta() {
    // the launcher's own: the real scenarios, a second between two looks at the PC, and nobody tells it what the PC does
    const launcher::ProbaCerinte adevarata;
    AERO_CHECK(adevarata.scenarii.size() == std::size(kScenarii) && adevarata.scenarii[1].secunde == kScenarii[1].secunde && adevarata.clipaMs == 1000 && adevarata.primulRaspunsMs == 500 && !adevarata.faraJob &&
               !adevarata.situatie && !adevarata.inTimpul && !adevarata.peEcran && adevarata.consolaJos);
    // ... and what it reads this PC with: each of them answers something that a PC can be
    const launcher::CitirePc pcul;
    const Marime ecranul = pcul.marime();
    // a program that has just been started has used no time that Windows counts yet, when this test runs alone: two seconds at most, until it has
    for (const ULONGLONG pana = GetTickCount64() + 2000; TimpiAcum().ai == 0 && GetTickCount64() < pana;) {}
    const TimpiPc timpi = pcul.procesor();
    const Frecventa mhz = pcul.frecventa();
    ULONGLONG t = GetTickCount64(), kbInstalati = 0;
    pcul.dormi(100);
    t = GetTickCount64() - t;
    AERO_CHECK(pcul.ecran() >= 0 && pcul.ecran() <= 7 && ecranul.w > 0 && ecranul.h > 0 && !ecranul.inAfaraEcranului && pcul.memorieLiberaMb() > 0 && t >= 80 && t < 5000);
    AERO_CHECK(pcul.memorieInstalataMb().has_value() == (GetPhysicallyInstalledSystemMemory(&kbInstalati) != FALSE) && pcul.memorieInstalataMb().value_or(1) > 0);
    AERO_CHECK(timpi.kernelCuLiber > 0 && timpi.liber > 0 && timpi.ai > 0 && (mhz.mhz ? *mhz.mhz > 300 : !mhz.deCe.empty()) && pcul.program().find('\\') == std::string::npos);
    AERO_CHECK(pcul.placa().has_value() == PlacaAcum().has_value() && !pcul.placaUnuia(nullptr) && !pcul.placaRaspunde(nullptr) && pcul.protectie() == ProtectiaEcranului());
    const std::optional<TimpiPlaca> alDwm = timpi.dwm ? pcul.placaDwm(timpi.dwm->pid) : std::nullopt;
    std::printf("info: how much the video card works for dwm.exe: %s\n", !timpi.dwm ? "there is none here" : alDwm ? "Windows says it" : "Windows does not say it here");
    AERO_CHECK(!timpi.dwm || !PlacaDinContoare(timpi.dwm->pid) || alDwm);
    // ... and it is what Windows says when it is asked without the tool, just before and just after. The screen: on a free PC every answer looks right, so also that it is this
    // function that is asked, which test_cerinte.cpp tries with every answer there is
    const int stare0 = StareaEcranului(), stare = pcul.ecran(), stare1 = StareaEcranului();
    const auto* const alEcranului = pcul.ecran.target<int (*)()>();
    AERO_CHECK((stare == stare0 || stare == stare1) && alEcranului && *alEcranului == &StareaEcranului);
    MEMORYSTATUSEX memorie{};
    memorie.dwLength = sizeof memorie;
    const bool stiuta = GlobalMemoryStatusEx(&memorie) != FALSE;
    const double liberMb = static_cast<double>(memorie.ullAvailPhys >> 20), spusaMb = static_cast<double>(pcul.memorieLiberaMb());
    AERO_CHECK(ecranul.w == GetSystemMetrics(SM_CXSCREEN) && ecranul.h == GetSystemMetrics(SM_CYSCREEN) && stiuta && std::fabs(liberMb - spusaMb) < 1024 + liberMb / 10);
    // The card: for everybody, for one program of ours, for dwm.exe. A hundredth of a second is let to the counters
    const auto Intre = [](const std::optional<TimpiPlaca>& a, const std::optional<TimpiPlaca>& x, const std::optional<TimpiPlaca>& b) {
        if (!a || !x || !b) return !x || a || b;
        bool r = a->motoare.size() == x->motoare.size() && x->motoare.size() == b->motoare.size();
        for (std::size_t i = 0; r && i < x->motoare.size(); ++i) r = x->motoare[i].timp + 100000 >= a->motoare[i].timp && x->motoare[i].timp <= b->motoare[i].timp + 100000;
        return r;
    };
    LucruPlaca().Lucreaza(50);  // so that this program has used it
    Sleep(300);                 // ... and its last piece of work has been counted
    const HANDLE eu = GetCurrentProcess();
    const auto toti0 = PlacaAcum(), toti = pcul.placa(), toti1 = PlacaAcum(), alMeu0 = PlacaAcum(eu), alMeu = pcul.placaUnuia(eu), alMeu1 = PlacaAcum(eu);
    AERO_CHECK(Intre(toti0, toti, toti1) && toti.has_value() == toti1.has_value() && Intre(alMeu0, alMeu, alMeu1) && alMeu.has_value() == alMeu1.has_value());
    if (timpi.dwm) {
        const auto dwm0 = PlacaProgram(timpi.dwm->pid), dwm = pcul.placaDwm(timpi.dwm->pid), dwm1 = PlacaProgram(timpi.dwm->pid);
        AERO_CHECK(Intre(dwm0, dwm, dwm1) && dwm.has_value() == dwm1.has_value());
    }

    std::vector<Caz> cazuri;
    const auto Pune = [&](ProbaUnealta p, std::function<void(const RaspunsUnealta&)> verifica) { cazuri.push_back({std::move(p), std::move(verifica), {}}); };
    const double nuclee = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);

    // everything as it should be: every figure in its own place, none of them equal to another
    static std::atomic<std::uint64_t> masurateLaJoc{0};
    static constexpr std::size_t kLangaExe = 40000;  // a file beside it, so that what is counted is more than the exe
    ProbaUnealta bun = Proba(L"bun", std::string(kLangaExe, ' '));
    bun.proba.inTimpul = [](const Scenariu& s, InTimpul& x) {
        if (std::wstring(s.nume) == L"game") masurateLaJoc = x.masurate;
        Linistit(s, x);
        x.dwmProcent = std::wstring(s.nume) == L"rest" ? 1 : std::wstring(s.nume) == L"use" ? 2 : 3;
    };
    bun.inainte = [](const std::wstring& d) {
        std::string e;
        fs::ScrieFisier(d + L"\\data\\library.json", "mine", 4, &e);
    };
    Pune(bun, [nuclee](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Spune(r.json, "ok") == "true" && Spune(r.json, "label") == build::LabelA() && r.text.rfind("DA: masurat.", 0) == 0);
        if (r.cod != 0) std::printf("%s\n", r.json.c_str());
        AERO_CHECK(Spune(r.json, "levels.0.name") == "classic" && Spune(r.json, "levels.0.width") == "1920" && Spune(r.json, "levels.0.height") == "1080" &&
                   Spune(r.json, "levels.0.offscreen") == "false" && Spune(r.json, "engine") == "Direct3D 11" && Spune(r.json, "feature_level") == "11_0" && Spune(r.json, "children") == "counted");
        AERO_CHECK(Cifra(r.json, "levels.0.start_ms.median") == kFalsStartMs && Cifra(r.json, "levels.0.gpu_ms_p95.median") == kFalsPlacaMs &&
                   Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs && Cifra(r.json, "levels.0.frames_lost_pct.median") == kFalsPierdute);
        AERO_CHECK(Cifra(r.json, "levels.0.video_memory_mb.counted.median") == kFalsVideoMb && Cifra(r.json, "levels.0.video_memory_mb.dxgi.median") == kFalsVideoWindowsMb &&
                   Cifra(r.json, "video_memory_card_mb") == 2048 && Cifra(r.json, "levels.0.video_card_others_pct.median") == 3 && Cifra(r.json, "levels.0.video_card_dwm_pct.median") == 4);
        AERO_CHECK(r.ecran.empty());  // only why it could not is said there
        // of the whole processor in, of one core out
        AERO_CHECK(Cifra(r.json, "levels.0.dwm_core_pct.rest.median") == nuclee && Cifra(r.json, "levels.0.dwm_core_pct.use.median") == 2 * nuclee &&
                   Cifra(r.json, "levels.0.dwm_core_pct.game.median") == 3 * nuclee && r.text.find("% dintr-un nucleu, video ") != std::string::npos);
        AERO_CHECK(Spune(r.json, "levels.0.covered") == "false" && Spune(r.json, "levels.0.video_memory_without_window_images") == "false" && Spune(r.json, "video_memory_card_at_least") == "false" &&
                   Spune(r.json, "window_probe") == "(none)" && r.text.find("Raportul intreg: fisierul .json cu acelasi nume\r\n") != std::string::npos);
        for (const char* cand : {"rest", "use", "peak"}) {
            const double mb = Cifra(r.json, std::string("levels.0.memory_mb.") + cand + ".median");
            AERO_CHECK(mb > 60 && mb < 200);
        }
        ULONGLONG kb = 0;
        AERO_CHECK(!GetPhysicallyInstalledSystemMemory(&kb) || Cifra(r.json, "memory_installed_mb") == static_cast<double>(kb >> 10));
        // the exe and the file beside it, to the last hundredth of a MB, written upwards; the data folder is not in it
        WIN32_FILE_ATTRIBUTE_DATA exe{};
        AERO_CHECK(GetFileAttributesExW((r.dosar + L"\\AeroGame.exe").c_str(), GetFileExInfoStandard, &exe));
        const double asteptat = cifre::Mb((static_cast<std::uint64_t>(exe.nFileSizeHigh) << 32 | exe.nFileSizeLow) + kLangaExe), instalat = Cifra(r.json, "disk_mb.installed");
        AERO_CHECK(asteptat > 1 && instalat >= asteptat - 1e-6 && instalat < asteptat + 0.0101 && Cifra(r.json, "disk_mb.data") >= 0 && !r.cerinteRamas);
        std::vector<std::uint8_t> b;
        std::string e;
        AERO_CHECK(fs::CitesteFisier(r.dosar + L"\\data\\library.json", b, 100, &e) && std::string(b.begin(), b.end()) == "mine");  // the person's stay
        // the game beside it uses half a core for a second: ours, not the others'
        AERO_CHECK(masurateLaJoc > 2000000);
    });

    // the PC is somebody else's while the launcher runs: tried once more, then it ends, and says whose fault it is. The same with the video card. On a made-up PC, these and the next ones: what
    // is asked here does not depend on the real one, whose counters answer late when dozens of tests start together
    const auto Liniste = [] { return std::make_shared<PcInchipuit>(); };
    static std::atomic<int> ocupat{0}, placa{0}, oData{0};
    ProbaUnealta p = PePc(L"ocupat", Liniste(), Doar(L"rest"));
    p.proba.inTimpul = [](const Scenariu& s, InTimpul& x) {
        Linistit(s, x);
        x.altiiProcent = 34;
        ++ocupat;
    };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "pc_busy" && ocupat == 2 && r.text.find("folosesc 34% din procesor") != std::string::npos && Spune(r.json, "levels") == "[]");
    });
    p = PePc(L"placa", Liniste(), Doar(L"use"));
    p.proba.inTimpul = [](const Scenariu& s, InTimpul& x) {
        Linistit(s, x);
        x.placaAltii = 40;
        ++placa;
    };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "video_card_busy" && placa == 2 && r.text.find("altcineva o foloseste 40% din timp (limita 10%)") != std::string::npos && r.ecran == r.text);
    });
    p = PePc(L"o_data", Liniste(), Doar(L"use"));  // only the first time: that run is thrown away, and the next three count
    p.proba.inTimpul = [](const Scenariu& s, InTimpul& x) {
        Linistit(s, x);
        if (oData++ == 0) x.placaAltii = 40;
    };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && oData == 4 && Cifra(r.json, "levels.0.video_card_others_pct.max") == 3); });
    // busy before it starts, for two looks: waited for
    static std::atomic<int> privit{0};
    p = PePc(L"asteapta", Liniste(), Doar(L"start"));
    p.proba.situatie = [](Situatie& s) {
        Liber(s);
        if (privit++ < 2) s.placaProcent = 15;
    };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && privit == 6); });  // two busy and a free one at the beginning, then one before each of the three starts
    // nobody can say whether the card was free: its times are not figures of the launcher, the rest are
    p = PePc(L"nestiut", Liniste(), Doar(L"use"));
    p.proba.inTimpul = [](const Scenariu& s, InTimpul& x) {
        Linistit(s, x);
        x.placaAltii.reset();
    };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Cifra(r.json, "levels.0.memory_mb.use.median") > 60 && Cifra(r.json, "levels.0.video_memory_mb.counted.median") == kFalsVideoMb);
        for (const char* ce : {"gpu_ms_p95", "frame_ms_p95", "frames_lost_pct", "video_card_others_pct"})
            AERO_CHECK(Spune(r.json, std::string("levels.0.") + ce + ".value") == "null" && Spune(r.json, std::string("levels.0.") + ce + ".why") == "not_measured");
    });

    // from here on the PC is made up, and everything the tool does with what it reads is its own. First: a free one, all four scenarios
    static Situatie vazut;
    static InTimpul cuLauncherul, cuJocul;
    const Pc liber = std::make_shared<PcInchipuit>();
    liber->placa = {4, 40};
    liber->placaDwm = {1, 6.5};
    liber->launcher = 30;
    liber->joc = 2;
    p = PePc(L"inchipuit", liber, kScurte);
    p.proba.situatie = [](Situatie& s) { vazut = s; };
    p.proba.inTimpul = [](const Scenariu& s, InTimpul& x) { (std::wstring(s.nume) == L"game" ? cuJocul : cuLauncherul) = x; };
    Pune(p, [liber, nuclee](const RaspunsUnealta& r) {
        AERO_CHECK(vazut.steag && vazut.ecran == 5 && vazut.liberMb == 100000 && Cam(vazut.altiiProcent, 2) && Cam(vazut.dwmProcent.value_or(-1), 3) && Cam(vazut.placaProcent.value_or(-1), 3));
        AERO_CHECK(Cam(cuLauncherul.altiiProcent, 5) && Cam(cuLauncherul.dwmProcent.value_or(-1), 7) && Cam(cuLauncherul.placaTot.value_or(-1), 40) && Cam(cuLauncherul.placaAltii.value_or(-1), 3.5) &&
                   Cam(cuLauncherul.placaDwm.value_or(-1), 6.5) && Cam(cuJocul.placaAltii.value_or(-1), 1.5));
        AERO_CHECK(r.cod == 0 && Cam(Cifra(r.json, "levels.0.video_card_others_pct.max"), 3.5) && Cam(Cifra(r.json, "levels.0.video_card_dwm_pct.max"), 6.5) &&
                   Cam(Cifra(r.json, "levels.0.dwm_core_pct.use.median") / nuclee, 7) && Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs);
        AERO_CHECK(Spune(r.json, "levels.0.neighbours") == "true" && Spune(r.json, "levels.0.frames_drawn_by") == "video_card" && r.text.find("altii 3.5%, dwm 6.5%; cu vecini, nu pe site") != std::string::npos);
        AERO_CHECK(Cifra(r.json, "processor_mhz_measured") == 4321 && Cifra(r.json, "memory_installed_mb") == 12345);
        // what dwm.exe did before anything of ours was there: beside what it did for us, and for whoever was there before
        AERO_CHECK(Cam(Cifra(r.json, "dwm_before_core_pct") / nuclee, 3) && Cam(Cifra(r.json, "levels.0.processor_others_pct.max"), 5));
        // when the card is looked at. "rest" times no frames: from its first image to its end, more than the second the processor is counted in. "use" does: only as long
        // as they are timed, before the processor's part begins
        AERO_CHECK(liber->rulari.size() == 12);
        for (std::size_t i = 0; i < liber->rulari.size(); ++i) {
            const PcInchipuit::Rulare& x = liber->rulari[i];
            AERO_CHECK(x.dwmIntai);  // so the stretch of everybody has dwm.exe's in it whole
            if (i / 3 == 1) AERO_CHECK(x.placa1 >= x.procesor1 && x.placa1 - x.placa0 >= 1900);
            if (i / 3 == 2) AERO_CHECK(x.placa1 > x.placa0 && x.placa1 <= x.procesor0);
        }
    });
    // Somebody else has the processor only while the frames are timed, and is gone when the processor is counted: the launcher's own figures are good, those of its frames are not
    const Pc laCadre = std::make_shared<PcInchipuit>();
    laCadre->altiiLaCadre = 40;
    Pune(PePc(L"ocupat_la_cadre", laCadre, Doar(L"use")), [laCadre](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && laCadre->rulari.size() == 3 && Cam(Cifra(r.json, "levels.0.processor_others_pct.max"), 40) && Spune(r.json, "levels.0.neighbours") == "true" &&
                   r.text.find("; cu vecini (procesorul: 40%), nu pe site") != std::string::npos);
    });
    // Each look before a start is compared with the one before it, not with the first of them all: busy for one look, free at the next one, and it starts
    const Pc elibereaza = std::make_shared<PcInchipuit>();
    elibereaza->laPrivire = {0, 60, 0};
    Pune(PePc(L"se_elibereaza", elibereaza, Doar(L"start")), [elibereaza](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && elibereaza->dormit == 1 && elibereaza->rulari.size() == 3); });
    // The first reading of the card may be a slow one: what it takes is taken out of the time the card is watched, or that would go on after the last of the frames
    const Pc incet = std::make_shared<PcInchipuit>();
    incet->intarziere = 600;
    Pune(PePc(L"citire_inceata", incet, Doar(L"use")), [incet](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && incet->rulari.size() == 3);
        for (const PcInchipuit::Rulare& x : incet->rulari) AERO_CHECK(x.placa1 >= x.placa0 + 600 && x.placa1 - x.placa0 < CadreMs(Doar(L"use")[0]) + 300);
    });
    // ... nor may it push the seconds that are counted: they begin when they should after the first image, not after that reading
    const Pc incetRepaus = std::make_shared<PcInchipuit>();
    incetRepaus->intarziere = 600;
    Pune(PePc(L"citire_inceata_repaus", incetRepaus, Doar(L"rest")), [incetRepaus](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && incetRepaus->rulari.size() == 3);
        for (const PcInchipuit::Rulare& x : incetRepaus->rulari) {
            if (x.procesor0 - x.placa0 > 1300) std::printf("  the seconds that are counted began %llu ms after the card was read\n", x.procesor0 - x.placa0);
            AERO_CHECK(x.procesor0 >= x.placa0 + 600 && x.procesor0 - x.placa0 <= 1300);
        }
    });
    // Before each start the card is looked at: the most of them all is said, not the last one, and before how many of them nobody knew
    const Pc porniri = std::make_shared<PcInchipuit>();
    porniri->laPrivire = {0, 0, 0, 3, 0, -1, 0, 2};  // the look at the beginning of the tool, then three starts; each has its own beginning
    Pune(PePc(L"inainte_de_porniri", porniri, Doar(L"start")), [porniri](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && porniri->rulari.size() == 3 && Cam(Cifra(r.json, "video_card_before_pct"), 3) && Cifra(r.json, "video_card_before_unknown_starts") == 1 &&
                   r.text.find("inainte de pornire: la 1 din 3 porniri nu se stie.") != std::string::npos);
    });
    // The screen is locked while the launcher runs: that run is thrown away, and done again when it is unlocked. Locked again: it ends, and says why
    const Pc blocatO = std::make_shared<PcInchipuit>(), blocatDoua = std::make_shared<PcInchipuit>();
    blocatO->laEcran = {5, 5, 1};
    blocatDoua->laEcran = {5, 5, 1, 5, 1};
    Pune(PePc(L"blocat_o_data", blocatO, Doar(L"start")), [blocatO](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && blocatO->rulari.size() == 4); });
    Pune(PePc(L"blocat_de_doua_ori", blocatDoua, Doar(L"start")), [blocatDoua](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && blocatDoua->rulari.size() == 2 && Spune(r.json, "why") == "screen_locked" && r.text.find("Ecranul e blocat") != std::string::npos);
    });
    // The whole of what is asked for on a PC that is to be recommended: both levels, each on a screen of its own size and on a large one that nobody has, drawn out of sight
    p = PePc(L"recomandat", std::make_shared<PcInchipuit>(), Doar(L"start"));
    p.rol = L"recommended";
    p.nivel.clear();
    Pune(p, [](const RaspunsUnealta& r) {
        std::string toate;
        for (int i = 0; i < 5; ++i) {
            const std::string n = "levels." + std::to_string(i) + ".";
            if (Spune(r.json, n + "name") != "(none)") toate += Spune(r.json, n + "name") + " " + Spune(r.json, n + "width") + "x" + Spune(r.json, n + "height") + " " + Spune(r.json, n + "offscreen") + "; ";
            if (i < 4) AERO_CHECK(Cifra(r.json, n + "start_ms.median") == kFalsStartMs && Spune(r.json, n + "stable") == "true");
        }
        if (toate != "classic 1920x1080 false; classic 3840x2160 true; modern 1920x1080 false; modern 3840x2160 true; ") std::printf("  the levels of a recommended PC: %s\n", toate.c_str());
        AERO_CHECK(r.cod == 0 && Spune(r.json, "role") == "recommended" && toate == "classic 1920x1080 false; classic 3840x2160 true; modern 1920x1080 false; modern 3840x2160 true; ");
    });
    // Right after its first image Windows says nothing of the launcher yet, twice: it is asked again before the card is read, and its frames have their figures
    // Or it says something, and nothing a moment later, when it is read: read again
    for (const bool laCitire : {false, true}) {
        const Pc taceIntai = std::make_shared<PcInchipuit>();
        (laCitire ? taceIntai->taceLaCitire : taceIntai->tace) = 2;
        Pune(PePc(laCitire ? L"tace_la_citire" : L"tace_intai", taceIntai, Doar(L"use")), [taceIntai](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && taceIntai->rulari.size() == 3 && Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs && Cifra(r.json, "levels.0.gpu_ms_p95.median") == kFalsPlacaMs &&
                   Cifra(r.json, "levels.0.video_card_others_pct.max") >= 0);
        });
    }
    // ... or it never does: nobody can tell its work from the others', so those have none, and no run is lost with them. It is not waited for longer than half a second
    const Pc taceMereu = std::make_shared<PcInchipuit>();
    taceMereu->tace = -1;
    Pune(PePc(L"tace_mereu", taceMereu, Doar(L"use")), [taceMereu](const RaspunsUnealta& r) {
        if (taceMereu->asteptat < 400 || taceMereu->asteptat > 1200) std::printf("  the launcher that Windows says nothing of was waited for %llu ms\n", taceMereu->asteptat);
        AERO_CHECK(r.cod == 0 && taceMereu->rulari.size() == 3 && Spune(r.json, "levels.0.failed") == "[]" && Cifra(r.json, "levels.0.memory_mb.use.median") > 60 && taceMereu->asteptat >= 400 &&
                   taceMereu->asteptat <= 1200);
        for (const char* ce : {"gpu_ms_p95", "frame_ms_p95", "frames_lost_pct", "video_card_others_pct"}) AERO_CHECK(Spune(r.json, std::string("levels.0.") + ce + ".why") == "not_measured");
    });
    // Of a level that is drawn off the screen only the start is said and the video memory that was counted, and of this that the images of a window are not in it: nothing else is of a window. After the four levels there is one more run, in a window as big as the biggest monitor: beside them, not one of them
    const Pc cuProba = std::make_shared<PcInchipuit>();
    p = PePc(L"proba", cuProba, Doar(L"use"), "use probe_busy");
    p.rol = L"recommended";
    p.nivel.clear();
    Pune(p, [cuProba](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && cuProba->rulari.size() == 13 && Spune(r.json, "levels.4") == "(none)");
        for (const int mare : {1, 3}) {
            const std::string n = "levels." + std::to_string(mare) + ".";
            for (const char* ce : {"frame_ms_p95", "frames_lost_pct", "dwm_core_pct.rest", "dwm_core_pct.use", "dwm_core_pct.game", "gpu_ms_p95", "memory_mb.rest", "memory_mb.use", "memory_mb.peak",
                                   "processor_core_pct.rest", "processor_core_pct.use", "processor_core_pct.game", "processor_pct.rest", "processor_pct.use", "processor_pct.game"})
                AERO_CHECK(Spune(r.json, n + ce + ".why") == "offscreen");
            AERO_CHECK(Spune(r.json, n + "offscreen") == "true" && Spune(r.json, n + "video_memory_without_window_images") == "true" && Spune(r.json, n + "covered") == "false" &&
                       Cifra(r.json, n + "video_memory_mb.counted.median") == kFalsVideoMb);
        }
        AERO_CHECK(Cifra(r.json, "levels.2.frame_ms_p95.median") == kFalsCadruMs && r.text.find("modern 3840x2160 (in afara ecranului): ") != std::string::npos &&
                   r.text.find("fara imaginile ferestrei; restul: nemasurat") != std::string::npos);
        AERO_CHECK(Spune(r.json, "window_probe.level") == "modern" && Cifra(r.json, "window_probe.width") == 2560 && Cifra(r.json, "window_probe.height") == 1440 &&
                   Cifra(r.json, "window_probe.counted") == kFalsVideoMb && Cifra(r.json, "window_probe.dxgi") == kFalsVideoWindowsMb && r.text.find("Proba, nu e nivel: fereastra 2560x1440, modern: video ") != std::string::npos);
        // its peak and its processor are its own: there the false launcher holds twice the memory, and works all the time
        double varf = 0, nucleu = 0;
        for (const char* n : {"levels.0.", "levels.1.", "levels.2.", "levels.3."}) {
            varf = (std::max)(varf, Cifra(r.json, std::string(n) + "memory_mb.peak.max"));
            nucleu = (std::max)(nucleu, Cifra(r.json, std::string(n) + "processor_core_pct.use.max"));
        }
        const double alProbei = Cifra(r.json, "window_probe.memory_peak_mb"), lucru = Cifra(r.json, "window_probe.processor_core_pct");
        if (alProbei <= varf + 40 || lucru <= nucleu + 20) std::printf("  the run in a window: peak %.1f MB beside %.1f, processor %.2f%% beside %.2f%%\n", alProbei, varf, lucru, nucleu);
        AERO_CHECK(varf > 60 && alProbei > varf + 40 && nucleu >= 0 && lucru > nucleu + 20);
    });
    // ... which has no room on a smaller screen, or fails: said, and the measurement is as good as it was
    for (const bool mic : {true, false}) {
        const Pc pc = std::make_shared<PcInchipuit>();
        if (mic) pc->marime = {1920, 1080, false, 100};
        p = PePc(mic ? L"proba_ecran_mic" : L"proba_picata", pc, Doar(L"use"), mic ? "" : "use probe_exit_code");
        p.rol = L"recommended";
        p.nivel.clear();
        Pune(p, [pc, mic](const RaspunsUnealta& r) {
            const std::string deCe = Spune(r.json, "window_probe.why");
            if (deCe != (mic ? "small_screen" : "run_exit_code")) std::printf("  the run in a window, %s: %s\n", mic ? "on a small screen" : "failed", deCe.c_str());
            AERO_CHECK(r.cod == 0 && Spune(r.json, "ok") == "true" && pc->rulari.size() == (mic ? 12u : 13u) && deCe == (mic ? "small_screen" : "run_exit_code") && Spune(r.json, "window_probe.value") == "null" &&
                       Spune(r.json, "engine") == "Direct3D 11" && r.text.rfind("DA: masurat.", 0) == 0);
        });
    }
    // ... or somebody comes while it runs, twice: the levels were measured by then, and nothing of what was read for that run is in the report
    static std::atomic<int> laRand{0};
    const Pc vineCineva = std::make_shared<PcInchipuit>();
    vineCineva->laPrivire.assign(40, 0.0);  // two at the beginning of the tool, and three for each of the twelve starts: two before it, one when it has started. Before the thirteenth Windows does not say it
    vineCineva->laPrivire[39] = -1;
    p = PePc(L"proba_ocupata", vineCineva, Doar(L"use"));
    p.rol = L"recommended";
    p.nivel.clear();
    p.proba.inTimpul = [](const Scenariu&, InTimpul& y) {
        if (++laRand > 12) y.altiiProcent = 34;
    };
    Pune(p, [vineCineva](const RaspunsUnealta& r) {
        if (Spune(r.json, "window_probe.why") != "pc_busy" || Cifra(r.json, "video_card_before_unknown_starts") != 0)
            std::printf("  the run in a window, on a busy PC: %d, %zu starts, %s, %s unknown\n", r.cod, vineCineva->rulari.size(), Spune(r.json, "window_probe.why").c_str(),
                        Spune(r.json, "video_card_before_unknown_starts").c_str());
        AERO_CHECK(r.cod == 0 && vineCineva->rulari.size() == 14 && Spune(r.json, "ok") == "true" && Spune(r.json, "window_probe.why") == "pc_busy" && Cifra(r.json, "video_card_before_unknown_starts") == 0 &&
                   r.text.rfind("DA: masurat.", 0) == 0 && r.text.find("nu se stie.") == std::string::npos);
    });
    // Somebody else's window stands over the launcher's, before or after: what it costs to be seen is not known, the rest is
    for (const char* cand : {"covered_first", "covered"})
        Pune(PePc(L"acoperita_" + json::Utf16(cand), std::make_shared<PcInchipuit>(), Doar(L"use"), std::string("use ") + cand), [](const RaspunsUnealta& r) {
            for (const char* ce : {"frame_ms_p95", "frames_lost_pct", "dwm_core_pct.use"}) AERO_CHECK(Spune(r.json, std::string("levels.0.") + ce + ".why") == "covered");
            AERO_CHECK(r.cod == 0 && Spune(r.json, "levels.0.covered") == "true" && Cifra(r.json, "levels.0.gpu_ms_p95.median") == kFalsPlacaMs && Cifra(r.json, "levels.0.memory_mb.use.median") > 60 &&
                       r.text.find("fereastra altui program statea peste launcher: cadrul si dwm, nemasurat") != std::string::npos);
        });
    // Two of its runs are drawn by one engine and the next ones by another: they are not runs of the same thing
    Pune(PePc(L"alt_motor", std::make_shared<PcInchipuit>(), {kScurte[0], kScurte[1]}, "rest other_engine"), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 1 && Spune(r.json, "levels.0.failed") == "[run_rest_engine_changed]" && Spune(r.json, "engine") == "Direct3D 11" && Cifra(r.json, "levels.0.start_ms.median") == kFalsStartMs);
    });
    const auto CuPlaca = [](PcInchipuit::Lucru placa, PcInchipuit::Lucru dwm, double launcher) {
        const Pc x = std::make_shared<PcInchipuit>();
        x->placa = placa;
        x->placaDwm = dwm;
        x->launcher = launcher;
        return x;
    };
    // under 2%: nobody to speak of. dwm.exe, however much: it draws our windows, and before a start those of whoever is there
    Pune(PePc(L"fara_vecini", CuPlaca({0, 32}, {0, 0.5}, 30), Doar(L"use")), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Cam(Cifra(r.json, "levels.0.video_card_others_pct.max"), 1.5) && Spune(r.json, "levels.0.neighbours") == "false" && r.text.find("vecini") == std::string::npos);
    });
    Pune(PePc(L"dwm_mult", CuPlaca({50, 60}, {48, 29}, 30), Doar(L"use")), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Cam(Cifra(r.json, "levels.0.video_card_others_pct.max"), 1) && Cam(Cifra(r.json, "levels.0.video_card_dwm_pct.max"), 29) &&
                   Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs);
    });
    // What Windows does not say never refuses a PC. dwm.exe's part, with the others over the limit: it may be all of it. The launcher's own part, at the end or all the
    // time (it closed meanwhile, or no program can be asked): the times are not known, and that is written
    const auto Nestiut = [](const RaspunsUnealta& r, bool dwm) {
        AERO_CHECK(r.cod == 0 && Cifra(r.json, "levels.0.memory_mb.use.median") > 60 && Cifra(r.json, "levels.0.gpu_ms_p95.median") == -1);
        for (const char* ce : {"gpu_ms_p95", "frame_ms_p95", "frames_lost_pct", "video_card_others_pct"}) AERO_CHECK(Spune(r.json, std::string("levels.0.") + ce + ".why") == "not_measured");
        // without dwm.exe's part there is a figure of the others, over the limit: nobody can decide. Without the launcher's own there is none at all
        AERO_CHECK((Spune(r.json, "levels.0.video_card_dwm_pct.why") == "not_measured") == !dwm && Spune(r.json, "levels.0.neighbours.why") == (dwm ? "not_measured" : "cannot_be_decided") &&
                   r.text.find("altii nu se stie") != std::string::npos);
    };
    // dwm.exe draws before the start too, 7 of the 8%: over the limit of 5 only because of it. It starts, and says that this is not known
    Pc x = CuPlaca({8, 60}, {7, 29}, 30);
    x->dwmSeStie = false;
    Pune(PePc(L"dwm_nestiut", x, Doar(L"use")), [Nestiut, x](const RaspunsUnealta& r) {
        Nestiut(r, false);
        AERO_CHECK(x->dormit == 0 && Spune(r.json, "video_card_before_pct.why") == "not_measured" && r.text.find("inainte de pornire: nu se stie") != std::string::npos);
    });
    x = CuPlaca({8, 40}, {7, 6.5}, 30);  // the same, known: 1% before
    Pune(PePc(L"dwm_stiut", x, Doar(L"use")), [x](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && x->dormit == 0 && Cam(Cifra(r.json, "video_card_before_pct"), 1) && r.text.find("inainte de pornire") == std::string::npos);
    });
    x = CuPlaca({0, 60}, {0, 29}, 30);
    x->launcherSeStie = false;
    Pune(PePc(L"launcher_nestiut", x, Doar(L"use")), [Nestiut](const RaspunsUnealta& r) { Nestiut(r, true); });
    x = CuPlaca({0, 60}, {0, 29}, 30);
    x->launcherSeInchide = true;
    Pune(PePc(L"inchis_intre_timp", x, Doar(L"use")), [Nestiut](const RaspunsUnealta& r) { Nestiut(r, true); });
    // ... under the limit they are at most that much, dwm.exe among them: a figure
    x = CuPlaca({0, 33}, {0, 2}, 30);
    x->dwmSeStie = false;
    Pune(PePc(L"dwm_nestiut_putin", x, Doar(L"use")), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Cam(Cifra(r.json, "levels.0.video_card_others_pct.max"), 3) && Spune(r.json, "levels.0.video_card_dwm_pct.why") == "not_measured" &&
                   Spune(r.json, "levels.0.neighbours.why") == "cannot_be_decided" && r.text.find("altii cel mult 3.0%, dwm nu se stie; vecini: nu se poate hotari") != std::string::npos);
    });
    // One engine of dwm.exe about which this Windows never says anything: the rest is counted, "at least" and "at most" are said, and which engine it is, once for all the runs.
    // Under 2% there is nobody beside it all the same
    for (const bool putin : {false, true}) {
        x = CuPlaca({4, putin ? 38.0 : 40.0}, {1, 6.5}, 30);
        x->dwmUnMotorMut = true;
        Pune(PePc(putin ? L"motor_mut_putin" : L"motor_mut", x, Doar(L"use")), [putin](const RaspunsUnealta& r) {
            AERO_CHECK(r.cod == 0 && Cam(Cifra(r.json, "levels.0.video_card_others_pct.max"), putin ? 1.5 : 3.5) && Spune(r.json, "levels.0.video_card_others_at_most") == "true" &&
                       Cam(Cifra(r.json, "levels.0.video_card_dwm_pct.max"), 6.5) && Spune(r.json, "levels.0.video_card_dwm_at_least") == "true" &&
                       Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs && Cam(Cifra(r.json, "video_card_before_pct"), 3));
            AERO_CHECK(Spune(r.json, "silent_engines.0.program") == "dwm.exe" && Spune(r.json, "silent_engines.0.engine") == "1" && Spune(r.json, "silent_engines.0.kind") == "Copy" &&
                       Spune(r.json, "silent_engines.1") == "(none)" && r.text.find("de care Windows nu spune: 1 Copy: dwm.exe\r\n") != std::string::npos);
            AERO_CHECK(Spune(r.json, "video_card_before_at_most") == "true");  // that engine is silent before a start too
            AERO_CHECK(putin ? Spune(r.json, "levels.0.neighbours") == "false" && r.text.find("vecini") == std::string::npos
                             : Spune(r.json, "levels.0.neighbours.why") == "cannot_be_decided" &&
                                   r.text.find("altii cel mult 3.5%, dwm cel putin 6.5%; vecini: nu se poate hotari") != std::string::npos);
        });
    }
    // ... and with the others over the limit: it may be only what that engine did, so it is not refused, and it says that nobody can decide
    x = CuPlaca({4, 60}, {1, 6.5}, 30);
    x->dwmUnMotorMut = true;
    Pune(PePc(L"motor_mut_peste", x, Doar(L"use")), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Spune(r.json, "levels.0.video_card_others_pct.why") == "not_measured" && Spune(r.json, "levels.0.neighbours.why") == "cannot_be_decided" &&
                   Spune(r.json, "levels.0.video_card_others_at_most") == "false" && r.text.find("altii nu se stie, dwm cel putin 6.5%; vecini: nu se poate hotari") != std::string::npos);
    });
    // no video card at all: the processor draws, and the frames' times are the launcher's all the same
    x = std::make_shared<PcInchipuit>();
    x->placaSeStie = x->dwmSeStie = x->launcherSeStie = false;
    Pune(PePc(L"fara_placa", x, Doar(L"use"), "use software"), [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && Cifra(r.json, "levels.0.frame_ms_p95.median") == kFalsCadruMs && Cifra(r.json, "levels.0.frames_lost_pct.median") == kFalsPierdute &&
                   Spune(r.json, "levels.0.gpu_ms_p95.why") == "not_measured" && Spune(r.json, "levels.0.video_card_others_pct.why") == "not_measured");
        AERO_CHECK(Spune(r.json, "levels.0.frames_drawn_by") == "processor" && Spune(r.json, "levels.0.neighbours") == "false" && r.text.find("cadre: le deseneaza procesorul") != std::string::npos);
    });

    // Refused, each for what was read, before a start (waited for, a minute of looks) and while the launcher runs. It is said on the screen too
    struct Refuz {
        const wchar_t* nume;
        std::function<void(PcInchipuit&)> pc;
        const char *deCe, *text;
        unsigned dormit;
    };
    for (const Refuz& z : std::vector<Refuz>{
             {L"placa_inainte", [](PcInchipuit& a) { a.placa = {50, 0}; }, "video_card_busy", "o foloseste 50% din timp (limita 5%)", 60},
             {L"placa_langa_dwm", [](PcInchipuit& a) { a.placa = {13, 0}, a.placaDwm = {7, 0}; }, "video_card_busy", "o foloseste 6% din timp (limita 5%)", 60},
             {L"procesor_inainte", [](PcInchipuit& a) { a.altii = {40, 0}; }, "pc_busy", "folosesc 40% din procesor", 60},
             {L"dwm_inainte", [](PcInchipuit& a) { a.dwm = {20, 0}; }, "screen_busy", "dwm.exe foloseste 20% din procesor", 60},
             {L"tot_ecranul", [](PcInchipuit& a) { a.ecran = 2; }, "full_screen_program", "game.exe tine tot ecranul", 60},
             {L"ecran_blocat", [](PcInchipuit& a) { a.ecran = 1; }, "screen_locked", "Ecranul e blocat", 0},
             {L"ecran_nestiut", [](PcInchipuit& a) { a.ecran = 0; }, "screen_locked", "Windows nu spune daca ecranul e liber", 0},
             {L"memorie_putina", [](PcInchipuit& a) { a.memorieLibera = 100; }, "not_enough_free_memory", "100 MB, trebuie cel putin 512 MB", 0},
             {L"placa_in_timpul", [](PcInchipuit& a) { a.placa = {0, 47}; }, "video_card_busy", "o foloseste 47% din timp (limita 10%)", 0},
             {L"procesor_in_timpul", [](PcInchipuit& a) { a.altii = {0, 34}; }, "pc_busy", "folosesc 34% din procesor", 0}}) {
        x = std::make_shared<PcInchipuit>();
        z.pc(*x);
        Pune(PePc(z.nume, x, Doar(L"use")), [z, x](const RaspunsUnealta& r) {
            const bool bine = r.cod == 2 && Spune(r.json, "why") == z.deCe && r.text.find(z.text) != std::string::npos && r.ecran == r.text && x->dormit == z.dormit;
            if (!bine) std::printf("  a PC that is made up (%ls): %d, %s, waited %u times: %s\n", z.nume, r.cod, Spune(r.json, "why").c_str(), x->dormit, r.text.substr(0, 150).c_str());
            AERO_CHECK(bine);
            // what was seen while it ran is not what the card did before it
            if (std::wstring(z.nume) == L"placa_in_timpul") AERO_CHECK(Cam(Cifra(r.json, "video_card_before_pct"), 0));
        });
    }
    // one start has one minute, both of its tries together: busy for 40 looks, spoiled while it ran, then busy again
    static std::atomic<int> priviri{0};
    x = std::make_shared<PcInchipuit>();
    p = PePc(L"un_minut", x, Doar(L"rest"));
    p.proba.situatie = [](Situatie& s) {
        const int n = ++priviri;  // the first one is before all the starts
        if (n > 1 && n != 42) s.altiiProcent = 34;
    };
    p.proba.inTimpul = [](const Scenariu&, InTimpul& y) { y.altiiProcent = 34; };
    Pune(p, [x](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "pc_busy" && x->rulari.size() == 1 && x->dormit == 60); });
    // what the launcher uses itself is not the others'
    static std::atomic<std::uint64_t> alLauncherului{0};
    p = PePc(L"munceste", std::make_shared<PcInchipuit>(), Doar(L"use"), "use busy");
    p.proba.inTimpul = [](const Scenariu&, InTimpul& y) { alLauncherului = y.masurate; };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && alLauncherului > 2000000 && Cifra(r.json, "levels.0.processor_core_pct.use.median") > 20); });
    // what cannot be measured on this PC is left out: a screen that is smaller, a level that needs a video card where the processor draws. With a card that level is measured
    x = std::make_shared<PcInchipuit>();
    x->marime = {1366, 768, false, 100};
    Pune(PePc(L"ecran_mic", x, Doar(L"start")), [x](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 1 && Spune(r.json, "levels.0.skipped") == "small_screen" && x->rulari.empty()); });
    for (const bool cuCard : {false, true}) {
        p = PePc(cuCard ? L"modern" : L"modern_fara_placa", std::make_shared<PcInchipuit>(), Doar(L"start"), cuCard ? "" : "start software");
        p.nivel = L"modern";
        Pune(p, [cuCard](const RaspunsUnealta& r) {
            AERO_CHECK(Spune(r.json, "levels.0.name") == "modern" && r.cod == (cuCard ? 0 : 1) && Spune(r.json, "levels.0.skipped") == (cuCard ? "(none)" : "no_video_card"));
        });
    }

    // A measurement that is already there is not touched when there is no new one: not beside --report, not in the data folder when --report leads nowhere. The new one
    // takes its place at the end, not before, and the refusal of the time before goes
    p = PePc(L"vechea_ramane", std::make_shared<PcInchipuit>(), Doar(L"start"));
    p.raport = L"r.json";
    p.inainte = [](const std::wstring& d) { Lasa(d + L"\\r.json", kVechi), Lasa(d + L"\\r.txt", "old"); };
    p.proba.inTimpul = [](const Scenariu&, InTimpul& y) { y.altiiProcent = 34; };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && Continut(r.dosar + L"\\r.json") == kVechi && Continut(r.dosar + L"\\r.txt") == "old" && Spune(Continut(r.dosar + L"\\r_refuz.json"), "why") == "pc_busy" &&
                   Cifra(Continut(r.dosar + L"\\r_refuz.json"), "earlier_peak_mb") == 710 && Continut(r.dosar + L"\\r_refuz.txt").rfind("NU: ", 0) == 0);
    });
    static std::atomic<bool> eraAcolo{false};
    p = PePc(L"cea_noua", std::make_shared<PcInchipuit>(), Doar(L"start"));
    p.raport = L"r.json";
    p.inainte = [](const std::wstring& d) { Lasa(d + L"\\r.json", kVechi), Lasa(d + L"\\r_refuz.json", "old"), Lasa(d + L"\\r_refuz.txt", "old"); };
    p.proba.inTimpul = [](const Scenariu&, InTimpul&) { eraAcolo = Continut(DosarExe() + L"\\teste_unealta\\cea_noua\\r.json") == kVechi; };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 0 && eraAcolo && Spune(Continut(r.dosar + L"\\r.json"), "ok") == "true" && Continut(r.dosar + L"\\r_refuz.json") == "(none)" && Continut(r.dosar + L"\\r_refuz.txt") == "(none)");
    });

    // An old report that cannot be replaced: known before anything is started, by --only-check too, with its name and why, and the two that are there stay as they are
    static HANDLE tinut[2] = {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE};
    const auto Tine = [](const std::wstring& cale) { return CreateFileW(cale.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); };
    struct Vechi {
        const wchar_t* nume;
        bool verificare;
        const char* spune;
    };
    for (const Vechi& z : {Vechi{L"vechi_dosar", false, "r.json e un dosar."}, Vechi{L"vechi_citire", false, "r.txt e doar pentru citire."}, Vechi{L"vechi_deschis", false, "r.json e deschis in alt program."},
                           Vechi{L"vechi_verificare", true, "r.json e doar pentru citire."}}) {
        x = std::make_shared<PcInchipuit>();
        p = PePc(z.nume, x, Doar(L"start"));
        p.raport = L"r.json";
        p.doarVerifica = z.verificare;
        const std::string spune = z.spune;
        const bool dosar = spune.find("dosar") != std::string::npos, deschis = spune.find("deschis") != std::string::npos;
        p.inainte = [=](const std::wstring& d) {
            if (dosar) CreateDirectoryW((d + L"\\r.json").c_str(), nullptr);
            else Lasa(d + L"\\r.json", kVechi);
            Lasa(d + L"\\r.txt", "old");
            if (deschis) tinut[0] = Tine(d + L"\\r.json");
            else if (!dosar) SetFileAttributesW((d + L"\\" + json::Utf16(spune.substr(0, spune.find(' ')))).c_str(), FILE_ATTRIBUTE_READONLY);
        };
        Pune(p, [=, verificare = z.verificare](const RaspunsUnealta& r) {
            if (deschis && tinut[0] != INVALID_HANDLE_VALUE) CloseHandle(tinut[0]);
            const std::wstring langa = r.dosar + (verificare ? L"\\r_check" : L"\\r_refuz");
            const bool bine = r.cod == 2 && x->rulari.empty() && x->dormit == 0 && r.ecran.rfind("NU: nu s-a putut masura. Raportul nu se poate scrie: " + spune, 0) == 0 &&
                              Continut(langa + L".txt") == r.ecran && Spune(Continut(langa + L".json"), "why") == "report_cannot_be_written";
            if (!bine) std::printf("  an old report in the way (%s): %d, %s\n", spune.c_str(), r.cod, r.ecran.substr(0, 150).c_str());
            AERO_CHECK(bine && (dosar || Continut(r.dosar + L"\\r.json") == kVechi) && Continut(r.dosar + L"\\r.txt") == "old");
        });
    }
    // opened while it measures: the new one is put beside it, with the hour in its name, and that is what the screen says
    p = PePc(L"deschis_intre_timp", std::make_shared<PcInchipuit>(), Doar(L"start"));
    p.raport = L"r.json";
    p.inainte = [](const std::wstring& d) { Lasa(d + L"\\r.json", kVechi), Lasa(d + L"\\r.txt", "old"); };
    p.proba.inTimpul = [Tine](const Scenariu&, InTimpul&) {
        if (tinut[1] == INVALID_HANDLE_VALUE) tinut[1] = Tine(DosarExe() + L"\\teste_unealta\\deschis_intre_timp\\r.json");
    };
    Pune(p, [](const RaspunsUnealta& r) {
        if (tinut[1] != INVALID_HANDLE_VALUE) CloseHandle(tinut[1]);
        const std::size_t primul = r.ecran.find("\r\n"), q = primul == std::string::npos ? r.ecran.size() : primul + 2;  // nothing on the screen fails below, and does not end the tests
        const std::string nume = r.ecran.substr(q, r.ecran.find("\r\n", q) - q);
        const std::string nou = Continut(r.dosar + L"\\" + json::Utf16(nume));
        AERO_CHECK(r.cod == 2 && r.ecran.rfind("NU: masurat, dar raportul vechi nu s-a putut inlocui.", 0) == 0 && nume.rfind("r_", 0) == 0 && Spune(nou, "ok") == "true" &&
                   Cifra(nou, "levels.0.start_ms.median") == kFalsStartMs);
        AERO_CHECK(Continut(r.dosar + L"\\r.json") == kVechi && Continut(r.dosar + L"\\r.txt") == "old" && Continut(r.dosar + L"\\r_refuz.json") == "(none)");
    });
    // every start has failed: that is not a measurement, and the one that is there stays
    p = PePc(L"picata", std::make_shared<PcInchipuit>(), Doar(L"start"), "start exit_code");
    p.raport = L"r.json";
    p.inainte = [](const std::wstring& d) { Lasa(d + L"\\r.json", kVechi), Lasa(d + L"\\r.txt", "old"); };
    Pune(p, [](const RaspunsUnealta& r) {
        const std::string aEi = Continut(r.dosar + L"\\r_refuz.json");
        AERO_CHECK(r.cod == 1 && Continut(r.dosar + L"\\r.json") == kVechi && Continut(r.dosar + L"\\r.txt") == "old" && Spune(aEi, "levels.0.failed") == "[run_start_exit_code]" &&
                   Cifra(aEi, "earlier_peak_mb") == 710 && Continut(r.dosar + L"\\r_refuz.txt").find("Nu are toate cifrele") != std::string::npos);
    });

    // the launcher keeps the video card busy itself, then the game beside it does: that is not somebody else's work, or no launcher that draws could be measured.
    // Here what Windows says is looked at, before it is changed. (The two at the same time are strangers to each other)
    static std::atomic<int> tot[2], altii[2];
    const bool cuPlaca = PlacaAcum() && LucruPlaca().Buna();
    for (const int care : {0, 1}) {
        p = Proba(care ? L"jocul_deseneaza" : L"deseneaza", care ? "dummy draws game draws" : "use draws", Doar(care ? L"game" : L"use"));  // the real launcher draws beside its game too
        p.proba.inTimpul = [care](const Scenariu& s, InTimpul& x) {
            tot[care] = static_cast<int>(x.placaTot.value_or(-1));
            altii[care] = static_cast<int>(x.placaAltii.value_or(-1));
            Linistit(s, x);
        };
        Pune(p, [care, cuPlaca](const RaspunsUnealta& r) {
            AERO_CHECK(r.cod == 0);
            if (r.cod != 0) std::printf("  it ended with %d, why %s, failed %s\n", r.cod, Spune(r.json, "why").c_str(), Spune(r.json, "levels.0.failed").c_str());
            if (!cuPlaca) return Sarite(1, "no video card that Windows says anything about here");
            std::printf("info: %s draws: the video card works %d%% of the time, %d%% of it for others\n", care ? "the game beside the launcher" : "the launcher", tot[care].load(), altii[care].load());
            AERO_CHECK(tot[care] > 30 && altii[care] >= 0 && altii[care] < tot[care] - 5);  // a part of it is ours, however small: somebody may be drawing on this PC as well
        });
    }

    // the launcher lies: the run has failed, with its reason, and there is no figure of it
    for (const auto& [minte, deCe] : std::map<std::string, std::string>{{"exit_code", "exit_code"}, {"wrong_size", "wrong_size"}, {"wrong_level", "wrong_level"},
                                                                        {"early", "ended_early"}, {"garbage", "no_answer"}, {"closed", "memory_not_read"}, {"engine", "engine_changed"}}) {
        Pune(Proba(L"minte_" + json::Utf16(minte), "use " + minte, Doar(L"use")), [minte, deCe](const RaspunsUnealta& r) {
            const bool bine = r.cod == 1 && Spune(r.json, "ok") == "false" && Spune(r.json, "levels.0.failed") == "[run_use_" + deCe + "]" &&
                              Spune(r.json, "levels.0.memory_mb.use.value") == "null" && Spune(r.json, "levels.0.gpu_ms_p95.value") == "null" && r.text.rfind("NU: ", 0) == 0;
            if (!bine) std::printf("  a launcher that lies (%s): %d, %s\n", minte.c_str(), r.cod, Spune(r.json, "levels.0.failed").c_str());
            AERO_CHECK(bine);
        });
    }
    // what it starts cannot be counted, and it has started something (or nobody can say): refused
    p = Proba(L"copil", "use child", Doar(L"use"));
    p.proba.faraJob = true;
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 1 && Spune(r.json, "levels.0.failed") == "[run_use_uncounted_child]" && Spune(r.json, "children") == "not_counted"); });

    // a build server's screen: it is said, and nothing is started. The screen of the PC that runs the tests is asked by none of them, or this one would measure here
    p = Proba(L"ecran_de_server", {}, Doar(L"start"));
    p.proba.pc.marime = [] { return Marime{1024, 768, false, 100}; };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 1 && Spune(r.json, "ok") == "false" && Spune(r.json, "levels.0.skipped") == "small_screen" && Spune(r.json, "engine.why") == "not_measured"); });

    // the exe is another one at the end than at the start
    static std::atomic<int> lookuri{0};
    p = Proba(L"alt_exe", {}, Doar(L"start"));
    const std::wstring exe = DosarExe() + L"\\teste_unealta\\alt_exe\\AeroGame.exe";
    p.proba.situatie = [exe](Situatie& s) {
        Liber(s);
        const bool acum = ++lookuri == 3;  // between the first start and the second
        for (int i = 0; acum && i < 100; ++i) {
            const HANDLE h = CreateFileW(exe.c_str(), FILE_APPEND_DATA, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            DWORD n = 0;
            if (h != INVALID_HANDLE_VALUE) {
                WriteFile(h, "x", 1, &n, nullptr);
                CloseHandle(h);
                break;
            }
            Sleep(20);
        }
    };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "exe_changed"); });

    // before anything is started: where the report goes, where the data are, who has them, a locked screen
    p = Proba(L"fara_loc", {}, Doar(L"start"));
    p.raport = L"nowhere\\r.json";
    p.inainte = [](const std::wstring& d) { Lasa(d + L"\\data\\requirements.json", kVechi), Lasa(d + L"\\data\\requirements.txt", "old"); };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "report_cannot_be_written" && r.text.find("--report") != std::string::npos && GetFileAttributesW((r.dosar + L"\\nowhere").c_str()) == INVALID_FILE_ATTRIBUTES);
        const std::wstring d = r.dosar + L"\\data\\requirements";  // the good one that was there has nothing to do with it
        AERO_CHECK(Continut(d + L".json") == kVechi && Continut(d + L".txt") == "old" && Continut(d + L"_refuz.json") == r.json && r.ecran == r.text);
    });
    p = Proba(L"date_aiurea", {}, Doar(L"start"));
    p.raport = L"r.json";
    p.inainte = [](const std::wstring& d) {
        std::string e;
        fs::StergeArbore(d + L"\\data", &e);
        fs::ScrieFisier(d + L"\\data", "a file", 6, &e);  // a link that leads elsewhere: test_jonctiune.cpp
    };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "data_is_elsewhere" && r.text.rfind("NU: ", 0) == 0 && r.text.find("sterge-l") == std::string::npos && Continut(r.dosar + L"\\data") == "a file");
    });
    // Another one has the data folder, and may be measuring right now (somebody has closed the window of the first, and started it again): this one says so, and touches nothing of it
    for (const bool verificare : {false, true}) {
        p = Proba(verificare ? L"folosit_verificare" : L"folosit", {}, Doar(L"start"));
        p.folosit = true;
        p.doarVerifica = verificare;
        p.inainte = [](const std::wstring& d) {
            std::string e;
            AERO_CHECK(fs::CreeazaDosare(d + L"\\data\\cerinte\\use", &e));
            Lasa(d + L"\\data\\cerinte\\use\\started.json", "of the first one");
        };
        Pune(p, [](const RaspunsUnealta& r) {
            AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "launcher_open" && r.cerinteRamas && Continut(r.dosar + L"\\data\\cerinte\\use\\started.json") == "of the first one");
        });
    }
    // "--report D:\Reports\", with its last sign: that folder, by its name, and the refusal goes beside it
    p = PePc(L"raport_cu_bara", std::make_shared<PcInchipuit>(), Doar(L"start"));
    p.raport = L"reports\\";
    p.inainte = [](const std::wstring& d) { CreateDirectoryW((d + L"\\reports").c_str(), nullptr); };
    Pune(p, [](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && r.ecran.rfind("NU: nu s-a putut masura. Raportul nu se poate scrie: reports e un dosar.", 0) == 0 && Continut(r.dosar + L"\\reports_refuz.txt") == r.ecran);
    });
    p = Proba(L"blocat", {}, Doar(L"start"));
    p.doarVerifica = true;
    p.proba.situatie = [](Situatie& s) {
        Liber(s);
        s.ecran = 1;
    };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 2 && Spune(r.json, "why") == "screen_locked" && Spune(r.json, "only_check") == "true"); });
    p.nume = L"verificare";
    p.proba.situatie = Liber;
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && r.text.rfind("DA: PC-ul e liber.", 0) == 0 && r.text.find("placa video") == std::string::npos); });
    // A screen that the first level does not fit on: known before anybody presses a key and waits. A screen saver that begins before the end: said, with the minutes, and it is for the person to put it off
    x = std::make_shared<PcInchipuit>();
    x->marime = {1366, 768, false, 100};
    ProbaUnealta scurta = PePc(L"verificare_ecran_mic", x, Doar(L"start"));
    scurta.doarVerifica = true;
    Pune(scurta, [x](const RaspunsUnealta& r) {
        AERO_CHECK(r.cod == 2 && x->rulari.empty() && Spune(r.json, "why") == "screen_too_small" && Spune(r.json, "screen") == "1366x768" && r.ecran == r.text &&
                   r.text.rfind("NU: nu s-a putut masura. Ecranul are 1366 x 768; trebuie cel putin 1920 x 1080.", 0) == 0);
    });
    struct Protectie {
        const wchar_t* nume;
        std::optional<unsigned> dupa;
        bool spune;
        const char *camp, *cat;
    };
    for (const Protectie& z : {Protectie{L"protectie_repede", 120u, true, "screen_saver_after_s", "120"}, Protectie{L"protectie_tarziu", 86400u, false, "screen_saver_after_s", "86400"},
                               Protectie{L"protectie_oprita", 0u, false, "screen_saver_after_s.why", "off"}, Protectie{L"protectie_nestiuta", std::nullopt, false, "screen_saver_after_s.why", "not_measured"}}) {
        x = std::make_shared<PcInchipuit>();
        x->protectie = z.dupa;
        scurta = PePc(z.nume, x, Doar(L"start"));
        scurta.doarVerifica = true;
        Pune(scurta, [z](const RaspunsUnealta& r) {
            const bool spune = r.text.find("ATENTIE: protectia ecranului pare pornita (dupa 2 minute) si ar strica masuratoarea.") != std::string::npos;
            if (spune != z.spune || Spune(r.json, z.camp) != z.cat) std::printf("  the screen saver (%ls): %s, %s\n", z.nume, Spune(r.json, z.camp).c_str(), r.text.c_str());
            AERO_CHECK(r.cod == 0 && spune == z.spune && Spune(r.json, z.camp) == z.cat && (z.spune || r.text.find("ATENTIE") == std::string::npos));
        });
    }
    p.nume = L"verificare_oarba";
    p.proba.situatie = [](Situatie& s) {
        Liber(s);
        s.placaProcent.reset();
    };
    Pune(p, [](const RaspunsUnealta& r) { AERO_CHECK(r.cod == 0 && r.text.find("Windows nu spune cat lucreaza placa video") != std::string::npos); });

    // all at once: each has its own folder and its own programs, and most of the time they only wait
    fs::Reseteaza();
    {
        const FaraDrept fara(kDreptDepanare);  // one of them closes itself
        std::vector<std::thread> fire;
        for (Caz& c : cazuri) fire.emplace_back([&c] { c.r = IncearcaUnealta(c.p); });
        for (std::thread& f : fire) f.join();
    }
    for (const Caz& c : cazuri) {
        const int picate = Picate();
        c.verifica(c.r);
        if (Picate() != picate) std::printf("  the case %ls: it ended with %d, why %s, failed %s\n", c.p.nume.c_str(), c.r.cod, Spune(c.r.json, "why").c_str(), Spune(c.r.json, "levels.0.failed").c_str());
    }

    // the copies of this program are some MB each
    std::string e;
    bool curat = true;
    for (int i = 0; i < 100; ++i, Sleep(50)) {  // Windows may hold an exe for a moment after it has ended
        curat = true;
        for (const Caz& c : cazuri) curat = fs::StergeArbore(c.r.dosar, &e) && curat;
        if (curat) break;
    }
    if (!curat) std::printf("  left behind: %s\n", e.c_str());
    AERO_CHECK(curat);
    fs::Reseteaza();
}

}  // namespace aero::test
