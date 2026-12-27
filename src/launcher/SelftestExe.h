// Aero Game Launcher - the selftest's `exe` group and its test library: seven of tests\pe's samples,
// one per badge (MS-DOS, 16-bit, 32-bit, 64-bit, ARM64, .NET AnyCPU, .NET 32-bit preferred), rebuilt here byte for byte the way
// tests\pe\make_corpus.py
// builds them. AeroTests checks they are identical to the .bin files, whose results tools/exe_probe.py wrote in expected.json, so
// "the same result as exe_probe.py" holds on a PC that has no tests\ folder (the Windows 7 test PC). None of them is a program:
// headers and one RET, never run.
#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "common/PeProbe.h"

namespace aero::launcher::exe {

struct Mostra {
    const char* nume;  // the file's name in tests\pe
    std::vector<std::uint8_t> date;
    pe::Tip asteptat;
};

std::vector<Mostra> Mostre();
inline constexpr wchar_t kDosarMostre[] = L"selftest_exe";  // where the `exe` group writes them, under the data folder

// lib: the test library. Without --library and without --scan-real the test writes it itself, in data\sl\, from
// Mostre() (so it exists on a PC without tests\ too): one game per badge, a path with diacritics and spaces, the exe two folders down,
// and three files that are NOT games (an uninstaller, a redistributable, a folder with only an installer). lib.scan wants exactly these
// games, each with its badge. The folder is removed before the report is written (fs.cleanup); the selftest never writes
// data\library.json, so nothing is left that points into it. The name is short because the test must work in every folder an update fits in (update/LimiteCai.h); AeroTests writes it in the longest one.
inline constexpr wchar_t kDosarBiblioteca[] = L"sl";
struct FisierTest {
    const wchar_t* cale;    // under data\sl
    const char* mostra;     // Mostra::nume
    const wchar_t* joc;     // the name the library must show; nullptr = must not become a game
    pe::Tip tip;
};
std::span<const FisierTest> BibliotecaTest();
bool ScrieBibliotecaTest(const std::wstring& dosar, std::string* e);

}  // namespace aero::launcher::exe
