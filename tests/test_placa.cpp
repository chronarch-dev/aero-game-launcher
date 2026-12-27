// Tests: for whom the video card worked (src/app/PlacaPc): the arithmetic on numbers written by hand, then Windows' own answers while this program keeps the
// card busy.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Consum.h"
#include "LucruPlaca.h"
#include "PornireLauncher.h"
#include "Test.h"
#include "app/PlacaPc.h"
#include "app/TimpiPc.h"

namespace aero::test {
namespace {

using namespace aero::app;

bool Este(const std::optional<double>& x, double asteptat) { return x && std::fabs(*x - asteptat) < 1e-9; }

void TestSocotealaPlacii() {
    // in 10000: the first engine worked 2000, the second one 500
    const TimpiPlaca a{1000, {{7, 0, 100}, {7, 1, 5000}}}, b{11000, {{7, 0, 2100}, {7, 1, 5500}}};
    AERO_CHECK(Este(AltiiPlaca(a, b), 20));  // the busiest one, not all of them together
    const TimpiPlaca zero{0, {{7, 0, 0}, {7, 1, 0}}}, noi{0, {{7, 0, 1700}, {7, 1, 0}}}, altul{0, {{7, 0, 1000}, {7, 1, 0}}}, mult{0, {{7, 0, 9999}, {7, 1, 9999}}};
    AERO_CHECK(Este(AltiiPlaca(a, b, {{zero, noi}}), 5));  // ours taken out of the first, the second is the busiest
    AERO_CHECK(Este(AltiiPlaca(a, b, {{zero, altul}}), 10));
    AERO_CHECK(Este(AltiiPlaca(a, b, {{zero, altul}, {zero, altul}}), 5) && Este(AltiiPlaca(a, b, {{zero, mult}}), 0));  // two of ours; never under 0
    // what cannot be ours for certain stays the others': another card's engines, one engine too few, a count that went back
    AERO_CHECK(Este(AltiiPlaca(a, b, {{TimpiPlaca{0, {{8, 0, 0}, {8, 1, 0}}}, TimpiPlaca{0, {{8, 0, 1700}, {8, 1, 0}}}}}), 20));
    AERO_CHECK(Este(AltiiPlaca(a, b, {{TimpiPlaca{0, {{7, 0, 0}}}, TimpiPlaca{0, {{7, 0, 1700}}}}}), 20) && Este(AltiiPlaca(a, b, {{noi, zero}}), 20));
    // no figure: no time between them, other engines, none, a count that went back
    AERO_CHECK(!AltiiPlaca(a, a) && !AltiiPlaca(b, a) && !AltiiPlaca({}, {}) && !AltiiPlaca({1, {}}, {2, {}}));
    AERO_CHECK(!AltiiPlaca(a, TimpiPlaca{11000, {{7, 0, 2100}}}) && !AltiiPlaca(a, TimpiPlaca{11000, {{8, 0, 2100}, {8, 1, 5500}}}));
    AERO_CHECK(!AltiiPlaca(a, TimpiPlaca{11000, {{7, 0, 99}, {7, 1, 5500}}}));
    // a long piece of work is counted when it ends: more than the time that passed is all of it
    AERO_CHECK(Este(AltiiPlaca(a, TimpiPlaca{11000, {{7, 0, 25000}, {7, 1, 5000}}}), 100));
    // An engine that says nothing at one of the two moments only: a figure that was there is missing, and what it says at the other is all its work since the program started. Nobody
    // knows then. For one of ours that is never taken out of the others'
    const TimpiPlaca mutLaInceput{0, {{7, 0, 0, false}, {7, 1, 0}}}, mutLaSfarsit{10000, {{7, 0, 0, false}, {7, 1, 100}}}, vorbeste{10000, {{7, 0, 943000}, {7, 1, 100}}};
    const TimpiPlaca vorbeaPutin{0, {{7, 0, 0}, {7, 1, 0}}};
    AERO_CHECK(!AltiiPlaca(mutLaInceput, vorbeste) && !AltiiPlaca(vorbeaPutin, mutLaSfarsit) && Este(AltiiPlaca(a, b, {{mutLaInceput, vorbeste}}), 20));
    AERO_CHECK(MotoareMute(mutLaInceput, vorbeste).empty() && MotoareMute(vorbeaPutin, mutLaSfarsit).empty());
    // at both: it is left out, the others are counted, and it is said which one it is. All of them: nobody knows, and that is not 0
    const std::vector<MotorPlaca> mute = MotoareMute(mutLaInceput, mutLaSfarsit);
    AERO_CHECK(Este(AltiiPlaca(mutLaInceput, mutLaSfarsit), 1) && mute.size() == 1 && mute[0].placa == 7 && mute[0].nod == 0);
    AERO_CHECK(Este(AltiiPlaca(a, b, {{TimpiPlaca{0, {{7, 0, 0, false}, {7, 1, 0}}}, TimpiPlaca{0, {{7, 0, 0, false}, {7, 1, 400}}}}}), 20));
    AERO_CHECK(!AltiiPlaca(TimpiPlaca{0, {{7, 0, 0, false}}}, TimpiPlaca{10000, {{7, 0, 0, false}}}));
    // what kind it is: only the names that every PC has, whatever comes after them; another one is nobody's business
    AERO_CHECK(FelulDinContor(L"pid_988_luid_0x00000000_0x00012df5_phys_0_eng_4_engtype_copy") == "Copy" && FelulDinContor(L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D") == "3D" &&
               FelulDinContor(L"pid_1_luid_0x0_0x1_phys_0_eng_9_engtype_Compute_0") == "Compute" && FelulDinContor(L"pid_1_luid_0x0_0x1_phys_0_eng_9_engtype_Zorila").empty() &&
               FelulDinContor(L"_total").empty() && FelulDinContor(nullptr).empty());
}

// the clock of the readings, made here once more: units of 100 ns
std::uint64_t Acum() {
    LARGE_INTEGER f{}, t{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return static_cast<std::uint64_t>(static_cast<long double>(t.QuadPart) * 1e7L / static_cast<long double>(f.QuadPart));
}

// Two cards, of two engines and of one, that answer what they are told to: every engine of every card is asked, each about itself
void TestCitireaPlacii() {
    constexpr std::uint64_t kUna = 7, kAlta = (std::uint64_t{9} << 32) | 3;
    IntrebariPlaca w;
    w.placi = {kUna, kAlta};
    w.motoare = [](std::uint64_t placa) { return std::optional<std::uint32_t>(placa == kUna ? 2 : 1); };
    w.timp = [](std::uint64_t placa, std::uint32_t nod) { return std::optional<std::int64_t>(placa == kUna ? 100 + nod : 300 + nod); };
    const auto Sunt = [](const std::optional<TimpiPlaca>& t, const std::vector<MotorPlaca>& asteptate) {
        if (!t || t->motoare.size() != asteptate.size()) return false;
        for (std::size_t i = 0; i < asteptate.size(); ++i)
            if (t->motoare[i].placa != asteptate[i].placa || t->motoare[i].nod != asteptate[i].nod || t->motoare[i].timp != asteptate[i].timp) return false;
        return true;
    };
    const std::uint64_t inainte = Acum();
    const std::optional<TimpiPlaca> toti = CitestePlaca(w, false);
    const std::uint64_t dupa = Acum();
    AERO_CHECK(Sunt(toti, {{kUna, 0, 100}, {kUna, 1, 101}, {kAlta, 0, 300}}) && Sunt(CitestePlaca(w, true), toti->motoare));
    AERO_CHECK(toti && toti->ceas + 10 >= inainte && toti->ceas <= dupa + 10);  // now, and not in another unit
    // an engine that says nothing: for everybody nobody knows the whole any more; for one program it is work that stays among the others'. None that says anything: not known
    IntrebariPlaca x = w;
    x.timp = [](std::uint64_t placa, std::uint32_t nod) { return placa == kUna && nod == 1 ? std::nullopt : std::optional<std::int64_t>(5); };
    const std::optional<TimpiPlaca> cuUnulMut = CitestePlaca(x, true);
    AERO_CHECK(!CitestePlaca(x, false) && Sunt(cuUnulMut, {{kUna, 0, 5}, {kUna, 1, 0}, {kAlta, 0, 5}}));
    AERO_CHECK(cuUnulMut && cuUnulMut->motoare[0].stiut && !cuUnulMut->motoare[1].stiut && cuUnulMut->motoare[2].stiut);  // ... and it is said which one
    x.timp = [](std::uint64_t, std::uint32_t) { return std::optional<std::int64_t>(); };
    AERO_CHECK(!CitestePlaca(x, false) && !CitestePlaca(x, true));
    x.timp = [](std::uint64_t, std::uint32_t) { return std::optional<std::int64_t>(-5); };
    AERO_CHECK(Sunt(CitestePlaca(x, false), {{kUna, 0, 0}, {kUna, 1, 0}, {kAlta, 0, 0}}));
    // a card that does not say how many engines it has, or says what no card has; no card
    for (const std::optional<std::uint32_t>& cate : {std::optional<std::uint32_t>(), std::optional<std::uint32_t>(0), std::optional<std::uint32_t>(257)}) {
        x = w;
        x.motoare = [cate](std::uint64_t placa) { return placa == kUna ? std::optional<std::uint32_t>(2) : cate; };
        AERO_CHECK(!CitestePlaca(x, false) && !CitestePlaca(x, true));
    }
    x = w;
    x.placi.clear();
    AERO_CHECK(!CitestePlaca(x, false) && !CitestePlaca(x, true));

    DWORD pid = 0;
    MotorPlaca m;
    AERO_CHECK(CitesteContor(L"pid_988_luid_0x00000000_0x00012df5_phys_0_eng_4_engtype_copy", pid, m) && pid == 988 && m.placa == 0x12df5 && m.nod == 4);
    AERO_CHECK(CitesteContor(L"pid_12_luid_0x0000000A_0x00000003_phys_0_eng_11_engtype_3D", pid, m) && pid == 12 && m.placa == ((std::uint64_t{10} << 32) | 3) && m.nod == 11);
    AERO_CHECK(!CitesteContor(L"pid_988_luid_0x00000000_0x00012df5_phys_1_eng_4_engtype_copy", pid, m) && !CitesteContor(L"_total", pid, m) && !CitesteContor(L"", pid, m) && !CitesteContor(nullptr, pid, m));

    // on a PC without a card, whoever has to be there for a time still is (the launcher that stands in for the real one, FalsLauncher.h)
    LucruPlaca fara(false);
    const ULONGLONG t = GetTickCount64();
    fara.LucreazaSauAsteapta(300);
    AERO_CHECK(!fara.Buna() && GetTickCount64() - t >= 280);
}

void TestPlacaDeAici() {
    constexpr int kVerificari = 8;
    if (!PlacaAcum()) return Sarite(kVerificari, "Windows does not say here how much the video card works");
    LucruPlaca l;
    if (!l.Buna()) return Sarite(kVerificari, "no video card with Direct3D 11 here");
    l.Lucreaza(100);  // the first pieces of work also bring the pictures into the card's memory
    const auto eu0 = PlacaAcum(GetCurrentProcess()), t0 = PlacaAcum();
    l.Lucreaza(1000);
    const auto t1 = PlacaAcum(), eu1 = PlacaAcum(GetCurrentProcess());
    AERO_CHECK(t0 && t1 && eu0 && eu1 && t0->motoare.size() == eu0->motoare.size() && !PlacaAcum(nullptr));
    // its own times, not the whole PC's under its name (then nobody else would ever be seen): others have drawn too since Windows started, for a tenth of a second at least
    const auto suma = [](const TimpiPlaca& t) {
        std::uint64_t s = 0;
        for (const MotorPlaca& m : t.motoare) s += m.timp;
        return s;
    };
    AERO_CHECK(t0 && eu0 && suma(*eu0) + 1000000 < suma(*t0));
    const auto tot = t0 && t1 ? AltiiPlaca(*t0, *t1) : std::nullopt, altii = t0 && t1 && eu0 && eu1 ? AltiiPlaca(*t0, *t1, {{*eu0, *eu1}}) : std::nullopt,
               alMeu = eu0 && eu1 ? AltiiPlaca(*eu0, *eu1) : std::nullopt;
    std::printf("info: the video card while it copies for this program: %.0f%% of the time, %.0f%% for this program, %.0f%% for the others\n", tot.value_or(-1), alMeu.value_or(-1),
                altii.value_or(-1));
    AERO_CHECK(tot && *tot > 30);             // it is seen that somebody uses it: with this beside it no launcher is measured
    // a PC whose card somebody else keeps busy gives this program what is left of it: then its own part says nothing
    if (altii && *altii > 30) {
        Sarite(2, "another program keeps the video card busy: how much of it this one gets cannot be judged now");
    } else {
        AERO_CHECK(alMeu && *alMeu > 20);         // ... and that it is this program
        AERO_CHECK(altii && *altii < *tot - 15);  // so it is not one of the others
    }
    // asked by its number, it is the same program: what dwm.exe is asked by. Whoever can be opened is asked directly: the counters say the same here, but they are slower, and an older
    // Windows has none. They come from a library that is loaded the first time they are read, so by now it is not here
    const bool fara = !GetModuleHandleW(L"pdh.dll");
    const auto prinNumar = PlacaProgram(GetCurrentProcessId());
    if (fara) AERO_CHECK(!GetModuleHandleW(L"pdh.dll"));
    else Sarite(1, "the library of the counters is already loaded: whether they were read cannot be seen");
    AERO_CHECK(eu1 && prinNumar && prinNumar->motoare.size() == eu1->motoare.size() && suma(*prinNumar) >= suma(*eu1) && suma(*prinNumar) < suma(*t1));
    // The counters, for a program that lets nobody open it: about this one they say what Windows says the other way, engine by engine. Read between two such answers, once the
    // work is over and counted: the last piece of it is, a moment after it has ended. A hundredth of a second is let to them
    Sleep(300);
    const auto inainte = PlacaAcum(GetCurrentProcess()), contoare = PlacaDinContoare(GetCurrentProcessId()), dupa = PlacaAcum(GetCurrentProcess());
    if (!contoare) return Sarite(1, "this Windows has no counters of the video card for each program (before Windows 10 1709)");
    // ... and they are not empty: a tenth of a second at least, unless somebody else has left this program next to nothing of the card
    bool laFel = inainte && dupa && contoare->motoare.size() == dupa->motoare.size() && dupa->motoare.size() == inainte->motoare.size() &&
                 suma(*contoare) > (altii && *altii > 30 ? 0u : 1000000u);
    if (!laFel) std::printf("  the counters: %llu in all, %zu engines\n", static_cast<unsigned long long>(suma(*contoare)), contoare->motoare.size());
    for (std::size_t i = 0; laFel && i < dupa->motoare.size(); ++i) {
        const MotorPlaca &x = contoare->motoare[i], &y = inainte->motoare[i], &z = dupa->motoare[i];
        laFel = x.placa == z.placa && x.nod == z.nod && x.timp + 100000 >= y.timp && x.timp <= z.timp + 100000;
        if (!laFel) std::printf("  engine %u: %llu before, %llu from the counters, %llu after\n", x.nod, static_cast<unsigned long long>(y.timp), static_cast<unsigned long long>(x.timp), static_cast<unsigned long long>(z.timp));
    }
    AERO_CHECK(laFel);
}

// A program that never used the card. Whoever can be opened is asked directly, and only the others by the counters: those are not on every Windows, and they do not know this one at all
void TestProgramFaraPlaca() {
    const HANDLE p = PornesteConsum({1, 0, 5});  // a copy of this program that holds 1 MB for five seconds, through the one door there is for that
    AERO_CHECK(p != nullptr);
    if (!p) return;
    const DWORD pid = GetProcessId(p);
    const std::optional<TimpiPlaca> direct = PlacaAcum(p), prinNumar = PlacaProgram(pid), contoare = PlacaDinContoare(pid);
    TerminateProcess(p, 0);
    WaitForSingleObject(p, 5000);
    CloseHandle(p);
    std::printf("info: a program that never used the card: asked directly Windows says %s, the counters say %s\n", direct ? "something" : "nothing", contoare ? "something" : "nothing");
    AERO_CHECK(direct.has_value() == prinNumar.has_value() && (!direct || direct->motoare.size() == prinNumar->motoare.size()));
}

// dwm.exe is asked for the whole time a level is measured: an engine of it that has said something never says nothing after that, nor less. If it did, its part would not be known
// (AltiiPlaca), and it must not be so on an ordinary PC
void TestDwmDeAici() {
    const TimpiPc pc = TimpiAcum();
    std::optional<TimpiPlaca> inainte = pc.dwm ? PlacaProgram(pc.dwm->pid) : std::nullopt;
    if (!inainte) return Sarite(1, "Windows does not say here how much the video card works for dwm.exe");
    std::size_t stiute = 0;
    for (const MotorPlaca& m : inainte->motoare) {
        stiute += m.stiut;
        const std::string fel = FelulMotorului(m.placa, m.nod);
        std::printf("info: engine %u of the video card, %s: Windows says %s for dwm.exe\n", m.nod, fel.empty() ? "of no known kind" : fel.c_str(), m.stiut ? "something" : "NOTHING");
    }
    int faraRaspuns = 0, pierdute = 0, inapoi = 0;
    ULONGLONG celMaiLung = 0;
    for (int i = 0; i < 100; ++i, Sleep(10)) {
        const ULONGLONG t = GetTickCount64();
        const std::optional<TimpiPlaca> x = PlacaProgram(pc.dwm->pid);
        celMaiLung = (std::max)(celMaiLung, GetTickCount64() - t);
        if (!x || x->motoare.size() != inainte->motoare.size()) {
            ++faraRaspuns;
            continue;
        }
        for (std::size_t k = 0; k < x->motoare.size(); ++k) {
            pierdute += inainte->motoare[k].stiut && !x->motoare[k].stiut;
            inapoi += x->motoare[k].stiut && x->motoare[k].timp < inainte->motoare[k].timp;
        }
        inainte = x;
    }
    std::printf("info: dwm.exe: %zu of %zu engines answer; of 100 readings %d said nothing, %d engines were lost, %d went back; the longest took %llu ms\n", stiute, inainte->motoare.size(), faraRaspuns,
                pierdute, inapoi, celMaiLung);
    AERO_CHECK(faraRaspuns == 0 && pierdute == 0 && inapoi == 0);
}

}  // namespace

void TestPlaca() {
    TestSocotealaPlacii();
    TestCitireaPlacii();
    TestPlacaDeAici();
    TestProgramFaraPlaca();
    TestDwmDeAici();
}

}  // namespace aero::test
