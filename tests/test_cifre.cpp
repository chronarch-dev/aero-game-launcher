// Tests: the arithmetic of the requirements report (src/app/Cifre.h) on numbers written by hand, each chosen so that a wrong rule gives another one.
#include <cmath>
#include <vector>

#include "Test.h"
#include "app/Cifre.h"

namespace aero::test {
namespace {

using namespace aero::app::cifre;

bool Este(const std::optional<double>& x, double asteptat) { return x && std::fabs(*x - asteptat) < 1e-9; }
bool Este(const std::optional<Rezumat>& x, double mediana, double minim, double maxim) { return x && x->mediana == mediana && x->minim == minim && x->maxim == maxim; }

}  // namespace

void TestCifre() {
    AERO_CHECK(Mb(0) == 0 && Mb(1048576) == 1 && Mb(314572800) == 300 && Mb(524288) == 0.5);  // not 1 000 000 bytes: 300 MB would be 314.6

    // neither the biggest, nor the mean (33), nor the one in the middle of the list as it came (90)
    AERO_CHECK(Este(Rezuma({4, 1, 90, 60, 10}), 10, 1, 90));
    AERO_CHECK(Este(Rezuma({4, 1, 90, 10}), 7, 1, 90) && Este(Rezuma({5}), 5, 5, 5));
    AERO_CHECK(!Rezuma({}));  // nothing measured: no figure

    // 40 frames of 1 to 40 ms, the slowest first: the 39th is the one; 34 to 40 are lost, 7 of 40
    std::vector<double> cadre;
    for (int i = 40; i >= 1; --i) cadre.push_back(i);
    const std::optional<Cadre> c = SocotesteCadre(cadre);
    AERO_CHECK(c && c->p95 == 39 && c->pierdute == 17.5 && Este(P95({5}), 5) && !P95({}) && !SocotesteCadre({}));
    AERO_CHECK(SocotesteCadre({33.4, 33.5})->pierdute == 50);

    AERO_CHECK(Stabil({100, 110, 105}) && Stabil({110, 100}) && Stabil({7}) && Stabil({0, 0, 0}));  // exactly 10% is not over 10%
    AERO_CHECK(!Stabil({100, 110.5, 105}) && !Stabil({111, 100}) && !Stabil({0, 1}) && !Stabil({}));

    // 0.525 s of processor, 0.3 of it in the kernel, in 2.1 s of clock. Asked for were 2 s: over those it would be 26.25
    const Citire a{1000, 7000, 9000, 0, 0, 0}, b{1000 + 21000000, 7000 + 3000000, 9000 + 2250000, 0, 0, 0};
    AERO_CHECK(Este(ProcentNucleu(a, b), 25.0));
    const Citire doua{1000 + 10000000, 7000 + 5000000, 9000 + 15000000, 0, 0, 0};  // two busy threads
    AERO_CHECK(Este(ProcentNucleu(a, doua), 200.0));
    AERO_CHECK(Este(ProcentNucleu(a, Citire{1000 + 10000000, 7000, 9000, 0, 0, 0}), 0.0));
    AERO_CHECK(!ProcentNucleu(a, a) && !ProcentNucleu(b, a));                       // no time between them, or the wrong way round
    AERO_CHECK(!ProcentNucleu(a, Citire{b.ceas, 6000, 9000, 0, 0, 0}));             // less processor time than before: not the same programs, so no figure
    AERO_CHECK(Este(ProcentProcesor(50, 4), 12.5) && Este(ProcentProcesor(200, 4), 50) && !ProcentProcesor(50, 0));

    // video memory: over a fifth but only 1.5 MB; exactly 32 MB; 35 MB, but under a fifth
    AERO_CHECK(SePotrivescVideo(7, 8.5) && SePotrivescVideo(7, 39) && SePotrivescVideo(200, 235) && SePotrivescVideo(200, 200));
    AERO_CHECK(!SePotrivescVideo(7, 39.5) && !SePotrivescVideo(7, 71) && !SePotrivescVideo(200, 245) && !SePotrivescVideo(200, 155));  // over both, on either side

    std::vector<Citire> citiri(5);
    const std::uint64_t mb[] = {100, 600, 101, 102, 103};
    for (std::size_t i = 0; i < 5; ++i) citiri[i].privata = mb[i] << 20;
    AERO_CHECK(Este(MemorieMb(citiri), 102, 100, 600) && !MemorieMb({}));
    citiri[3].privata.reset();  // one of its processes could not be read then: no figure, not a smaller one
    AERO_CHECK(!MemorieMb(citiri) && !MemorieMb({Citire{}}));
    // one process of a group: gone before it was opened, closed to others, Windows does not say whose it is; a stranger's, ended (its memory read or not); ours, not read or read
    const auto Grup = [](bool deschis, bool negasit, std::optional<bool> alNostru, bool terminat, std::optional<std::uint64_t> memorie) { return MemorieInGrup({deschis, negasit, alNostru, terminat, memorie}); };
    AERO_CHECK(Grup(false, true, {}, false, {}) == 0u && !Grup(false, false, {}, false, {}) && !Grup(true, false, {}, false, 700ull));
    AERO_CHECK(Grup(true, false, false, false, 700ull) == 0u && Grup(true, false, true, true, 700ull) == 0u && Grup(true, false, true, true, {}) == 0u);
    AERO_CHECK(!Grup(true, false, true, false, {}) && Grup(true, false, true, false, 700ull) == 700u);
    // 5 were counted before it, so with it 6. As many as before, or fewer, or a count that is missing: nobody can say
    AERO_CHECK(APornitAltul(5u, 6u) == false && APornitAltul(5u, 7u) == true && APornitAltul(0u, 1u) == false && APornitAltul(0u, 3u) == true);
    AERO_CHECK(!APornitAltul(5u, 5u).has_value() && !APornitAltul(5u, 4u).has_value() && !APornitAltul({}, 6u).has_value() && !APornitAltul(5u, {}).has_value());
    AERO_CHECK(VarfulSePotriveste(100, 100) && VarfulSePotriveste(300, 100) && VarfulSePotriveste(99, 100) && !VarfulSePotriveste(98.9, 100) && !VarfulSePotriveste(0, 100));
    AERO_CHECK(!VarfulSePotriveste(100, 0));  // a program always has some memory
}

}  // namespace aero::test
