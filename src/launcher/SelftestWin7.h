// Aero Game Launcher - the pieces of the selftest's run on the Windows 7 test PC that do not need the window:
// the files TEST_AUTOMAT.cmd wrote with Windows' own tools (read only), the PC line and its fingerprint, the history of the runs
// (istoric.jsonl, kept next to the update folders) and the summary's ASCII. Selftest.cpp drives the rest.
#pragma once
#include <cstdint>
#include <cwctype>
#include <map>
#include <string>
#include <vector>

#include "gfx/DirectX.h"

namespace aero::launcher::win7 {

// A text file written by a Windows tool: UTF-16 LE (wmic; with or without a BOM), UTF-8 (with or without a BOM) or the console's
// code page (systeminfo) -> UTF-8. "" if it is missing or empty.
std::string CitesteText(const std::wstring& fisier);

// wmic's column output ("Name   NumberOfCores") -> one map per row, keyed by the header's names
std::vector<std::map<std::string, std::string>> TabelWmic(const std::string& text);

// The PC: the summary's "PC:" line and the fingerprint (processor, video card, its driver, memory, screen)
struct Pc {
    std::string cpu, ghz, nuclee, memorie, placa, vram, dx, driver, ecran, windows;
    bool proces32 = false;                        // read by a 32-bit process: the video memory may be cut, and Linie() says so
    std::string Linie() const;                    // "PC: Core 2 Quad Q9400 2.7 GHz, 4 nuclee | 4 GB | GeForce GTX 750, <VRAM> MB, DX 11.0, ..."
    std::string Amprenta() const;                 // 12 hex characters of the SHA-256 of the five parts
    std::string Schimbat(const Pc& vechi) const;  // "placa video: A -> B; driver: C -> D" ("" = the same PC)
};
// `sysinfo` = the folder TEST_AUTOMAT.cmd filled (procesor.txt, placa_video.txt, dxdiag.txt; any may be missing). The video card
// comes from the graphics engine (DXGI) when it knows it; the processor from CPUID; memory, cores and screen from Windows.
Pc CitestePc(const std::wstring& sysinfo, const std::wstring& placa, std::uint64_t vram, int nivelD3D, const std::string& windows);

// What Windows' own tool says of the PC's DirectX (dxdiag.txt): what the version card says has to be the same (ui.card_directx)
struct DxDiag {
    int versiune = 0;  // "DirectX Version": the one that this Windows has; 0 = not in the text
    int ddi = 0;       // "DDI Version" of the card, its first number: the newest one that the driver knows; 0 = not there
    int nivel = 0;     // the first of the card's "Feature Levels" (0xc200 = 12_2); 0 = not there (Windows 7 does not write them)
};
DxDiag CitesteDxDiag(const std::string& text, const std::string& placa);
// Do they say the same? A card whose driver knows no DirectX 12 has 11, though dxdiag writes that Windows has 12. What it did not write is not compared
bool AcelasiDirectX(const gfx::DirectX& fisa, const DxDiag& dx);

struct JocIstoric {
    std::string nume, exe, insigna;
    std::uint64_t marime = 0, data = 0;  // the exe's size and last write time (FILETIME as one number)
};
struct Rulare {
    std::string eticheta, data;
    std::string exeSha256;  // which exe ran: two builds can have the same label ("" in the lines written before it was kept)
    int cod = 1;  // 0 = DA, 3 = DA + manual tests, 1 = NU
    Pc pc;
    std::map<std::string, double> perf;  // "start_ms", "library_ms", "scan_ms", "frames_p95_ms", "memory_mb", ...
    std::vector<JocIstoric> jocuri;
};
std::string InJson(const Rulare& r);  // one line, without the newline
bool DinJson(const std::string& linie, Rulare& r);
// istoric.jsonl: every run that could be read, oldest first (a damaged line is skipped, never fatal)
// `necitit` = the file is there and could not be read (held by another program, too big): the runs in it are not known, so it must not be written over
std::vector<Rulare> CitesteIstoric(const std::wstring& fisier, bool* necitit = nullptr);

// The same text twice: `en` for the JSON report (the selftest is a public function), `ro` for this PC's own files, with diacritics in
// jocuri_win7.txt and performanta_win7.txt and through Ascii() in the summary
struct Text {
    std::string en, ro;
    Text& operator+=(const Text& t) {
        en += t.en;
        ro += t.ro;
        return *this;
    }
};
inline Text operator+(Text a, const Text& b) { return a += b; }

// What today's numbers are compared with, by the label and the start of that exe's SHA-256: "V0.9 Build 0 (exe a1b2c3d4)"; a run of
// another exe with this build's label (`eticheta`, `sha`) is called "another build with the same label". No run (null): empty
Text Baza(const Rulare* r, const std::string& eticheta, const std::string& sha);

// The update's own checks (test_win7.json): what was asked, and what became of it in this run
struct Ceruta {
    std::string test, ce;     // its name in the selftest, and what it means
    bool obligatorie = true;  // the update is not accepted without it
    bool exista = false, ok = false, sarita = false;
    Text motiv;               // why it was skipped
    std::string dacaSarita;   // what the person can do about it ("" = nothing)
};
struct Cerute {
    int bune = 0, total = 0;
    std::vector<Text> rele, sarite;
    std::vector<std::string> deFacut;  // `dacaSarita` of the obligatory ones that were skipped, each once
    Text Detaliu() const;
};
// A check that had nothing to look at on this PC was not passed: it is listed apart, with its reason, and is a NO when it was obligatory
Cerute Judeca(const std::vector<Ceruta>& cerute);

// The first line after a NO: why, in Romanian, for the person in front of the PC. Without the checks' names, which are further down, for whoever repairs it.
// `ce` is what the folder's own list says the check means ("" = it is not in the list), `ro` what the check itself found
struct Picata {
    std::string nume, ce, ro;
};
std::string DeCe(const std::vector<Picata>& rele, bool deFacut);

// Why Aero Modern is not measured. `permis` = the card can draw it, only that it is not one Auto would choose it for: a person still can. `fereastraBuna` = the
// window has the card's best engine, so it is the card that is under Aero Modern's minimum
inline Text DeCeFaraModern(bool permis, bool fereastraBuna) {
    if (permis) return {"Aero Modern: skipped - under the recommended card; it can be chosen by hand", "Aero Modern: sărit - sub placa recomandată; se poate alege de mână"};
    if (fereastraBuna) return {"Aero Modern: skipped - the card is under Aero Modern's minimum (correct)", "Aero Modern: sărit - placa e sub minimul Aero Modern (corect)"};
    return {"Aero Modern: skipped - the window has not got the card's best engine (gfx.window)", "Aero Modern: sărit - fereastra nu a primit motorul bun al plăcii (gfx.window)"};
}
// lib.scan found no game. With real drives walked (`discuri`), every place to its end (`necautate` = those that did not answer or reached the folder limit), that
// is a PC without games: nothing to check, so skipped. Anything else is a failure: nothing was tested
inline bool FaraJocuri(std::size_t discuri, std::size_t necautate, bool cautareaEBuna, std::size_t jocuri) {
    return discuri != 0 && necautate == 0 && cautareaEBuna && jocuri == 0;
}

// start.shim: whether a program under this file name is left alone by Windows. `strat` = a compatibility layer was on it before its first line (PazaDlluri::strat). Only
// Windows 7 is asked about that; "launch" in the name is wrong on every Windows, or it would first be seen on the Windows 7 PC (common/NumeExe.h)
inline bool FaraStrat(bool windows7, bool strat, std::wstring nume) {
    for (wchar_t& c : nume) c = static_cast<wchar_t>(std::towlower(c));
    return nume.find(L"launch") == std::wstring::npos && !(windows7 && strat);
}

// ASCII for the Windows 7 console: Romanian (and other Latin) letters without their marks, anything else '?'
std::string Ascii(const std::string& utf8);

}  // namespace aero::launcher::win7
