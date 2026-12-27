// Tests: update packages made by tools/agupdate.py (tests\update, written by tests\update\make_packages.py with the RFC 8032
// test key). The launcher must accept exactly what the tool packs and refuse what the tool's verify refuses, with the message
// for that fault. Files are written only next to AeroTests.exe (teste_update_tmp\) and removed at the end.
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <string>
#include <vector>

#include "Pachet.h"
#include "Test.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "update/AgUpdate.h"
#include "update/Changelog.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::json::Valoare;
using aero::update::Problema;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

std::wstring DosarUpdate() { return aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\update"); }

const char* Spune(Problema p) {
    switch (p) {
        case Problema::Niciuna: return "ok";
        case Problema::Deteriorat: return "damaged";
        case Problema::AltProdus: return "not_ours";
        case Problema::MaiVechi: return "older";
        case Problema::Pentru32: return "for_32";
        case Problema::Pentru64: return "for_64";
        case Problema::BuildMinim: return "min_build";
    }
    return "?";
}

bool OctetiDinHex(const std::string& h, std::vector<std::uint8_t>& out) {
    if (h.size() % 2) return false;
    out.clear();
    for (std::size_t i = 0; i < h.size(); i += 2) {
        auto v = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
        const int a = v(h[i]), b = v(h[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back(static_cast<std::uint8_t>(a * 16 + b));
    }
    return true;
}

// the manifest the C++ read must be the one agupdate.py wrote, field by field
void ComparaManifest(const std::string& nume, const aero::update::Manifest& m, const Valoare& py, bool areChangelog) {
    std::string s;
    std::int64_t n = 0;
    bool ok = py.Text("version", s) && s == m.versiune;
    ok = ok && py.Intreg("build", n) && n == m.build;
    ok = ok && py.Intreg("rev", n) && n == m.rev;
    ok = ok && py.Text("name", s) && s == m.nume;
    ok = ok && py.Text("channel", s) && s == m.canal;
    ok = ok && py.Text("arch", s) && s == m.arhitectura;
    ok = ok && py.Text("min_windows", s) && s == m.minWindows;
    ok = ok && py.Intreg("min_build", n) && n == m.minBuild;
    ok = ok && areChangelog == m.areChangelog;
    const Valoare* f = py.Cauta("files");
    ok = ok && f && f->EsteLista() && f->Marime() == m.fisiere.size();
    for (std::size_t i = 0; ok && i < m.fisiere.size(); ++i) {
        const Valoare& e = (*f)[i];
        ok = e.Text("path", s) && s == m.fisiere[i].cale;
        ok = ok && e.Intreg("size", n) && static_cast<std::uint64_t>(n) == m.fisiere[i].marime;
        ok = ok && e.Text("sha256", s) && s == m.fisiere[i].sha256;
    }
    if (!ok) std::printf("  tests\\update\\%s: the manifest read by the launcher differs from agupdate.py's\n", nume.c_str());
    AERO_CHECK(ok);
}

void TestPachetePython() {
    const std::wstring dosar = DosarUpdate();
    std::vector<std::uint8_t> text;
    std::string eroare;
    const bool citit = aero::fs::CitesteFisier(dosar + L"\\expected.json", text, 1u << 20, &eroare);
    if (!citit) std::printf("  tests\\update\\expected.json: %s (run: python tests/update/make_packages.py)\n", eroare.c_str());
    AERO_CHECK(citit);
    Valoare exp;
    AERO_CHECK(aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), exp, &eroare));
    std::string hex;
    std::vector<std::uint8_t> pub;
    AERO_CHECK(exp.Text("public_key", hex) && OctetiDinHex(hex, pub) && pub.size() == 32);
    const Valoare* fisiere = exp.Cauta("files");
    AERO_CHECK(fisiere && fisiere->EsteObiect() && fisiere->Marime() >= 18);
    if (pub.size() != 32 || !fisiere || !fisiere->EsteObiect()) return;

    int bune = 0, refuzate = 0;
    for (std::size_t i = 0; i < fisiere->Marime(); ++i) {
        const std::string& nume = fisiere->Cheie(i);
        const Valoare& e = fisiere->ValoareLa(i);
        std::string asteptat;
        AERO_CHECK(e.Text("launcher", asteptat));
        const aero::update::Rezultat r = aero::update::Verifica(dosar + L"\\" + aero::json::Utf16(nume), pub.data());
        if (asteptat != Spune(r.problema))
            std::printf("  tests\\update\\%s: launcher says %s (%s), expected %s\n", nume.c_str(), Spune(r.problema), r.detaliu.c_str(),
                        asteptat.c_str());
        AERO_CHECK(asteptat == Spune(r.problema));
        // the fixture itself: Python valid <=> the launcher accepts
        const Valoare* py = e.Cauta("python");
        AERO_CHECK(py && py->EsteLista() && ((py->Marime() == 0) == (asteptat == "ok")));
        if (r.Ok()) {
            ++bune;
            const Valoare* m = e.Cauta("manifest");
            const Valoare* cl = e.Cauta("has_changelog");
            AERO_CHECK(m && m->EsteObiect() && cl && cl->EsteBool());
            if (m && cl) ComparaManifest(nume, r.manifest, *m, cl->CaBool());
        } else {
            ++refuzate;
            AERO_CHECK(!r.detaliu.empty());  // the log always says why
        }
    }
    AERO_CHECK(bune == 8 && refuzate >= 13);

    // why each one is refused: the selftest and the message for the person depend on it
    using aero::update::Motiv;
    const struct {
        const wchar_t* nume;
        Motiv motiv;
    } motive[] = {{L"semnatura_stricata", Motiv::Semnatura}, {L"manifest_modificat", Motiv::Semnatura}, {L"fisier_modificat", Motiv::SumaFisier},
                  {L"changelog_modificat", Motiv::SumaFisier}, {L"changelog_nesemnat", Motiv::Manifest}, {L"changelog_lipsa", Motiv::Structura},
                  {L"fisier_lipsa", Motiv::Structura}, {L"fisier_in_plus", Motiv::Structura}, {L"cale_nesigura", Motiv::Structura},
                  {L"intrare_necunoscuta", Motiv::Structura}, {L"ok_x64", Motiv::Niciunul}, {L"alt_produs", Motiv::Niciunul}};
    for (const auto& m : motive) {
        const aero::update::Rezultat r = aero::update::Verifica(dosar + L"\\" + m.nume + L".agupdate", pub.data());
        if (r.motiv != m.motiv) std::printf("  %s: %s (%s)\n", aero::json::Utf8(m.nume).c_str(), aero::update::NumeMotiv(r.motiv), r.detaliu.c_str());
        AERO_CHECK(r.motiv == m.motiv);
    }
    // cut anywhere: truncated, never "another product" and never another fault
    std::vector<std::uint8_t> intreg;
    AERO_CHECK(aero::fs::CitesteFisier(dosar + L"\\ok_x64.agupdate", intreg, 1u << 20, &eroare) && intreg.size() > 200);
    for (const std::size_t n : {std::size_t(10), intreg.size() / 4, intreg.size() / 2, intreg.size() - 30, intreg.size() - 1}) {
        const aero::update::Rezultat r = aero::update::VerificaMemorie(intreg.data(), n, pub.data());
        AERO_CHECK(r.problema == Problema::Deteriorat && r.motiv == Motiv::Trunchiat);
    }
    // not there, or held by another program: the disk's fault, not the package's
    AERO_CHECK(aero::update::Verifica(dosar + L"\\missing.agupdate", pub.data()).motiv == Motiv::Citire);

    // the verified packages against an installed launcher (architecture, older, min_build)
    const aero::update::Rezultat x64 = aero::update::Verifica(dosar + L"\\ok_x64.agupdate", pub.data());
    const aero::update::Rezultat x86 = aero::update::Verifica(dosar + L"\\ok_x86.agupdate", pub.data());
    const aero::update::Rezultat mb = aero::update::Verifica(dosar + L"\\min_build_3.agupdate", pub.data());
    AERO_CHECK(x64.Ok() && x86.Ok() && mb.Ok());
    AERO_CHECK(aero::update::Potrivire(x64.manifest, "x64", 4, 0) == Problema::Niciuna);
    AERO_CHECK(aero::update::Potrivire(x64.manifest, "x64", 5, 0) == Problema::MaiVechi);
    AERO_CHECK(aero::update::Potrivire(x64.manifest, "x86", 4, 0) == Problema::Pentru64);
    AERO_CHECK(aero::update::Potrivire(x86.manifest, "x64", 4, 0) == Problema::Pentru32);
    AERO_CHECK(aero::update::Potrivire(mb.manifest, "x64", 7, 0) == Problema::Niciuna);    // 7.1 over 7.0
    AERO_CHECK(aero::update::Potrivire(mb.manifest, "x64", 7, 1) == Problema::MaiVechi);   // the same version
    AERO_CHECK(aero::update::Potrivire(mb.manifest, "x64", 2, 0) == Problema::BuildMinim);
    AERO_CHECK(aero::update::Potrivire(mb.manifest, "x64", 3, 0) == Problema::Niciuna);
    AERO_CHECK(aero::update::Potrivire(mb.manifest, "x64", 2, 0, false) == Problema::Niciuna);  // the full installer
    // the right package checked with another key: refused (a launcher trusts only its own key)
    std::vector<std::uint8_t> altaCheie = pub;
    altaCheie[0] ^= 1;
    AERO_CHECK(aero::update::Verifica(dosar + L"\\ok_x64.agupdate", altaCheie.data()).problema == Problema::Deteriorat);

    // the signed bytes read again at install time: the same package (with its signed changelog), never another one
    std::vector<std::uint8_t> sm, ss, sc;
    AERO_CHECK(aero::update::CitesteSemnat(dosar + L"\\ok_x64.agupdate", x64.manifest, pub.data(), sm, ss, sc, &eroare));
    AERO_CHECK(x64.manifest.areChangelog && sc.size() == x64.manifest.changelogMarime &&
               std::string(sc.begin(), sc.end()).find("Test package") != std::string::npos);
    AERO_CHECK(!aero::update::CitesteSemnat(dosar + L"\\min_build_3.agupdate", x64.manifest, pub.data(), sm, ss, sc, &eroare));
    AERO_CHECK(!aero::update::CitesteSemnat(dosar + L"\\ok_x64.agupdate", x64.manifest, altaCheie.data(), sm, ss, sc, &eroare));
    // its changelog alone, changed or taken out after the package was verified
    for (const wchar_t* n : {L"changelog_modificat", L"changelog_lipsa"}) {
        Motiv de = Motiv::Niciunul;
        AERO_CHECK(!aero::update::CitesteSemnat(dosar + L"\\" + n + L".agupdate", x64.manifest, pub.data(), sm, ss, sc, &eroare, &de) && de == Motiv::SumaFisier);
    }
    const aero::update::Rezultat fc = aero::update::Verifica(dosar + L"\\fara_changelog.agupdate", pub.data());
    AERO_CHECK(fc.Ok() && !fc.manifest.areChangelog);
    AERO_CHECK(aero::update::CitesteSemnat(dosar + L"\\fara_changelog.agupdate", fc.manifest, pub.data(), sm, ss, sc, &eroare) && sc.empty());

    // extraction of the tool's package, then every file checked against its manifest
    aero::fs::Reseteaza();
    const std::wstring tmp = DosarExe() + L"\\teste_update_tmp";
    CreateDirectoryW(tmp.c_str(), nullptr);
    aero::fs::PermiteDosar(tmp);
    AERO_CHECK(x64.Ok() && aero::update::Extrage(dosar + L"\\ok_x64.agupdate", x64.manifest, tmp, &eroare));
    for (const aero::update::FisierManifest& f : x64.manifest.fisiere) {
        std::wstring cale = tmp + L"\\" + aero::json::Utf16(f.cale);
        for (wchar_t& c : cale)
            if (c == L'/') c = L'\\';
        std::vector<std::uint8_t> date;
        AERO_CHECK(aero::fs::CitesteFisier(cale, date, 1u << 20, &eroare));
        AERO_CHECK(date.size() == f.marime && aero::sha256::Hex(aero::sha256::Calculeaza(date.data(), date.size())) == f.sha256);
        DeleteFileW(cale.c_str());
    }
    RemoveDirectoryW((tmp + L"\\app\\lang").c_str());
    RemoveDirectoryW((tmp + L"\\app").c_str());
    AERO_CHECK(RemoveDirectoryW(tmp.c_str()) != 0);  // empty: nothing else was written
    aero::fs::Reseteaza();
}

bool CheieTest(std::vector<std::uint8_t>& pub) {
    std::vector<std::uint8_t> text;
    std::string e, hex;
    Valoare exp;
    return aero::fs::CitesteFisier(DosarUpdate() + L"\\expected.json", text, 1u << 20, &e) &&
           aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), exp, &e) &&
           exp.Text("public_key", hex) && OctetiDinHex(hex, pub) && pub.size() == 32;
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string Continut(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!aero::fs::CitesteFisier(c, b, 1u << 20, &e)) return "<missing>";
    return std::string(b.begin(), b.end());
}

void Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    const bool ok = aero::fs::CreeazaDosare(c.substr(0, c.find_last_of(L'\\')), &e) && aero::fs::ScrieFisier(c, s.data(), s.size(), &e);
    if (!ok) std::printf("  cannot write a test file: %s\n", e.c_str());
    AERO_CHECK(ok);
}

// The transaction: a file in use, an installation, a file the new version no longer has, a power cut
// before and after the commit, the last 3 backups, an unreadable journal. The user's data folder is never touched.
void TestTranzactie() {
    using aero::update::Loc;
    using aero::update::RezultatInstalare;
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::wstring pachete = DosarUpdate();
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_tranzactie_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);  // what an interrupted earlier run left
    const Loc l{baza + L"\\rad", baza + L"\\date"};
    const std::wstring exe = l.radacina + L"\\app\\AeroGame.exe", upd = l.radacina + L"\\app\\AeroUpdater.exe",
                       ro = l.radacina + L"\\app\\lang\\ro.json", setari = l.date + L"\\settings.json",
                       jurnal = aero::update::FisierJurnal(l), nou = l.radacina + L"\\.aero-new", vechi = l.radacina + L"\\.aero-old",
                       backup = aero::update::DosarBackup(l);
    // the "old version": its own bytes, so that a replacement (and a restore) can be seen
    Pune(exe, "old launcher");
    Pune(upd, "old updater");
    Pune(ro, "old ro");
    Pune(setari, "{\"mine\": true}");
    const auto r5 = aero::update::Verifica(pachete + L"\\ok_x64.agupdate", pub.data());
    const auto r7 = aero::update::Verifica(pachete + L"\\min_build_3.agupdate", pub.data());
    const auto r9 = aero::update::Verifica(pachete + L"\\fara_lang.agupdate", pub.data());
    AERO_CHECK(r5.Ok() && r7.Ok() && r9.Ok());
    if (!r5.Ok() || !r7.Ok() || !r9.Ok()) return;
    auto curat = [&] { return !Exista(nou) && !Exista(vechi) && !Exista(jurnal); };

    // 1. the last file is in use (opened without sharing): the swap stops there and the two files already swapped come back
    const HANDLE h = CreateFileW(ro.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    AERO_CHECK(h != INVALID_HANDLE_VALUE);
    RezultatInstalare ri = aero::update::Instaleaza(pachete + L"\\ok_x64.agupdate", r5.manifest, l, pub.data());
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    AERO_CHECK(!ri.ok && ri.restaurat && !ri.detaliu.empty());
    AERO_CHECK(Continut(exe) == "old launcher" && Continut(upd) == "old updater" && Continut(ro) == "old ro");
    AERO_CHECK(curat() && !Exista(aero::update::DosarUpdate(l) + L"\\installed.json"));

    // 2. installed: every file is the package's, the old ones are the backup, the signed manifest is kept, the settings untouched
    ri = aero::update::Instaleaza(pachete + L"\\ok_x64.agupdate", r5.manifest, l, pub.data());
    if (!ri.ok) std::printf("  install: %s\n", ri.detaliu.c_str());
    AERO_CHECK(ri.ok && !ri.restaurat && curat());
    AERO_CHECK(Continut(exe) == "MZ test launcher (not a program)" && Continut(upd) == "MZ test updater (not a program)");
    AERO_CHECK(Continut(backup + L"\\0.0\\app\\AeroGame.exe") == "old launcher" && Continut(backup + L"\\0.0\\app\\lang\\ro.json") == "old ro");
    AERO_CHECK(Exista(aero::update::DosarUpdate(l) + L"\\installed.json") && Exista(aero::update::DosarUpdate(l) + L"\\installed.sig"));
    AERO_CHECK(Continut(aero::update::FisierChangelog(l)).find("Test package") != std::string::npos);
    AERO_CHECK(Continut(setari) == "{\"mine\": true}");
    // the version card's check: the signed manifest is there (no AeroGame.exe at its root here: "differs"); another key: none
    AERO_CHECK(aero::update::PotrivireOficiala(l, "00", pub.data()) == 0);
    std::vector<std::uint8_t> alta = pub;
    alta[0] ^= 1;
    AERO_CHECK(aero::update::PotrivireOficiala(l, "00", alta.data()) == 2);

    // 2b. the package file replaced by another one after it was verified: nothing is touched
    ri = aero::update::Instaleaza(pachete + L"\\min_build_3.agupdate", r5.manifest, l, pub.data());
    AERO_CHECK(!ri.ok && !ri.restaurat && curat() && Continut(exe) == "MZ test launcher (not a program)");
    AERO_CHECK(Continut(aero::update::FisierChangelog(l)).find("Test package") != std::string::npos);
    AERO_CHECK(!ri.schimbat && std::string(aero::update::NumeRezultat(ri)) == "damaged");

    // 2c. a leftover that cannot go (a file in it is open), or a package the disk cannot read: nothing was changed, and it says so
    Pune(nou + L"\\in_use.dll", "x");
    HANDLE t = CreateFileW((nou + L"\\in_use.dll").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    ri = aero::update::Instaleaza(pachete + L"\\min_build_3.agupdate", r7.manifest, l, pub.data());
    if (t != INVALID_HANDLE_VALUE) CloseHandle(t);
    AERO_CHECK(!ri.ok && !ri.restaurat && !ri.schimbat && std::string(aero::update::NumeRezultat(ri)) == "not_installed" && !Exista(jurnal));
    ri = aero::update::Instaleaza(baza + L"\\missing.agupdate", r7.manifest, l, pub.data());
    AERO_CHECK(!ri.ok && !ri.schimbat && ri.motiv == aero::update::Motiv::Citire && std::string(aero::update::NumeRezultat(ri)) == "not_installed" && curat());
    AERO_CHECK(Continut(exe) == "MZ test launcher (not a program)");

    // 3. a newer version over it, then one without app/lang/ro.json: the file leaves, into the backup
    ri = aero::update::Instaleaza(pachete + L"\\min_build_3.agupdate", r7.manifest, l, pub.data());
    AERO_CHECK(ri.ok && curat());
    ri = aero::update::Instaleaza(pachete + L"\\fara_lang.agupdate", r9.manifest, l, pub.data());
    AERO_CHECK(ri.ok && curat() && !Exista(ro) && Continut(backup + L"\\0.0\\app\\lang\\ro.json") == "{\"hello\": \"salut, ăâîșț\"}\n");
    AERO_CHECK(Continut(exe) == "MZ test launcher (not a program)" && Continut(setari) == "{\"mine\": true}");

    // 4. a power cut in the middle of the swap: the updater moved out and replaced, ro.json still waiting in .aero-new
    std::string err;
    AERO_CHECK(aero::fs::Muta(upd, vechi + L"\\app\\AeroUpdater.exe", &err));
    Pune(upd, "half-installed updater");
    Pune(nou + L"\\app\\lang\\ro.json", "new ro");
    const std::string plan = R"("files": [{"path": "app/AeroUpdater.exe", "existed": true, "new": true},
                                          {"path": "app/lang/ro.json", "existed": false, "new": true}])";
    Pune(jurnal, R"({"state": "swap", "from_build": 9, "from_rev": 0, "to_build": 11, "to_rev": 0, )" + plan + "}");
    RezultatInstalare rr;
    AERO_CHECK(aero::update::Reia(l, &rr) && rr.restaurat && !rr.ok);
    AERO_CHECK(Continut(upd) == "MZ test updater (not a program)" && !Exista(ro) && curat());
    AERO_CHECK(!aero::update::Reia(l, &rr));  // nothing left to do

    // 5. a power cut after the commit: the new files are in place, the old ones still in .aero-old -> finished, kept as 3.0;
    //    with backups 1.0, 2.0, 4.0, 5.0 already there only the 3 newest builds stay (5.0, 4.0, 3.0)
    Pune(vechi + L"\\app\\AeroUpdater.exe", "updater of build 3");
    for (const wchar_t* b : {L"1.0", L"2.0", L"4.0", L"5.0"}) Pune(backup + L"\\" + b + L"\\app\\x.txt", "old");
    Pune(jurnal, R"({"state": "commit", "from_build": 3, "from_rev": 0, "to_build": 9, "to_rev": 0, )" + plan + "}");
    AERO_CHECK(aero::update::Reia(l, &rr) && rr.ok && curat());
    AERO_CHECK(Continut(backup + L"\\3.0\\app\\AeroUpdater.exe") == "updater of build 3");
    AERO_CHECK(Exista(backup + L"\\5.0") && Exista(backup + L"\\4.0") && !Exista(backup + L"\\2.0") && !Exista(backup + L"\\1.0") &&
               !Exista(backup + L"\\0.0"));
    AERO_CHECK(Continut(upd) == "MZ test updater (not a program)");

    // 6. a journal that cannot be read: nothing is touched (and it stays, for a person to look at)
    Pune(jurnal, "not a journal");
    AERO_CHECK(aero::update::Reia(l, &rr) && !rr.ok && !rr.restaurat && Exista(jurnal));
    AERO_CHECK(rr.jurnal && !rr.schimbat && std::string(aero::update::NumeRezultat(rr)) == "journal");
    AERO_CHECK(Continut(upd) == "MZ test updater (not a program)");
    //    one of a later version is not understood either; one without "format" (4 and 5, above) is format 1
    Pune(jurnal, R"({"format": 2, "state": "commit", "from_build": 3, "from_rev": 0, "to_build": 9, "to_rev": 0, )" + plan + "}");
    AERO_CHECK(aero::update::Reia(l, &rr) && !rr.ok && rr.jurnal && Exista(jurnal));
    //    held by another program: it cannot be read now, which is not the same thing
    t = CreateFileW(jurnal.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    AERO_CHECK(aero::update::Reia(l, &rr) && !rr.ok && !rr.jurnal && std::string(aero::update::NumeRezultat(rr)) == "rollback_failed" &&
               rr.fisier == "journal.json");
    if (t != INVALID_HANDLE_VALUE) CloseHandle(t);
    AERO_CHECK(aero::fs::StergeFisier(jurnal, &err));

    // 7. paths a package may never write
    for (const char* c : {"data", "data/settings.json", "DATA/library.json", "portable.flag", "Portable.Flag", ".aero-new/x.dll", ".aero-old/x",
                          ".aero-new-prev/x.dll", ".Aero-Old-Prev"})
        AERO_CHECK(aero::update::CaleRezervata(c));
    for (const char* c : {"database.dll", "app/data/x.json", "portable.flag.txt", "AeroGame.exe"}) AERO_CHECK(!aero::update::CaleRezervata(c));

    AERO_CHECK(aero::fs::StergeArbore(baza, &err) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// The package replaced after it was checked, by another one that is signed too: the same version, the same files, each as long as before. Refused, and nothing is touched
void TestPachetInlocuit() {
    using aero::update::Motiv;
    const CheiePachet k;
    const auto Cu = [&](const char* launcher) {
        Pac p;
        p.fisiere = {{"AeroGame.exe", launcher}, {"AeroUpdater.exe", "MZ updater"}};
        return Fa(k, p);
    };
    const std::vector<std::uint8_t> verificat = Cu("MZ launcher one"), altul = Cu("MZ launcher two");
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_inlocuit_tmp", pachet = baza + L"\\p.agupdate";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const aero::update::Loc l{baza + L"\\rad", baza + L"\\date"};
    const std::wstring exe = l.radacina + L"\\AeroGame.exe", scos = baza + L"\\scos";
    Pune(exe, "old launcher");
    const auto Pachet = [&](const std::vector<std::uint8_t>& b) { return aero::fs::ScrieFisier(pachet, b.data(), b.size(), &e); };
    AERO_CHECK(Pachet(verificat));
    const aero::update::Rezultat r = aero::update::Verifica(pachet, k.publica);
    AERO_CHECK(r.Ok() && altul.size() == verificat.size() && aero::update::VerificaMemorie(altul.data(), altul.size(), k.publica).Ok());
    if (!r.Ok()) return;

    AERO_CHECK(Pachet(altul));
    std::vector<std::uint8_t> sm, ss, sc;
    Motiv motiv = Motiv::Niciunul;
    AERO_CHECK(!aero::update::CitesteSemnat(pachet, r.manifest, k.publica, sm, ss, sc, &e, &motiv) && motiv == Motiv::SumaFisier);
    motiv = Motiv::Niciunul;
    AERO_CHECK(!aero::update::Extrage(pachet, r.manifest, scos, &e, &motiv) && motiv == Motiv::SumaFisier && !Exista(scos + L"\\AeroGame.exe"));
    aero::update::RezultatInstalare ri = aero::update::Instaleaza(pachet, r.manifest, l, k.publica);
    AERO_CHECK(!ri.ok && !ri.restaurat && !ri.schimbat && std::string(aero::update::NumeRezultat(ri)) == "damaged");
    AERO_CHECK(Continut(exe) == "old launcher" && !Exista(l.radacina + L"\\AeroUpdater.exe") && !Exista(aero::update::DosarUpdate(l) + L"\\installed.json"));

    // the one that was checked goes in
    AERO_CHECK(Pachet(verificat));
    ri = aero::update::Instaleaza(pachet, r.manifest, l, k.publica);
    AERO_CHECK(ri.ok && Continut(exe) == "MZ launcher one" && Continut(l.radacina + L"\\AeroUpdater.exe") == "MZ updater");
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// What a power cut, a file in use or an antivirus leaves half done: the installed manifest before the backup, the backup
// finished without losing what was already in it, an old file that is gone never called "restored"
void TestTranzactieIntrerupta() {
    using aero::update::Loc;
    using aero::update::RezultatInstalare;
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_intrerupta_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const Loc l{baza + L"\\rad", baza + L"\\date"};
    const std::wstring exe = l.radacina + L"\\app\\AeroGame.exe", upd = l.radacina + L"\\app\\AeroUpdater.exe",
                       jurnal = aero::update::FisierJurnal(l), nou = l.radacina + L"\\.aero-new", vechi = l.radacina + L"\\.aero-old",
                       copie = aero::update::DosarBackup(l) + L"\\3.0\\app", instalat = aero::update::DosarUpdate(l) + L"\\installed.json";
    const auto Jurnalul = [&](const char* stare) {
        Pune(jurnal, std::string(R"({"state": ")") + stare +
                         R"(", "from_build": 3, "from_rev": 0, "to_build": 9, "to_rev": 0, "files": [
                             {"path": "app/AeroUpdater.exe", "existed": true, "new": true},
                             {"path": "app/AeroGame.exe", "existed": true, "new": true}]})");
    };
    const auto Curata = [&] { AERO_CHECK(aero::fs::StergeArbore(l.radacina, &e) && aero::fs::StergeArbore(l.date, &e)); };
    const auto Tine = [](const std::wstring& c) {
        const HANDLE h = CreateFileW(c.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        AERO_CHECK(h != INVALID_HANDLE_VALUE);
        return h;
    };
    RezultatInstalare r;

    // 1. committed, and the backup cannot be written (a file in it is open): the installed version is already the new one, with its
    //    changelog; only the backup waits, and the next start finishes it
    Pune(exe, "new exe");
    Pune(upd, "new upd");
    Pune(vechi + L"\\app\\AeroUpdater.exe", "old upd");
    Pune(vechi + L"\\app\\AeroGame.exe", "old exe");
    Pune(copie + L"\\AeroUpdater.exe", "an earlier copy");
    Pune(instalat, "old manifest");
    Pune(aero::update::FisierChangelog(l), "old changelog");
    Pune(aero::update::DosarNext(l) + L"\\manifest.json", "new manifest");
    Pune(aero::update::DosarNext(l) + L"\\manifest.sig", "new signature");
    Pune(aero::update::DosarNext(l) + L"\\changelog.json", "new changelog");
    Jurnalul("commit");
    HANDLE h = Tine(copie + L"\\AeroUpdater.exe");
    //    the update IS installed, and it is said once; the cleanup that waits is never shown as a failure, nor announced again
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && !r.restaurat && !r.anuntat && Exista(jurnal) && aero::update::ExistaNeterminat(l));
    AERO_CHECK(std::string(aero::update::NumeRezultat(r)).empty() && !r.detaliu.empty());
    aero::update::MarcheazaAnuntat(l);
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && r.anuntat && std::string(aero::update::NumeRezultat(r)) == "cleanup" && Exista(jurnal));
    CloseHandle(h);
    AERO_CHECK(Continut(instalat) == "new manifest" && Continut(aero::update::FisierChangelog(l)) == "new changelog");
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && !Exista(jurnal) && !Exista(vechi) && !Exista(aero::update::DosarNext(l)));
    AERO_CHECK(Continut(copie + L"\\AeroUpdater.exe") == "old upd" && Continut(copie + L"\\AeroGame.exe") == "old exe");
    AERO_CHECK(Continut(exe) == "new exe" && Continut(upd) == "new upd" && Continut(instalat) == "new manifest");
    Curata();

    // 2. a power cut in the middle of the backup: what was already moved there stays, the rest joins it
    Pune(exe, "new exe");
    Pune(upd, "new upd");
    Pune(copie + L"\\AeroUpdater.exe", "old upd");
    Pune(vechi + L"\\app\\AeroGame.exe", "old exe");
    Jurnalul("commit");
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && !Exista(jurnal) && !Exista(vechi));
    AERO_CHECK(Continut(copie + L"\\AeroUpdater.exe") == "old upd" && Continut(copie + L"\\AeroGame.exe") == "old exe");
    //    and after all of it was moved: an empty .aero-old does not cost the backup
    AERO_CHECK(aero::fs::CreeazaDosare(vechi, &e));
    Jurnalul("commit");
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && !Exista(jurnal) && !Exista(vechi));
    AERO_CHECK(Continut(copie + L"\\AeroUpdater.exe") == "old upd" && Continut(copie + L"\\AeroGame.exe") == "old exe");
    Curata();

    // 3. both files swapped, then the old exe disappears from .aero-old: the new one in its place is not "the previous version".
    //    What can come back does, nothing is deleted, and the journal stays for the installer
    Pune(exe, "new exe");
    Pune(upd, "new upd");
    Pune(vechi + L"\\app\\AeroUpdater.exe", "old upd");
    AERO_CHECK(aero::fs::CreeazaDosare(nou, &e));
    Jurnalul("swap");
    for (int ori = 0; ori < 2; ++ori) {  // the same answer at every start
        AERO_CHECK(aero::update::Reia(l, &r) && !r.ok && !r.restaurat && !r.detaliu.empty() && Exista(jurnal));
        AERO_CHECK(std::string(aero::update::NumeRezultat(r)) == "rollback_failed");
        AERO_CHECK(Continut(upd) == "old upd" && Continut(exe) == "new exe" && Continut(nou + L"\\app\\AeroUpdater.exe") == "new upd");
    }
    Curata();

    // 4. a power cut in the rollback's own cleanup (.aero-old already gone, .aero-new half deleted): it was restored, and says so
    Pune(exe, "old exe");
    Pune(upd, "old upd");
    Pune(nou + L"\\app\\AeroUpdater.exe", "new upd");
    Jurnalul("swap");
    AERO_CHECK(aero::update::Reia(l, &r) && r.restaurat && !Exista(jurnal) && !Exista(nou));
    AERO_CHECK(Continut(exe) == "old exe" && Continut(upd) == "old upd");

    // 5. the cleanup's order: while .aero-old cannot go, .aero-new stays too (without it, the old files would look like the new ones)
    Pune(vechi + L"\\app\\in_use.dll", "x");
    Pune(nou + L"\\app\\AeroUpdater.exe", "new upd");
    Pune(nou + L"\\app\\AeroGame.exe", "new exe");
    Jurnalul("swap");
    h = Tine(vechi + L"\\app\\in_use.dll");
    AERO_CHECK(aero::update::Reia(l, &r) && r.restaurat && !Exista(jurnal));
    CloseHandle(h);
    AERO_CHECK(Exista(nou + L"\\app\\AeroUpdater.exe") && Exista(nou + L"\\app\\AeroGame.exe"));
    Curata();

    // 6. a power cut while the installed manifest was being put in place: its signature moved, the manifest not yet
    Pune(exe, "new exe");
    Pune(upd, "new upd");
    Pune(instalat, "old manifest");
    Pune(aero::update::DosarUpdate(l) + L"\\installed.sig", "new signature");
    Pune(aero::update::DosarNext(l) + L"\\manifest.json", "new manifest");
    Jurnalul("commit");
    AERO_CHECK(aero::update::Reia(l, &r) && r.ok && !aero::update::ExistaNeterminat(l) && !Exista(aero::update::DosarNext(l)));
    AERO_CHECK(Continut(instalat) == "new manifest" && Continut(aero::update::DosarUpdate(l) + L"\\installed.sig") == "new signature");
    Curata();

    // 7. an old file held open: the rollback waits, nothing is deleted, and the next start finishes it. The new launcher keeps the place
    //    until then: without one there would be no next start, and nobody to say anything
    Pune(exe, "new exe");
    Pune(upd, "new upd");
    Pune(vechi + L"\\app\\AeroGame.exe", "old exe");
    Pune(vechi + L"\\app\\AeroUpdater.exe", "old upd");
    AERO_CHECK(aero::fs::CreeazaDosare(nou, &e));
    Jurnalul("swap");
    h = Tine(vechi + L"\\app\\AeroGame.exe");
    AERO_CHECK(aero::update::Reia(l, &r) && !r.ok && !r.restaurat && r.schimbat && r.fisier == "app/AeroGame.exe" && Exista(jurnal));
    AERO_CHECK(Continut(exe) == "new exe" && Continut(upd) == "old upd");
    CloseHandle(h);
    AERO_CHECK(aero::update::Reia(l, &r) && r.restaurat && Continut(exe) == "old exe" && Continut(upd) == "old upd" && !Exista(jurnal));
    Curata();

    // 8. only the parked journal: a repair that stopped while it was putting things back. The rest comes back, then the update is judged
    Pune(exe, "old exe");
    Pune(upd, "old upd");
    Pune(nou + L"-prev\\app\\AeroUpdater.exe", "new upd");
    Pune(nou + L"\\app\\AeroUpdater.exe", "the repair's");
    Pune(aero::update::FisierJurnalPrev(l), R"({"state": "swap", "from_build": 3, "from_rev": 0, "to_build": 9, "to_rev": 0, "files": [
        {"path": "app/AeroUpdater.exe", "existed": true, "new": true}]})");
    AERO_CHECK(aero::update::ExistaNeterminat(l));
    AERO_CHECK(aero::update::Reia(l, &r) && r.restaurat && !aero::update::ExistaNeterminat(l) && !Exista(nou) && !Exista(nou + L"-prev"));
    AERO_CHECK(Continut(exe) == "old exe" && Continut(upd) == "old upd");

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// The one name every result has (update/Updater.h), over every combination: "nothing was changed" only when nothing was, "restored" only
// when it was, and a package the disk could not read is never "damaged"
void TestNumeleRezultatului() {
    using aero::update::Motiv;
    using aero::update::RezultatInstalare;
    const Motiv motive[] = {Motiv::Niciunul, Motiv::Structura, Motiv::Trunchiat, Motiv::Semnatura, Motiv::Manifest, Motiv::SumaFisier, Motiv::Citire, Motiv::Scriere};
    for (const Motiv m : motive) {
        const bool stricat = m != Motiv::Niciunul && m != Motiv::Citire && m != Motiv::Scriere;
        for (int k = 0; k < 32; ++k) {
            RezultatInstalare r;
            r.ok = (k & 1) != 0;
            r.restaurat = (k & 2) != 0;
            r.schimbat = (k & 4) != 0;
            r.jurnal = (k & 8) != 0;
            r.anuntat = (k & 16) != 0;
            r.motiv = m;
            const std::string asteptat = r.ok          ? (r.anuntat ? "cleanup" : "")
                                         : r.restaurat ? "failed"
                                         : r.schimbat  ? "rollback_failed"
                                         : r.jurnal    ? "journal"
                                         : stricat     ? "damaged"
                                                       : "not_installed";
            AERO_CHECK(aero::update::NumeRezultat(r) == asteptat);
        }
        AERO_CHECK(std::string(aero::update::NumeRefuz(Problema::Deteriorat, m)) == (m == Motiv::Citire || m == Motiv::Scriere ? "not_installed" : "damaged"));
        for (const Problema p : {Problema::Niciuna, Problema::AltProdus, Problema::MaiVechi, Problema::Pentru32, Problema::Pentru64, Problema::BuildMinim})
            AERO_CHECK(std::string(aero::update::NumeRefuz(p, m)) == (p == Problema::Niciuna ? "" : Spune(p)));
    }
}

// The updater's work without its process: what it finds, what it leaves for the launcher, and that the two never start each other for ever
void TestUpdaterul() {
    using aero::update::Loc;
    using aero::update::RezultatUpdater;
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::wstring pachete = DosarUpdate();
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_lucru_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const Loc l{baza + L"\\rad", baza + L"\\date"};
    const std::wstring jurnal = aero::update::FisierJurnal(l), rezultat = aero::update::FisierRezultat(l),
                       descarcat = l.date + L"\\update\\download\\x.agupdate";
    RezultatUpdater r;
    const auto Lucru = [&](const std::wstring& p) { return aero::update::Lucreaza(l, p, "x64", pub.data(), r); };
    const auto Copiaza = [&](const std::wstring& din, const std::wstring& la) {
        std::vector<std::uint8_t> b;
        AERO_CHECK(aero::fs::CitesteFisier(din, b, 64u << 20, &e));
        Pune(la, std::string(b.begin(), b.end()));
    };

    // nothing unfinished: --resume has nothing to say. A package: refused for its own reason, with where it came from
    AERO_CHECK(!Lucru(L"") && !aero::update::TrebuieReluat(l, false));
    Copiaza(pachete + L"\\semnatura_stricata.agupdate", descarcat);
    AERO_CHECK(Lucru(descarcat) && !r.ok && r.problema == "damaged" && r.sursa == "download" && !r.detaliu.empty());
    AERO_CHECK(Lucru(pachete + L"\\semnatura_stricata.agupdate") && r.problema == "damaged" && r.sursa == "file");
    AERO_CHECK(Lucru(baza + L"\\missing.agupdate") && r.problema == "not_installed" && r.sursa == "file");
    AERO_CHECK(Lucru(pachete + L"\\alt_produs.agupdate") && r.problema == "not_ours");
    AERO_CHECK(Lucru(pachete + L"\\ok_x64.agupdate") && r.problema == "not_ours" && r.eticheta == "V1.0 Build 5 (ALEXANDRIA)");  // no launcher here
    std::wstring altfel = descarcat;
    CharUpperBuffW(altfel.data(), static_cast<DWORD>(altfel.size()));
    AERO_CHECK(std::string(aero::update::SursaPachetului(l, altfel)) == "download");
    AERO_CHECK(std::string(aero::update::SursaPachetului(l, l.date + L"\\update\\downloads\\x.agupdate")) == "file");

    // over a real launcher (the one built with these tests: build 0): installed, announced once although its cleanup cannot finish yet
    const std::wstring exe = DosarExe() + L"\\app\\AeroGame.exe";
    if (!Exista(exe)) std::printf("  %s is missing: build the whole solution first\n", aero::json::Utf8(exe).c_str());
    AERO_CHECK(Exista(exe));
    Copiaza(exe, l.radacina + L"\\AeroGame.exe");
    AERO_CHECK(Lucru(pachete + L"\\ok_x86.agupdate") && r.problema == "for_32" && !r.ok);
    AERO_CHECK(Lucru(pachete + L"\\min_build_3.agupdate") && r.problema == "min_build" && !r.ok);
    Pune(l.radacina + L"\\app\\AeroUpdater.exe", "old updater");
    Pune(aero::update::DosarBackup(l) + L"\\0.0\\app\\AeroUpdater.exe", "an earlier copy");
    HANDLE h = CreateFileW((aero::update::DosarBackup(l) + L"\\0.0\\app\\AeroUpdater.exe").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    AERO_CHECK(h != INVALID_HANDLE_VALUE);
    AERO_CHECK(Lucru(pachete + L"\\ok_x64.agupdate") && r.ok && r.problema.empty() && Exista(jurnal));
    AERO_CHECK(aero::update::Anunta(l, r, &e) && Exista(rezultat));
    AERO_CHECK(!aero::update::TrebuieReluat(l, false));  // the result waits to be shown: this start shows it
    RezultatUpdater citit;
    AERO_CHECK(aero::update::CitesteRezultat(l, citit) && citit.ok && citit.problema.empty() && citit.sursa == "file");
    AERO_CHECK(aero::fs::StergeFisier(rezultat, &e));
    for (int ori = 0; ori < 2; ++ori) {  // the next starts: tried again, and nothing more to show
        AERO_CHECK(aero::update::TrebuieReluat(l, false));
        AERO_CHECK(Lucru(L"") && r.ok && r.problema == "cleanup" && aero::update::Anunta(l, r, &e) && aero::fs::StergeFisier(rezultat, &e));
    }
    // asked to install another package meanwhile: the unfinished one comes first, and the person hears that nothing was changed
    AERO_CHECK(Lucru(pachete + L"\\ok_x64.agupdate") && !r.ok && r.problema == "not_installed");
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    AERO_CHECK(Lucru(L"") && r.ok && !aero::update::ExistaNeterminat(l) && !aero::update::TrebuieReluat(l, false));
    AERO_CHECK(Continut(aero::update::DosarBackup(l) + L"\\0.0\\app\\AeroUpdater.exe") == "old updater");

    // an unfinished update that stays so, and a result that cannot be written (something holds its place): the launcher is told
    // with --after-update and starts, instead of sending the update back to the updater for ever
    Pune(jurnal, "not a journal");
    AERO_CHECK(aero::fs::CreeazaDosare(rezultat + L"\\x", &e));
    AERO_CHECK(Lucru(pachete + L"\\ok_x64.agupdate") && !r.ok && r.problema == "journal");  // the package is not installed over it
    AERO_CHECK(!aero::update::Anunta(l, r, &e) && !e.empty());
    AERO_CHECK(aero::fs::StergeArbore(rezultat, &e));
    AERO_CHECK(!aero::update::TrebuieReluat(l, true) && aero::update::TrebuieReluat(l, false));

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// The changelog the update window shows: the shape of a real draft (changelog/<tag>.json), empty sections left out, the limits
void TestChangelog() {
    using aero::update::Changelog;
    Changelog c;
    // a whole draft: read to its end, "New" first, no empty section, "verificari" ignored (not for the window)
    std::vector<std::uint8_t> b;
    std::string e;
    const std::wstring draft = aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\changelog\\sample.json");
    AERO_CHECK(aero::fs::CitesteFisier(draft, b, 1u << 20, &e));
    AERO_CHECK(aero::update::CitesteChangelog(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), c));
    AERO_CHECK(c.eticheta == "V1.0 Build 1 (SAMPLE) Pre-release" && c.tip == "pre-release" && !c.nota.empty() && c.tag == "v1.0-build1-sample");
    AERO_CHECK(c.sectiuni.size() == 2 && c.sectiuni[0].titlu == "New");
    for (const auto& s : c.sectiuni) AERO_CHECK(!s.randuri.empty());
    // the shape: label, type, note, sections in order, empty lines and empty sections skipped
    const std::string forma = R"j({"label": "V1.0 Build 1 (ALEXANDRIA)", "type": "stable", "sections": [{"title": "New", "lines": ["a", "", "b"]},
           {"title": "Improved", "lines": []}, {"title": "Squashed bugs", "lines": ["c"]}], "verificari": [{"x": 1}]})j";
    AERO_CHECK(aero::update::CitesteChangelog(forma, c));
    AERO_CHECK(c.sectiuni.size() == 2 && c.sectiuni[0].titlu == "New" && c.sectiuni[0].randuri.size() == 2 &&
               c.sectiuni[1].titlu == "Squashed bugs" && c.tag.empty());  // no "tag": empty (only #0's tag has a note of its own)
    AERO_CHECK(aero::update::CitesteChangelog(R"({"tag": "v0.9-build0.3", "type": "pre-release"})", c) && c.tag == "v0.9-build0.3");
    AERO_CHECK(aero::update::CitesteChangelog("{}", c) && c.sectiuni.empty() && c.eticheta.empty());  // a package without one
    // not that shape: refused (the window then shows no list)
    AERO_CHECK(!aero::update::CitesteChangelog("[1, 2]", c));
    AERO_CHECK(!aero::update::CitesteChangelog(R"({"sections": {"New": ["a"]}})", c));
    AERO_CHECK(!aero::update::CitesteChangelog(R"({"sections": [{"title": "New", "lines": [1]}]})", c));
    AERO_CHECK(!aero::update::CitesteChangelog("not json", c));
    AERO_CHECK(!aero::update::CitesteChangelog(R"({"sections": [{"title": "New", "lines": ["a"]}, {"title": "X", "lines": [2]}]})", c) &&
               c.sectiuni.empty());  // refused half way: no half list either
    // the translation: "i18n" in the launcher's language, used only with the English shape; otherwise the English
    const std::string baza = R"j({"label": "V1.0 Build 1 (ALEXANDRIA)", "type": "stable", "note": "N", "sections": [
        {"title": "New", "lines": ["a", "", "b"]}, {"title": "Improved", "lines": []}, {"title": "Squashed bugs", "lines": ["c"]}])j";
    const std::string bunRo = R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "Nou", "lines": ["ă", "", "b"]},
        {"title": "Îmbunătățit", "lines": []}, {"title": "Bug-uri reparate", "lines": ["c"]}]}}})j";
    AERO_CHECK(aero::update::CitesteChangelog(baza + bunRo, c, "ro") && c.limba == "ro" && c.nota == "Nota" && c.sectiuni.size() == 2 &&
               c.sectiuni[0].titlu == "Nou" && c.sectiuni[0].randuri.size() == 2 && c.sectiuni[0].randuri[0] == "ă" &&
               c.sectiuni[1].titlu == "Bug-uri reparate" && c.eticheta == "V1.0 Build 1 (ALEXANDRIA)");
    AERO_CHECK(aero::update::CitesteChangelog(baza + bunRo, c) && c.limba == "en" && c.nota == "N" && c.sectiuni[0].titlu == "New");
    AERO_CHECK(aero::update::CitesteChangelog(baza + bunRo, c, "en") && c.limba == "en" && c.sectiuni[0].randuri[0] == "a");
    AERO_CHECK(aero::update::CitesteChangelog(baza + bunRo, c, "de") && c.limba == "en" && c.sectiuni[0].titlu == "New");  // none: English
    const char* rele[] = {
        // one line fewer; a line empty where the English one is not; an empty title; one section fewer; no note while the English has one
        R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "Nou", "lines": ["a", ""]}, {"title": "Î", "lines": []}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "Nou", "lines": ["", "x", "b"]}, {"title": "Î", "lines": []}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "", "lines": ["a", "", "b"]}, {"title": "Î", "lines": []}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "Nou", "lines": ["a", "", "b"]}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": {"sections": [{"title": "Nou", "lines": ["a", "", "b"]}, {"title": "Î", "lines": []}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": {"note": "Nota", "sections": [{"title": "Nou", "lines": ["a", "", 3]}, {"title": "Î", "lines": []}, {"title": "B", "lines": ["c"]}]}}})j",
        R"j(, "i18n": {"ro": ["Nou"]}})j",
        R"j(, "i18n": "ro"})j",
    };
    for (const char* r : rele) {
        const bool ok = aero::update::CitesteChangelog(baza + r, c, "ro");
        AERO_CHECK(ok && c.limba == "en" && c.nota == "N" && c.sectiuni.size() == 2 && c.sectiuni[0].titlu == "New" &&
                   c.sectiuni[0].randuri[0] == "a");
    }
    // the limits: 400 lines in all, 2000 bytes per line cut on a whole UTF-8 character with "…"
    std::string mare = R"({"sections": [{"title": "New", "lines": [)";
    for (int i = 0; i < 450; ++i) mare += (i ? ", \"" : "\"") + std::to_string(i) + "\"";
    mare += "]}]}";
    AERO_CHECK(aero::update::CitesteChangelog(mare, c) && c.sectiuni.size() == 1 && c.sectiuni[0].randuri.size() == 400);
    std::string lung = "a";
    for (int i = 0; i < 1500; ++i) lung += "\xC8\x99";  // "ș" (2 bytes) x 1500, after one byte: a cut at 2000 splits one
    AERO_CHECK(aero::update::CitesteChangelog(R"({"sections": [{"title": "New", "lines": [")" + lung + "\"]}]}", c));
    if (!c.sectiuni.empty() && !c.sectiuni[0].randuri.empty()) {
        const std::string& r = c.sectiuni[0].randuri[0];
        AERO_CHECK(r.size() <= 2003 && r.size() >= 1998 && r.compare(r.size() - 3, 3, "\xE2\x80\xA6") == 0);
        AERO_CHECK(aero::json::Utf16(r).find(L'\uFFFD') == std::wstring::npos);  // no broken character
    }
}

// what the launcher and the updater say to each other: the command line (paths with spaces, a drive root) and result.json
void TestUpdaterComun() {
    using aero::update::Loc;
    const Loc l{L"D:\\", L"C:\\Users\\Ana Maria\\AppData\\Local\\AeroGameLauncher"};
    const std::wstring linie = aero::update::LinieUpdater(L"C:\\Users\\Ana Maria\\x\\AeroUpdater.exe",
                                                          L"E:\\Update-uri noi\\Aero V1.0.agupdate", l, 4242, true);
    int n = 0;
    LPWSTR* v = CommandLineToArgvW(linie.c_str(), &n);
    AERO_CHECK(v != nullptr && n == 10);
    if (v && n == 10) {
        AERO_CHECK(std::wstring(v[0]) == L"C:\\Users\\Ana Maria\\x\\AeroUpdater.exe");
        AERO_CHECK(std::wstring(v[1]) == L"--install" && std::wstring(v[2]) == L"E:\\Update-uri noi\\Aero V1.0.agupdate");
        AERO_CHECK(std::wstring(v[3]) == L"--root" && std::wstring(v[4]) == L"D:\\");  // the trailing backslash survived
        AERO_CHECK(std::wstring(v[5]) == L"--data" && std::wstring(v[6]) == l.date);
        AERO_CHECK(std::wstring(v[7]) == L"--wait" && std::wstring(v[8]) == L"4242" && std::wstring(v[9]) == L"--portable");
    }
    if (v) LocalFree(v);
    v = CommandLineToArgvW(aero::update::LinieUpdater(L"u.exe", L"", l, 7, false).c_str(), &n);
    AERO_CHECK(v != nullptr && n == 8 && std::wstring(v[1]) == L"--resume");
    if (v) LocalFree(v);
    // the file the launcher was asked to open goes along with --resume, and only with it
    v = CommandLineToArgvW(aero::update::LinieUpdater(L"u.exe", L"", l, 7, true, L"E:\\Update-uri noi\\x.agupdate").c_str(), &n);
    AERO_CHECK(v != nullptr && n == 11 && std::wstring(v[9]) == L"--open" && std::wstring(v[10]) == L"E:\\Update-uri noi\\x.agupdate");
    if (v) LocalFree(v);
    AERO_CHECK(aero::update::LinieUpdater(L"u.exe", L"p.agupdate", l, 7, true, L"x.agupdate").find(L"--open") == std::wstring::npos);
    AERO_CHECK(aero::update::Argument(L"C:\\a b\\\\") == L"\"C:\\a b\\\\\\\\\"");

    // result.json: written by the updater, read once by the launcher
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_updater_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const Loc t{baza + L"\\rad", baza + L"\\date"};
    aero::update::RezultatUpdater r, citit;
    AERO_CHECK(!aero::update::CitesteRezultat(t, citit));  // none yet
    r.restaurat = true;
    r.problema = "failed";
    r.eticheta = "V1.0 Build 2 (PHAROS)";
    r.sursa = "download";
    r.detaliu = "swap app/x.dll: access denied";
    AERO_CHECK(aero::update::ScrieRezultat(t, r, &e));
    AERO_CHECK(aero::update::CitesteRezultat(t, citit) && !citit.ok && citit.restaurat && citit.problema == "failed" &&
               citit.eticheta == r.eticheta && citit.sursa == r.sursa && citit.detaliu == r.detaliu);
    AERO_CHECK(aero::fs::ScrieFisier(aero::update::FisierRezultat(t), "{\"ok\": 1}", 9, &e));
    AERO_CHECK(!aero::update::CitesteRezultat(t, citit));  // not what the updater writes: ignored
    AERO_CHECK(aero::update::ExeUpdater(t) == baza + L"\\date\\update\\AeroUpdater.exe");
    AERO_CHECK(aero::fs::StergeArbore(baza, &e));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

}  // namespace

void TestUpdate() {
    TestPachetePython();
    TestTranzactie();
    TestPachetInlocuit();
    TestTranzactieIntrerupta();
    TestNumeleRezultatului();
    TestUpdaterul();
    TestChangelog();
    TestUpdaterComun();
}

}  // namespace aero::test
