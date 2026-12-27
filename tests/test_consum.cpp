// Tests: the requirements tool, measuring a program that uses a known amount of memory and processor (Consum.h). Every figure is compared with what was asked
// of that program, over what the same program takes when it is asked for nothing.
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "Consum.h"
#include "PornireLauncher.h"
#include "Test.h"

namespace aero::test {
namespace {

using namespace aero::app::cifre;
using V = std::vector<std::wstring>;

void TestLinia() {
    Consum c;
    AERO_CHECK(CitesteConsum({L"300", L"50", L"20"}, c) && c.mb == 300 && c.procent == 50 && c.secunde == 20 && c.varf == 0 && c.scrieri == 0 && !c.copil);
    AERO_CHECK(LinieConsum(c) == L"300 50 20");
    AERO_CHECK(CitesteConsum({L"100", L"0", L"20", L"--child", L"--write", L"7", L"--spike", L"500"}, c) && c.varf == 500 && c.scrieri == 7 && c.copil);
    AERO_CHECK(LinieConsum(c) == L"100 0 20 --spike 500 --write 7 --child" && !c.inchis);
    AERO_CHECK(CitesteConsum({L"1", L"0", L"2", L"--closed", L"--child"}, c) && c.inchis && c.copil && LinieConsum(c) == L"1 0 2 --child --closed");
    for (const V& rea : {V{}, V{L"300"}, V{L"300", L"50"}, V{L"300", L"50", L"0"}, V{L"300", L"101", L"20"}, V{L"-1", L"0", L"20"}, V{L"300 ", L"50", L"20"}, V{L"3", L"5", L"2", L"9"},
                         V{L"3", L"5", L"2", L"--spike"}, V{L"3", L"5", L"2", L"--spike", L"0"}, V{L"3", L"5", L"2", L"--spike", L"--child"}, V{L"3", L"5", L"2", L"--child", L"--child"}})
        AERO_CHECK(!CitesteConsum(rea, c));
}

bool Aproape(const std::optional<double>& x, double asteptat, double abatere) { return x && std::fabs(*x - asteptat) <= abatere; }

// Programs that run at the same time, read at moments the test chooses, not every 250 ms: whether a reading falls on a peak of 100 ms must not be luck
class Cadran {
public:
    Cadran(const std::vector<Consum>& ce, bool faraJob = false) : inceput_(GetTickCount64()) {
        for (const Consum& c : ce) m_.push_back(std::make_unique<ConsumMasurat>(c, faraJob));
        citiri_.resize(m_.size());
        for (const auto& m : m_) AERO_CHECK(*m && m->CopiiNumarati() == !faraJob);
    }
    void Citeste(ULONGLONG ms) {  // since they were started
        for (ULONGLONG t; (t = GetTickCount64() - inceput_) < ms;) Sleep(static_cast<DWORD>(ms - t));
        for (std::size_t i = 0; i < m_.size(); ++i) {
            const std::optional<Citire> c = m_[i]->Citeste();
            AERO_CHECK(c.has_value());
            citiri_[i].push_back(c.value_or(Citire{}));
        }
    }
    const ConsumMasurat& operator[](std::size_t i) const { return *m_[i]; }
    const std::vector<Citire>& Citiri(std::size_t i) const { return citiri_[i]; }
    std::optional<double> Procesor(std::size_t i) const { return ProcentNucleu(citiri_[i].front(), citiri_[i].back()); }
    double Memoria(std::size_t i) const { return MemorieMb(citiri_[i]).value_or(Rezumat{}).mediana; }
    double Varful(std::size_t i) const { return Mb(m_[i]->Varf().value_or(0)); }
    // The program itself knows whether the PC gave it the processor time it wanted (Consum.h): if not, its percent says nothing about the tool
    void VerificaProcesor(std::size_t i, double asteptat) const {
        const int cod = m_[i]->Cod(10000);
        if (cod == 3) return Sarite(1, "the PC was too busy for the test program to use the processor time it was asked to");
        AERO_CHECK(cod == 0 && Aproape(Procesor(i), asteptat, 3));
    }

private:
    ULONGLONG inceput_;
    std::vector<std::unique_ptr<ConsumMasurat>> m_;
    std::vector<std::vector<Citire>> citiri_;
};

struct Gol {
    double memoria = 0, varful = 0;
};

// What the program takes for itself, then: 300 MB and half a core; a peak of 500 MB for 100 ms; another one like it; seven writes
Gol TestCifreleStiute() {
    enum { Nimic, Mare, Varf, Copil, Scrie };
    Cadran c({{0, 0, 20}, {300, 50, 20}, {100, 0, 20, 500}, {100, 25, 20, 0, 0, true}, {0, 0, 20, 0, 7, true}});
    for (const ULONGLONG ms : {2000, 9000, 11500, 18000}) c.Citeste(ms);  // the peak and the writes are at 10 s
    const Gol gol{c.Memoria(Nimic), c.Varful(Nimic)};
    std::printf("info: the test program: %.1f MB by itself, peak %.1f, %.2f%% of a core\n", gol.memoria, gol.varful, c.Procesor(Nimic).value_or(-1));
    std::printf("info: over it, 300 MB and 50%%: %.1f MB, %.1f%% · 100 MB, 500 more for 100 ms: %.1f MB, peak %.1f · two of 100 MB and 25%%: %.1f MB, %.1f%%, peak %.1f\n",
                c.Memoria(Mare) - gol.memoria, c.Procesor(Mare).value_or(-1), c.Memoria(Varf) - gol.memoria, c.Varful(Varf) - gol.varful, c.Memoria(Copil) - 2 * gol.memoria,
                c.Procesor(Copil).value_or(-1), c.Varful(Copil) - 2 * gol.varful);

    AERO_CHECK(gol.memoria > 0.2 && gol.memoria < 60);
    AERO_CHECK(c.Procesor(Nimic).value_or(100) < 1);
    AERO_CHECK(std::fabs(c.Memoria(Mare) - gol.memoria - 300) <= 5);
    c.VerificaProcesor(Mare, 50);
    AERO_CHECK(c[Mare].Cod(10000) != 4 && c[Varf].Cod(10000) == 0);
    // half of its work is in the kernel, or a tool that forgets the kernel's time would not be seen above
    const Citire &m1 = c.Citiri(Mare).front(), &m2 = c.Citiri(Mare).back();
    const double kernel = static_cast<double>(m2.kernel - m1.kernel), alLui = static_cast<double>(m2.utilizator - m1.utilizator);
    AERO_CHECK(kernel > alLui / 2 && alLui > kernel / 2);
    // the readings before and after the peak do not know about it; Windows does
    AERO_CHECK(std::fabs(MemorieMb(c.Citiri(Varf)).value_or(Rezumat{}).maxim - gol.memoria - 100) <= 5);
    AERO_CHECK(std::fabs(c.Varful(Varf) - gol.varful - 600) <= 5);
    AERO_CHECK(std::fabs(c.Memoria(Copil) - 2 * (gol.memoria + 100)) <= 5);
    AERO_CHECK(std::fabs(c.Varful(Copil) - 2 * (gol.varful + 100)) <= 5);
    c.VerificaProcesor(Copil, 50);
    const Citire &a = c.Citiri(Scrie).front(), &b = c.Citiri(Scrie).back(), &g = c.Citiri(Nimic).front(), &h = c.Citiri(Nimic).back();
    AERO_CHECK(b.scrieri - a.scrieri == 14 && b.scrisi - a.scrisi == 14000);  // two of them, seven times 1000 bytes each
    AERO_CHECK(h.scrieri == g.scrieri && h.scrisi == g.scrisi);
    return gol;
}

// The loop: a reading at the start, one every quarter of a second, one at the end; none after the program has gone, but its peak is still known
void TestUrmarirea(const Gol& gol) {
    const ConsumMasurat m({50, 0, 2});
    const std::vector<Citire> r = m.Urmareste(1000);
    AERO_CHECK(r.size() >= 4 && r.size() <= 6 && r.back().ceas - r.front().ceas >= 9900000 && r.back().ceas - r.front().ceas < 15000000);
    const ULONGLONG t = GetTickCount64();
    const std::vector<Citire> panaLaCapat = m.Urmareste(20000);
    AERO_CHECK(!panaLaCapat.empty() && GetTickCount64() - t < 5000);
    AERO_CHECK(m.Cod(0) == 0 && !m.Citeste() && m.Urmareste(1000).empty());
    AERO_CHECK(std::fabs(Mb(m.Varf().value_or(0)) - gol.varful - 50) <= 5);
}

// What the closed programs below need: a right that is on goes off, and comes back. Tried with one that every program has on, to go through folders; the debug one is on only for what a build
// server's tools start
void TestDreptul() {
    constexpr const wchar_t* kTreceri = L"SeChangeNotifyPrivilege";
    const bool depanare = AreDrept(kDreptDepanare);
    std::printf("info: the debug right: %s\n", depanare ? "on" : "off");
    AERO_CHECK(AreDrept(kTreceri) && !AreDrept(L"no such right"));
    {
        const FaraDrept una(kTreceri), alta(kDreptDepanare);
        AERO_CHECK(!AreDrept(kTreceri) && !AreDrept(kDreptDepanare));
    }
    AERO_CHECK(AreDrept(kTreceri) && AreDrept(kDreptDepanare) == depanare);
}

// A program that does not let itself be read, alone or as the child of one that does; more programs than the first list has room for (16); one that has ended
// while the others run. A sum without one of them is never given
void TestNecitite(const Gol& gol) {
    const FaraDrept fara(kDreptDepanare);
    {
        const ConsumMasurat singur({100, 0, 4, 0, 0, false, true}), copil({100, 0, 4, 0, 0, true, true}), deschis({100, 0, 4, 0, 0, true});
        Sleep(1500);
        const auto a = singur.Citeste(), b = copil.Citeste(), c = deschis.Citeste();
        AERO_CHECK(a && !a->privata && b && !b->privata && c && c->privata);  // the rest of the reading is still there: from the job
        AERO_CHECK(!MemorieMb(singur.Urmareste(300)) && !MemorieMb(copil.Urmareste(300)));
        AERO_CHECK(std::fabs(Mb(singur.Varf().value_or(0)) - gol.varful - 100) <= 5 && singur.Cod(10000) == 0);  // it did run, with its 100 MB
    }
    const ConsumMasurat multi({2, 0, 5, 0, 0, false, false, 19});
    Sleep(2500);
    const auto x = multi.Citeste();
    AERO_CHECK(x && x->privata && std::fabs(Mb(*x->privata) - 20 * (gol.memoria + 2)) <= 20);
    const ConsumMasurat scurt({50, 0, 4, 0, 0, false, false, 0, 1});  // its child ends after a second
    Sleep(2500);
    const auto y = scurt.Citeste();
    AERO_CHECK(y && y->privata && std::fabs(Mb(*y->privata) - gol.memoria - 50) <= 5);

    // one that ends between the moment its number was read and the moment it is asked: held here, so its number is still its own. It has ended; it is not one that
    // cannot be read, which would leave the whole sum unknown
    const HANDLE p = PornesteConsum({10, 0, 1});
    const DWORD pid = GetProcessId(p);
    Sleep(300);
    const UnProces viu = CitesteProces(pid);
    AERO_CHECK(p && viu.deschis && !viu.terminat && Mb(viu.memorie.value_or(0)) > 5 && WaitForSingleObject(p, 20000) == WAIT_OBJECT_0);
    const UnProces dus = CitesteProces(pid);
    AERO_CHECK(dus.deschis && dus.terminat && MemorieInGrup(dus) == std::uint64_t{0});
    if (p) CloseHandle(p);
}

// how many programs run now in the job this process is in
DWORD InJob() {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION b{};
    return QueryInformationJobObject(nullptr, JobObjectBasicAccountingInformation, &b, sizeof b, nullptr) ? b.ActiveProcesses : 0;
}

// The tool itself started inside a job that lets nothing out. Since Windows 8 a second job inside it is allowed; Windows 7 refuses it, and only the program
// itself can be read: here that is asked for, because this Windows does not refuse
void TestInAltJob(const Gol& gol) {
    AERO_CHECK(IntraInJob());
    {
        Cadran c({{50, 0, 4, 0, 0, true}});
        c.Citeste(1500);
        AERO_CHECK(c[0].Pasi() == "the outer job lets nothing out; in a job of its own" && std::fabs(c.Memoria(0) - 2 * (gol.memoria + 50)) <= 5);
        AERO_CHECK(!c[0].ACreatCopii());  // they are counted: nobody has to ask
        AERO_CHECK(InJob() == 3);
    }
    // it was let go in the middle of its time: it has ended, and so has the one it had started. Only this process is left in the job
    for (int i = 0; i < 100 && InJob() != 1; ++i) Sleep(20);
    AERO_CHECK(InJob() == 1);
    {
        Cadran c({{100, 25, 6, 200}}, true);  // its peak at 3 s
        for (const ULONGLONG ms : {1000, 2500, 5000}) c.Citeste(ms);
        AERO_CHECK(c[0].Pasi() == "the outer job lets nothing out; without a job" && c[0].ACreatCopii() == std::optional(false));
        AERO_CHECK(std::fabs(c.Memoria(0) - gol.memoria - 100) <= 5);
        AERO_CHECK(std::fabs(c.Varful(0) - gol.varful - 300) <= 5);
        c.VerificaProcesor(0, 25);
        AERO_CHECK(std::fabs(c.Varful(0) - gol.varful - 300) <= 5);  // it has ended, and Windows still knows
    }
    {
        Cadran c({{50, 0, 3, 0, 3, true}}, true);
        for (const ULONGLONG ms : {1000, 2500}) c.Citeste(ms);
        AERO_CHECK(c[0].ACreatCopii() == std::optional(true));                       // the run is refused for it
        AERO_CHECK(std::fabs(c.Memoria(0) - gol.memoria - 50) <= 5);                 // only itself
        AERO_CHECK(c.Citiri(0).back().scrieri - c.Citiri(0).front().scrieri == 3 && c.Citiri(0).back().scrisi - c.Citiri(0).front().scrisi == 3000);
    }
}

}  // namespace

void TestConsum() {
    TestLinia();
    const Gol gol = TestCifreleStiute();
    TestUrmarirea(gol);
    TestDreptul();
    TestNecitite(gol);
    TestInAltJob(gol);
}

}  // namespace aero::test
