// Tests: how long the launcher's own folder may be (update/LimiteCai.h). The limits, counted from the code, are tried on the disk
// one character under, at, and one character over: a package with the longest path there can be, the backup with the longest version
// number, the selftest's own update tests and library. Too long is "path too long", never "refused". Everything is in
// teste_cai_tmp\, next to AeroTests.exe, and removed at the end.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "Pachet.h"
#include "Test.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "launcher/Selftest.h"
#include "launcher/SelftestExe.h"
#include "launcher/SelftestUpdate.h"
#include "ui/DialogUpdate.h"
#include "update/AgUpdate.h"
#include "update/Instalator.h"
#include "update/LimiteCai.h"
#include "update/UltimaVerificare.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::update::Loc;
using aero::update::Motiv;

constexpr std::size_t kRadacina = 154, kDate = 167;  // what update::Limite() must count

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string Continut(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!aero::fs::CitesteFisier(c, b, 1u << 20, &e)) return "<missing>";
    return std::string(b.begin(), b.end());
}

bool Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    const bool ok = aero::fs::CreeazaDosare(c.substr(0, c.find_last_of(L'\\')), &e) && aero::fs::ScrieFisier(c, s.data(), s.size(), &e);
    if (!ok) std::printf("  cannot write a test file (%zu characters): %s\n", c.size(), e.c_str());
    return ok;
}

// a folder in `baza` whose whole path has exactly `n` characters
std::wstring Lung(const std::wstring& baza, std::size_t n) { return baza + L"\\" + std::wstring(n - baza.size() - 1, L'r'); }

bool PreaLunga(const std::string& e) { return e.find("path too long") != std::string::npos && e.find("refused") == std::string::npos; }

// the longest names a package may have: 64 bytes in its folder, and one character in the longest folder
const std::string kLung(64, 'x'), kAdanc = std::string(62, 'd') + "/y";

Pac Versiunea(std::int64_t build, std::int64_t rev, bool lungi) {
    const std::string v = std::to_string(build) + "." + std::to_string(rev);
    Pac p;
    p.build = build;
    p.rev = rev;
    p.fisiere = {{"AeroGame.exe", "MZ launcher " + v}, {"AeroUpdater.exe", "MZ updater " + v}};
    if (lungi) {
        p.fisiere.push_back({kLung, "long " + v});
        p.fisiere.push_back({kAdanc, "deep " + v});
    }
    return p;
}

void TestLimitele() {
    using aero::update::VerificaCaile;
    const aero::update::LimiteCai m = aero::update::Limite();
    if (m.radacina != kRadacina || m.date != kDate) {
        std::printf("  the longest program folder: %zu, data folder: %zu\n", m.radacina, m.date);
        for (const auto& c : aero::update::CaiDeLucru())
            std::printf("    %s %s%s%s: %zu\n", c.inDate ? "data" : "root", aero::json::Utf8(c.cale).c_str(), c.scris ? " (written)" : "",
                        c.dosar ? " (folder)" : "", c.Maxim());
    }
    AERO_CHECK(m.radacina == kRadacina && m.date == kDate);
    AERO_CHECK(m.radacina + 5 <= m.date);  // a portable copy: "\data" is inside the program folder, which decides alone
    AERO_CHECK(aero::fs::kMaxSufix == 30 && aero::update::kMaxCaleInPachet == 64);
    const auto loc = [](std::size_t r, std::size_t d) { return Loc{std::wstring(r, L'r'), std::wstring(d, L'd')}; };
    AERO_CHECK(VerificaCaile(loc(kRadacina - 1, 20)).ok && VerificaCaile(loc(kRadacina, 20)).ok && VerificaCaile(loc(20, kDate)).ok);
    aero::update::VerdictCale v = VerificaCaile(loc(kRadacina + 1, 20));
    AERO_CHECK(!v.ok && !v.inDate && v.lungime == kRadacina + 1 && v.maxim == kRadacina);
    v = VerificaCaile(loc(20, kDate + 1));
    AERO_CHECK(!v.ok && v.inDate && v.lungime == kDate + 1 && v.maxim == kDate);
    v = VerificaCaile(loc(200, 205));
    AERO_CHECK(!v.ok && !v.inDate && v.lungime == 200);

    // what the person reads: the number and its plural, in each language
    const aero::i18n::Limba inainte = aero::i18n::Curenta();
    aero::i18n::Seteaza(aero::i18n::Limba::En);
    aero::ui::Dialog d = aero::ui::DialogCalePreaLunga({false, false, 201, kRadacina});
    AERO_CHECK(!d.bun && !d.instaleaza && d.text ==
               L"This folder's path is too long (201 characters): updates cannot be installed here, and saving may fail. Move Aero Game "
               L"Launcher to a folder with a shorter path (at most 154 characters).");
    aero::i18n::Seteaza(aero::i18n::Limba::Ro);
    d = aero::ui::DialogCalePreaLunga({false, false, 201, kRadacina});
    AERO_CHECK(d.text == L"Calea acestui dosar este prea lungă (201 caractere): actualizările nu se pot instala aici, iar salvarea poate eșua. "
                         L"Mutați Aero Game Launcher într-un dosar cu o cale mai scurtă (cel mult 154 de caractere).");
    aero::i18n::Seteaza(inainte);
}

// the file layer: what is too long is said, not counted as an attempt to write outside
void TestFisiereLungi(const std::wstring& baza) {
    namespace fs = aero::fs;
    std::string e;
    const std::uint64_t refuzate = fs::Stare().refuzate;
    const std::wstring d = Lung(baza, 200);
    AERO_CHECK(fs::CreeazaDosare(d, &e));
    const auto fisier = [&](std::size_t n) { return d + L"\\" + std::wstring(n - d.size() - 1, L'f'); };
    AERO_CHECK(fs::ScrieFisier(fisier(259 - 30), "x", 1, &e) && Continut(fisier(259 - 30)) == "x");
    AERO_CHECK(!fs::ScrieFisier(fisier(259 - 29), "x", 1, &e) && PreaLunga(e) && !Exista(fisier(259 - 29)));
    // a file may be moved where it could not be written: no temporary name
    AERO_CHECK(fs::Muta(fisier(259 - 30), fisier(259), &e) && Continut(fisier(259)) == "x");
    AERO_CHECK(!fs::Muta(fisier(259), fisier(260), &e) && PreaLunga(e) && Exista(fisier(259)));
    AERO_CHECK(fs::StergeFisier(fisier(259), &e));
    // folders: 247 characters; one too long leaves none of its parents behind
    AERO_CHECK(fs::CreeazaDosare(fisier(247), &e) && fs::StergeDosarGol(fisier(247)));
    AERO_CHECK(!fs::CreeazaDosare(fisier(248), &e) && PreaLunga(e) && !Exista(fisier(248)));
    AERO_CHECK(!fs::CreeazaDosare(d + L"\\parent\\" + std::wstring(48, L'g'), &e) && PreaLunga(e) && !Exista(d + L"\\parent"));
    AERO_CHECK(fs::CreeazaDosare(d + L"\\a", &e) && !fs::MutaDosar(d + L"\\a", fisier(248), &e) && PreaLunga(e) && Exista(d + L"\\a"));
    AERO_CHECK(fs::MutaDosar(d + L"\\a", fisier(247), &e) && fs::StergeDosarGol(fisier(247)));
    // 260 and more, in every function
    const std::wstring x = fisier(260), y = fisier(300);
    for (const std::wstring& c : {x, y}) {
        AERO_CHECK(fs::CaleCompleta(c).empty() && !fs::EsteInauntru(c));
        AERO_CHECK(!fs::CreeazaDosare(c, &e) && PreaLunga(e));
        AERO_CHECK(!fs::ScrieFisier(c, "x", 1, &e) && PreaLunga(e));
        AERO_CHECK(!fs::StergeFisier(c, &e) && PreaLunga(e));
        AERO_CHECK(!fs::StergeArbore(c, &e) && PreaLunga(e));
        AERO_CHECK(!fs::Muta(c, d + L"\\b", &e) && PreaLunga(e));
        AERO_CHECK(!fs::MutaDosar(c, d + L"\\b", &e) && PreaLunga(e));
        AERO_CHECK(!fs::StergeDosarGol(c) && !fs::PermiteDosar(c) && !fs::PermiteFisier(c));
    }
    AERO_CHECK(fs::PermiteDosar(d) && fs::PermiteFisier(d + L"\\f") && !fs::PermiteDosar(L"") && !fs::PermiteFisier(L"\\\\?\\" + d));
    AERO_CHECK(fs::Stare().refuzate == refuzate);
    // a path that is wrong, not long, is still refused and counted
    AERO_CHECK(!fs::ScrieFisier(L"\\\\?\\" + d + L"\\f", "x", 1, &e) && e.find("refused") != std::string::npos);
    AERO_CHECK(!fs::StergeFisier(L"\\\\.\\" + d + L"\\f", &e) && !fs::CreeazaDosare(L"", &e) && fs::Stare().refuzate == refuzate + 3);
    AERO_CHECK(fs::StergeArbore(d, &e));
}

// the limits of a package and of its version, exactly at the edge
void TestLimitelePachetului(const CheiePachet& k) {
    const auto verifica = [&k](const Pac& p) {
        const std::vector<std::uint8_t> b = Fa(k, p);
        return aero::update::VerificaMemorie(b.data(), b.size(), k.publica);
    };
    const auto cale = [&](const std::string& c) {
        Pac p;
        p.fisiere = {{c, "x"}};
        return verifica(p);
    };
    std::string litere;  // 32 letters of 2 bytes each: 64 bytes, although only 32 characters on the disk
    for (int i = 0; i < 32; ++i) litere += "ă";
    AERO_CHECK(cale(kLung).Ok() && cale(kAdanc).Ok() && cale(litere).Ok());
    for (const std::string& c : {kLung + "x", "d" + kAdanc, litere + "x", litere + "ă"}) {
        const aero::update::Rezultat r = cale(c);
        AERO_CHECK(!r.Ok() && r.motiv == Motiv::Manifest && r.detaliu.find("path too long") != std::string::npos);
    }
    const auto versiune = [&](std::int64_t build, std::int64_t rev, std::int64_t minBuild) {
        Pac p;
        p.build = build;
        p.rev = rev;
        p.minBuild = minBuild;
        p.fisiere = {{"a.txt", "x"}};
        return verifica(p);
    };
    AERO_CHECK(versiune(65535, 999, 65535).Ok() && versiune(0, 0, 0).Ok());
    for (const auto& r : {versiune(65536, 0, 0), versiune(5, 1000, 0), versiune(5, 0, 65536), versiune(-1, 0, 0), versiune(5, -1, 0), versiune(5, 0, -1)})
        AERO_CHECK(!r.Ok() && r.motiv == Motiv::Manifest && r.detaliu.find("build number") != std::string::npos);
}

// the full installer, then an update, in a portable folder of 153, 154 and 155 characters
void TestRadacina(const std::wstring& baza, const CheiePachet& k) {
    std::string e;
    const std::vector<std::uint8_t> v1 = Fa(k, Versiunea(65534, 999, true)), v2 = Fa(k, Versiunea(65535, 999, true)), scurt = Fa(k, Versiunea(3, 0, false));
    const std::wstring p2 = baza + L"\\p2.agupdate";
    AERO_CHECK(aero::fs::ScrieFisier(p2, v2.data(), v2.size(), &e));
    const aero::update::Rezultat r2 = aero::update::Verifica(p2, k.publica);
    AERO_CHECK(r2.Ok());
    const std::wstring lung(kLung.begin(), kLung.end()), adanc = std::wstring(62, L'd') + L"\\y";
    for (const std::size_t n : {kRadacina - 1, kRadacina, kRadacina + 1}) {
        aero::update::Tinta t;
        t.loc.radacina = Lung(baza, n);
        t.loc.date = t.loc.radacina + L"\\data";
        t.portabil = true;
        const Loc& l = t.loc;
        const std::uint64_t refuzate = aero::fs::Stare().refuzate;
        const auto curat = [&] {
            const aero::update::Resturi r = aero::update::ResturiTranzactie(l);
            return std::none_of(r.dosare.begin(), r.dosare.end(), Exista) && std::none_of(r.fisiere.begin(), r.fisiere.end(), Exista);
        };
        const bool incape = n <= kRadacina;
        AERO_CHECK(aero::update::VerificaCaile(l).ok == incape);
        aero::update::RezultatSetup rs = aero::update::InstaleazaComplet(v1.data(), v1.size(), t, true, k.publica);
        if (incape) {
            // "installed" and nothing after it: the cleanup is finished too (Tranzactie.cpp says there what is left)
            if (rs.detaliu != "installed") std::printf("  %zu characters: %s\n", n, rs.detaliu.c_str());
            AERO_CHECK(rs.ok && rs.detaliu == "installed" && curat() && Exista(l.radacina + L"\\portable.flag"));
            AERO_CHECK(Continut(l.radacina + L"\\" + lung) == "long 65534.999" && Continut(l.radacina + L"\\" + adanc) == "deep 65534.999");
            const aero::update::RezultatInstalare ri = aero::update::Instaleaza(p2, r2.manifest, l, k.publica);
            if (ri.detaliu != "installed") std::printf("  %zu characters: %s\n", n, ri.detaliu.c_str());
            AERO_CHECK(ri.ok && ri.detaliu == "installed" && curat());
            AERO_CHECK(Continut(l.radacina + L"\\" + lung) == "long 65535.999" && Continut(l.radacina + L"\\" + adanc) == "deep 65535.999");
            // (these test exes have no version of their own, so their backup is named 0.0; the longest name is tried in TestDate)
            const std::wstring b = aero::update::DosarCopie(l, 0, 0);
            AERO_CHECK(Continut(b + L"\\" + lung) == "long 65534.999" && Continut(b + L"\\" + adanc) == "deep 65534.999");
        } else {
            // nothing begins: the installer says why, and a launcher that is there stays as it was after an update
            AERO_CHECK(!rs.ok && !rs.restaurat && PreaLunga(rs.detaliu) && !Exista(l.radacina + L"\\AeroGame.exe"));
            rs = aero::update::InstaleazaComplet(scurt.data(), scurt.size(), t, true, k.publica);
            AERO_CHECK(rs.ok);
            const aero::update::RezultatInstalare ri = aero::update::Instaleaza(p2, r2.manifest, l, k.publica);
            AERO_CHECK(!ri.ok && !ri.schimbat && PreaLunga(ri.detaliu) && std::string(aero::update::NumeRezultat(ri)) == "not_installed");
            AERO_CHECK(Continut(l.radacina + L"\\AeroGame.exe") == "MZ launcher 3.0" && !Exista(aero::update::FisierJurnal(l)));
        }
        AERO_CHECK(aero::fs::Stare().refuzate == refuzate);
        AERO_CHECK(aero::fs::StergeArbore(l.radacina, &e));
    }
}

// the data folder of an installed copy at 167 and 168 characters: the backup of the longest version, after the commit
void TestDate(const std::wstring& baza) {
    std::string e;
    for (const std::size_t n : {kDate, kDate + 1}) {
        const Loc l{baza + L"\\p", Lung(baza, n)};
        const std::wstring vechi = l.radacina + L"\\.aero-old\\" + std::wstring(62, L'd') + L"\\y";
        AERO_CHECK(Pune(l.radacina + L"\\" + std::wstring(62, L'd') + L"\\y", "new") && Pune(vechi, "old"));
        AERO_CHECK(Pune(aero::update::FisierJurnal(l),
                        R"({"format": 1, "state": "commit", "from_build": 65535, "from_rev": 999, "to_build": 65535, "to_rev": 999, "files": [{"path": ")" +
                            kAdanc + R"(", "existed": true, "new": true}]})"));
        aero::update::RezultatInstalare r;
        AERO_CHECK(aero::update::Reia(l, &r) && r.ok);
        const std::wstring copie = aero::update::DosarCopie(l, 65535, 999) + L"\\" + std::wstring(62, L'd') + L"\\y";
        if (n == kDate) {
            const bool gata = r.detaliu == "finished an update that was installed";
            if (!gata) std::printf("  data folder of %zu characters: %s\n", n, r.detaliu.c_str());
            AERO_CHECK(gata && Continut(copie) == "old" && !Exista(aero::update::FisierJurnal(l)));
        } else {  // the old file is not lost: it waits in .aero-old, with the journal
            AERO_CHECK(PreaLunga(r.detaliu) && !Exista(copie) && Continut(vechi) == "old" && Exista(aero::update::FisierJurnal(l)));
        }
        AERO_CHECK(aero::fs::StergeArbore(l.radacina, &e) && aero::fs::StergeArbore(l.date, &e));
    }
}

// the selftest in the longest folder an update fits in: all of its update tests and its library work there
void TestSelftest(const std::wstring& baza) {
    std::string e;
    const std::wstring rad = Lung(baza, kRadacina), date = rad + L"\\data";
    AERO_CHECK(aero::fs::CreeazaDosare(date, &e));
    const std::vector<aero::launcher::VerificareUpdate> v = aero::launcher::TesteUpdate(date + L"\\" + aero::launcher::kDosarUpdate, true, true);
    AERO_CHECK(v.size() >= 11);
    for (const aero::launcher::VerificareUpdate& x : v) {
        if (!x.ok) std::printf("  %s in a folder of %zu characters: %s\n", x.nume.c_str(), kRadacina, x.detaliu.c_str());
        AERO_CHECK(x.ok);
    }
    const bool scrisa = aero::launcher::exe::ScrieBibliotecaTest(date + L"\\" + aero::launcher::exe::kDosarBiblioteca, &e);
    if (!scrisa) std::printf("  the test library in a folder of %zu characters: %s\n", kRadacina, e.c_str());
    AERO_CHECK(scrisa);
    // its other folders: the longest file each of them writes
    std::wstring mostra;
    for (const auto& m : aero::launcher::exe::Mostre())
        if (std::wstring n = aero::json::Utf16(m.nume); n.size() > mostra.size()) mostra = std::move(n);
    const std::wstring sub = date + L"\\";
    AERO_CHECK(Pune(sub + aero::launcher::exe::kDosarMostre + L"\\" + mostra, "x"));
    AERO_CHECK(Pune(aero::update::FisierUltimaVerificare(sub + aero::launcher::kDosarRetea), "x"));
    AERO_CHECK(Pune(sub + aero::launcher::kDosarPerf + L"\\pornire_0.json", "x") && Pune(sub + aero::launcher::kDosarPerf + L"\\gol\\x", "x"));
    AERO_CHECK(Pune(sub + aero::launcher::kDosarDisc + L"\\" + aero::launcher::kJocAdanc + L"\\main.pak", "x") && Pune(sub + aero::launcher::kCacheSelftest, "x") &&
               Pune(sub + aero::launcher::kSetariSelftest, "x"));
    AERO_CHECK(aero::fs::StergeArbore(rad, &e));
}

}  // namespace

void TestCai() {
    TestLimitele();
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_cai_tmp";
    AERO_CHECK(aero::fs::PermiteDosar(baza) && baza.size() < kRadacina - 3);
    std::string e;
    aero::fs::StergeArbore(baza, &e);  // what an interrupted earlier run left
    AERO_CHECK(aero::fs::CreeazaDosare(baza, &e));
    const CheiePachet k;
    TestLimitelePachetului(k);
    TestFisiereLungi(baza);
    const std::uint64_t refuzate = aero::fs::Stare().refuzate;
    TestRadacina(baza, k);
    TestDate(baza);
    TestSelftest(baza);
    AERO_CHECK(aero::fs::Stare().refuzate == refuzate);
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    aero::fs::Reseteaza();
}

}  // namespace aero::test
