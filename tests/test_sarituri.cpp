// Tests: no test may leave early without saying so. A test that cannot run on this PC goes through Sarite(), which counts what is missing and puts it on the
// last line; one that only prints a note, or only returns, leaves a last line that says "OK" for something nobody looked at.
// Looked for in the sources, in every function called Test...: a "return;" with no AERO_CHECK (which has failed by then) and no Sarite just before it, and,
// anywhere, a printed note that something was not checked. What this cannot see: checks inside an "if" that has no "else" (those are for whoever reads the test).
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Fs.h"
#include "common/Json.h"

namespace aero::test {
namespace {

// "line: what is wrong", for each
std::vector<std::string> Tacute(const std::string& sursa) {
    std::vector<std::string> randuri(1), r;
    for (const char c : sursa) {
        if (c == '\n') randuri.emplace_back();
        else if (c != '\r') randuri.back() += c;
    }
    bool inTest = false;
    for (std::size_t i = 0; i < randuri.size(); ++i) {
        const std::string& x = randuri[i];
        const auto Are = [](const std::string& rand, const char* ce) { return rand.find(ce) != std::string::npos; };
        if (x.rfind("void Test", 0) == 0) inTest = true;
        if (x.rfind("}", 0) == 0) inTest = false;
        const std::size_t adanc = x.find_first_not_of(' ');
        if (inTest && Are(x, (std::string("ret") + "urn;").c_str()) && adanc <= 8) {  // deeper is inside a function of its own (a lambda)
            bool spus = Are(x, "Sarite(");
            for (std::size_t k = 1; k <= 3 && k <= i; ++k) spus = spus || Are(randuri[i - k], "AERO_CHECK(") || Are(randuri[i - k], "Sarite(");
            if (!spus) r.push_back(std::to_string(i + 1) + ": it leaves, and nobody hears about it");
        }
        // in pieces: this file is looked at too
        const auto Nota = [&](const char* a, const char* b) { return Are(x, "printf(") && Are(x, (std::string(a) + b).c_str()); };
        if (Nota("not ", "checked") || Nota("runs ", "only") || Nota("skip", "ped")) r.push_back(std::to_string(i + 1) + ": a note instead of Sarite");
    }
    return r;
}

std::string DosarTeste() {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    return json::Utf8(fs::CaleCompleta(exe.substr(0, exe.find_last_of(L'\\')) + L"\\..\\..\\..\\tests"));
}

}  // namespace

void TestSarituri() {
    // first, that one would be seen. (Leaving, written in two pieces: this file is one of those that are looked at)
    using V = std::vector<std::string>;
    const std::string pleaca = std::string("ret") + "urn;";
    AERO_CHECK(Tacute("void TestX() {\n    if (!Exista(d)) " + pleaca + "\n    AERO_CHECK(true);\n}\n") == V{"2: it leaves, and nobody hears about it"});
    AERO_CHECK(Tacute("void TestX() {\n    if (!Exista(d)) {\n        std::printf(\"info: no folder\\n\");\n        " + pleaca + "\n    }\n}\n") ==
               V{"4: it leaves, and nobody hears about it"});
    AERO_CHECK(Tacute(std::string("void TestX() {\n    std::printf(\"  note: this was not ") + "checked\\n\");\n}\n") == V{"2: a note instead of Sarite"});
    // these are said
    AERO_CHECK(Tacute("void TestX() {\n    AERO_CHECK(bun);\n    if (!bun) " + pleaca + "\n    if (!placa) return Sarite(3, \"no card\");\n}\nvoid Ajutor() {\n    " + pleaca +
                      "\n}\n").empty());
    AERO_CHECK(Tacute("void TestX() {\n    Fir([&] {\n            if (!h) " + pleaca + "\n    });\n}\n").empty());

    const std::wstring dosar = json::Utf16(DosarTeste());
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + L"\\*.cpp").c_str(), &f);
    AERO_CHECK(h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) return;
    int fisiere = 0, teste = 0;
    bool toate = true;
    do {
        std::vector<std::uint8_t> b;
        std::string e;
        toate = fs::CitesteFisier(dosar + L"\\" + f.cFileName, b, 16u << 20, &e) && toate;
        ++fisiere;
        teste += std::wstring(f.cFileName).rfind(L"test_", 0) == 0;
        for (const std::string& x : Tacute(std::string(b.begin(), b.end()))) {
            std::printf("  the test %s:%s\n", json::Utf8(f.cFileName).c_str(), x.c_str());
            toate = false;
        }
    } while (FindNextFileW(h, &f));
    FindClose(h);
    AERO_CHECK(toate && fisiere >= 25);

    // every module that Test.h knows is one that main.cpp runs: one that was written and forgotten there would be missed by nobody
    std::vector<std::uint8_t> h1, m1;
    std::string e;
    AERO_CHECK(fs::CitesteFisier(dosar + L"\\Test.h", h1, 1u << 20, &e) && fs::CitesteFisier(dosar + L"\\main.cpp", m1, 1u << 20, &e));
    const std::string antet(h1.begin(), h1.end()), ruleaza(m1.begin(), m1.end());
    int module = 0;
    for (std::size_t p = antet.find("\nvoid Test"); p != std::string::npos; p = antet.find("\nvoid Test", p + 1)) {
        const std::string nume = antet.substr(p + 6, antet.find('(', p) - p - 6);
        // the whole row, from its beginning: one behind "//" is not run
        const bool este = ruleaza.find(nume == "TestStari" ? "\n    if (!faraStari && !doarUnele) aero::test::TestStari();" : "\n    {\"" + nume + "\", aero::test::" + nume + "},") != std::string::npos;
        if (!este) std::printf("  the module %s is in Test.h, and main.cpp does not run it\n", nume.c_str());
        AERO_CHECK(este);
        ++module;
    }
    AERO_CHECK(module == teste);  // a file of tests, a module: one that is not even in Test.h would run nowhere
}

}  // namespace aero::test
