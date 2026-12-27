// Tests: the EXE detection (PeProbe) against the reference, tools/exe_probe.py. tests\pe\expected.json is what the reference
// says about every sample (written by tests\pe\make_corpus.py); here the C++ result is turned into the same dictionary and the
// two must be identical, field by field, from memory and from the file (read in 64 KiB blocks). Then our own exe, a real one.
#include <windows.h>

#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/PeProbe.h"

namespace aero::test {
namespace {

using aero::json::Valoare;

std::wstring CaleExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::wstring(buf, n);
}

std::wstring DosarPe() {
    const std::wstring exe = CaleExe();
    return aero::fs::CaleCompleta(exe.substr(0, exe.find_last_of(L'\\')) + L"\\..\\..\\..\\tests\\pe");
}

// The C++ result as exe_probe.py's dictionary: the same keys for the same kind of file, in sorted order (expected.json is
// written with sort_keys), so the two JSON texts must be equal.
Valoare CaPython(const aero::pe::Rezultat& r) {
    Valoare o = Valoare::Obiect();
    const bool estePe = r.format == "PE32" || r.format == "PE32+";
    auto lista = [](const std::vector<std::string>& v) {
        Valoare l = Valoare::Lista();
        for (const std::string& s : v) l.Adauga(Valoare::Text(s));
        return l;
    };
    if (estePe && r.dotnet) o.Pune("clr_flags", Valoare::Intreg(r.clrFlags));
    if (estePe) o.Pune("dll", Valoare::Bool(r.dll));
    if (estePe && r.dotnet) o.Pune("dotnet", Valoare::Bool(true));
    if (!r.eroare.empty()) o.Pune("error", Valoare::Text(r.eroare));
    if (!r.format.empty()) o.Pune("format", Valoare::Text(r.format));
    if (estePe) o.Pune("imports", lista(r.importuri));
    o.Pune("kind", Valoare::Text(aero::pe::Nume(r.tip)));
    if (estePe) {
        o.Pune("large_address_aware", Valoare::Bool(r.largeAddressAware));
        o.Pune("machine", Valoare::Text(r.masinaText));
        o.Pune("os_version", Valoare::Text(r.osVersiune));
        o.Pune("sections", lista(r.sectiuni));
        o.Pune("subsystem", Valoare::Text(r.subsistemText));
        o.Pune("subsystem_version", Valoare::Text(r.subsistemVersiune));
    }
    if (!r.tintaNe.empty()) o.Pune("target_os", Valoare::Text(r.tintaNe));
    if (estePe) o.Pune("timestamp", Valoare::Intreg(r.timestamp));
    return o;
}

void Compara(const std::string& nume, const char* cum, const aero::pe::Rezultat& r, const Valoare& asteptat) {
    const std::string noi = aero::json::Scrie(CaPython(r));
    const std::string ei = aero::json::Scrie(asteptat);
    if (noi != ei) std::printf("  %s (%s):\n    C++:    %s\n    Python: %s\n", nume.c_str(), cum, noi.c_str(), ei.c_str());
    AERO_CHECK(noi == ei);
}

void TestCorpus() {
    const std::wstring dosar = DosarPe();
    AERO_CHECK(!dosar.empty());
    std::vector<std::uint8_t> text;
    std::string eroare;
    const bool citit = aero::fs::CitesteFisier(dosar + L"\\expected.json", text, 4u << 20, &eroare);
    if (!citit) std::printf("  tests\\pe\\expected.json: %s (run: python tests/pe/make_corpus.py)\n", eroare.c_str());
    AERO_CHECK(citit);
    Valoare exp;
    AERO_CHECK(aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), exp, &eroare));
    const Valoare* fisiere = exp.Cauta("files");
    AERO_CHECK(fisiere && fisiere->EsteObiect() && fisiere->Marime() >= 40);
    if (!fisiere || !fisiere->EsteObiect()) return;

    std::set<std::string> tipuri;
    for (std::size_t i = 0; i < fisiere->Marime(); ++i) {
        const std::string& nume = fisiere->Cheie(i);
        const Valoare& asteptat = fisiere->ValoareLa(i);
        const std::wstring cale = dosar + L"\\" + aero::json::Utf16(nume);
        std::vector<std::uint8_t> date;
        const bool ok = aero::fs::CitesteFisier(cale, date, 1u << 20, &eroare);
        if (!ok) std::printf("  tests\\pe\\%s: %s\n", nume.c_str(), eroare.c_str());
        AERO_CHECK(ok);
        Compara(nume, "memory", aero::pe::Sondeaza(date.data(), date.size()), asteptat);
        const aero::pe::Rezultat dinFisier = aero::pe::SondeazaFisier(cale);
        Compara(nume, "file", dinFisier, asteptat);
        tipuri.insert(aero::pe::Nume(dinFisier.tip));
    }
    // every kind the badge can show is in the samples (only "error" needs a file that cannot be read: below)
    for (const char* k : {"not-exe", "16-bit", "32-bit", "64-bit", "ARM64", ".NET (AnyCPU)", ".NET (32-bit preferred)", "MS-DOS", "other"}) {
        if (!tipuri.count(k)) std::printf("  no sample gives \"%s\"\n", k);
        AERO_CHECK(tipuri.count(k) == 1);
    }
}

void TestFisiereReale() {
    // our own exe: a real program built by the same toolchain as the launcher
    const std::wstring exe = CaleExe();
    const aero::pe::Rezultat r = aero::pe::SondeazaFisier(exe);
#ifdef _WIN64
    AERO_CHECK(r.tip == aero::pe::Tip::Biti64);
    AERO_CHECK(r.format == "PE32+" && r.masinaText == "x64");
#else
    AERO_CHECK(r.tip == aero::pe::Tip::Biti32);
    AERO_CHECK(r.format == "PE32" && r.masinaText == "x86");
    AERO_CHECK(r.largeAddressAware);
#endif
    AERO_CHECK(r.subsistemText == "console" && r.subsistemVersiune == "6.1" && r.osVersiune == "6.1");
    AERO_CHECK(!r.dotnet && !r.dll);
    bool kernel32 = false, crt = false;
    for (const std::string& i : r.importuri) {
        if (CompareStringOrdinal(aero::json::Utf16(i).c_str(), -1, L"KERNEL32.dll", -1, TRUE) == CSTR_EQUAL) kernel32 = true;
        if (i.rfind("vcruntime", 0) == 0 || i.rfind("VCRUNTIME", 0) == 0 || i.rfind("api-ms-win", 0) == 0) crt = true;
    }
    AERO_CHECK(kernel32);
    AERO_CHECK(!crt);  // static CRT, no API sets (the same rule as tools/pe_check.py)
    AERO_CHECK(r.sectiuni.size() >= 3);
    // the same answer from memory as from the 64 KiB blocks
    std::vector<std::uint8_t> date;
    std::string eroare;
    AERO_CHECK(aero::fs::CitesteFisier(exe, date, 64u << 20, &eroare));
    AERO_CHECK(aero::json::Scrie(CaPython(aero::pe::Sondeaza(date.data(), date.size()))) == aero::json::Scrie(CaPython(r)));

    // what cannot be read is "error", never a crash or a guess
    const aero::pe::Rezultat lipsa = aero::pe::SondeazaFisier(DosarPe() + L"\\nu_exista.bin");
    AERO_CHECK(lipsa.tip == aero::pe::Tip::Eroare && !lipsa.eroare.empty() && std::string(aero::pe::Nume(lipsa.tip)) == "error");
    const aero::pe::Rezultat dosar = aero::pe::SondeazaFisier(DosarPe());
    AERO_CHECK(dosar.tip == aero::pe::Tip::Eroare);
    const aero::pe::Rezultat nul = aero::pe::Sondeaza(nullptr, 5);
    AERO_CHECK(nul.tip == aero::pe::Tip::NuEExe);
}

// every prefix of a real PE: a file cut anywhere gives a result, and the same one from memory and from the file reader
void TestTrunchiat() {
    std::vector<std::uint8_t> date;
    std::string eroare;
    const std::wstring cale = DosarPe() + L"\\pe32_x86_gui.bin";
    const bool citit = aero::fs::CitesteFisier(cale, date, 1u << 20, &eroare);
    AERO_CHECK(citit);
    if (!citit) return;
    // the same file, made one byte shorter each time
    const std::wstring exe = CaleExe(), dosar = exe.substr(0, exe.find_last_of(L'\\')) + L"\\teste_pe_tmp", taiat = dosar + L"\\cut.bin";
    aero::fs::PermiteDosar(dosar);
    AERO_CHECK(aero::fs::CreeazaDosare(dosar, &eroare) && aero::fs::ScrieFisier(taiat, date.data(), date.size(), &eroare));
    int bune = 0, laFel = 0;
    for (std::size_t n = date.size() + 1; n-- > 0;) {
        const HANDLE h = CreateFileW(taiat.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER unde{};
        unde.QuadPart = static_cast<LONGLONG>(n);
        const bool scurtat = h != INVALID_HANDLE_VALUE && SetFilePointerEx(h, unde, nullptr, FILE_BEGIN) && SetEndOfFile(h);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        const aero::pe::Rezultat r = aero::pe::Sondeaza(date.data(), n);
        if (r.tip != aero::pe::Tip::Eroare) ++bune;
        const std::string m = aero::json::Scrie(CaPython(r)), f = scurtat ? aero::json::Scrie(CaPython(aero::pe::SondeazaFisier(taiat))) : "not cut";
        if (m == f) ++laFel;
        else if (n + 3 > date.size() || n < 3) std::printf("  cut at %zu:\n    memory: %s\n    file:   %s\n", n, m.c_str(), f.c_str());
    }
    AERO_CHECK(bune == static_cast<int>(date.size()) + 1 && laFel == bune);
    AERO_CHECK(aero::fs::StergeArbore(dosar, &eroare));
    AERO_CHECK(aero::pe::Sondeaza(date.data(), date.size()).tip == aero::pe::Tip::Biti32);
    AERO_CHECK(aero::pe::Sondeaza(date.data(), 2).tip == aero::pe::Tip::MsDos);
    AERO_CHECK(aero::pe::Sondeaza(date.data(), 1).tip == aero::pe::Tip::NuEExe);
}

}  // namespace

void TestPe() {
    TestCorpus();
    TestFisiereReale();
    TestTrunchiat();
}

}  // namespace aero::test
