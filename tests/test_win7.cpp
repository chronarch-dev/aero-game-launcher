// Tests: the Windows 7 test's readers (src/launcher/SelftestWin7, the Windows 7 test PC's run): the files Windows' own tools write
// (wmic = UTF-16 LE with "\r\r\n", with or without a BOM; dxdiag / systeminfo = a code page), wmic's columns (in characters, not
// bytes), the PC line, its fingerprint and what changed, the history (istoric.jsonl) and the summary's ASCII. Files only in
// teste_win7_tmp\ next to AeroTests.exe, removed at the end. Nothing of the real PC is asserted (processor, memory, screen vary).
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/PeProbe.h"
#include "launcher/SelftestExe.h"
#include "launcher/SelftestMem.h"
#include "launcher/SelftestWin7.h"

namespace aero::test {
namespace {

namespace w7 = aero::launcher::win7;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    return aero::fs::ScrieFisier(c, s.data(), s.size(), &e);
}

std::wstring Col(const std::wstring& s, std::size_t w) { return s + std::wstring(w > s.size() ? w - s.size() : 0, L' '); }

std::string Utf16(const std::wstring& w, bool bom) {
    std::string r = bom ? std::string("\xFF\xFE", 2) : std::string();
    r.append(reinterpret_cast<const char*>(w.data()), w.size() * sizeof(wchar_t));
    return r;
}

void TestText(const std::wstring& d) {
    // wmic > file: UTF-16 LE with a BOM, "\r\r\n" after every line, an empty line at the end
    const std::wstring proc = Col(L"MaxClockSpeed", 15) + Col(L"Name", 32) + Col(L"NumberOfCores", 15) + L"\r\r\n" + Col(L"2666", 15) +
                              Col(L"Intel(R) Core(TM)2 Quad  Q9400", 32) + Col(L"4", 15) + L"\r\r\n\r\r\n";
    AERO_CHECK(Pune(d + L"\\procesor.txt", Utf16(proc, true)));
    const std::string t = w7::CitesteText(d + L"\\procesor.txt");
    AERO_CHECK(t.find("Q9400") != std::string::npos && t.find('\0') == std::string::npos);
    const auto p = w7::TabelWmic(t);
    AERO_CHECK(p.size() == 1);
    if (p.size() == 1) {
        AERO_CHECK(p[0].at("MaxClockSpeed") == "2666");
        AERO_CHECK(p[0].at("Name") == "Intel(R) Core(TM)2 Quad  Q9400");
        AERO_CHECK(p[0].at("NumberOfCores") == "4");
    }
    // without a BOM, and a localized name (non-ASCII) before other columns: the columns stay in place
    const std::wstring video = Col(L"AdapterRAM", 12) + Col(L"DriverVersion", 16) + Col(L"Name", 40) + L"\r\r\n" + Col(L"", 12) +
                               Col(L"6.1.7600.16385", 16) + Col(L"Adaptor de afi\x0219" L"are de baz\x0103 Microsoft", 40) + L"\r\r\n" +
                               Col(L"536870912", 12) + Col(L"8.970.100.9001", 16) + Col(L"ATI Radeon HD 4600 Series", 40) + L"\r\r\n";
    AERO_CHECK(Pune(d + L"\\placa_video.txt", Utf16(video, false)));
    const auto v = w7::TabelWmic(w7::CitesteText(d + L"\\placa_video.txt"));
    AERO_CHECK(v.size() == 2);
    if (v.size() == 2) {
        AERO_CHECK(v[0].at("AdapterRAM").empty());
        AERO_CHECK(v[0].at("Name") == "Adaptor de afi\xC8\x99" "are de baz\xC4\x83 Microsoft");
        AERO_CHECK(v[1].at("DriverVersion") == "8.970.100.9001");
        AERO_CHECK(v[1].at("Name") == "ATI Radeon HD 4600 Series");
    }
    // a non-ASCII value BEFORE another column: the next column is where the header says, in characters (in UTF-8 bytes "ș" and
    // "ă" are 2 each, and the old cutting read "4" as " 4"... or lost it)
    const auto q = w7::TabelWmic(aero::json::Utf8(Col(L"Name", 24) + Col(L"NumberOfCores", 15) + L"\r\r\n" +
                                                  Col(L"Procesor \x0219i \x0103\x0103\x0103", 24) + Col(L"4", 15) + L"\r\r\n"));
    AERO_CHECK(q.size() == 1 && q[0].at("NumberOfCores") == "4" && q[0].at("Name") == "Procesor \xC8\x99i \xC4\x83\xC4\x83\xC4\x83");
    AERO_CHECK(w7::TabelWmic("").empty());
    AERO_CHECK(w7::TabelWmic("Name\r\n").empty());  // a header and no row
    // UTF-8 with a BOM, then plain UTF-8, then a code page (not UTF-8): never "" for a file that has text
    AERO_CHECK(Pune(d + L"\\a.txt", "\xEF\xBB\xBF" "DDI Version: 10.1\r\n"));
    AERO_CHECK(w7::CitesteText(d + L"\\a.txt") == "DDI Version: 10.1\r\n");
    AERO_CHECK(Pune(d + L"\\b.txt", "Card name: X\xE9\r\n"));  // 0xE9 alone is not UTF-8
    const std::string b = w7::CitesteText(d + L"\\b.txt");
    AERO_CHECK(b.rfind("Card name: X", 0) == 0 && b.size() > 13);
    AERO_CHECK(w7::CitesteText(d + L"\\lipsa.txt").empty());
}

void TestPc(const std::wstring& d) {
    // dxdiag in the old code page: the driver of the card the graphics engine named, the DDI version when there is no feature level
    AERO_CHECK(Pune(d + L"\\dxdiag.txt",
                    "------------------\r\nDisplay Devices\r\n---------------\r\n          Card name: ATI Radeon HD 4600 Series\r\n"
                    "     Driver Version: 8.970.100.9001\r\n        DDI Version: 10.1\r\n"));
    // the card DXGI names matches a wmic row (case aside): its driver and memory
    w7::Pc a = w7::CitestePc(d, L"ati radeon hd 4600 series", 0, 0, "Windows 7 Ultimate x64");
    AERO_CHECK(a.ghz == "2.7 GHz");
    AERO_CHECK(a.driver == "8.970.100.9001");
    AERO_CHECK(a.vram == "512 MB");
    AERO_CHECK(a.dx == "DX 10.1");
    AERO_CHECK(a.placa == "ati radeon hd 4600 series");
    // two cards, none of them the one DXGI names: no wmic row (never "the first one"), the driver from dxdiag
    w7::Pc b = w7::CitestePc(d, L"NVIDIA GeForce GTX 750", 2147483648ull, 0xb000, "Windows 7 Ultimate x64");
    AERO_CHECK(b.driver == "8.970.100.9001");
    AERO_CHECK(b.vram == "2048 MB");
    AERO_CHECK(b.dx == "DX 11.0");
    AERO_CHECK(b.proces32 == (sizeof(void*) == 4));
    b.proces32 = true;  // the 32-bit build: the memory is there, with the note
    AERO_CHECK(b.Linie().find("2048 MB (proces pe 32 de biti: poate fi mai mica decat valoarea reala), DX 11.0, driver ") != std::string::npos);
    b.proces32 = false;
    const std::string linie = b.Linie();
    AERO_CHECK(linie.rfind("PC: ", 0) == 0 && linie.find("NVIDIA GeForce GTX 750, 2048 MB, DX 11.0, driver 8.970.100.9001") != std::string::npos);
    // the fingerprint: the same PC -> the same 12 characters; another card -> another one, and Schimbat says what
    AERO_CHECK(a.Amprenta().size() == 12);
    w7::Pc a2 = a;
    a2.vram = "1 MB";  // not part of the fingerprint
    AERO_CHECK(a2.Amprenta() == a.Amprenta() && a2.Schimbat(a).empty());
    AERO_CHECK(b.Amprenta() != a.Amprenta());
    const std::string s = b.Schimbat(a);
    AERO_CHECK(s.find("placa video: ati radeon hd 4600 series -> NVIDIA GeForce GTX 750") != std::string::npos);
    // no sysinfo folder at all (TEST_AUTOMAT.cmd could not run wmic): still a line, never a crash
    const w7::Pc c = w7::CitestePc(L"", L"", 0, 0, "");
    AERO_CHECK(c.Linie().find("placa video necunoscuta") != std::string::npos);
}

// dxdiag's text beside the version card's DirectX (ui.card_directx)
void TestDxDiag() {
    using aero::gfx::DirectX;
    const std::string sistem = "System Information\r\n          DirectX Version: DirectX 12\r\n      DX Setup Parameters: Not found\r\n";
    const auto Card = [](const char* nume, const char* ddi, const char* niveluri) {
        return std::string("           Card name: ") + nume + "\r\n      Driver Version: 1.2.3.4\r\n         DDI Version: " + ddi + "\r\n" +
               (*niveluri ? std::string("      Feature Levels: ") + niveluri + "\r\n" : std::string()) + "        Driver Model: WDDM 3.2\r\n";
    };
    // the second card is the one: not the first one's answers, and not those of the one after it
    const std::string text = sistem + Card("Old Card", "11.3", "11_0,10_1") + Card("New  Card 5", "12", "12_2,12_1,12_0,11_1,11_0") + Card("Other", "10.1", "10_1,10_0");
    const w7::DxDiag nou = w7::CitesteDxDiag(text, "new card 5"), vechi = w7::CitesteDxDiag(text, "Old Card"), ultim = w7::CitesteDxDiag(text, "Other");
    AERO_CHECK(nou.versiune == 12 && nou.ddi == 12 && nou.nivel == 0xc200);
    AERO_CHECK(vechi.versiune == 12 && vechi.ddi == 11 && vechi.nivel == 0xb000 && ultim.ddi == 10 && ultim.nivel == 0xa100);
    const w7::DxDiag lipsa = w7::CitesteDxDiag(text, "Card"), gol = w7::CitesteDxDiag("", "Old Card");
    AERO_CHECK(lipsa.versiune == 12 && lipsa.ddi == 0 && lipsa.nivel == 0 && gol.versiune == 0 && gol.ddi == 0 && gol.nivel == 0);
    // Windows 7: no feature levels in it
    const w7::DxDiag w = w7::CitesteDxDiag("DirectX Version: DirectX 11\r\n" + Card("New Card 5", "11", ""), "New Card 5");
    AERO_CHECK(w.versiune == 11 && w.ddi == 11 && w.nivel == 0);
    // the same: the newest, a card whose driver has no DirectX 12, a very old one, Windows 7
    AERO_CHECK(w7::AcelasiDirectX(DirectX{12, 0xc200}, nou) && w7::AcelasiDirectX(DirectX{11, 0xb000}, vechi) && w7::AcelasiDirectX(DirectX{11, 0xa100}, ultim));
    AERO_CHECK(w7::AcelasiDirectX(DirectX{11, 0xb000}, w) && w7::AcelasiDirectX(DirectX{12, 0xc200}, gol) && w7::AcelasiDirectX(DirectX{11, 0xb000}, lipsa));  // what is not written is not compared
    // not the same: the level of the engine that draws, one level less, another version, more than Windows has
    AERO_CHECK(!w7::AcelasiDirectX(DirectX{12, 0xb000}, nou) && !w7::AcelasiDirectX(DirectX{12, 0xc200}, {12, 12, 0xc100}));
    AERO_CHECK(!w7::AcelasiDirectX(DirectX{11, 0xb000}, nou) && !w7::AcelasiDirectX(DirectX{12, 0xb000}, vechi) && !w7::AcelasiDirectX(DirectX{12, 0xb000}, w));
    AERO_CHECK(!w7::AcelasiDirectX(DirectX{12, 0xc200}, {11, 0, 0}) && !w7::AcelasiDirectX(DirectX{0, 0}, nou));
}

void TestIstoric(const std::wstring& d) {
    w7::Rulare r;
    r.eticheta = "V0.9 Build 0 (ALEXANDRIA) Pre-release";
    r.data = "2026-12-05T09:00:00Z";
    r.cod = 3;
    r.pc.cpu = "Core 2 Quad Q9400";
    r.pc.placa = "Radeon HD 4670";
    r.pc.driver = "8.970";
    r.pc.windows = "Windows 7 x64";
    r.perf["start_ms"] = 2400;
    r.perf["frames_p95_ms"] = 7.5;
    w7::JocIstoric j;
    j.nume = "Jocul \xC8\x99" "i \"ghilimele\"";
    j.exe = "D:\\Jocuri\\Joc\\joc.exe";
    j.insigna = "32";
    j.marime = 123456789012ull;
    j.data = 133000000000000000ull;
    r.jocuri.push_back(j);
    const std::string linie = w7::InJson(r);
    AERO_CHECK(linie.find('\n') == std::string::npos);
    w7::Rulare b;
    AERO_CHECK(w7::DinJson(linie, b));
    AERO_CHECK(b.eticheta == r.eticheta && b.data == r.data && b.cod == 3);
    AERO_CHECK(b.pc.Amprenta() == r.pc.Amprenta() && b.pc.windows == r.pc.windows);
    AERO_CHECK(b.perf.size() == 2 && b.perf["start_ms"] == 2400 && b.perf["frames_p95_ms"] == 7.5);
    AERO_CHECK(b.jocuri.size() == 1);
    if (b.jocuri.size() == 1) {
        AERO_CHECK(b.jocuri[0].nume == j.nume && b.jocuri[0].exe == j.exe && b.jocuri[0].insigna == "32");
        AERO_CHECK(b.jocuri[0].marime == j.marime && b.jocuri[0].data == j.data);
    }
    // the file: a damaged line in the middle is skipped, the others read, oldest first
    w7::Rulare r2 = r;
    r2.cod = 0;
    AERO_CHECK(Pune(d + L"\\istoric.jsonl", linie + "\n{stricat\n\n" + w7::InJson(r2) + "\n"));
    const auto ist = w7::CitesteIstoric(d + L"\\istoric.jsonl");
    AERO_CHECK(ist.size() == 2 && ist[0].cod == 3 && ist[1].cod == 0);
    // none yet, or there and not readable: only the second one must not be written over (the runs in it are the ones today's numbers are compared with)
    bool necitit = true;
    AERO_CHECK(w7::CitesteIstoric(d + L"\\lipsa.jsonl", &necitit).empty() && !necitit);
    const HANDLE tine = CreateFileW((d + L"\\istoric.jsonl").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    fs::Rabdare(0);
    AERO_CHECK(tine != INVALID_HANDLE_VALUE && w7::CitesteIstoric(d + L"\\istoric.jsonl", &necitit).empty() && necitit);
    fs::Rabdare(1000);
    CloseHandle(tine);
    AERO_CHECK(w7::CitesteIstoric(d + L"\\istoric.jsonl", &necitit).size() == 2 && !necitit);
    AERO_CHECK(!w7::DinJson("", b) && !w7::DinJson("[]", b));

    // the line keeps which exe ran, and the comparison names it
    const std::string sha = "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90", alta = "ffb2c3d4" + sha.substr(8);
    AERO_CHECK(linie.find("exe_sha256") == std::string::npos && b.exeSha256.empty());  // a line from before it was kept is still read
    r.exeSha256 = sha;
    w7::Rulare c;
    AERO_CHECK(w7::DinJson(w7::InJson(r), c) && c.exeSha256 == sha && c.eticheta == r.eticheta && c.perf.size() == 2);
    const std::string et = r.eticheta;
    // the same exe again; another build of the same label; another label (whatever its exe); a line without the sum
    AERO_CHECK(w7::Baza(&c, et, sha).en == et + " (exe a1b2c3d4)" && w7::Baza(&c, et, sha).ro == et + " (exe a1b2c3d4)");
    AERO_CHECK(w7::Baza(&c, et, alta).en == "another build with the same label (exe a1b2c3d4)");
    AERO_CHECK(w7::Baza(&c, et, alta).ro == "un alt build cu aceea\xC8\x99i etichet\xC4\x83 (exe a1b2c3d4)");
    AERO_CHECK(w7::Baza(&c, "V1.0 Build 1", alta).ro == et + " (exe a1b2c3d4)");
    AERO_CHECK(w7::Baza(&b, et, sha).en == et + " (exe unknown)" && w7::Baza(&b, et, sha).ro == et + " (exe necunoscut)");
    AERO_CHECK(w7::Baza(nullptr, et, sha).en.empty() && w7::Baza(nullptr, et, sha).ro.empty());  // nothing to compare with
    // on the console: the same words without the marks
    AERO_CHECK(w7::Ascii(w7::Baza(&c, et, alta).ro) == "un alt build cu aceeasi eticheta (exe a1b2c3d4)");
    // the two languages stay apart when texts are put together
    w7::Text t = w7::Text{"a", "b"} + w7::Text{"c", "d"};
    t += {"e", "f"};
    AERO_CHECK(t.en == "ace" && t.ro == "bdf");
}

void TestAscii() {
    AERO_CHECK(w7::Ascii("PENTRU RAPORT: DA") == "PENTRU RAPORT: DA");
    AERO_CHECK(w7::Ascii("\xC8\x99" "a" "\xC8\x9B" "\xC4\x83" "\xC3\xAE" "\xC3\xA2" " \xC8\x98" "\xC8\x9A") == "sataia ST");  // ș a ț ă î â Ș Ț
    AERO_CHECK(w7::Ascii("a \xC2\xB7 b \xE2\x86\x92 c \xE2\x80\x9E" "d\xE2\x80\x9D e\xE2\x80\xA6") == "a - b -> c \"d\" e...");  // · → „ ” …
    AERO_CHECK(w7::Ascii("\xE2\x9C\x93") == "?");                                                              // anything else: '?'
    AERO_CHECK(w7::Ascii("tab\there") == "tab here");
    // a UTF-8 letter cut in half never empties the line
    const std::string rupt = std::string("expect.auto: 3 din 4 ") + "\xC2";
    const std::string a = w7::Ascii(rupt);
    AERO_CHECK(a.rfind("expect.auto: 3 din 4 ", 0) == 0 && a.size() == rupt.size());
    AERO_CHECK(w7::Ascii("").empty());
}

// the update's own checks: one that was skipped is not one that passed
void TestCerute() {
    const auto C = [](const char* test, bool obligatorie, bool exista, bool ok, bool sarita) {
        w7::Ceruta c;
        c.test = test;
        c.ce = "what it is for";
        c.obligatorie = obligatorie;
        c.exista = exista;
        c.ok = ok;
        c.sarita = sarita;
        if (sarita) c.motiv = {"no card", "fără placă"};
        return c;
    };
    w7::Cerute r = w7::Judeca({});
    AERO_CHECK(r.bune == 0 && r.total == 0 && r.rele.empty() && r.sarite.empty());
    r = w7::Judeca({C("a.one", true, true, true, false), C("a.two", false, true, true, false)});
    AERO_CHECK(r.bune == 2 && r.total == 2 && r.rele.empty() && r.sarite.empty() && r.Detaliu().en == "this update's own checks passed: 2 of 2");
    // skipped, and allowed to be: said, with its reason, not counted as passed, and no "no"
    r = w7::Judeca({C("a.one", true, true, true, false), C("a.two", false, true, true, true)});
    AERO_CHECK(r.bune == 1 && r.total == 2 && r.rele.empty() && r.sarite.size() == 1 && r.sarite[0].en == "a.two: no card" && r.sarite[0].ro == "a.two: fără placă");
    AERO_CHECK(r.Detaliu().en == "this update's own checks passed: 1 of 2, skipped: 1 · skipped: a.two: no card");
    // skipped, but obligatory: a "no", and still said among the skipped ones
    r = w7::Judeca({C("a.two", true, true, true, true)});
    AERO_CHECK(r.bune == 0 && r.rele.size() == 1 && r.sarite.size() == 1 && r.rele[0].en == "a.two: skipped, but obligatory: no card" && r.deFacut.empty());
    // what the person can do about it is said once, and only when it was obligatory
    std::vector<w7::Ceruta> trei{C("a.one", true, true, true, true), C("a.two", true, true, true, true), C("a.three", false, true, true, true)};
    trei[0].dacaSarita = trei[1].dacaSarita = "Close the game";
    trei[2].dacaSarita = "Another thing";
    r = w7::Judeca(trei);
    AERO_CHECK(r.rele.size() == 2 && r.sarite.size() == 3 && r.deFacut == std::vector<std::string>{"Close the game"});
    // failed, or not there at all: a "no", obligatory or not
    r = w7::Judeca({C("a.one", false, true, false, false), C("a.two", false, false, false, false)});
    AERO_CHECK(r.bune == 0 && r.rele.size() == 2 && r.sarite.empty());
    AERO_CHECK(r.rele[0].en == "a.one: failed (what it is for)" && r.rele[1].ro == "a.two: nu există în acest build (what it is for)");
}

// the first line after a "no" says why, in Romanian, without the names of the checks
void TestDeCe() {
    const w7::Picata cerut{"expect.auto", "", "verificări trecute: 1 din 3 · a.one: picat"}, lista{"a.one", "Jocurile sunt găsite", "lipsesc 3"}, altul{"b.two", "", "timp: 9 s"};
    // what the folder's list has words for comes first, wherever it stands; the check that only repeats the others is not counted
    std::string s = w7::DeCe({altul, cerut, lista}, false);
    AERO_CHECK(s == "NU. De ce: nu a trecut verificarea „Jocurile sunt găsite”. Ce a ieșit: lipsesc 3. Mai este una, mai jos.");
    AERO_CHECK(w7::DeCe({lista, altul, altul}, false).find("Mai sunt 2, mai jos.") != std::string::npos);
    AERO_CHECK(w7::DeCe({altul}, false) == "NU. De ce: timp: 9 s.");
    AERO_CHECK(w7::DeCe({{"a.one", "Jocurile sunt găsite", ""}}, false) == "NU. De ce: nu a trecut verificarea „Jocurile sunt găsite”.");
    // English only, or nothing but a check that had to be skipped: still a reason, never a name
    AERO_CHECK(w7::DeCe({{"c.three", "", ""}}, false) == "NU. De ce: o verificare a launcherului nu a trecut. Care, mai jos.");
    AERO_CHECK(w7::DeCe({cerut}, true).find("DE FACUT") != std::string::npos && w7::DeCe({cerut}, false).find("DE FACUT") == std::string::npos);
    for (const std::string& x : {s, w7::DeCe({altul}, true), w7::DeCe({cerut}, true), w7::DeCe({}, false), w7::DeCe({{"c.three", "", ""}}, true)})
        AERO_CHECK(x.rfind("NU. De ce: ", 0) == 0 && x.find("a.one") == std::string::npos && x.find("b.two") == std::string::npos && x.find("c.three") == std::string::npos && x.find("expect.") == std::string::npos);
}

// A virtual machine with Windows 7, without games and with a card that Auto would not choose Aero Modern for (25.12.2026): neither is a mistake, and what is said of
// them is true
void TestPcFaraJocuri() {
    AERO_CHECK(w7::FaraJocuri(1, 0, true, 0) && w7::FaraJocuri(3, 0, true, 0) && !w7::FaraJocuri(1, 0, true, 1) && !w7::FaraJocuri(1, 0, false, 0));
    AERO_CHECK(!w7::FaraJocuri(0, 0, true, 0));                                      // no drive was walked: a library that was given, or a search that found none
    AERO_CHECK(!w7::FaraJocuri(1, 1, true, 0) && !w7::FaraJocuri(0, 1, true, 0));  // one did not answer, or was searched only in part
    const w7::Text demana = w7::DeCeFaraModern(true, true), minim = w7::DeCeFaraModern(false, true), motor = w7::DeCeFaraModern(false, false);
    AERO_CHECK(demana.ro == "Aero Modern: sărit - sub placa recomandată; se poate alege de mână" && demana.en.find("minimum") == std::string::npos);
    AERO_CHECK(minim.ro == "Aero Modern: sărit - placa e sub minimul Aero Modern (corect)" && motor.ro.find("gfx.window") != std::string::npos);
    AERO_CHECK(w7::DeCeFaraModern(true, false).ro == demana.ro);
}

// a string of an exe's version resource (common/version.rc2 writes it in American English, Unicode)
std::wstring DinResurse(const std::wstring& exe, const wchar_t* cheie) {
    const aero::FunctiiVersiuneDll* v = aero::FunctiiVersiune();
    DWORD x = 0;
    std::vector<std::uint8_t> b(v ? v->marime(exe.c_str(), &x) : 0);
    void* t = nullptr;
    UINT n = 0;
    if (b.empty() || !v->citeste(exe.c_str(), 0, static_cast<DWORD>(b.size()), b.data()) ||
        !v->cauta(b.data(), (std::wstring(L"\\StringFileInfo\\040904B0\\") + cheie).c_str(), &t, &n) || !t)
        return L"";
    return static_cast<const wchar_t*>(t);
}

// The programs as they are built: exactly these two in app\, each calling itself by its file's name in its resources, the launcher by the one name the code knows
// (common/NumeExe.h; the linker has it from AeroGameLauncher.vcxproj). None has "launch" in it: Windows 7 would put its compatibility layer on it
void TestNumeleNoastre() {
    const std::wstring app = DosarExe() + L"\\app\\";
    std::vector<std::wstring> gasite;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((app + L"*.exe").c_str(), &f);
    AERO_CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) {
        do gasite.push_back(f.cFileName);
        while (FindNextFileW(h, &f));
        FindClose(h);
    }
    std::sort(gasite.begin(), gasite.end());
    AERO_CHECK(gasite == (std::vector<std::wstring>{L"" AERO_EXE, L"AeroUpdater.exe"}));
    for (const std::wstring& n : gasite) {
        std::printf("  built: %s\n", aero::json::Utf8(n).c_str());
        AERO_CHECK(DinResurse(app + n, L"OriginalFilename") == n && DinResurse(app + n, L"InternalName") == n && w7::FaraStrat(false, false, n));
        AERO_CHECK(DinResurse(app + n, L"ProductName") == L"Aero Game Launcher");  // the product keeps its name
    }
    AERO_CHECK(w7::FaraStrat(false, false, L"" AERO_EXE_INSTALATOR L"1.0_Build1_ALEXANDRIA_x64.exe"));
    // the installer gets its name in tools/new_release.py: "AeroGame", then "_", the version ("V1.0") and the rest
    std::vector<std::uint8_t> b;
    std::string e;
    AERO_CHECK(aero::fs::CitesteFisier(DosarExe() + L"\\..\\..\\..\\tools\\new_release.py", b, 1u << 20, &e));
    const std::string py(b.begin(), b.end()), inceput = std::string(AERO_EXE_INSTALATOR).substr(0, std::string(AERO_EXE_INSTALATOR).find("_V"));
    AERO_CHECK(std::string(AERO_EXE_INSTALATOR) == inceput + "_V" && py.find("rest = f\"_{version}_Build") != std::string::npos);
    for (const char* arh : {"x64", "x86"}) AERO_CHECK(py.find("f\"" + inceput + "{rest}_" + arh + ".exe\"") != std::string::npos);
    AERO_CHECK(!w7::FaraStrat(false, false, L"AeroGameLauncher.exe") && !w7::FaraStrat(true, false, L"My LAUNCHER.exe"));
    AERO_CHECK(!w7::FaraStrat(true, true, L"" AERO_EXE) && w7::FaraStrat(false, true, L"" AERO_EXE) && w7::FaraStrat(true, false, L"" AERO_EXE));
}

// the selftest's `exe` samples (SelftestExe): the very bytes of tests\pe\<name> (make_corpus.py), and the badge the selftest
// expects is the one tools/exe_probe.py wrote in expected.json; the C++ probe agrees from memory
void TestMostre() {
    const std::wstring pe = aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\pe");
    std::vector<std::uint8_t> b;
    std::string e;
    aero::json::Valoare exp;
    AERO_CHECK(aero::fs::CitesteFisier(pe + L"\\expected.json", b, 1u << 20, &e) &&
               aero::json::Parseaza(std::string(b.begin(), b.end()), exp));
    const aero::json::Valoare* fisiere = exp.Cauta("files");
    AERO_CHECK(fisiere != nullptr);
    const auto mostre = aero::launcher::exe::Mostre();
    AERO_CHECK(mostre.size() == 7);  // one per badge, ARM64 included (the test library needs every badge)
    std::set<aero::pe::Tip> insigne;
    for (const auto& m : mostre) insigne.insert(m.asteptat);
    AERO_CHECK(insigne.size() == 7 && insigne.count(aero::pe::Tip::Arm64) == 1);
    for (const auto& m : mostre) {
        std::vector<std::uint8_t> disc;
        const bool citit = aero::fs::CitesteFisier(pe + L"\\" + aero::json::Utf16(m.nume), disc, 1u << 20, &e);
        AERO_CHECK(citit && disc == m.date);
        std::string tip;
        const aero::json::Valoare* f = fisiere ? fisiere->Cauta(m.nume) : nullptr;
        AERO_CHECK(f && f->Text("kind", tip) && tip == aero::pe::Nume(m.asteptat));
        AERO_CHECK(aero::pe::Sondeaza(m.date.data(), m.date.size()).tip == m.asteptat);
        if (!citit || disc != m.date || tip != aero::pe::Nume(m.asteptat)) std::printf("  mostra: %s\n", m.nume);
    }
}

// mem.cycle's verdict must be able to say no. The run that was measured (a fall of 57 MB at the start, then flat) passes;
// the same fall followed by a leak of 0.15 MB per cycle, or a jump of 6 MB at the end, does not; nothing measured is not a pass.
void TestMemorie() {
    namespace m = aero::launcher::mem;
    double baza = 0;
    AERO_CHECK(m::FaraScurgere({156.2, 120.4, 99.8, 99.1, 99.3, 99.1}, &baza) && baza == 99.1);
    AERO_CHECK(m::FaraScurgere({98.0, 98.5, 98.2, 98.9, 99.0, 99.4}));      // noise of a few hundred KB
    AERO_CHECK(!m::FaraScurgere({156.2, 99.0, 100.5, 102.0, 103.5, 105.0}));  // the fall, then 1.5 MB per 10 cycles
    AERO_CHECK(!m::FaraScurgere({99.0, 99.0, 99.0, 99.0, 99.0, 105.1}));       // 6 MB at the end
    AERO_CHECK(m::FaraScurgere({99.0, 99.0, 99.0, 99.0, 99.0, 103.9}));        // within 5 MB
    AERO_CHECK(!m::FaraScurgere({99.0, 100.0, 101.0, 102.0, 103.0, 104.0}));   // 0.1 MB per cycle, 50 times: 5 MB
    AERO_CHECK(!m::FaraScurgere({}) && !m::FaraScurgere({99.0}));

    // How many cycles: 60 from the last fall on. A run that was measured, which fell only after 40, and the same one with a leak on top: with 50 cycles in all, a leak
    // of 0.5 MB per cycle had ten of them to be seen in, and passed; with 50 after the fall, one of 0.1 did, because the memory came down by another 0.1 after it
    AERO_CHECK(m::MaiTrebuie({}) && m::MaiTrebuie({99, 99, 99, 99, 99, 99}) && !m::MaiTrebuie({99, 99, 99, 99, 99, 99, 99}) && !m::MaiTrebuie({156, 99, 99.9, 99, 99.5, 99, 98.2, 99}));
    for (const double scurgere : {0.0, 0.1, 0.12, 0.5}) {
        const double masurate[] = {164.8, 146.2, 144.4, 144.5, 107.8, 107.7};
        std::vector<double> x;
        while (m::MaiTrebuie(x)) x.push_back(masurate[(std::min)(x.size(), std::size(masurate) - 1)] + scurgere * 10 * static_cast<double>(x.size()));
        AERO_CHECK(x.size() == 11 && m::FaraScurgere(x) == (scurgere == 0));
    }
    std::vector<double> cade;  // it falls again and again: it ends all the same
    while (m::MaiTrebuie(cade)) cade.push_back(1000 - 10.0 * static_cast<double>(cade.size()));
    AERO_CHECK(cade.size() == 21);

    // what mem.cycle says: what was not drawn takes no memory, so it says nothing about a leak; a game that holds the screen is no fault of the window's
    using aero::launcher::mem::Ciclu;
    AERO_CHECK(m::CumE(true, 0, 0) == Ciclu::Bun && m::CumE(true, 0, 1) == Ciclu::Sarit && m::CumE(true, 0, 180) == Ciclu::Sarit);
    for (const int amanate : {0, 1, 180}) AERO_CHECK(m::CumE(false, 0, amanate) == Ciclu::Rau && m::CumE(true, 1, amanate) == Ciclu::Rau && m::CumE(false, 180, amanate) == Ciclu::Rau);

    // net.window: a window that was not drawn, or not every time, or not in time
    using aero::launcher::FereastraVie;
    AERO_CHECK(FereastraVie(68, 68, 40) && FereastraVie(1, 1, 250) && !FereastraVie(68, 68, 251) && !FereastraVie(0, 0, 0) && !FereastraVie(68, 0, 1) && !FereastraVie(68, 67, 40));
}

}  // namespace

void TestWin7() {
    const std::wstring d = DosarExe() + L"\\teste_win7_tmp";
    std::string e;
    aero::fs::PermiteDosar(d);  // the files' guard (fs.inside): writes only where allowed
    aero::fs::StergeArbore(d, &e);
    AERO_CHECK(aero::fs::CreeazaDosare(d, &e));
    TestText(d);
    TestPc(d);
    TestDxDiag();
    TestIstoric(d);
    TestAscii();
    TestCerute();
    TestDeCe();
    TestPcFaraJocuri();
    TestNumeleNoastre();
    TestMostre();
    TestMemorie();
    AERO_CHECK(aero::fs::StergeArbore(d, &e));
    AERO_CHECK(GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES);
}

}  // namespace aero::test
