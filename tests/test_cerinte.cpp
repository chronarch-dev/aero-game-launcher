// Tests: the requirements report (src/app/Cerinte) without a launcher and without a window: the runs are made up here, and every number is reckoned by hand.
// The launcher itself, started and read by the tool, is not started here: that is tried on the two PCs.
#include <windows.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "Test.h"
#include "app/Cerinte.h"
#include "app/Ecran.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/Json.h"

namespace aero::test {
namespace {

using namespace aero::app;
using namespace aero::app::cerinte;
using cifre::Citire;

bool Este(const std::optional<double>& x, double asteptat) { return x && std::fabs(*x - asteptat) < 1e-9; }
bool Este(const Cifra& c, double mediana, double minim, double maxim) {
    return c.cifra && c.cifra->mediana == mediana && c.cifra->minim == minim && c.cifra->maxim == maxim;
}

void TestFisiere() {
    const Pornit p{812.5, "Direct3D 11", "modern", 0xb000, 2147483648u, true, 1920, 1080, true};
    Pornit q;
    AERO_CHECK(DinJson(InJson(p), q) && q.acoperita && DinJson(InJson(Pornit{1, "Direct3D 9", "classic"}), q) && !q.acoperita);
    AERO_CHECK(DinJson(InJson(p), q) && q.startMs == 812.5 && q.motor == p.motor && q.nivel == p.nivel && q.nivelD3D == 0xb000 && q.memoriePlaca == 2147483648u && q.software &&
               q.latime == 1920 && q.inaltime == 1080);
    Masurat m, n;
    m.videoVarf = 71303168;
    m.videoAcum = 5;
    m.placaMs = 0.25;
    m.motor = "Direct3D 9";
    m.acoperita = true;
    AERO_CHECK(DinJson(InJson(m), n) && n.motor == "Direct3D 9" && n.acoperita);
    std::string faraMotor = InJson(m);  // an answer that does not say what has drawn is no answer
    faraMotor.replace(faraMotor.find("\"engine\""), 8, "\"engin_\"");
    AERO_CHECK(!DinJson(faraMotor, n));
    AERO_CHECK(DinJson(InJson(m), n) && n.videoVarf == m.videoVarf && n.videoAcum == 5 && !n.videoWindows && n.placaMs == m.placaMs && !n.cadruMs && !n.cadrePierdute);
    AERO_CHECK(!DinJson("", q) && !DinJson("{}", q) && !DinJson("{}", n) && !DinJson("{\"video_now\":5}", n) && !DinJson("{\"video_now\":-1}", n));  // half an answer is none
}

void TestPiedici() {
    AERO_CHECK(LiberCeruta({}) == 512 && LiberCeruta(100) == 512 && LiberCeruta(256) == 512 && LiberCeruta(300) == 600);

    Situatie bun;
    bun.steag = true;
    bun.ecran = 5;  // QUNS_ACCEPTS_NOTIFICATIONS
    bun.liberMb = 512;
    bun.altiiProcent = 9.9;
    AERO_CHECK(CeImpiedica(bun) == Piedica::Niciuna);
    const auto Cu = [&](const std::function<void(Situatie&)>& schimba) {
        Situatie s = bun;
        schimba(s);
        return CeImpiedica(s);
    };
    AERO_CHECK(Cu([](Situatie& s) { s.steag = false; }) == Piedica::FaraSteag && Cu([](Situatie& s) { s.altLauncher = true; }) == Piedica::AltLauncher);
    AERO_CHECK(Cu([](Situatie& s) { s.ecran = 2; }) == Piedica::Joc && Cu([](Situatie& s) { s.ecran = 3; }) == Piedica::Joc);
    AERO_CHECK(Cu([](Situatie& s) { s.liberMb = 511; }) == Piedica::PutinaMemorie && Cu([](Situatie& s) { s.altiiProcent = 10; }) == Piedica::Ocupat);
    AERO_CHECK(Cu([](Situatie& s) { s.varfVechiMb = 300; s.liberMb = 599; }) == Piedica::PutinaMemorie && Cu([](Situatie& s) { s.varfVechiMb = 300; s.liberMb = 600; }) == Piedica::Niciuna);
    // dwm.exe has a limit of its own: somebody else draws. The others come first; when Windows does not say it, it is among them already
    AERO_CHECK(Cu([](Situatie& s) { s.dwmProcent = 10; }) == Piedica::EcranOcupat && Cu([](Situatie& s) { s.dwmProcent = 9.9; }) == Piedica::Niciuna &&
               Cu([](Situatie& s) { s.dwmProcent = 50; s.altiiProcent = 50; }) == Piedica::Ocupat);
    AERO_CHECK(CeImpiedica({}) == Piedica::FaraSteag && Situatie{}.altiiProcent >= kAltiiProcent);  // what was not read is not taken for good
    // locked, a screen saver, or Windows does not say: nothing is drawn as a person would see it. Presentations and quiet hours are fine
    AERO_CHECK(Cu([](Situatie& s) { s.ecran = 1; }) == Piedica::EcranBlocat && Cu([](Situatie& s) { s.ecran = 0; }) == Piedica::EcranBlocat &&
               Cu([](Situatie& s) { s.ecran = 4; }) == Piedica::Niciuna && Cu([](Situatie& s) { s.ecran = 6; }) == Piedica::Niciuna);
    // the video card, with the processor almost free. Unknown is not busy: then what depends on the card is not measured (DinRaspuns)
    AERO_CHECK(Cu([](Situatie& s) { s.altiiProcent = 1; s.placaProcent = 5; }) == Piedica::PlacaOcupata && Cu([](Situatie& s) { s.placaProcent = 4.9; }) == Piedica::Niciuna &&
               Cu([](Situatie& s) { s.placaProcent.reset(); }) == Piedica::Niciuna && Cu([](Situatie& s) { s.placaProcent = 90; s.altiiProcent = 50; }) == Piedica::Ocupat);
    AERO_CHECK(!Situatie{}.placaProcent && std::string(Cod(Piedica::PlacaOcupata)) == "video_card_busy" && std::string(Cod(Piedica::EcranBlocat)) == "screen_locked");
    // while the launcher runs
    const auto InTimpulCu = [](double altii, std::optional<double> placa) {
        InTimpul x;
        x.altiiProcent = altii;
        x.placaAltii = placa;
        return CeAStricat(x);
    };
    AERO_CHECK(InTimpulCu(9.9, 9.9) == Piedica::Niciuna && InTimpulCu(9.9, std::nullopt) == Piedica::Niciuna && InTimpulCu(10, 0) == Piedica::Ocupat && InTimpulCu(1, 10) == Piedica::PlacaOcupata);
    AERO_CHECK(CeAStricat({}) == Piedica::Ocupat);  // nobody looked: not taken for good

    // What the PC is like at each second, on a clock that is made up here: the first `cat` seconds so, then so, then free
    struct Bucata {
        unsigned cat;
        std::function<void(Situatie&)> cum;
    };
    unsigned secunda = 0, privit = 0, minut = 0;
    Situatie ultima;
    const auto dormi = [&](unsigned ms) { secunda += ms / 1000; };
    const auto Asteapta = [&](const std::vector<Bucata>& bucati, unsigned ramas) {
        secunda = privit = 0;
        minut = ramas;
        return AsteaptaLiber(
            [&] {
                Situatie s = bun;
                unsigned pana = 0;
                for (const Bucata& b : bucati)
                    if (pana += b.cat; secunda < pana) {
                        b.cum(s);
                        break;
                    }
                ++privit;
                return s;
            },
            dormi, &minut, &ultima);
    };
    const auto ocupat = [](Situatie& s) { s.altiiProcent = 34; };
    const auto deseneaza = [](Situatie& s) { s.dwmProcent = 23; };
    const auto peTot = [](Situatie& s) {
        s.ecran = 2;
        s.program = "game.exe";
    };
    // busy for 3 seconds, then free; busy all the time: looked at every second for a minute
    AERO_CHECK(Asteapta({{3, ocupat}}, 60) == Piedica::Niciuna && secunda == 3 && privit == 4 && minut == 57 && ultima.altiiProcent == 9.9);
    AERO_CHECK(Asteapta({{999, ocupat}}, 60) == Piedica::Ocupat && secunda == 60 && privit == 61 && minut == 0 && ultima.altiiProcent == 34);
    AERO_CHECK(Explica(Piedica::Ocupat, ultima) == "PC-ul e ocupat: alte programe folosesc 34% din procesor (limita 10%).");
    // somebody who draws may stop too: waited for in the same way
    AERO_CHECK(Asteapta({{5, deseneaza}}, 60) == Piedica::Niciuna && Asteapta({{999, deseneaza}}, 60) == Piedica::EcranOcupat && secunda == 60);
    AERO_CHECK(Explica(Piedica::EcranOcupat, ultima) == "PC-ul e ocupat: altcineva deseneaza, dwm.exe foloseste 23% din procesor (limita 10%)." && std::string(Cod(Piedica::EcranOcupat)) == "screen_busy");
    const auto deseneazaPePlaca = [](Situatie& s) { s.placaProcent = 15; };
    AERO_CHECK(Asteapta({{5, deseneazaPePlaca}}, 60) == Piedica::Niciuna && secunda == 5 && Asteapta({{999, deseneazaPePlaca}}, 60) == Piedica::PlacaOcupata && secunda == 60);
    AERO_CHECK(Explica(Piedica::PlacaOcupata, ultima) == "Placa video e ocupata: altcineva o foloseste 15% din timp (limita 5%).");
    ultima.placaLimita = kPlacaInTimpul;  // seen while the launcher ran: the other limit
    AERO_CHECK(Explica(Piedica::PlacaOcupata, ultima) == "Placa video e ocupata: altcineva o foloseste 15% din timp (limita 10%).");
    AERO_CHECK(Asteapta({{999, [](Situatie& s) { s.ecran = 1; }}}, 60) == Piedica::EcranBlocat && secunda == 0 && Explica(Piedica::EcranBlocat, ultima).find("Ecranul e blocat") == 0);
    // a window over the whole screen: for 5 seconds it stops nothing, for 70 it does, and the program is named
    AERO_CHECK(Asteapta({{5, peTot}}, 60) == Piedica::Niciuna && secunda == 5 && minut == 55);
    AERO_CHECK(Asteapta({{70, peTot}}, 60) == Piedica::Joc && secunda == 60 && ultima.program == "game.exe");
    AERO_CHECK(Asteapta({{60, peTot}}, 60) == Piedica::Niciuna && secunda == 60);  // gone exactly when the minute is over
    AERO_CHECK(Explica(Piedica::Joc, ultima) == "Un program (nu se stie care) tine tot ecranul. Inchide-l si porneste din nou.");
    ultima.program = "game.exe";
    AERO_CHECK(Explica(Piedica::Joc, ultima) == "game.exe tine tot ecranul. Inchide-l si porneste din nou.");
    // one minute for all the reasons together: 30 s and 25 s pass, 40 s and 30 s do not, although neither of them is over a minute
    AERO_CHECK(Asteapta({{30, ocupat}, {25, peTot}}, 60) == Piedica::Niciuna && secunda == 55 && minut == 5);
    AERO_CHECK(Asteapta({{40, ocupat}, {30, peTot}}, 60) == Piedica::Joc && secunda == 60);
    AERO_CHECK(Asteapta({{20, peTot}, {20, deseneaza}, {30, ocupat}}, 60) == Piedica::Ocupat && secunda == 60);
    // ... and for a second try of the same start: what is left of it
    AERO_CHECK(Asteapta({{10, peTot}}, 5) == Piedica::Joc && secunda == 5 && Asteapta({{1, ocupat}}, 0) == Piedica::Ocupat && secunda == 0 && Asteapta({}, 0) == Piedica::Niciuna);
    // what does not go away by itself is not waited for
    AERO_CHECK(Asteapta({{999, [](Situatie& s) { s.liberMb = 400; s.varfVechiMb = 300; }}}, 60) == Piedica::PutinaMemorie && secunda == 0 && minut == 60);
    AERO_CHECK(Explica(Piedica::PutinaMemorie, ultima) == "Prea putina memorie libera: 400 MB, trebuie cel putin 600 MB. Inchide din programe.");
    AERO_CHECK(Asteapta({{999, [](Situatie& s) { s.altLauncher = true; }}}, 60) == Piedica::AltLauncher && secunda == 0);
}

// who has the whole screen: the name of its file, and only when it can be said
void TestEcran() {
    const RECT ecran{1920, 0, 4480, 1440};
    AERO_CHECK(AcoperaTot(ecran, ecran) && AcoperaTot({1912, -8, 4488, 1448}, ecran));
    AERO_CHECK(!AcoperaTot({1920, 0, 4480, 1392}, ecran) && !AcoperaTot({1920, 0, 4479, 1440}, ecran) && !AcoperaTot({1921, 0, 4480, 1440}, ecran) && !AcoperaTot({1920, 1, 4480, 1440}, ecran));
    AERO_CHECK(!AcoperaTot({0, 0, 100, 100}, {0, 0, 0, 0}));  // a monitor that is not known
    AERO_CHECK(FaraCale(L"C:\\Users\\Zorila\\Games\\game.exe") == L"game.exe" && FaraCale(L"game.exe") == L"game.exe" && FaraCale(L"") == L"" && FaraCale(L"D:x.exe") == L"x.exe");
    AERO_CHECK(CineTineEcranul().find_first_of(L"\\/:") == std::wstring::npos);  // whatever is in front of this PC now
    // somebody else's window over a part of ours: 25 points of it, none of them near its edges, where the taskbar is. One is enough, and so is one where nobody's window is
    const RECT zona{100, 200, 2020, 1280};
    std::vector<POINT> intrebate;
    const auto Peste = [&](const RECT& altul, DWORD alCui) {
        intrebate.clear();
        return AcoperitaDin(zona, 7, [&, alCui](POINT p) {
            intrebate.push_back(p);
            return PtInRect(&altul, p) ? alCui : DWORD{7};
        });
    };
    AERO_CHECK(!Peste({}, 8) && intrebate.size() == 25);
    for (const POINT& p : intrebate) AERO_CHECK(p.x >= 100 + 192 && p.x <= 2020 - 192 && p.y >= 200 + 108 && p.y <= 1280 - 108);
    AERO_CHECK(!Peste({0, 1232, 3000, 1280}, 8) && Peste({1000, 700, 1120, 780}, 8) && Peste({1000, 700, 1120, 780}, 0) && !Peste({1000, 700, 1120, 780}, 7) && Peste({0, 0, 3000, 320}, 8) &&
               Peste({1700, 1100, 3000, 3000}, 8));
    AERO_CHECK(Acoperita(nullptr));  // no window: nothing of ours is seen
    const std::optional<unsigned> protectie = ProtectiaEcranului();  // of this PC: off, or after some time that a person can set
    AERO_CHECK(!protectie || *protectie <= 9999u * 60);
    // what Windows says of the screen, whatever it says; when it does not answer, 0, not what was left in the answer
    static QUERY_USER_NOTIFICATION_STATE stare;
    static HRESULT raspuns;
    const auto Windows = [](QUERY_USER_NOTIFICATION_STATE* s) -> HRESULT {
        *s = stare;
        return raspuns;
    };
    for (int i = 1; i <= 7; ++i) {
        stare = static_cast<QUERY_USER_NOTIFICATION_STATE>(i);
        raspuns = S_OK;
        const int bun = StareaEcranuluiDin(Windows);
        raspuns = E_FAIL;
        AERO_CHECK(bun == i && StareaEcranuluiDin(Windows) == 0);
    }

    Raport r;
    r.oprit = Piedica::Joc;
    r.eticheta = "V0.0 Build 0";
    r.situatie.ecran = 3;
    r.situatie.program = "game.exe";
    json::Valoare v;
    std::string s;
    AERO_CHECK(json::Parseaza(InJson(DeScris(r, {"ZORILA"})), v) && v.Text("program", s) && s == "game.exe" && v.Text("why", s) && s == "full_screen_program" && !v.Cauta("field"));
    AERO_CHECK(Text(r).find("NU: nu s-a putut masura. game.exe tine tot ecranul.") == 0);
    // it is called as the person is: the reason stays, the field is said, the name is not
    r.situatie.program = "Zorila.exe";
    const Raport x = DeScris(r, {"ZORILA"});
    const std::string scris = InJson(x) + Text(x);
    AERO_CHECK(x.oprit == Piedica::Joc && x.camp == "program" && CodIesire(x) == 2 && scris.find("orila") == std::string::npos);
    AERO_CHECK(json::Parseaza(InJson(x), v) && v.Text("field", s) && s == "program" && v.Text("why", s) && s == "full_screen_program" && v.Cauta("program") && v.Cauta("program")->EsteObiect());
    AERO_CHECK(Text(x).find("NU: nu s-a putut masura. Un program tine tot ecranul; numele lui, campul program, nu se scrie. Inchide-l.") == 0);
    r.oprit = Piedica::Ocupat;  // only that reason names a program
    AERO_CHECK(InJson(r).find("\"program\"") == std::string::npos);
}

Citire La(double secunde, double nucleu, std::uint64_t mb, std::uint64_t scrieri, std::uint64_t scrisi) {
    Citire c;
    c.ceas = 1000 + static_cast<std::uint64_t>(secunde * 1e7);
    c.kernel = static_cast<std::uint64_t>(nucleu * 6e6);  // seconds of processor: 60% in the kernel
    c.utilizator = static_cast<std::uint64_t>(nucleu * 4e6);
    c.privata = mb << 20;
    c.scrieri = scrieri;
    c.scrisi = scrisi;
    return c;
}

void TestCitiri() {
    constexpr Scenariu s{L"rest", 90, 60};
    // it starts with 20 s of processor and 50 writes; after the 60th second: 1.5 s of processor in 30, 2 writes of 900 bytes together
    const std::vector<Citire> inainte{La(0, 0, 90, 0, 0), La(30, 20, 400, 50, 99999), La(60, 20, 100, 50, 99999)}, dupa{La(60, 20, 100, 50, 99999), La(90, 21.5, 110, 52, 100899)};
    Rulare r;
    AERO_CHECK(DinCitiri(inainte, dupa, s, 4, r) && Este(r.nucleu, 5) && Este(r.procesor, 1.25) && r.scrieri == 2 && r.scrisi == 900);
    AERO_CHECK(r.memorieMb == 100);  // of 90, 100, 100, 110, 400
    AERO_CHECK(!DinCitiri(inainte, {La(60, 20, 100, 50, 0), La(75, 20, 100, 50, 0)}, s, 4, r) && !DinCitiri(inainte, {La(60, 20, 100, 50, 0)}, s, 4, r) && !DinCitiri(inainte, {}, s, 4, r));

    // one reading in which a process could not be read: the memory is not known, the processor still is
    std::vector<Citire> cuGaura = dupa;
    cuGaura[0].privata.reset();
    Rulare g;
    AERO_CHECK(DinCitiri(inainte, cuGaura, s, 4, g) && !g.memorieMb && Este(g.nucleu, 5) && g.scrieri == 2);

    Masurat m;
    m.videoVarf = 80 << 20;
    m.videoAcum = 8 << 20;
    m.videoWindows = 16 << 20;
    m.placaMs = 1.5;
    m.cadruMs = 2.5;
    m.cadrePierdute = 0.5;
    // nobody can say whether the card was free meanwhile: what it holds is still the launcher's, its times may be somebody else's too
    DinRaspuns(m, r);
    AERO_CHECK(r.videoMb == 80 && r.videoWindowsMb == 16 && !r.placaMs && !r.cadruMs && !r.cadrePierdute);
    r.placaAltii = 0;
    DinRaspuns(m, r);
    AERO_CHECK(r.videoMb == 80 && r.videoWindowsMb == 16 && r.videoSePotriveste == true && r.placaMs == 1.5 && r.cadruMs == 2.5 && r.cadrePierdute == 0.5);
    m.videoWindows = 80 << 20;  // the same as the peak, but not at the same moment
    DinRaspuns(m, r);
    AERO_CHECK(r.videoSePotriveste == false);
    Rulare gol;
    DinRaspuns({}, gol);
    AERO_CHECK(!gol.videoMb && !gol.videoWindowsMb && !gol.videoSePotriveste && !gol.placaMs);

    // the processor draws: its frames wait for no card, so their times are the launcher's whoever had the card; the card's own are not
    Rulare cuProcesorul;
    cuProcesorul.software = true;
    DinRaspuns(m, cuProcesorul);
    AERO_CHECK(!cuProcesorul.placaMs && cuProcesorul.cadruMs == 2.5 && cuProcesorul.cadrePierdute == 0.5);

    // whose the work of the card was: 1000 units of time, one engine
    const auto Clipa = [](std::uint64_t ceas, std::optional<std::uint64_t> tot, std::optional<std::uint64_t> launcher, std::optional<std::uint64_t> joc, std::optional<std::uint64_t> dwm) {
        const auto T = [ceas](std::optional<std::uint64_t> x) { return x ? std::optional(TimpiPlaca{ceas, {{7, 0, *x}}}) : std::nullopt; };
        return ClipaPlaca{T(tot), T(launcher), T(joc), T(dwm)};
    };
    using O = std::optional<std::uint64_t>;
    const auto Cine = [&](O tot, O launcher, O joc, O dwm) {
        InTimpul x;
        x.placaTot = x.placaAltii = x.placaDwm = 99;  // whatever was there goes
        DinPlaca(Clipa(1000, 50, 10, 10, 10), Clipa(2000, tot ? O(50 + *tot) : O(), launcher ? O(10 + *launcher) : O(), joc ? O(10 + *joc) : O(), dwm ? O(10 + *dwm) : O()), x);
        return x;
    };
    InTimpul x = Cine(600, 300, 100, 150);
    AERO_CHECK(Este(x.placaTot, 60) && Este(x.placaAltii, 5) && Este(x.placaDwm, 15));
    AERO_CHECK(CeAStricat(x) == Piedica::Ocupat);  // the processor was not looked at
    x = Cine(600, 300, std::nullopt, 150);  // the game's part stays among the others': over the limit it may be only that
    AERO_CHECK(Este(x.placaTot, 60) && !x.placaAltii && Este(x.placaDwm, 15));
    x = Cine(500, 300, std::nullopt, 150);
    AERO_CHECK(Este(x.placaAltii, 5));
    x = Cine(399, 300, std::nullopt, std::nullopt);  // dwm.exe's too, while it is under the limit
    AERO_CHECK(Este(x.placaAltii, 9.9) && !x.placaDwm);
    AERO_CHECK(x.altiiCelMult && !x.altiiNehotarati);
    x = Cine(400, 300, std::nullopt, std::nullopt);  // at the limit it may be only dwm.exe
    AERO_CHECK(Este(x.placaTot, 40) && !x.placaAltii && !x.placaDwm && x.altiiNehotarati && !x.altiiCelMult);  // ... so nobody can decide, and that is said
    // a locked screen shows nothing: the run is spoiled, whoever else was there
    InTimpul blocat;
    blocat.altiiProcent = 1;
    AERO_CHECK(CeAStricat(blocat) == Piedica::Niciuna);
    blocat.ecranBlocat = true;
    AERO_CHECK(CeAStricat(blocat) == Piedica::EcranBlocat);
    x = Cine(400, std::nullopt, 100, 150);
    AERO_CHECK(Este(x.placaTot, 40) && !x.placaAltii && Este(x.placaDwm, 15));
    x = Cine(std::nullopt, 300, 100, 150);
    AERO_CHECK(!x.placaTot && !x.placaAltii && !x.placaDwm);
    // a game about which nothing is said at either moment never opened the card: what is left is the others'
    x = InTimpul{};
    DinPlaca(Clipa(1000, 50, 10, std::nullopt, 10), Clipa(2000, 650, 310, std::nullopt, 160), x);
    AERO_CHECK(Este(x.placaAltii, 15) && Este(x.placaDwm, 15));
    // the launcher, before or after: it has drawn by then, so nothing said is not nothing used, however little everybody together has done
    for (const bool laInceput : {true, false}) {
        DinPlaca(Clipa(1000, 50, laInceput ? O() : O(10), std::nullopt, 10), Clipa(2000, 90, laInceput ? O(20) : O(), std::nullopt, 10), x);
        AERO_CHECK(Este(x.placaTot, 4) && !x.placaAltii && Este(x.placaDwm, 0));
    }
    // One engine of dwm.exe that says nothing at the beginning, and at the end all its work since Windows started: a neighbour with a third of the card must not go behind it
    ClipaPlaca c0 = Clipa(1000, 50, 10, std::nullopt, std::nullopt), c1 = Clipa(2000, 650, 310, std::nullopt, 943000);
    for (ClipaPlaca* c2 : {&c0, &c1})
        for (std::optional<TimpiPlaca>* t : {&c2->tot, &c2->launcher}) (*t)->motoare.push_back({7, 1, 0});
    c1.dwm->motoare.push_back({7, 1, 5});
    for (const bool mut : {false, true}) {
        c0.dwm = TimpiPlaca{1000, {{7, 0, mut ? 0u : 942990u, !mut}, {7, 1, 5}}};
        DinPlaca(c0, c1, x);
        AERO_CHECK(mut ? !x.placaDwm && !x.placaAltii : Este(x.placaDwm, 1) && Este(x.placaAltii, 29) && CeAStricat(x) != Piedica::Niciuna);
        AERO_CHECK(x.mute.empty() && !x.dwmCelPutin && !x.altiiCelMult);
    }
    // ... at the end only: the same
    c0.dwm = TimpiPlaca{1000, {{7, 0, 942990}, {7, 1, 5}}};
    c1.dwm = TimpiPlaca{2000, {{7, 0, 0, false}, {7, 1, 5}}};
    DinPlaca(c0, c1, x);
    AERO_CHECK(!x.placaDwm && !x.placaAltii && x.mute.empty());
    // ... at both: so is this PC. The rest of dwm.exe's part is counted, and it is at least that much; so the others have at most what is left, and it is said which engine it is
    c0.dwm = TimpiPlaca{1000, {{7, 0, 100}, {7, 1, 0, false}}};
    c1.dwm = TimpiPlaca{2000, {{7, 0, 350}, {7, 1, 0, false}}};
    DinPlaca(c0, c1, x);
    AERO_CHECK((Este(x.placaDwm, 25) && x.dwmCelPutin && Este(x.placaAltii, 5) && x.altiiCelMult && x.mute == std::vector<MotorMut>{{"dwm.exe", 1, 1, ""}}));
    x.altiiProcent = 1;
    AERO_CHECK(CeAStricat(x) == Piedica::Niciuna);
    // ... over the limit nobody can decide: not known, and refused by nobody
    c1.dwm->motoare[0].timp = 200;
    DinPlaca(c0, c1, x);
    AERO_CHECK(Este(x.placaDwm, 10) && x.dwmCelPutin && !x.placaAltii && !x.altiiCelMult && x.mute.size() == 1);
    // ... of the launcher, and of a second card
    c0.dwm = c1.dwm = std::nullopt;
    for (ClipaPlaca* c2 : {&c0, &c1})
        for (std::optional<TimpiPlaca>* t : {&c2->tot, &c2->launcher}) (*t)->motoare.push_back({8, 0, 0, t == &c2->tot});
    c1.launcher->motoare[0].timp = 560;
    DinPlaca(c0, c1, x);
    AERO_CHECK((Este(x.placaAltii, 5) && x.altiiCelMult && !x.placaDwm && !x.dwmCelPutin && x.mute == std::vector<MotorMut>{{"launcher", 2, 0, ""}}));
    // ... all of them: CitestePlaca says nothing then, and nothing is not "at least 0"
    c0.launcher = c1.launcher = std::nullopt;
    DinPlaca(c0, c1, x);
    AERO_CHECK(!x.placaAltii && !x.altiiCelMult && x.mute.empty());

    // Before a start there is only dwm.exe to tell apart. Not known, and the others over the limit: it may be all of it, and that refuses nobody. Under it, they are at most that much
    const auto Inainte = [&](O tot, O dwm, bool mut = false) {
        ClipaPlaca una = Clipa(1000, 50, std::nullopt, std::nullopt, 10), alta = Clipa(2000, tot ? O(50 + *tot) : O(), std::nullopt, std::nullopt, dwm ? O(10 + *dwm) : O());
        if (mut) una.dwm->motoare[0].stiut = false;
        return PlacaInainte(una, alta);
    };
    AERO_CHECK(Este(Inainte(80, 70), 1) && Este(Inainte(130, 70), 6) && !Inainte(80, std::nullopt) && !Inainte(50, std::nullopt) && Este(Inainte(49, std::nullopt), 4.9) && !Inainte(std::nullopt, 70));
    AERO_CHECK(!Inainte(80, 70, true));
    // an engine of dwm.exe that is silent all the time: under the limit the others are at most that much, over it nobody can decide
    for (const bool peste : {false, true}) {
        const TimpiPlaca t0{1000, {{7, 0, 50}, {7, 1, 0}}}, t1{2000, {{7, 0, peste ? 180u : 130u}, {7, 1, 0}}}, d0{1000, {{7, 0, 10}, {7, 1, 0, false}}}, d1{2000, {{7, 0, 80}, {7, 1, 0, false}}};
        const std::optional<double> altii = PlacaInainte({t0, {}, {}, d0}, {t1, {}, {}, d1});
        AERO_CHECK(peste ? !altii : Este(altii, 1));
    }
    Situatie necunoscuta;
    necunoscuta.steag = true;
    necunoscuta.ecran = 5;
    necunoscuta.liberMb = 100000;
    necunoscuta.altiiProcent = 1;
    necunoscuta.placaProcent = Inainte(80, std::nullopt);
    AERO_CHECK(CeImpiedica(necunoscuta) == Piedica::Niciuna);

    // "at most" goes with the figure: dwm.exe not known, or one of its engines silent
    bool celMult = false;
    const ClipaPlaca laInceput = Clipa(1000, 50, std::nullopt, std::nullopt, 10);
    AERO_CHECK(Este(PlacaInainte(laInceput, Clipa(2000, 99, std::nullopt, std::nullopt, std::nullopt), &celMult), 4.9) && celMult);
    AERO_CHECK(Este(PlacaInainte(laInceput, Clipa(2000, 130, std::nullopt, std::nullopt, 80), &celMult), 1) && !celMult);
    AERO_CHECK(!PlacaInainte(laInceput, Clipa(2000, 150, std::nullopt, std::nullopt, std::nullopt), &celMult) && !celMult);  // no figure, so not "at most" either
    // of all the starts the most, whichever it was; and how many of them had no answer
    InaintePorniri toate;
    const auto Adauga = [&toate](std::optional<double> cat, bool m = false) {
        Situatie s;
        s.placaProcent = cat;
        s.placaCelMult = m;
        if (cat) s.dwmProcent = *cat / 2;
        toate.Adauga(s, 4);
    };
    AERO_CHECK(!toate.altii && toate.porniri == 0);
    Adauga(3, true);
    AERO_CHECK(Este(toate.altii, 3) && toate.celMult);
    Adauga(1);
    Adauga(std::nullopt);
    AERO_CHECK(Este(toate.altii, 3) && toate.celMult && toate.porniri == 3 && toate.faraRaspuns == 1);
    AERO_CHECK(Este(toate.dwm, 6));  // the most of them all too, but of one core: 1.5% of four
    Adauga(3);  // as much again, and now for certain
    AERO_CHECK(Este(toate.altii, 3) && !toate.celMult);
    Adauga(3, true);
    AERO_CHECK(!toate.celMult);
    Adauga(4, true);
    AERO_CHECK(Este(toate.altii, 4) && toate.celMult && toate.porniri == 6 && toate.faraRaspuns == 1);

    // the frames' times are not the card's times
    Masurat c;
    DinCadre({40, 10, 20}, {3, 1, 2}, c);
    AERO_CHECK(c.cadruMs == 40 && c.placaMs == 3 && c.cadrePierdute && std::fabs(*c.cadrePierdute - 100.0 / 3) < 1e-9);
    Masurat doarCadre, nimic;
    DinCadre({10}, {}, doarCadre);
    DinCadre({}, {}, nimic);
    AERO_CHECK(doarCadre.cadruMs == 10 && !doarCadre.placaMs && !nimic.cadruMs && !nimic.cadrePierdute && !nimic.placaMs);
}

// The launcher, made up: how many times each scenario was run, and what the n-th run of it says
struct Prefacut {
    std::map<std::wstring, int> rulari;
    std::function<void(const std::wstring&, int, Rulare&)> schimba = [](const std::wstring&, int, Rulare&) {};
    Rulare operator()(const Scenariu& s) {
        const int n = rulari[s.nume]++;
        // no two figures alike, in any scenario: one that is put in another one's place is seen
        const double k = 10.0 * (std::wstring(s.nume) == L"rest" ? 1 : std::wstring(s.nume) == L"use" ? 2 : std::wstring(s.nume) == L"game" ? 3 : 0) + n;
        Rulare r;
        r.startMs = 500 + k;
        r.memorieMb = 100 + k;
        r.varfMb = 200 + n;
        r.nucleu = 4 + k;
        r.procesor = 50 + k;
        r.dwm = 300 + k;
        r.scrieri = 0;
        r.scrisi = 7;
        r.videoMb = 64;
        r.videoWindowsMb = 70;
        r.videoSePotriveste = true;
        r.placaMs = 0.5;
        r.cadruMs = 2;
        r.cadrePierdute = 0.25;
        r.placaAltii = 6;
        r.placaDwm = 8;
        schimba(s.nume, n, r);
        return r;
    }
};
const std::vector<Scenariu> kToate{std::begin(kScenarii), std::end(kScenarii)};
NivelMasurat Nivel(Prefacut& p, Piedica* opreste = nullptr) {
    Piedica x = Piedica::Niciuna;
    const NivelMasurat n = MasoaraNivel("classic", kFullHd, kToate, std::ref(p), &x);
    if (opreste) *opreste = x;
    return n;
}

void TestRulari() {
    Prefacut p;
    NivelMasurat n = Nivel(p);
    AERO_CHECK(p.rulari[L"start"] == 3 && p.rulari[L"rest"] == 3 && p.rulari[L"use"] == 3 && p.rulari[L"game"] == 3);
    AERO_CHECK(n.stabil && n.picate.empty() && Este(n.start, 501, 500, 502) && Este(n.memRepaus, 111, 110, 112) && Este(n.memFolosit, 121, 120, 122) && Este(n.memVarf, 201, 200, 202));
    AERO_CHECK(Este(n.nucleuRepaus, 15, 14, 16) && Este(n.nucleuFolosit, 25, 24, 26) && Este(n.nucleuJoc, 35, 34, 36));
    AERO_CHECK(Este(n.procRepaus, 61, 60, 62) && Este(n.procFolosit, 71, 70, 72) && Este(n.procJoc, 81, 80, 82));
    AERO_CHECK(Este(n.video, 64, 64, 64) && Este(n.videoWindows, 70, 70, 70) && Este(n.placa, 0.5, 0.5, 0.5) && Este(n.cadru, 2, 2, 2) && Este(n.cadrePierdute, 0.25, 0.25, 0.25) &&
               Este(n.placaAltii, 6, 6, 6) && Este(n.placaDwm, 8, 8, 8) && Este(n.scrieri, 0, 0, 0) && Este(n.scrisi, 7, 7, 7) && n.software == std::optional(false) && n.cuVecini == std::optional(true));
    // somebody beside it: over 2% in one of the three is enough. Never when the processor draws; and when nobody knows, that is what is said
    for (const auto& [altii, software, vecini] :
         std::vector<std::tuple<std::optional<double>, bool, std::optional<bool>>>{{2, false, false}, {2.1, false, true}, {50, true, false}, {std::nullopt, true, false}, {std::nullopt, false, std::nullopt}}) {
        p = {};
        p.schimba = [a = altii, s2 = software](const std::wstring& s, int i, Rulare& r) {
            if (s != L"use") return;
            r.software = s2;
            r.placaAltii = i == 1 ? a : 0;
        };
        n = Nivel(p);
        AERO_CHECK(n.software == std::optional(software) && n.cuVecini == vecini && n.placaAltii.cifra.has_value() == altii.has_value());
    }
    // or somebody who keeps the processor busy meanwhile, 10% of it or more, in one of the three: whoever draws
    for (const bool software : {false, true})
        for (const double altii : {9.9, 10.0}) {
            p = {};
            p.schimba = [altii, software](const std::wstring& s, int i, Rulare& r) {
                r.software = software;
                r.placaAltii = 0;
                if (s == L"use") r.procesorAltii = i == 1 ? altii : 1;
            };
            n = Nivel(p);
            AERO_CHECK(Este(n.procesorAltii, 1, 1, altii) && n.cuVecini == std::optional(altii >= 10));
        }
    // "at most", in one of the three runs: under 2% there is still nobody beside it, over it nobody can decide; "at least" goes to dwm.exe's figure and to no other
    for (const double altii : {1.5, 6.0}) {
        p = {};
        p.schimba = [altii](const std::wstring& s, int i, Rulare& r) {
            r.placaAltii = altii;
            r.altiiCelMult = s == L"use" && i == 1;
            r.dwmCelPutin = s == L"use" && i == 2;
        };
        n = Nivel(p);
        AERO_CHECK(n.altiiCelMult && n.dwmCelPutin && n.cuVecini == (altii < 2 ? std::optional(false) : std::nullopt));
    }

    // Off the screen there is no window: only its start and the video memory that was counted are figures of the launcher. Of all the others none is, whatever was read, and
    // nothing is missing from the report for it
    p = {};
    Piedica niciuna = Piedica::Niciuna;
    n = MasoaraNivel("modern", k4K, kToate, std::ref(p), &niciuna);
    for (const Cifra* c : {&n.cadru, &n.cadrePierdute, &n.dwmRepaus, &n.dwmFolosit, &n.dwmJoc, &n.memRepaus, &n.memFolosit, &n.memVarf, &n.nucleuRepaus, &n.nucleuFolosit, &n.nucleuJoc, &n.procRepaus,
                           &n.procFolosit, &n.procJoc, &n.placa})
        AERO_CHECK(!c->cifra && c->deCe == DeCe::InAfara);
    AERO_CHECK(n.stabil && n.picate.empty() && !n.acoperita && Este(n.start, 501, 500, 502) && Este(n.video, 64, 64, 64) && Este(n.placaDwm, 8, 8, 8) && Este(n.scrieri, 0, 0, 0));
    Raport inAfara;
    inAfara.niveluri = {n};
    AERO_CHECK(AreToateCifrele(inAfara) && n.varfulRularilor.value_or(0) > 0);
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use" && i == 1) r.picata = "exit_code";
    };
    inAfara.niveluri = {MasoaraNivel("modern", k4K, kToate, std::ref(p), &niciuna)};
    AERO_CHECK(!AreToateCifrele(inAfara) && !inAfara.niveluri[0].varfulRularilor);
    // Under somebody else's window, in one of the three runs of one scenario: the same ones of that scenario, and of no other
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) { r.acoperita = s == L"use" && i == 1; };
    n = Nivel(p);
    for (const Cifra* c : {&n.cadru, &n.cadrePierdute, &n.dwmFolosit}) AERO_CHECK(!c->cifra && c->deCe == DeCe::Acoperita);
    AERO_CHECK(n.acoperita && n.stabil && n.picate.empty() && n.dwmRepaus.cifra && n.dwmJoc.cifra && Este(n.placa, 0.5, 0.5, 0.5) && Este(n.memFolosit, 121, 120, 122));
    // Only while it starts: that scenario has none of those figures, so none is lost, and nobody is told that one is
    p = {};
    p.schimba = [](const std::wstring& s, int, Rulare& r) { r.acoperita = s == L"start"; };
    n = Nivel(p);
    for (const Cifra* c : {&n.start, &n.cadru, &n.cadrePierdute, &n.dwmRepaus, &n.dwmFolosit, &n.dwmJoc}) AERO_CHECK(c->cifra.has_value());
    AERO_CHECK(!n.acoperita && n.stabil && n.picate.empty());

    // the peak is the biggest of the four scenarios, round by round
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use") r.varfMb = std::vector<double>{300, 150, 320}[static_cast<std::size_t>(i)];
    };
    AERO_CHECK(Este(Nivel(p).memVarf, 300, 201, 320));

    // more than 10% apart: once more, and the second three are the ones that count
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use") r.memorieMb = i == 1 ? 150 : i < 3 ? 100 : 90;
    };
    n = Nivel(p);
    AERO_CHECK(p.rulari[L"use"] == 6 && p.rulari[L"rest"] == 3 && n.stabil && Este(n.memFolosit, 90, 90, 90));
    // still apart: not a figure, and only that scenario
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use") r.memorieMb = i % 3 == 1 ? 150 : 100;
    };
    n = Nivel(p);
    AERO_CHECK(p.rulari[L"use"] == 6 && !n.stabil && !n.memFolosit.cifra && n.memFolosit.deCe == DeCe::Instabil && !n.cadru.cifra && n.memRepaus.cifra && !n.memVarf.cifra &&
               n.memVarf.deCe == DeCe::Instabil && n.picate.empty() && !n.software && !n.cuVecini);

    // a run that says nothing ends its scenario, not the others
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use" && i == 1) r.picata = "exit_code";
    };
    n = Nivel(p);
    AERO_CHECK(p.rulari[L"use"] == 2 && p.rulari[L"game"] == 3 && n.picate == std::vector<std::string>{"run_use_exit_code"} && n.stabil && !n.memFolosit.cifra &&
               n.memFolosit.deCe == DeCe::Nemasurat && !n.memVarf.cifra && n.memRepaus.cifra);
    // its memory could not be read, or its peak, or the peak is under the memory: the run has failed with that reason, and there is no figure. Never 0
    struct Necitit {
        std::optional<double> memorie, varf;
        const char* deCe;
    };
    for (const Necitit& x : {Necitit{std::nullopt, 200, "memory_not_read"}, Necitit{100, std::nullopt, "peak_not_read"}, Necitit{100, 60, "peak_below_memory"}, Necitit{100, 0, "peak_below_memory"},
                             Necitit{0, 200, "peak_below_memory"}}) {
        p = {};
        p.schimba = [&x](const std::wstring& s, int i, Rulare& r) {
            if (s != L"rest" || i != 2) return;
            r.memorieMb = x.memorie;
            r.varfMb = x.varf;
        };
        n = Nivel(p);
        AERO_CHECK(n.picate == std::vector<std::string>{std::string("run_rest_") + x.deCe} && !n.memRepaus.cifra && n.memRepaus.deCe == DeCe::Nemasurat && !n.memVarf.cifra && n.memFolosit.cifra);
    }
    // one figure missing in one of the runs: only that figure is missing
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use" && i == 2) r.placaMs.reset();
    };
    n = Nivel(p);
    AERO_CHECK(!n.placa.cifra && n.placa.deCe == DeCe::Nemasurat && n.cadru.cifra && n.picate.empty());
    // what dwm.exe used, for each of the three; unknown in one run = not known, and nothing fails for it
    AERO_CHECK(Este(n.dwmRepaus, 311, 310, 312) && Este(n.dwmFolosit, 321, 320, 322) && Este(n.dwmJoc, 331, 330, 332));
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use" && i == 1) r.dwm.reset();
    };
    n = Nivel(p);
    AERO_CHECK(!n.dwmFolosit.cifra && n.dwmFolosit.deCe == DeCe::Nemasurat && n.dwmRepaus.cifra && n.nucleuFolosit.cifra && n.stabil && n.picate.empty());

    // it wrote while nobody touched it, once in the three; written while it was used is no fault
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"rest" && i == 2) r.scrieri = 1;
        if (s == L"use") r.scrieri = 9;
    };
    n = Nivel(p);
    AERO_CHECK(n.picate == std::vector<std::string>{"idle_writes"} && Este(n.scrieri, 0, 0, 1));
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"use" && i == 0) r.videoSePotriveste = false;
    };
    n = Nivel(p);
    AERO_CHECK(n.picate == std::vector<std::string>{"video_memory"} && n.video.cifra && n.videoWindows.cifra);  // both are still said

    // the PC is not free any more: everything ends there
    p = {};
    p.schimba = [](const std::wstring& s, int i, Rulare& r) {
        if (s == L"rest" && i == 1) r.opreste = Piedica::Joc;
    };
    Piedica opreste = Piedica::Niciuna;
    Nivel(p, &opreste);
    AERO_CHECK(opreste == Piedica::Joc && p.rulari[L"rest"] == 2 && p.rulari[L"use"] == 0);
}

void TestFrecventa() {
    const Frecventa f = AlegeFrecventa({3600, 3610, 3590, 3605, 3601});
    AERO_CHECK(f.mhz == 3601 && f.deCe.empty() && AlegeFrecventa({1000, 1020, 1000, 1000, 1010}).mhz == 1000);  // exactly 2%
    const Frecventa g = AlegeFrecventa({3600, 3610, 3590, 3605, 3700});
    AERO_CHECK(!g.mhz && g.deCe == "the five probes differ by 3.1%");
    AERO_CHECK(!AlegeFrecventa({3600, 3600, 3600, 3600}).mhz && !AlegeFrecventa({}).mhz && !AlegeFrecventa({0, 0, 0, 0, 0}).mhz);

    // Two chains of other instructions, 3 cycles and 1: they say the same only if both numbers of cycles are right. Tried a few times, because the processor
    // may change its pace between them; a wrong number of cycles is wrong by a third at the least, every time
    const DWORD_PTR inainte = SetThreadAffinityMask(GetCurrentThread(), 1);
    ProbaFrecventa();
    double a = 0, b = 0;
    bool egale = false;
    for (int i = 0; i < 20 && !egale; ++i) {
        a = ProbaFrecventa();
        b = ProbaFrecventa(true);
        egale = a > 100 && b > 100 && std::fabs(a - b) <= b * 0.03;
    }
    if (inainte) SetThreadAffinityMask(GetCurrentThread(), inainte);
    if (!egale) std::printf("  the two chains: %.0f and %.0f MHz\n", a, b);
    AERO_CHECK(egale);
}

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring s(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    return s.substr(0, s.find_last_of(L'\\'));
}

void TestDisc() {
    const std::wstring d = DosarExe() + L"\\teste_cerinte";
    std::string e;
    fs::Reseteaza();
    AERO_CHECK(fs::PermiteDosar(d) && fs::StergeArbore(d, &e) && fs::CreeazaDosare(d + L"\\data\\cerinte\\use", &e) && fs::CreeazaDosare(d + L"\\data2", &e));
    const auto Pune = [&](const wchar_t* nume, std::size_t octeti) {
        const std::string b(octeti, 'x');
        return fs::ScrieFisier(d + nume, b.data(), b.size(), &e);
    };
    AERO_CHECK(Pune(L"\\a.exe", 5000) && Pune(L"\\data2\\b", 100000) && Pune(L"\\data\\library.json", 7000) && Pune(L"\\data\\cerinte\\use\\c", 3000));
    const std::optional<Spatiu> tot = SpatiulDosarului(d, L""), fara = SpatiulDosarului(d, d + L"\\data");
    AERO_CHECK(tot && fara && tot->marime == 115000 && fara->marime == 105000);  // data2 is not in data
    AERO_CHECK(tot && fara && fara->peDisc >= fara->marime && fara->peDisc < fara->marime + 2 * 65536 && tot->peDisc > fara->peDisc);
    AERO_CHECK(!SpatiulDosarului(d + L"\\nothing", L""));  // not there: not 0
    // a folder that Windows does not let be read, somewhere below: what is left is not the size
    const std::wstring inchis = d + L"\\data2\\closed";
    AERO_CHECK(fs::CreeazaDosare(inchis, &e) && SpatiulDosarului(d, L"").value_or(Spatiu{}).marime == 115000);
    ACL nimeni{};
    SECURITY_DESCRIPTOR sd{};
    AERO_CHECK(InitializeAcl(&nimeni, sizeof nimeni, ACL_REVISION) && InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) && SetSecurityDescriptorDacl(&sd, TRUE, &nimeni, FALSE) &&
               SetFileSecurityW(inchis.c_str(), DACL_SECURITY_INFORMATION, &sd));
    AERO_CHECK(!SpatiulDosarului(d, L"") && SpatiulDosarului(d, d + L"\\data2").has_value());
    AERO_CHECK(SetSecurityDescriptorDacl(&sd, TRUE, nullptr, FALSE) && SetFileSecurityW(inchis.c_str(), DACL_SECURITY_INFORMATION, &sd) && SpatiulDosarului(d, L"").has_value());
    // a file that is listed and cannot be asked how much room it takes: its name ends in a dot, which Windows leaves out when it is opened in the usual way
    const std::wstring ciudat = L"\\\\?\\" + d + L"\\data2\\strange.";
    const HANDLE h = CreateFileW(ciudat.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    AERO_CHECK(h != INVALID_HANDLE_VALUE && CloseHandle(h) && !SpatiulDosarului(d, L"") && SpatiulDosarului(d, d + L"\\data2").has_value());
    AERO_CHECK(DeleteFileW(ciudat.c_str()) && SpatiulDosarului(d, L"").has_value());

    // only data\cerinte\ goes, with everything in it
    Locuri loc;
    loc.dosarExe = d;
    loc.date = d + L"\\data";
    const auto Exista = [&](const wchar_t* c) { return GetFileAttributesW((d + c).c_str()) != INVALID_FILE_ATTRIBUTES; };
    AERO_CHECK(DateleLaLocul(loc) && StergeCerinte(loc, &e) && !Exista(L"\\data\\cerinte") && Exista(L"\\data\\library.json") && Exista(L"\\a.exe"));
    AERO_CHECK(DateleLaLocul(loc) && StergeCerinte(loc, &e));  // there is none: fine
    AERO_CHECK(Pune(L"\\data\\cerinte", 5) && !StergeCerinte(loc, &e) && Exista(L"\\data\\cerinte") && !DateleLaLocul(loc));  // a file with that name is not ours
    AERO_CHECK(fs::StergeArbore(d, &e));
    fs::Reseteaza();
}

Raport Bun() {
    Raport r;
    r.eticheta = "V0.0 Build 0";
    r.exeSha256 = std::string(64, '1');
    r.copiiNumarati = true;
    r.arch = "x64";
    r.rol = "minimum";
    r.os = "Windows 7 SP1 (6.1.7601)";
    r.motor = "Direct3D 11";
    r.nivelD3D = 0xb000;
    r.memoriePlacaMb = 2048;
    r.memorieInstalataMb = 4096;
    r.frecventa.mhz = 3600.4;
    r.instalat = Spatiu{3 << 20, 4 << 20};
    r.date = Spatiu{1 << 19, 1 << 20};
    r.inainte = {1.5, false, 12, 0};
    r.secunde = 2 * SecundePeNivel();
    Prefacut p;
    r.niveluri.push_back(Nivel(p));
    r.niveluri.push_back(r.niveluri[0]);
    r.niveluri[1].nume = "modern";
    r.niveluri[1].sarit = "no_video_card";
    return r;
}
// a field of the report; one that is missing is never what is expected
const json::Valoare* Drum(const json::Valoare& v, std::initializer_list<const char*> chei) {
    const json::Valoare* x = &v;
    for (const char* c : chei) x = x ? x->Cauta(c) : nullptr;
    return x;
}
double Real(const json::Valoare& v, std::initializer_list<const char*> chei) {
    const json::Valoare* x = Drum(v, chei);
    return x && x->EsteNumar() ? x->CaReal() : -1;
}
std::string Scris(const json::Valoare& v, std::initializer_list<const char*> chei) {
    const json::Valoare* x = Drum(v, chei);
    return x && x->EsteText() ? x->CaText() : std::string("(none)");
}
bool Nul(const json::Valoare& v, std::initializer_list<const char*> chei) {
    const json::Valoare* x = Drum(v, chei);
    return x && x->EsteNul();
}
bool Spune(const json::Valoare& v, const char* cheie, bool da) {
    const json::Valoare* x = v.Cauta(cheie);
    return x && x->EsteBool() && x->CaBool() == da;
}
std::string Rand(const std::string& text, std::size_t care) {
    std::size_t p = 0;
    for (; care > 0 && p != std::string::npos; --care) p = text.find("\r\n", p) + 2;
    return text.substr(p, text.find("\r\n", p) - p);
}

void TestRaport() {
    AERO_CHECK(SecundePeNivel() == 405);  // 3 x (5 + 90 + 20 + 20) s
    // From which second on the processor is counted, for each: at rest once the start is over (the first minute is not rest); in use after the half that is
    // drawn as fast as it can be, and one second more; beside a game after its first five. Written twice on purpose: changing it changes every figure
    const auto Asa = [](const Scenariu& s, const wchar_t* nume, unsigned secunde, unsigned dela) { return std::wstring(s.nume) == nume && s.secunde == secunde && s.dela == dela; };
    AERO_CHECK(kToate.size() == 4 && Asa(kToate[0], L"start", 5, 0) && Asa(kToate[1], L"rest", 90, 60) && Asa(kToate[2], L"use", 20, 11) && Asa(kToate[3], L"game", 20, 5) && kRulari == 3);

    Raport r = Bun();
    AERO_CHECK(EBun(r) && CodIesire(r) == 0);
    json::Valoare v;
    AERO_CHECK(json::Parseaza(InJson(r), v));
    AERO_CHECK(Scris(v, {"schema"}) == "aero-requirements-1" && Spune(v, "ok", true) && Scris(v, {"feature_level"}) == "11_0" && Scris(v, {"children"}) == "counted" && !v.Cauta("why"));
    AERO_CHECK(Real(v, {"processor_mhz_measured"}) == 3600);
    const auto NivelulDin = [](const json::Valoare& raport, std::size_t i) {
        const json::Valoare* l = raport.Cauta("levels");
        return l && l->EsteLista() && i < l->Marime() ? (*l)[i] : json::Valoare();
    };
    const json::Valoare clasic = NivelulDin(v, 0), modern = NivelulDin(v, 1);
    AERO_CHECK(Real(clasic, {"memory_mb", "peak", "median"}) == 201 && Real(clasic, {"memory_mb", "peak", "min"}) == 200 && Real(clasic, {"memory_mb", "peak", "max"}) == 202);
    // every figure in the field with its name
    AERO_CHECK(Real(clasic, {"start_ms", "median"}) == 501 && Real(clasic, {"memory_mb", "rest", "median"}) == 111 && Real(clasic, {"memory_mb", "use", "median"}) == 121);
    AERO_CHECK(Real(clasic, {"processor_core_pct", "rest", "median"}) == 15 && Real(clasic, {"processor_core_pct", "use", "median"}) == 25 && Real(clasic, {"processor_core_pct", "game", "median"}) == 35);
    AERO_CHECK(Real(clasic, {"processor_pct", "rest", "median"}) == 61 && Real(clasic, {"processor_pct", "use", "median"}) == 71 && Real(clasic, {"processor_pct", "game", "median"}) == 81);
    AERO_CHECK(Real(clasic, {"video_memory_mb", "counted", "median"}) == 64 && Real(clasic, {"video_memory_mb", "dxgi", "median"}) == 70 && Real(clasic, {"gpu_ms_p95", "median"}) == 0.5 &&
               Real(clasic, {"frame_ms_p95", "median"}) == 2 && Real(clasic, {"frames_lost_pct", "median"}) == 0.25 && Real(clasic, {"video_card_others_pct", "median"}) == 6 &&
               Real(clasic, {"video_card_dwm_pct", "median"}) == 8);
    // beside whom, and who drew them
    AERO_CHECK(Spune(clasic, "neighbours", true) && Scris(clasic, {"frames_drawn_by"}) == "video_card" && Text(r).find("\r\n  cadre: le deseneaza placa video; din placa, in timpul lor: altii 6.0%, dwm 8.0%; cu vecini, nu pe site\r\n") != std::string::npos);
    Raport procesor = r;
    procesor.niveluri[0].software = true;
    procesor.niveluri[0].cuVecini = false;
    procesor.niveluri[0].placaAltii = procesor.niveluri[0].placaDwm = {};
    json::Valoare alProcesorului;
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Spune(NivelulDin(alProcesorului, 0), "neighbours", false) && Scris(NivelulDin(alProcesorului, 0), {"frames_drawn_by"}) == "processor" &&
               Text(procesor).find("\r\n  cadre: le deseneaza procesorul; din placa, in timpul lor: altii nu se stie, dwm nu se stie\r\n") != std::string::npos);
    AERO_CHECK(Scris(NivelulDin(alProcesorului, 0), {"processor_others_pct", "why"}) == "not_measured");
    procesor.niveluri[0].procesorAltii.cifra = cifre::Rezumat{3, 2, 40.01};  // the frames were timed on a busy processor
    procesor.niveluri[0].cuVecini = true;
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Real(NivelulDin(alProcesorului, 0), {"processor_others_pct", "max"}) == 40.1 &&
               Text(procesor).find("altii nu se stie, dwm nu se stie; cu vecini (procesorul: 41%), nu pe site\r\n") != std::string::npos);
    procesor.niveluri[0].software.reset();  // "use" said nothing: then there are no frames to speak of
    procesor.niveluri[0].cuVecini.reset();
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Nul(NivelulDin(alProcesorului, 0), {"frames_drawn_by", "value"}) && Text(procesor).find("cadre:") == std::string::npos);
    AERO_CHECK(Nul(NivelulDin(alProcesorului, 0), {"neighbours", "value"}) && Scris(NivelulDin(alProcesorului, 0), {"neighbours", "why"}) == "not_measured" &&
               Scris(modern, {"neighbours", "why"}) == "skipped" && Scris(modern, {"frames_drawn_by", "why"}) == "skipped");  // yes, no, or nobody knows
    // the card before the start: a figure, or that it is not known, in both
    AERO_CHECK(Real(v, {"video_card_before_pct"}) == 1.5 && Text(r).find("inainte de pornire") == std::string::npos);
    AERO_CHECK(Spune(v, "video_card_before_at_most", false) && Real(v, {"video_card_before_unknown_starts"}) == 0);
    procesor.inainte = {std::nullopt, false, 12, 12};
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Scris(alProcesorului, {"video_card_before_pct", "why"}) == "not_measured" &&
               Text(procesor).find("\r\nCat lucra placa video pentru altii inainte de pornire: nu se stie.\r\n") != std::string::npos);
    // ... known before some of the starts, and at most that much
    AERO_CHECK(Scris(alProcesorului, {"dwm_before_core_pct", "why"}) == "not_measured");
    procesor.inainte = {2.41, true, 12, 3, 30.001};  // the most there was: not less than it was
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Real(alProcesorului, {"video_card_before_pct"}) == 2.5 && Real(alProcesorului, {"dwm_before_core_pct"}) == 30.01 && Spune(alProcesorului, "video_card_before_at_most", true) &&
               Real(alProcesorului, {"video_card_before_unknown_starts"}) == 3 &&
               Text(procesor).find("\r\nCat lucra placa video pentru altii inainte de pornire: la 3 din 12 porniri nu se stie.\r\n") != std::string::npos);
    // what refused a start while the launcher ran is not what the card did before it
    procesor.oprit = Piedica::PlacaOcupata;
    procesor.situatie.placaProcent = 47;
    procesor.situatie.placaLimita = kPlacaInTimpul;
    AERO_CHECK(json::Parseaza(InJson(procesor), alProcesorului) && Real(alProcesorului, {"video_card_before_pct"}) == 2.5 && Text(procesor).find("o foloseste 47% din timp (limita 10%)") != std::string::npos);
    // engines that say nothing: named once, at the top, and "at least" and "at most" beside the figures. In the report each in its own field
    AERO_CHECK(Spune(clasic, "video_card_others_at_most", false) && Spune(clasic, "video_card_dwm_at_least", false) && v.Cauta("silent_engines") && v.Cauta("silent_engines")->Marime() == 0 &&
               Text(r).find("Motoare") == std::string::npos);
    Raport cuMute = r;
    cuMute.mute = {{"dwm.exe", 1, 3, "VideoDecode"}, {"dwm.exe", 1, 5, ""}, {"launcher", 2, 0, "3D"}};
    cuMute.niveluri[0].altiiCelMult = cuMute.niveluri[0].dwmCelPutin = true;
    cuMute.niveluri[0].cuVecini.reset();
    json::Valoare alMutelor;
    AERO_CHECK(json::Parseaza(InJson(cuMute), alMutelor));
    const json::Valoare* const lista = alMutelor.Cauta("silent_engines");
    AERO_CHECK(lista && lista->Marime() == 3 && Scris((*lista)[0], {"program"}) == "dwm.exe" && Real((*lista)[0], {"card"}) == 1 && Real((*lista)[0], {"engine"}) == 3 &&
               Scris((*lista)[0], {"kind"}) == "VideoDecode" && Scris((*lista)[1], {"kind", "why"}) == "not_measured" && Real((*lista)[2], {"card"}) == 2);
    const json::Valoare nivelulLor = NivelulDin(alMutelor, 0);
    AERO_CHECK(Spune(nivelulLor, "video_card_others_at_most", true) && Spune(nivelulLor, "video_card_dwm_at_least", true) && Nul(nivelulLor, {"neighbours", "value"}) &&
               Scris(nivelulLor, {"neighbours", "why"}) == "cannot_be_decided");
    const std::string alLor = Text(cuMute);
    const std::size_t randul = alLor.find("\r\nMotoare ale placii video de care Windows nu spune: 3 VideoDecode: dwm.exe; 5: dwm.exe; placa 2 0 3D: launcher\r\n");
    AERO_CHECK(randul != std::string::npos && randul < alLor.find("classic 1920x1080") && alLor.find("Motoare", randul + 10) == std::string::npos &&
               alLor.find("altii cel mult 6.0%, dwm cel putin 8.0%; vecini: nu se poate hotari\r\n") != std::string::npos);
    // two engines silent for all three: each once, with its programs, and nothing is cut. Many more than have room: they are counted
    const auto Motoarele = [&](int cate) {
        cuMute.mute.clear();
        for (const char* program : {"dwm.exe", "launcher", "game"})
            for (int i = 0; i < cate; ++i) cuMute.mute.push_back({program, 1, static_cast<std::uint32_t>(3 + i), i == 0 && std::string(program) == "dwm.exe" ? "" : "VideoDecode"});
        const std::string t2 = Text(cuMute);
        const std::size_t a = t2.find("Motoare ale");
        return t2.substr(a, t2.find("\r\n", a) - a);
    };
    AERO_CHECK(Motoarele(2) == "Motoare ale placii video de care Windows nu spune: 3 VideoDecode: dwm.exe, launcher, joc; 4 VideoDecode: dwm.exe, launcher, joc");
    AERO_CHECK(Motoarele(9) == "Motoare ale placii video de care Windows nu spune: 3 VideoDecode: dwm.exe, launcher, joc; 4 VideoDecode: dwm.exe, launcher, joc; +7, in raport");
    // over the limit nobody can decide either: no figure of the others, and it says so
    Raport nehotarat = cuMute;
    nehotarat.niveluri[0].altiiCelMult = false;
    nehotarat.niveluri[0].altiiNehotarati = true;
    nehotarat.niveluri[0].placaAltii = {};
    AERO_CHECK(json::Parseaza(InJson(nehotarat), alMutelor) && Scris(NivelulDin(alMutelor, 0), {"neighbours", "why"}) == "cannot_be_decided" &&
               Scris(NivelulDin(alMutelor, 0), {"video_card_others_pct", "why"}) == "not_measured" &&
               Text(nehotarat).find("altii nu se stie, dwm cel putin 8.0%; vecini: nu se poate hotari\r\n") != std::string::npos);
    // nothing lost is 0, not "-0"
    Raport nimicPierdut = r;
    nimicPierdut.niveluri[0].cadrePierdute.cifra = cifre::Rezumat{0, 0, 0};
    AERO_CHECK(InJson(nimicPierdut).find("-0") == std::string::npos && json::Parseaza(InJson(nimicPierdut), alProcesorului) && Real(NivelulDin(alProcesorului, 0), {"frames_lost_pct", "max"}) == 0);
    nimicPierdut.niveluri[0].cadrePierdute.cifra = cifre::Rezumat{-0.0001, -0.0001, -0.0001};  // nor is what is rounded to it
    AERO_CHECK(InJson(nimicPierdut).find("-0") == std::string::npos);
    AERO_CHECK(Real(clasic, {"idle_writes", "median"}) == 0 && Real(clasic, {"idle_writes_bytes", "median"}) == 7);
    AERO_CHECK(Real(v, {"video_memory_card_mb"}) == 2048 && Real(v, {"memory_installed_mb"}) == 4096 && Real(clasic, {"width"}) == 1920 && Real(clasic, {"height"}) == 1080 &&
               Spune(clasic, "offscreen", false) && Spune(clasic, "stable", true));
    Raport mare = r;
    mare.niveluri[0].marime = k4K;
    json::Valoare vm;
    AERO_CHECK(json::Parseaza(InJson(mare), vm) && Real(NivelulDin(vm, 0), {"width"}) == 3840 && Real(NivelulDin(vm, 0), {"height"}) == 2160 && Spune(NivelulDin(vm, 0), "offscreen", true));
    AERO_CHECK(Real(clasic, {"dwm_core_pct", "rest", "median"}) == 311 && Real(clasic, {"dwm_core_pct", "use", "min"}) == 320 && Real(clasic, {"dwm_core_pct", "game", "max"}) == 332 &&
               Nul(modern, {"dwm_core_pct", "use", "value"}) && Scris(modern, {"dwm_core_pct", "use", "why"}) == "skipped" && !clasic.Cauta("dwm_cpu"));
    // off the screen: what its video memory has not in it is said beside it. Under another window: said on the level too
    AERO_CHECK(Spune(NivelulDin(vm, 0), "video_memory_without_window_images", true) && Spune(clasic, "video_memory_without_window_images", false) && Spune(clasic, "covered", false));
    mare.niveluri[0].cadru = mare.niveluri[0].dwmFolosit = {std::nullopt, DeCe::InAfara};
    std::string alMare = Text(mare);
    AERO_CHECK(alMare.find("\r\nclassic 3840x2160 (in afara ecranului): pornire 501 ms, video 64 MB\r\n"
                           "  video: fara imaginile ferestrei; restul: nemasurat, nu e o fereastra pe ecran\r\n") != std::string::npos);
    // its peak is no figure of a window, but so much must be free, twice, before the next time all the same
    mare.niveluri[0].memVarf = {std::nullopt, DeCe::InAfara};
    mare.niveluri[0].varfulRularilor = 363.04;
    AERO_CHECK(Este(VarfulDinRaport(InJson(mare)), 363.1) && json::Parseaza(InJson(mare), vm) && Scris(NivelulDin(vm, 0), {"memory_mb", "peak", "why"}) == "offscreen");
    Raport acoperit = r;
    acoperit.niveluri[0].acoperita = true;
    acoperit.niveluri[0].cadru = acoperit.niveluri[0].dwmFolosit = {std::nullopt, DeCe::Acoperita};
    AERO_CHECK(json::Parseaza(InJson(acoperit), vm) && Spune(NivelulDin(vm, 0), "covered", true) && Scris(NivelulDin(vm, 0), {"frame_ms_p95", "why"}) == "covered" &&
               Text(acoperit).find("\r\n  fereastra altui program statea peste launcher: cadrul si dwm, nemasurat\r\n") != std::string::npos && Text(r).find("altui program") == std::string::npos);
    // the run in a window that is no level; why there is none; nothing at all when nobody asked for it
    AERO_CHECK(!v.Cauta("window_probe") && Text(r).find("Proba") == std::string::npos);
    Raport cuProba = r;
    cuProba.proba = ProbaFereastra{"modern", 40.24, 47.41, "", 366.42, 5.251};  // one run: each of them is the biggest one too, and none is written less than it was
    AERO_CHECK(json::Parseaza(InJson(cuProba), vm) && Scris(vm, {"window_probe", "level"}) == "modern" && Real(vm, {"window_probe", "width"}) == 2560 && Real(vm, {"window_probe", "height"}) == 1440 &&
               Real(vm, {"window_probe", "counted"}) == 40.3 && Real(vm, {"window_probe", "dxgi"}) == 47.5 && Real(vm, {"window_probe", "memory_peak_mb"}) == 366.5 &&
               Real(vm, {"window_probe", "processor_core_pct"}) == 5.26 && EBun(cuProba));
    std::string alProbei = Text(cuProba);
    alProbei = alProbei.substr((std::min)(alProbei.find("Proba, nu e nivel: "), alProbei.size()));
    alProbei = alProbei.substr(0, alProbei.find('\r'));
    AERO_CHECK(alProbei == "Proba, nu e nivel: fereastra 2560x1440, modern: video 40.3 MB numarat, 47.5 MB dupa Windows, varf 367 MB, CPU 5.3% dintr-un nucleu");
    cuProba.proba = ProbaFereastra{"modern", 40, 47, ""};
    AERO_CHECK(json::Parseaza(InJson(cuProba), vm) && Scris(vm, {"window_probe", "memory_peak_mb", "why"}) == "not_measured" && Scris(vm, {"window_probe", "processor_core_pct", "why"}) == "not_measured" &&
               Text(cuProba).find(" MB dupa Windows, varful nu se stie, CPU nu se stie\r\n") != std::string::npos);
    cuProba.proba = ProbaFereastra{"modern", std::nullopt, std::nullopt, "small_screen"};
    AERO_CHECK(json::Parseaza(InJson(cuProba), vm) && Nul(vm, {"window_probe", "value"}) && Scris(vm, {"window_probe", "why"}) == "small_screen" && EBun(cuProba) && CodIesire(cuProba) == 0 &&
               Text(cuProba).find("\r\nProba in fereastra 2560x1440: nemasurat (ecranul e mai mic)\r\n") != std::string::npos);
    // the card's memory as a program of 32 bits is told of it
    AERO_CHECK(!PlacaCelPutin(16061, 8) && PlacaCelPutin(3072, 4) && !PlacaCelPutin(3071, 4) && Spune(v, "video_memory_card_at_least", false));
    Raport celPutin = r;
    celPutin.memoriePlacaMb = 3072;
    celPutin.placaCelPutin = true;
    AERO_CHECK(json::Parseaza(InJson(celPutin), vm) && Spune(vm, "video_memory_card_at_least", true) && Text(celPutin).find(" | placa cel putin 3072 MB | ") != std::string::npos);
    AERO_CHECK(InJson(r).find("cold") == std::string::npos);  // a tool that has just read the exe cannot say what a cold start takes
    AERO_CHECK(Scris(modern, {"skipped"}) == "no_video_card" && Nul(modern, {"memory_mb", "use", "value"}) && Scris(modern, {"memory_mb", "use", "why"}) == "skipped");
    AERO_CHECK(Real(v, {"disk_mb", "installed"}) == 3 && Real(v, {"disk_mb", "installed_on_disk"}) == 4 && Real(v, {"disk_mb", "data"}) == 0.5 && Real(v, {"disk_mb", "data_on_disk"}) == 1 &&
               Scris(v, {"disk_mb", "update_peak", "why"}) == "not_measured");
    Raport faraDisc = r;  // the folder could not be read to its end
    faraDisc.instalat.reset();
    AERO_CHECK(json::Parseaza(InJson(faraDisc), vm) && Nul(vm, {"disk_mb", "installed", "value"}) && Scris(vm, {"disk_mb", "installed_on_disk", "why"}) == "not_measured" &&
               Real(vm, {"disk_mb", "data"}) == 0.5 && Text(faraDisc).find("Pe disc: programul nemasurat, datele 1.0 MB") != std::string::npos);
    AERO_CHECK(Este(VarfulDinRaport(InJson(r)), 202) && !VarfulDinRaport("") && !VarfulDinRaport("{}") && !VarfulDinRaport("{\"levels\":[{}]}"));

    // the biggest one is written upwards, the median as it is nearest: 400.04 MB is not 400.0
    Raport putin = r;
    putin.niveluri[0].memVarf.cifra = cifre::Rezumat{400.04, 400.04, 400.04};
    putin.instalat->marime = (50u << 20) + 4000;  // 50.0038 MB
    AERO_CHECK(json::Parseaza(InJson(putin), v) && Real(NivelulDin(v, 0), {"memory_mb", "peak", "max"}) == 400.1 && Real(NivelulDin(v, 0), {"memory_mb", "peak", "median"}) == 400 &&
               Real(v, {"disk_mb", "installed"}) == 50.01);

    std::string t = Text(r);
    // (its peak is the biggest of the three, 200, 201 and 202, not the middle one)
    AERO_CHECK(Rand(t, 0) == "DA: masurat." && t.find("classic 1920x1080: pornire 501 ms, memorie 121 MB (varf 202 MB), CPU 25.0% + dwm 321.0% dintr-un nucleu, video 64 MB, cadru 2.0 ms") != std::string::npos);
    // the longest one there can be is not cut
    Raport lat = r;
    lat.niveluri[0].nume = "modern";
    lat.niveluri[0].start.cifra = cifre::Rezumat{12345, 12345, 12345};
    lat.niveluri[0].memFolosit.cifra = lat.niveluri[0].memVarf.cifra = lat.niveluri[0].video.cifra = cifre::Rezumat{1234, 1234, 1234};
    lat.niveluri[0].nucleuFolosit.cifra = lat.niveluri[0].cadru.cifra = cifre::Rezumat{100, 100, 100};
    lat.niveluri[0].dwmFolosit.cifra.reset();
    AERO_CHECK(Text(lat).find("CPU 100.0% + dwm nemasurat dintr-un nucleu, video 1234 MB, cadru 100.0 ms\r\n") != std::string::npos);
    AERO_CHECK(t.find("modern 1920x1080: sarit, nivelul cere o placa video adevarata") != std::string::npos);
    // ... nor one of which nothing was measured, or nothing stable, or only a part: every figure there or not, in every way there is, at the longest name and the longest figures
    Raport gol = r;
    gol.niveluri.resize(1);
    gol.niveluri[0].nume = "classic";
    std::size_t celMaiLung = 0, taiate = 0;
    for (unsigned care = 0; care < 2 * 3 * 128; ++care) {
        NivelMasurat& n = gol.niveluri[0];
        n.marime = care < 3 * 128 ? kFullHd : k4K;
        const Cifra lipsa{std::nullopt, care / 128 % 3 == 1 ? DeCe::Instabil : DeCe::Nemasurat}, lunga{cifre::Rezumat{12345, 12345, 12345}}, medie{cifre::Rezumat{1234, 1234, 1234}}, mica{cifre::Rezumat{100, 100, 100}};
        n.start = care & 1 ? lipsa : lunga;
        n.memFolosit = care & 2 ? lipsa : medie;
        n.nucleuFolosit = care & 2 ? lipsa : mica;  // from the same readings (DinCitiri): never one without the other
        n.dwmFolosit = care & 8 ? lipsa : mica;
        n.video = care & 16 ? lipsa : medie;
        n.cadru = care & 32 ? lipsa : mica;
        n.placaAltii = n.placaDwm = care & 64 ? lipsa : mica;
        // a run that said nothing takes the peak with it (MasoaraNivel)
        n.memVarf = care & 3 ? lipsa : medie;
        n.software = care / 128 % 3 == 2;
        for (const bool multe : {false, true}) {  // "at most" comes only with what is under the limit (DinPlaca)
            n.altiiCelMult = n.dwmCelPutin = multe && !(care & 64);
            if (n.altiiCelMult) n.placaAltii.cifra = cifre::Rezumat{9.9, 9.9, 9.9};
            n.cuVecini = *n.software ? std::optional(false) : n.altiiCelMult ? std::nullopt : std::optional(true);
            const std::string scurt = Text(gol);
            for (std::size_t p2 = 0, q; (q = scurt.find("\r\n", p2)) != std::string::npos; p2 = q + 2) {
                celMaiLung = (std::max)(celMaiLung, q - p2);
                taiate += scurt.substr(p2, q - p2).find("...") != std::string::npos;
            }
        }
    }
    if (taiate) std::printf("  lines of the short report that were cut: %zu, the longest has %zu\n", taiate, celMaiLung);
    AERO_CHECK(taiate == 0 && celMaiLung > 100 && celMaiLung <= 144);

    // everything left out is not "measured"
    Raport sarite = r;
    sarite.niveluri.erase(sarite.niveluri.begin());
    AERO_CHECK(!EBun(sarite) && CodIesire(sarite) == 1 && !AreToateCifrele(sarite) && !AreToateCifrele(Raport{}));

    // one that failed, one that is not stable. "No" with all its figures is a result like any other; without them it says so
    const char* const kNuToate = "Nu are toate cifrele: raportul dinainte nu e atins, acesta e in fisierele cu _refuz in nume.";
    AERO_CHECK(AreToateCifrele(r) && Text(r).find(kNuToate) == std::string::npos);
    r.niveluri[0].picate = {"idle_writes"};
    AERO_CHECK(!EBun(r) && CodIesire(r) == 1 && Rand(Text(r), 0).rfind("NU: ", 0) == 0 && Text(r).find("PICAT, classic 1920x1080: scrie pe disc cand nu face nimic") != std::string::npos);
    AERO_CHECK(AreToateCifrele(r) && Text(r).find(kNuToate) == std::string::npos);
    r.niveluri[0].picate = {"idle_writes", "run_use_exit_code"};
    AERO_CHECK(!AreToateCifrele(r) && Text(r).find(kNuToate) != std::string::npos);
    r = Bun();
    r.niveluri[0].memVarf = {std::nullopt, DeCe::Nemasurat};
    AERO_CHECK(!AreToateCifrele(r));
    r = Bun();
    r.niveluri[0].stabil = false;
    AERO_CHECK(!AreToateCifrele(r));
    r.niveluri[0].memFolosit = {std::nullopt, DeCe::Instabil};
    AERO_CHECK(CodIesire(r) == 1 && json::Parseaza(InJson(r), v) && Spune(v, "ok", false) && Scris(NivelulDin(v, 0), {"memory_mb", "use", "why"}) == "unstable" &&
               Text(r).find("memorie instabil") != std::string::npos);

    // the processor's frequency that could not be read says why
    r = Bun();
    r.frecventa = {std::nullopt, "the five probes differ by 3.1%"};
    AERO_CHECK(json::Parseaza(InJson(r), v) && Nul(v, {"processor_mhz_measured", "value"}) && Scris(v, {"processor_mhz_measured", "detail"}) == r.frecventa.deCe);

    // it could not measure: 2, with the reason, and it keeps the peak of the report it takes the place of
    r = Bun();
    r.niveluri.clear();
    r.oprit = Piedica::Ocupat;
    r.situatie.altiiProcent = 34;
    r.situatie.varfVechiMb = 240;
    AERO_CHECK(!EBun(r) && CodIesire(r) == 2);
    AERO_CHECK(json::Parseaza(InJson(r), v) && Scris(v, {"why"}) == "pc_busy" && Spune(v, "ok", false) && Este(VarfulDinRaport(InJson(r)), 240));
    AERO_CHECK(Rand(Text(r), 0) == "NU: nu s-a putut masura. PC-ul e ocupat: alte programe folosesc 34% din procesor (limita 10%).");
    AERO_CHECK(Scris(v, {"disk_mb", "installed", "why"}) == "not_measured");  // nobody looked: not 0

    // --only-check: 0 = the PC is free, 2 = it is not
    r.doarVerifica = true;
    AERO_CHECK(CodIesire(r) == 2);
    r.oprit = Piedica::Niciuna;
    AERO_CHECK(CodIesire(r) == 0 && Rand(Text(r), 0) == "DA: PC-ul e liber." && Text(r).find("cam 14 minute") != std::string::npos);  // 810 s

    // ... and a screen saver that begins before a measurement would end: a warning, and it is the person's to put off
    r.protectie = 600u;
    AERO_CHECK(CodIesire(r) == 0 && Rand(Text(r), 0) == "DA: PC-ul e liber." &&
               Text(r).find("\r\nATENTIE: protectia ecranului pare pornita (dupa 10 minute) si ar strica masuratoarea. Pune-o pe Fara; daca ai pus-o deja, mergi mai departe.\r\n") != std::string::npos &&
               json::Parseaza(InJson(r), v) && Real(v, {"screen_saver_after_s"}) == 600);
    for (const std::optional<unsigned> nu : {std::optional(0u), std::optional(3600u), std::optional<unsigned>()}) {
        r.protectie = nu;
        AERO_CHECK(Text(r).find("ATENTIE") == std::string::npos && json::Parseaza(InJson(r), v) &&
                   (nu == 3600u ? Real(v, {"screen_saver_after_s"}) == 3600 : Nul(v, {"screen_saver_after_s", "value"}) && Scris(v, {"screen_saver_after_s", "why"}) == (nu ? "off" : "not_measured")));
    }
    // a screen on which nothing would fit
    r.oprit = Piedica::EcranMic;
    r.situatie.ecranW = 1366;
    r.situatie.ecranH = 768;
    AERO_CHECK(CodIesire(r) == 2 && Rand(Text(r), 0) == "NU: nu s-a putut masura. Ecranul are 1366 x 768; trebuie cel putin 1920 x 1080." && json::Parseaza(InJson(r), v) &&
               Scris(v, {"why"}) == "screen_too_small" && Scris(v, {"screen"}) == "1366x768");

    // a very long report still fits: 30 lines, each fit for the console of Windows 7
    r = Bun();
    r.niveluri = std::vector<NivelMasurat>(20, NivelMasurat(r.niveluri[0]));
    for (NivelMasurat& n : r.niveluri) {
        n.stabil = false;
        n.picate = {"idle_writes", "\xC8\x99" + std::string(300, 'x')};
    }
    r.copiiNumarati = r.curat = false;
    r.inainte = {};
    r.mute = {{"dwm.exe", 1, 3, "VideoDecode"}};
    t = Text(r);
    std::size_t randuri = 0, lung = 0, straine = 0;
    for (std::size_t p = 0, q; (q = t.find("\r\n", p)) != std::string::npos; p = q + 2, ++randuri) lung = (std::max)(lung, q - p);
    for (const char c : t) straine += (c < 0x20 || c > 0x7E) && c != '\r' && c != '\n';
    AERO_CHECK(randuri == 30 && lung == 144 && straine == 0);
}

// Every report there can be, as far as its words go: measured, failed in every way, not stable, stopped by each reason, only looked at
std::vector<Raport> Toate() {
    std::vector<Raport> r{Bun()};
    r[0].eticheta = build::LabelA();
    Raport x = r[0];
    x.frecventa = AlegeFrecventa({3600, 3610, 3590, 3605, 3700});
    x.copiiNumarati = x.niveluri[0].stabil = x.curat = false;
    x.niveluri[0].memFolosit = {std::nullopt, DeCe::Instabil};
    x.niveluri[0].picate = {"idle_writes",           "video_memory",         "run_use_exit_code",   "run_game_no_game",  "run_rest_uncounted_child", "run_start_wrong_level",
                            "run_start_wrong_size", "run_use_did_not_end", "run_rest_ended_early", "run_use_no_answer", "run_use_memory_not_read", "run_use_peak_not_read", "run_use_peak_below_memory"};
    x.instalat.reset();
    x.niveluri[1].sarit = "small_screen";
    r.push_back(x);
    x.niveluri[0].picate.erase(x.niveluri[0].picate.begin(), x.niveluri[0].picate.begin() + 5);
    x.frecventa = AlegeFrecventa({});
    r.push_back(x);
    x.situatie.varfVechiMb = 240;
    x.rol = "recommended";
    for (const char* camp : {"", "text"}) {
        x.camp = camp;
        x.situatie.ecran = *camp ? 1 : 0;  // the screen is locked, or Windows does not say: not the same words
        for (int p = 1; p <= static_cast<int>(Piedica::DatePersonale); ++p) {
            x.oprit = static_cast<Piedica>(p);
            r.push_back(x);
        }
    }
    // an old file that is in the way, with its name and without it; one that was put beside the old one; one that was put nowhere
    for (const Situatie::Fisier ce : {Situatie::Fisier::EDosar, Situatie::Fisier::DoarCitire, Situatie::Fisier::Deschis, Situatie::Fisier::Altceva})
        for (const char* fisier : {"requirements.json", ""}) {
            Raport y;
            y.oprit = Piedica::RaportNescris;
            y.situatie.ceAre = ce;
            y.situatie.fisier = fisier;
            y.camp = *fisier ? "" : "file";
            r.push_back(y);
        }
    x.camp.clear();
    x.oprit = Piedica::Niciuna;
    x.inainte = {};
    // fewer figures than the report before it, for each reason there is; one start about which nothing is known
    for (const char* deCe : {"not_measured", "not_asked", "unstable", "small_screen", "no_video_card"}) {
        Raport y = r[0];
        y.lipsesc = {std::string("modern 3840x2160 frame_ms_p95: ") + deCe, "disk_mb.data_on_disk: not_measured"};
        y.inainte = {2, true, 12, 3};
        y.niveluri[0].altiiNehotarati = true;
        y.niveluri[0].cuVecini.reset();
        r.push_back(y);
    }
    x.niveluri[0].altiiCelMult = x.niveluri[0].dwmCelPutin = true;
    x.niveluri[0].cuVecini.reset();
    x.niveluri[0].placaAltii.cifra = x.niveluri[0].placaDwm.cifra = cifre::Rezumat{3, 3, 3};
    for (const char* fel : kFeluriMotoare) {
        x.mute = {{"dwm.exe", 1, 3, fel}, {"launcher", 2, 0, ""}, {"game", 1, 1, fel}};
        r.push_back(x);
    }
    x.nou = "requirements_21-30-05.json";
    r.push_back(x);
    x.nou.clear();
    // a level off the screen, one under another window, the run in a window with each way it can end, a card with "at least" so much, a screen saver
    for (const char* deCe : {"", "small_screen", "run_exit_code", "run_engine_changed", "pc_busy", "video_card_busy", "screen_locked"}) {
        Raport y = r[0];
        y.niveluri.resize(1);
        y.niveluri.push_back(y.niveluri[0]);
        y.niveluri[0].marime = k4K;
        y.niveluri[0].cadru = y.niveluri[0].cadrePierdute = y.niveluri[0].dwmFolosit = {std::nullopt, DeCe::InAfara};
        y.niveluri[1].acoperita = true;
        y.niveluri[1].cadru = y.niveluri[1].dwmFolosit = {std::nullopt, DeCe::Acoperita};
        y.niveluri[1].picate = {"run_use_engine_changed"};
        y.proba = *deCe ? ProbaFereastra{"modern", std::nullopt, std::nullopt, deCe} : ProbaFereastra{"modern", 40, 47, ""};
        y.placaCelPutin = true;
        y.protectie = *deCe ? 0u : 60u;
        r.push_back(y);
    }
    for (const char* deCe : {"with_neighbours", "cannot_be_decided", "covered"}) {
        Raport y = r[0];
        y.lipsesc = {std::string("classic 1920x1080 neighbours: ") + deCe};
        r.push_back(y);
    }
    x.oprit = Piedica::RaportNescris;
    x.scris = false;
    r.push_back(x);
    x.oprit = Piedica::Niciuna;
    x.scris = true;
    x.doarVerifica = true;
    r.push_back(x);
    return r;
}

// Every value of a report that says nothing: "" or 0. Where it is
void Goale(const json::Valoare& v, const std::string& unde, std::string& r) {
    if ((v.EsteText() && v.CaText().empty()) || (v.EsteNumar() && v.CaReal() == 0)) r += " " + unde;
    for (std::size_t i = 0; v.EsteObiect() && i < v.Marime(); ++i) Goale(v.ValoareLa(i), unde + "." + v.Cheie(i), r);
    for (std::size_t i = 0; v.EsteLista() && i < v.Marime(); ++i) Goale(v[i], unde + "[" + std::to_string(i) + "]", r);
}

// Stopped, for each of the reasons there are, before anything was measured: what nobody looked at is null, with the reason from the list; never 0, never ""
void TestOprit() {
    for (int p = 1; p <= static_cast<int>(Piedica::DatePersonale); ++p) {
        for (const bool verificare : {false, true}) {
            Raport r;  // as the tool has it at that moment
            r.oprit = static_cast<Piedica>(p);
            r.doarVerifica = verificare;
            r.eticheta = "V0.0 Build 0";
            r.exeSha256 = std::string(64, 'a');
            r.arch = "x64";
            r.rol = "minimum";
            r.os = "Windows 7 SP1 (6.1.7601)";
            if (r.oprit == Piedica::DatePersonale) {  // this one is made by DeScris
                r.oprit = Piedica::Niciuna;
                r.os += " Zorila";
                r = DeScris(r, {"ZORILA"});
            }
            json::Valoare v;
            std::string goale, rele;
            const bool citit = json::Parseaza(InJson(r), v);
            Goale(v, "", goale);
            for (const char* camp : {"video_card_before_pct", "video_memory_card_mb", "memory_installed_mb", "engine", "feature_level", "children", "processor_mhz_measured"})
                if (!Nul(v, {camp, "value"}) || Scris(v, {camp, "why"}) != "not_measured") rele += std::string(" ") + camp;
            if (!Nul(v, {"processor_mhz_measured", "detail", "value"}) || Scris(v, {"processor_mhz_measured", "detail", "why"}) != "not_measured") rele += " detail";
            if (!goale.empty() || !rele.empty()) std::printf("  stopped by \"%s\": empty%s; not said as not measured%s\n", Cod(static_cast<Piedica>(p)), goale.c_str(), rele.c_str());
            AERO_CHECK(citit && goale.empty() && rele.empty() && Scris(v, {"why"}) == Cod(static_cast<Piedica>(p)) && Scris(v, {"role"}) == "minimum" && CodIesire(r) == 2);
        }
    }
    // measured, but with an engine that has no feature level and does not say the card's memory (Direct3D 9): the same
    Raport r = Bun();
    r.motor = "Direct3D 9";
    r.nivelD3D = 0;
    r.memoriePlacaMb.reset();
    r.memorieInstalataMb.reset();
    json::Valoare v;
    AERO_CHECK(json::Parseaza(InJson(r), v) && Scris(v, {"engine"}) == "Direct3D 9" && Nul(v, {"feature_level", "value"}) && Nul(v, {"video_memory_card_mb", "value"}));
    AERO_CHECK(Text(r).find("Direct3D 9 | placa nemasurat | memorie nemasurat | procesor 3600 MHz") != std::string::npos);
    r.copiiNumarati = false;
    AERO_CHECK(json::Parseaza(InJson(r), v) && Scris(v, {"children"}) == "not_counted" && Text(r).find("nu s-a putut numara") != std::string::npos &&
               Text(Bun()).find("nu s-a putut numara") == std::string::npos);
}

// No name of a PC or of a person, no path. But an account may be called as a word of the report: thirteen minutes of measuring are not thrown away for it
void TestNume() {
    std::string texte;
    for (const Raport& r : Toate()) texte += InJson(r) + Text(r);
    AERO_CHECK(FaraDatePersonale(texte, {"use"}) && FaraDatePersonale(texte, {"game"}) && FaraDatePersonale(texte, {"Modern", "ALEXANDRIA", "Windows"}));
    std::set<std::string> cuvinte;
    std::string refuzate, cuvant;
    for (const char c : texte + " ") {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            cuvant += c;
            continue;
        }
        if (!cuvant.empty()) cuvinte.insert(cuvant);
        cuvant.clear();
    }
    for (const std::string& x : cuvinte)  // each of its words, as the name of an account
        if (!FaraDatePersonale(texte, {x})) refuzate += " " + x;
    if (!refuzate.empty()) std::printf("  words of the report taken for a name:%s\n", refuzate.c_str());
    AERO_CHECK(refuzate.empty() && cuvinte.size() > 200);

    // an invented name is found wherever it gets in, whatever its letters; a part of a word is not a name, a figure is not one either
    Raport r = Bun();
    r.os = "Windows 7 SP1 on Zorila-PC";
    const std::string j = InJson(r) + Text(r);
    AERO_CHECK(!FaraDatePersonale(j, {"ZORILA"}) && !FaraDatePersonale(j, {"x", "zorila-pc"}) && !FaraDatePersonale(j + "Ana Zorila", {"Ana Zorila"}));
    AERO_CHECK(!FaraDatePersonale("{\"os\":\"\xC8\x99tefana\"}", {"\xC8\x98TEFANA"}) && !FaraDatePersonale("C:\\x", {}));
    AERO_CHECK(FaraDatePersonale(j, {"Zor", "rila", "SOMEBODY", "PC", "", "2048", "4096"}));
    r = Bun();
    r.niveluri[0].nume = "zorila";  // in a field that has never had one
    AERO_CHECK(!FaraDatePersonale(InJson(r), {"Zorila"}));

    // refused: it says why, not whose name it was, and the peak is not lost. A clean one is written as it is
    r.niveluri[0].nume = "classic";
    r.os = "Windows 7 SP1 on Zorila-PC";
    const Raport x = DeScris(r, {"ZORILA"}), bun = DeScris(Bun(), {"ZORILA"});
    const std::string scris = InJson(x) + Text(x);
    AERO_CHECK(x.oprit == Piedica::DatePersonale && CodIesire(x) == 2 && FaraDatePersonale(scris, {"ZORILA"}) && scris.find("orila") == std::string::npos);
    AERO_CHECK(Rand(Text(x), 0) == "NU: nu s-a putut masura. Numele contului sau al PC-ului, ori o cale, era in campul os: nu s-a scris.");
    // which field, wherever it is, and never what was in it
    AERO_CHECK(x.camp == "os" && scris.find("\"field\": \"os\"") != std::string::npos);
    Raport y = Bun();
    y.niveluri[1].nume = "Zorila";
    y = DeScris(y, {"ZORILA"});
    AERO_CHECK(y.camp == "levels[1].name" && InJson(y).find("orila") == std::string::npos && Text(y).find("era in campul levels[1].name: nu s-a scris.") != std::string::npos);
    y = Bun();
    y.motor = "C:\\x";
    y = DeScris(y, {});
    AERO_CHECK(y.camp == "engine" && InJson(y).find('\\') == std::string::npos && !Drum(json::Valoare(), {"field"}) && InJson(Bun()).find("\"field\"") == std::string::npos);
    AERO_CHECK(scris.find("\"why\": \"personal_data\"") != std::string::npos && Este(VarfulDinRaport(InJson(x)), 202));
    AERO_CHECK(InJson(bun) == InJson(Bun()) && Text(bun) == Text(Bun()));
}

// The files: the short check never touches a measurement, and the peak of the last measurement is never forgotten
void TestFisiereleRaportului() {
    const Fisiere m = FisierelePentru(L"D:\\a.b\\r.json", false), c = FisierelePentru(L"D:\\a.b\\r.json", true), fara = FisierelePentru(L"D:\\a.b\\r", true);
    AERO_CHECK(m.json == L"D:\\a.b\\r.json" && m.text == L"D:\\a.b\\r.txt" && c.json == L"D:\\a.b\\r_check.json" && c.text == L"D:\\a.b\\r_check.txt" && m.vechi == c.vechi);
    AERO_CHECK(m.refuzJson == L"D:\\a.b\\r_refuz.json" && m.refuzText == L"D:\\a.b\\r_refuz.txt" && c.refuzJson == c.json && c.refuzText == c.text);  // the short check has one answer, yes or no
    AERO_CHECK(fara.json == L"D:\\a.b\\r_check" && fara.text == L"D:\\a.b\\r_check.txt" && FisierelePentru(L"", true).json.empty() && !SePotScrie(FisierelePentru(L"", false)));
    const Fisiere text = FisierelePentru(L"D:\\r.TXT", false);
    AERO_CHECK(text.json == L"D:\\r.TXT" && text.text == L"D:\\r_summary.txt" && text.refuzJson == L"D:\\r_refuz.TXT" && text.refuzText == L"D:\\r_refuz_summary.txt");  // two files, whatever the name

    const std::wstring d = DosarExe() + L"\\teste_cerinte_raport", raport = d + L"\\requirements.json";
    std::string e;
    fs::Reseteaza();
    AERO_CHECK(fs::PermiteDosar(d) && fs::StergeArbore(d, &e) && fs::CreeazaDosare(d, &e));
    const auto Continut = [&](const std::wstring& cale) {
        std::vector<std::uint8_t> b;
        return fs::CitesteFisier(cale, b, 1u << 20, &e) ? std::string(b.begin(), b.end()) : std::string("(none)");
    };
    const Fisiere masurare = FisierelePentru(raport, false), verificare = FisierelePentru(raport, true);
    AERO_CHECK(SePotScrie(masurare) && !VarfulDinainte(masurare));  // nothing was measured here yet
    // a folder that is not there: known at once, not when the measuring is over; and nothing is left behind by the trying
    AERO_CHECK(!SePotScrie(FisierelePentru(d + L"\\nothing\\r.json", false)) && GetFileAttributesW((d + L"\\nothing").c_str()) == INVALID_FILE_ATTRIBUTES);
    AERO_CHECK(SePotScrie(masurare, true) && GetFileAttributesW((raport + L".try").c_str()) == INVALID_FILE_ATTRIBUTES &&
               GetFileAttributesW((masurare.refuzJson + L".try").c_str()) == INVALID_FILE_ATTRIBUTES && Continut(masurare.json) == "(none)");
    // An old file that cannot be replaced, each of the four: known at once, with its name and what is the matter with it, and nothing is done to it. The first two are not in
    // the way of a refusal
    using F = Situatie::Fisier;
    for (const std::wstring& care : {masurare.json, masurare.text, masurare.refuzJson, masurare.refuzText}) {
        for (const F ce : {F::EDosar, F::DoarCitire, F::Deschis}) {
            HANDLE h = INVALID_HANDLE_VALUE;
            if (ce == F::EDosar) CreateDirectoryW(care.c_str(), nullptr);
            else fs::ScrieFisier(care, "old", 3, &e);
            if (ce == F::DoarCitire) SetFileAttributesW(care.c_str(), FILE_ATTRIBUTE_READONLY);
            if (ce == F::Deschis) h = CreateFileW(care.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            Situatie s;
            const bool alRefuzului = care == masurare.refuzJson || care == masurare.refuzText;
            const bool bine = !SePotScrie(masurare, false, &s) && s.ceAre == ce && json::Utf16(s.fisier) == care.substr(d.size() + 1) && SePotScrie(masurare, true) == !alRefuzului;
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            const bool neatins = ce == F::EDosar ? (GetFileAttributesW(care.c_str()) & FILE_ATTRIBUTE_DIRECTORY) != 0 : Continut(care) == "old";
            SetFileAttributesW(care.c_str(), FILE_ATTRIBUTE_NORMAL);
            const bool dus = ce == F::EDosar ? RemoveDirectoryW(care.c_str()) != FALSE : fs::StergeFisier(care, &e);
            if (!bine || !neatins || !dus) std::printf("  in the way: %ls, %d: said %s, %d\n", care.c_str(), static_cast<int>(ce), s.fisier.c_str(), static_cast<int>(s.ceAre));
            AERO_CHECK(bine && neatins && dus);
        }
    }
    AERO_CHECK(SePotScrie(masurare));
    // what the person reads, and the report
    Raport inDrum;
    inDrum.oprit = Piedica::RaportNescris;
    inDrum.situatie.fisier = "cerinte.json";
    json::Valoare alLui;
    for (const auto& [ce, spune, cod] : std::vector<std::tuple<F, std::string, std::string>>{{F::EDosar, "e un dosar", "is_a_folder"},
                                                                                             {F::DoarCitire, "e doar pentru citire", "read_only"},
                                                                                             {F::Deschis, "e deschis in alt program", "open_in_another_program"},
                                                                                             {F::Altceva, "nu se lasa inlocuit", "cannot_be_replaced"}}) {
        inDrum.situatie.ceAre = ce;
        AERO_CHECK(Rand(Text(inDrum), 0) == "NU: nu s-a putut masura. Raportul nu se poate scrie: cerinte.json " + spune + "." && json::Parseaza(InJson(inDrum), alLui) &&
                   Scris(alLui, {"file"}) == "cerinte.json" && Scris(alLui, {"file_is"}) == cod && Scris(alLui, {"why"}) == "report_cannot_be_written");
    }
    inDrum.situatie.fisier = "Zorila.json";  // called as the person is: which file it was is not said, the reason is
    const Raport faraNume = DeScris(inDrum, {"ZORILA"});
    AERO_CHECK(faraNume.oprit == Piedica::RaportNescris && faraNume.camp == "file" && (InJson(faraNume) + Text(faraNume)).find("orila") == std::string::npos &&
               Rand(Text(faraNume), 0) == "NU: nu s-a putut masura. Raportul nu se poate scrie: un fisier vechi (numele, campul file, nu se scrie) nu se lasa inlocuit.");
    Raport r = Bun();
    r.niveluri[0].memVarf.cifra = cifre::Rezumat{700, 690, 710};
    std::string spus;
    AERO_CHECK(Scrie(masurare, r, {"ZORILA"}, &spus) == 0);
    const std::string j = Continut(masurare.json), t = Continut(masurare.text);
    AERO_CHECK(j == InJson(r) && t == Text(r) && spus == t && Continut(masurare.refuzJson) == "(none)");
    const auto Neatinsa = [&] { return Continut(masurare.json) == j && Continut(masurare.text) == t; };

    // --only-check, the PC is free: it knows the peak, its report says it, and the measurement's two files are as they were
    const std::optional<double> varf = VarfulDinainte(verificare);
    AERO_CHECK(SePotScrie(verificare) && Este(varf, 710) && LiberCeruta(varf) == 1420);
    Raport v = Bun();
    v.niveluri.clear();
    v.doarVerifica = true;
    v.situatie.varfVechiMb = varf;
    AERO_CHECK(Scrie(verificare, v, {}) == 0 && Este(VarfulDinRaport(Continut(verificare.json)), 710) && Neatinsa());

    // the whole run after it asks for twice that peak, and until it is over the old measurement is there: one that is cut, or refused, loses nothing. Refused: said in two files of its own
    AERO_CHECK(SePotScrie(masurare) && Este(VarfulDinainte(masurare), 710) && Neatinsa());
    v.doarVerifica = false;
    v.oprit = Piedica::Ocupat;
    AERO_CHECK(Scrie(masurare, v, {}, &spus) == 2 && Neatinsa() && Continut(masurare.refuzText) == spus && spus.rfind("NU: ", 0) == 0 && Continut(masurare.refuzJson).find("pc_busy") != std::string::npos);
    // for a name in it: the same, and what is on the disk says so without it
    Raport cuNume = Bun();
    cuNume.os = "Windows 7 SP1 on Zorila-PC";
    AERO_CHECK(Scrie(masurare, cuNume, {"ZORILA"}, &spus) == 2 && Neatinsa() && Continut(masurare.refuzJson).find("personal_data") != std::string::npos &&
               (Continut(masurare.refuzJson) + Continut(masurare.refuzText) + spus).find("orila") == std::string::npos);
    // the peak is known from any of the three, when the others are not there
    AERO_CHECK(Scrie(masurare, v, {}) == 2 && fs::StergeFisier(masurare.json, &e) && fs::StergeFisier(verificare.json, &e) && Este(VarfulDinainte(masurare), 710) && Este(VarfulDinainte(verificare), 710));
    // measured, but not stable: without all its figures it is not a measurement, also when there is no other. It has no peak of its own, and still knows the last one
    const Raport bunul = r;
    r.niveluri[0].memVarf = {std::nullopt, DeCe::Instabil};
    r.niveluri[0].varfulRularilor.reset();
    r.niveluri[0].stabil = false;
    r.situatie.varfVechiMb = varf;
    AERO_CHECK(Scrie(masurare, r, {}) == 1 && Continut(masurare.json) == "(none)" && Continut(masurare.refuzJson) == InJson(r) && Este(VarfulDinainte(masurare), 710));
    // "no" with every figure is a result: it takes the place of a good one, and the refusal goes
    Raport nu = bunul;
    nu.niveluri[0].picate = {"idle_writes"};
    AERO_CHECK(Scrie(masurare, bunul, {}) == 0 && Continut(masurare.refuzJson) == "(none)" && Scrie(masurare, nu, {}) == 1 && Continut(masurare.json) == InJson(nu) && Continut(masurare.text) == Text(nu) &&
               Continut(masurare.refuzJson) == "(none)" && Continut(masurare.refuzText) == "(none)");
    // ... and then one without all of them touches nothing
    AERO_CHECK(Scrie(masurare, r, {}, &spus) == 1 && Continut(masurare.json) == InJson(nu) && Continut(masurare.text) == Text(nu) && Continut(masurare.refuzJson) == InJson(r) &&
               Continut(masurare.refuzText) == spus && spus.find("Nu are toate cifrele") != std::string::npos);
    // Fewer figures than the one that is there: that one stays, also when everything else went well, and it is said which one is missing and why. A PC that never says one of them
    // keeps its reports coming
    AERO_CHECK(Scrie(masurare, bunul, {}) == 0);
    const std::string intreg = Continut(masurare.json);
    Raport faraCadre = bunul;
    faraCadre.niveluri[0].cadru = faraCadre.niveluri[0].placa = {};
    json::Valoare alLor;
    AERO_CHECK(Scrie(masurare, faraCadre, {"ZORILA"}, &spus) == 1 && Continut(masurare.json) == intreg && Continut(masurare.refuzText) == spus &&
               Rand(spus, 0) == "NU: masurat, dar cu mai putine cifre decat raportul dinainte, care ramane. Acesta e in fisierele cu _refuz in nume.");
    AERO_CHECK(spus.find("\r\nLipsesc, fata de cel dinainte: classic 1920x1080 gpu_ms_p95: not_measured; +1, in raport\r\n") != std::string::npos && spus.find("Nu are toate cifrele") == std::string::npos &&
               json::Parseaza(Continut(masurare.refuzJson), alLor) && Spune(alLor, "ok", false) && alLor.Cauta("fewer_than_before") && alLor.Cauta("fewer_than_before")->Marime() == 2);
    AERO_CHECK(Scrie(masurare, bunul, {}) == 0 && Continut(masurare.refuzJson) == "(none)");  // with all of them it takes its place again
    AERO_CHECK(fs::StergeFisier(masurare.json, &e) && Scrie(masurare, faraCadre, {}) == 0 && Scrie(masurare, faraCadre, {}) == 0 && Continut(masurare.json) == InJson(faraCadre));
    // the comparison itself: a level that was not asked for, or is left out now, is said once; what neither has, what only one version knows and what cannot be read are no loss
    const std::string vechi = InJson(bunul);
    Raport altul = bunul;
    altul.niveluri[0].sarit = "small_screen";
    AERO_CHECK(CeLipseste(vechi, vechi).empty() && CeLipseste(vechi, InJson(altul)) == std::vector<std::string>{"classic 1920x1080: small_screen"});
    altul.niveluri.clear();
    altul.instalat.reset();
    AERO_CHECK((CeLipseste(vechi, InJson(altul)) == std::vector<std::string>{"classic 1920x1080: not_asked", "disk_mb.installed: not_measured", "disk_mb.installed_on_disk: not_measured"}));
    altul = bunul;
    altul.niveluri[0].memVarf = {std::nullopt, DeCe::Instabil};
    AERO_CHECK(CeLipseste(vechi, InJson(altul)) == std::vector<std::string>{"classic 1920x1080 memory_mb.peak: unstable"} && CeLipseste(InJson(altul), vechi).empty());
    // The one that was measured alone on the card stays, when the new one was not, or nobody can say so. The other way round nothing is lost, and an older one that does not say it is not asked
    Raport singur = bunul, vecini = bunul, nehotarat = bunul;
    singur.niveluri[0].cuVecini = false;
    vecini.niveluri[0].cuVecini = true;
    nehotarat.niveluri[0].cuVecini.reset();
    nehotarat.niveluri[0].altiiCelMult = true;
    AERO_CHECK(CeLipseste(InJson(singur), InJson(vecini)) == std::vector<std::string>{"classic 1920x1080 neighbours: with_neighbours"} &&
               CeLipseste(InJson(singur), InJson(nehotarat)) == std::vector<std::string>{"classic 1920x1080 neighbours: cannot_be_decided"});
    AERO_CHECK(CeLipseste(InJson(singur), InJson(singur)).empty() && CeLipseste(InJson(vecini), InJson(singur)).empty() && CeLipseste(InJson(vecini), InJson(vecini)).empty() &&
               CeLipseste(InJson(nehotarat), InJson(vecini)).empty());
    AERO_CHECK(Scrie(masurare, singur, {}) == 0 && Scrie(masurare, vecini, {}, &spus) == 1 && Continut(masurare.json) == InJson(singur) && Rand(spus, 0).rfind("NU: masurat, dar cu mai putine cifre", 0) == 0);
    AERO_CHECK(fs::StergeFisier(masurare.json, &e) && Scrie(masurare, bunul, {}) == 0 && Continut(masurare.refuzJson) == "(none)");  // as it was before these
    // the times of a level off the screen, which an older version took for figures, are no loss; under another window they are
    Raport afara = bunul, sub = bunul;
    afara.niveluri[0].cadru = afara.niveluri[0].dwmFolosit = {std::nullopt, DeCe::InAfara};
    sub.niveluri[0].cadru = {std::nullopt, DeCe::Acoperita};
    AERO_CHECK(CeLipseste(vechi, InJson(afara)).empty() && CeLipseste(vechi, InJson(sub)) == std::vector<std::string>{"classic 1920x1080 frame_ms_p95: covered"});
    AERO_CHECK(CeLipseste("", vechi).empty() && CeLipseste("not a report", vechi).empty() && CeLipseste("{\"levels\":[{\"name\":\"Zorila\",\"width\":1,\"height\":1,\"start_ms\":{\"median\":1}}]}", vechi).empty() &&
               CeLipseste("{\"levels\":[{\"name\":\"classic\",\"width\":1920,\"height\":1080,\"start_cold_ms\":{\"median\":1}}]}", vechi).empty());
    AERO_CHECK(Scrie(masurare, nu, {}) == 1 && Continut(masurare.json) == InJson(nu));  // as it was before this
    // Somebody opens one of the two while it measures: neither is touched, the new one is put beside them, whole, and its name is said. Never "yes" beside an old one
    for (const std::wstring& tinut : {masurare.json, masurare.text}) {
        const HANDLE h = CreateFileW(tinut.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        const int cod = Scrie(masurare, bunul, {"ZORILA"}, &spus);
        CloseHandle(h);
        const std::string nume = Rand(spus, 1);
        const std::wstring nou = d + L"\\" + json::Utf16(nume);
        AERO_CHECK(cod == 2 && Rand(spus, 0) == "NU: masurat, dar raportul vechi nu s-a putut inlocui. Cel nou e langa el, cu numele:" && nume.rfind("requirements_", 0) == 0 &&
                   nume.size() == std::string("requirements_21-30-05.json").size() && spus.find("DA: ") == std::string::npos);
        AERO_CHECK(Continut(nou) == InJson(bunul) && Continut(nou.substr(0, nou.size() - 5) + L".txt") == spus && Continut(masurare.json) == InJson(nu) && Continut(masurare.text) == Text(nu));
        AERO_CHECK(fs::StergeFisier(nou, &e) && fs::StergeFisier(nou.substr(0, nou.size() - 5) + L".txt", &e));
    }
    const Fisiere aleLui = FisierelePentru(d + L"\\zorila.json", false);  // called as the person is: not said, only what was added to it
    AERO_CHECK(fs::ScrieFisier(aleLui.json, "old", 3, &e));
    const HANDLE h = CreateFileW(aleLui.json.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    AERO_CHECK(Scrie(aleLui, bunul, {"ZORILA"}, &spus) == 2 && Rand(spus, 1).rfind("acelasi nume, plus _", 0) == 0 && spus.find("orila") == std::string::npos);
    CloseHandle(h);
    // the place is gone in the meantime: 2, and what was measured is still there to be said, but nobody is sent to a file
    AERO_CHECK(Scrie(FisierelePentru(d + L"\\nothing\\r.json", false), bunul, {}, &spus) == 2 && Rand(spus, 0) == "NU: masurat, dar raportul nu s-a putut scrie nicaieri. Cifrele sunt doar mai jos." &&
               spus.find("classic 1920x1080: pornire") != std::string::npos && spus.find("Raportul intreg") == std::string::npos && Text(bunul).find("Raportul intreg") != std::string::npos);
    v.oprit = Piedica::Niciuna;
    v.doarVerifica = true;
    AERO_CHECK(Scrie(FisierelePentru(d + L"\\nothing\\r.json", true), v, {}, &spus) == 2 && spus.rfind("NU: nu s-a putut masura. Raportul nu se poate scrie", 0) == 0 && spus.find("Raportul intreg") == std::string::npos);
    AERO_CHECK(fs::StergeArbore(d, &e));
    fs::Reseteaza();
}

}  // namespace

void TestCerinte() {
    TestFisiere();
    TestPiedici();
    TestEcran();
    TestCitiri();
    TestRulari();
    TestFrecventa();
    TestDisc();
    TestRaport();
    TestOprit();
    TestNume();
    TestFisiereleRaportului();
}

}  // namespace aero::test
