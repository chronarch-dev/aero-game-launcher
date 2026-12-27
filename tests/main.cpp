// Aero Game Launcher - the unit tests (AeroTests.exe, console). Run: out\x64\Release\AeroTests.exe (exit code 0 = all passed).
// The test data (tests\pe\, tests\keys\) is found three folders above the exe: out\<Platform>\<Configuration>\AeroTests.exe.
// Every module adds its own tests\test_<module>.cpp and one line below. AeroTests also runs on GitHub (Windows Server):
// no test may require the real PC to be an official Windows (the Windows check of the real PC is the selftest's job).
#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "Consum.h"
#include "FalsLauncher.h"
#include "Test.h"

namespace {
int g_run = 0;
int g_failed = 0;
int g_sarite = 0;

struct Modul {
    const char* nume;
    void (*ruleaza)();
};
// in the order that they run in
constexpr Modul kModule[] = {
    {"TestSarituri", aero::test::TestSarituri},
    {"TestBuildInfo", aero::test::TestBuildInfo},
    {"TestWindows", aero::test::TestWindows},
    {"TestCore", aero::test::TestCore},
    {"TestPe", aero::test::TestPe},
    {"TestI18n", aero::test::TestI18n},
    {"TestUpdate", aero::test::TestUpdate},
    {"TestReparatii", aero::test::TestReparatii},
    {"TestCai", aero::test::TestCai},
    {"TestOnline", aero::test::TestOnline},
    {"TestInstalator", aero::test::TestInstalator},
    {"TestSetup", aero::test::TestSetup},
    {"TestLive", aero::test::TestLive},
    {"TestWin7", aero::test::TestWin7},
    {"TestJonctiune", aero::test::TestJonctiune},
    {"TestGfx", aero::test::TestGfx},
    {"TestText", aero::test::TestText},
    {"TestMotoare", aero::test::TestMotoare},
    {"TestApp", aero::test::TestApp},
    {"TestUi", aero::test::TestUi},
    {"TestIconita", aero::test::TestIconita},
    {"TestCifre", aero::test::TestCifre},
    {"TestCerinte", aero::test::TestCerinte},
    {"TestTimpi", aero::test::TestTimpi},
    {"TestPlaca", aero::test::TestPlaca},
    {"TestUnealta", aero::test::TestUnealta},
    {"TestConsum", aero::test::TestConsum},  // the last one: it ends with this process tied to a job
};
}  // namespace

namespace aero::test {

void Check(bool ok, const char* what, const char* file, int line) {
    ++g_run;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL %s:%d  %s\n", file, line, what);
    }
}

void Sarite(int n, const char* deCe) {
    g_sarite += n;
    std::printf("SKIPPED %d checks: %s\n", n, deCe);
}

int Rulate() { return g_run; }
int Picate() { return g_failed; }

}  // namespace aero::test

// No argument = everything. In parts, each in a process of its own: --states = only the 440 states of an interrupted update (the disk's speed), --no-states = everything else,
// --only TestApp+TestUi = those modules, --list = the modules' names. Two parts at once need a folder each: the tests write beside the exe.
int wmain(int argc, wchar_t** argv) {
    const std::wstring_view a = argc > 1 ? argv[1] : L"";
    if (a == L"--consume") {  // the canary of the requirements tool, not a test (Consum.h); under another name too, so before the next one
        aero::test::Consum c;
        if (aero::test::CitesteConsum({argv + 2, argv + argc}, c)) return aero::test::Consuma(c);
        std::printf("FAIL: AeroTests --consume <MB> <percent of one core> <seconds> [--spike <MB>] [--write <times>] [--child]\n");
        return 2;
    }
    if (const auto cod = aero::test::CaLauncher({argv + 1, argv + argc})) return *cod;  // one that stands for the launcher the requirements tool measures
    if (aero::test::LasaLinia()) return 0;  // a copy of this program that stands for one of ours
    if (argc == 2 && a == L"--list") {
        for (const Modul& m : kModule) std::printf("%s\n", m.nume);
        return 0;
    }
    const bool doarStari = argc == 2 && a == L"--states", faraStari = argc == 2 && a == L"--no-states", doarUnele = argc == 3 && a == L"--only";
    if (argc > 1 && !doarStari && !faraStari && !doarUnele) {
        std::printf("FAIL: AeroTests [--states | --no-states | --only <module>[+<module>] | --list]\n");
        return 2;
    }
    std::vector<std::string> alese;
    if (doarUnele) {
        std::string nume;
        for (const wchar_t* p = argv[2];; ++p) {
            if (*p && *p != L'+') {
                nume += *p < 128 ? static_cast<char>(*p) : '?';
                continue;
            }
            // a name written wrong would run nothing, and say OK
            if (std::none_of(std::begin(kModule), std::end(kModule), [&](const Modul& m) { return nume == m.nume; }) || std::count(alese.begin(), alese.end(), nume)) {
                std::printf("FAIL: --only: \"%s\" is no module, or is there twice\n", nume.c_str());
                return 2;
            }
            alese.push_back(std::move(nume));
            nume.clear();
            if (!*p) break;
        }
    }
    if (!faraStari && !doarUnele) aero::test::TestStari();
    if (!doarStari) {
        for (const Modul& m : kModule) {
            if (doarUnele && !std::count(alese.begin(), alese.end(), m.nume)) continue;
            const int inainte = g_run + g_sarite;
            m.ruleaza();
            if (g_run + g_sarite == inainte) {  // a module that looked at nothing does not say "OK"
                ++g_failed;
                std::printf("FAIL %s: not one check\n", m.nume);
            }
        }
    }
    const std::string sarite = g_sarite ? ", " + std::to_string(g_sarite) + " skipped (see SKIPPED above)" : "";
    std::printf("%s: %d checks, %d failed%s\n", g_failed ? "FAIL" : "OK", g_run, g_failed, sarite.c_str());
    return g_failed ? 1 : 0;
}
