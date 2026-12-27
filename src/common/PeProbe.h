// Aero Game Launcher - the EXE detection behind the architecture badge.
// For the same bytes it gives the same result as tools/exe_probe.py, the reference: tests\pe\expected.json is written by that
// script (tests\pe\make_corpus.py) and AeroTests compares every field. Only the headers are read, every offset is checked
// against the file size, so a truncated or corrupt file gives a result, never a crash. A file is read in 64 KiB blocks, only
// where the headers point: a game of several gigabytes costs a few reads.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace aero::pe {

enum class Tip {
    NuEExe,         // "not-exe"
    Biti16,         // "16-bit" (NE)
    Biti32,         // "32-bit"
    Biti64,         // "64-bit"
    Arm64,          // "ARM64"
    NetAnyCpu,      // ".NET (AnyCPU)": x86 in the PE header, but runs as 64-bit on 64-bit Windows
    Net32Preferat,  // ".NET (32-bit preferred)"
    MsDos,          // "MS-DOS"
    Altul,          // "other" (LE/LX, ARMNT, IA64, unknown machine, bad optional header)
    Eroare,         // "error": the file could not be opened or read
};

// the exact 'kind' text of exe_probe.py
const char* Nume(Tip t) noexcept;

struct Rezultat {
    Tip tip = Tip::Eroare;
    std::string format;     // "", "NE", "LE", "LX", "MZ", "PE" (bad optional header), "PE32", "PE32+"
    std::string tintaNe;    // NE only: "OS/2", "Windows" or "?"
    std::string eroare;     // "bad optional header", or why the file could not be read
    // PE only (format PE32 / PE32+):
    std::uint16_t masina = 0;
    std::string masinaText;  // "x86", "x64", "ARM64", "ARMNT", "IA64" or "0x1c0" (lower-case hex, like Python's hex())
    std::uint32_t timestamp = 0;
    bool largeAddressAware = false;
    bool dll = false;
    // the values below are the numbers when present; the texts are exactly what exe_probe.py prints ("None" when missing)
    std::uint16_t osMajor = 0, osMinor = 0, subsistemMajor = 0, subsistemMinor = 0, subsistem = 0;
    std::string osVersiune, subsistemVersiune, subsistemText;  // "6.1", "6.1", "gui" / "console" / "16"
    std::vector<std::string> sectiuni;   // section names (UTF-8; a byte above 0x7F becomes U+FFFD, like Python's "replace")
    std::vector<std::string> importuri;  // "kernel32.dll", ..., then the delay-loaded ones as "d3d9.dll (delay)"
    bool dotnet = false;                 // has a CLR header (DataDirectory[14] inside a section)
    std::uint32_t clrFlags = 0;
};

Rezultat Sondeaza(const std::uint8_t* date, std::size_t n);
// Reads the file (any folder: reading game folders is not restricted). tip == Eroare if it cannot be opened or read.
Rezultat SondeazaFisier(const std::wstring& cale);

}  // namespace aero::pe
