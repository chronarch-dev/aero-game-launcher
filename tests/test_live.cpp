// Tests: the selftest's upd.live checks (src/launcher/SelftestLive), on a folder made here as the live update test leaves it:
// a program folder with the new files, the signed installed manifest (a throw-away key), the old exe in backup\0.0\, the settings
// with the "upd_live" marker and the library. Then each thing the update could get wrong, one at a time: exactly its check fails.
// Everything in teste_live_tmp\ next to AeroTests.exe, removed at the end. No network (the broken package's check is the
// selftest's, against the local feed of the live test).
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "Test.h"
#include "app/Biblioteca.h"
#include "common/Ed25519.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/PeProbe.h"
#include "common/Sha256.h"
#include "launcher/SelftestLive.h"
#include "update/Online.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::json::Valoare;
using aero::launcher::CerereLive;
using aero::launcher::VerificareUpdate;

constexpr const char* kInainte = "V0.9 Build 0 (ALEXANDRIA) Pre-release";
constexpr const char* kDupa = "V0.9 Build 0.1 (ALEXANDRIA) Update test 1";
const char* const kJocuri[] = {"Aurora Drift", "Copper Valley", "Joc cu diacritice ăîșțâ"};

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

void Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    const bool ok = aero::fs::CreeazaDosare(c.substr(0, c.find_last_of(L'\\')), &e) && aero::fs::ScrieFisier(c, s.data(), s.size(), &e);
    if (!ok) std::printf("  cannot write a test file: %s\n", e.c_str());
    AERO_CHECK(ok);
}

void Sterge(const std::wstring& c) {
    std::string e;
    aero::fs::StergeFisier(c, &e);
}

std::string Sha(const std::string& s) { return aero::sha256::Hex(aero::sha256::Calculeaza(s.data(), s.size())); }

struct Fisier {
    const char* cale;
    std::string date;
};

const std::vector<Fisier>& FisiereNoi() {
    static const std::vector<Fisier> f = {{"AeroGame.exe", "MZ the new launcher (not a program)"},
                                          {"AeroUpdater.exe", "MZ the new updater (not a program)"},
                                          {"lang/ro.json", "{\"test\": 1}"}};
    return f;
}

// the folder as the live test leaves it; `marcaj`: write the "upd_live" key
struct Loc {
    std::wstring baza, rad, date, jocuri;
    std::uint8_t secreta[64] = {}, publica[32] = {};
    std::string manifest;
    std::uint8_t sig[64] = {};
};

std::string Setari(const Loc& l, const char* updates, bool marcaj) {
    Valoare v = Valoare::Obiect();
    v.Pune("v", Valoare::Intreg(1));
    v.Pune("language", Valoare::Text("ro"));
    v.Pune("graphics", Valoare::Text("classic"));
    v.Pune("updates", Valoare::Text(updates));
    v.Pune("channel", Valoare::Text("stable"));
    Valoare d = Valoare::Lista();
    d.Adauga(Valoare::Text(aero::json::Utf8(l.jocuri)));
    v.Pune("folders", std::move(d));
    if (marcaj) {
        Valoare m = Valoare::Obiect();
        m.Pune("before_label", Valoare::Text(kInainte));
        m.Pune("after_label", Valoare::Text(kDupa));
        m.Pune("before_build", Valoare::Intreg(0));
        m.Pune("before_rev", Valoare::Intreg(0));
        m.Pune("before_sha256", Valoare::Text(Sha("MZ the old launcher (not a program)")));
        m.Pune("token", Valoare::Text("3f9c2a7e5b1d4c8a9e0f6b2d7a1c5e3b"));
        m.Pune("folder", Valoare::Text(aero::json::Utf8(l.jocuri)));
        m.Pune("language", Valoare::Text("ro"));
        m.Pune("graphics", Valoare::Text("classic"));
        m.Pune("updates", Valoare::Text("off"));
        Valoare j = Valoare::Lista();
        for (const char* n : kJocuri) j.Adauga(Valoare::Text(n));
        m.Pune("games", std::move(j));
        v.Pune("upd_live", std::move(m));
    }
    return aero::json::Scrie(v, true);
}

std::string Biblioteca(const Loc& l, std::size_t cate) {
    std::vector<aero::app::Joc> v;
    for (std::size_t i = 0; i < cate && i < sizeof kJocuri / sizeof kJocuri[0]; ++i) {
        aero::app::Joc j;
        j.nume = aero::json::Utf16(kJocuri[i]);
        j.dosar = l.jocuri + L"\\" + j.nume;
        j.exe = j.dosar + L"\\joc.exe";
        j.tip = aero::pe::Tip::Biti64;
        j.gasitPrin = l.jocuri;
        j.incredere = 90;
        v.push_back(std::move(j));
    }
    return aero::app::InJson(v);
}

void Pregateste(Loc& l) {
    std::string e;
    aero::fs::StergeArbore(l.baza, &e);
    for (const Fisier& f : FisiereNoi()) {
        std::wstring w = aero::json::Utf16(f.cale);
        for (wchar_t& c : w)
            if (c == L'/') c = L'\\';
        Pune(l.rad + L"\\" + w, f.date);
    }
    Valoare lista = Valoare::Lista();
    for (const Fisier& f : FisiereNoi()) {
        Valoare x = Valoare::Obiect();
        x.Pune("path", Valoare::Text(f.cale));
        x.Pune("sha256", Valoare::Text(Sha(f.date)));
        x.Pune("size", Valoare::Intreg(static_cast<std::int64_t>(f.date.size())));
        lista.Adauga(std::move(x));
    }
    const std::string cl = std::string("{\"label\": \"") + kDupa + "\", \"note\": \"\", \"sections\": [{\"title\": \"New\", \"lines\": [\"Live test\"]}]}";
    Valoare jc = Valoare::Obiect();
    jc.Pune("sha256", Valoare::Text(Sha(cl)));
    jc.Pune("size", Valoare::Intreg(static_cast<std::int64_t>(cl.size())));
    Valoare m = Valoare::Obiect();
    m.Pune("arch", Valoare::Text("x64"));
    m.Pune("build", Valoare::Intreg(0));
    m.Pune("changelog", std::move(jc));
    m.Pune("channel", Valoare::Text("stable"));
    m.Pune("files", std::move(lista));
    m.Pune("format", Valoare::Intreg(1));
    m.Pune("min_build", Valoare::Intreg(0));
    m.Pune("min_windows", Valoare::Text("6.1"));
    m.Pune("name", Valoare::Text("ALEXANDRIA"));
    m.Pune("product", Valoare::Text("Aero Game Launcher"));
    m.Pune("rev", Valoare::Intreg(1));
    m.Pune("version", Valoare::Text("V0.9"));
    l.manifest = aero::json::Scrie(m, true);
    aero::ed25519::Semneaza(l.sig, l.secreta, l.manifest.data(), l.manifest.size());
    const std::wstring upd = aero::update::DosarUpdate({l.rad, l.date});
    Pune(upd + L"\\installed.json", l.manifest);
    Pune(upd + L"\\installed.sig", std::string(reinterpret_cast<const char*>(l.sig), sizeof l.sig));
    Pune(upd + L"\\changelog.json", cl);
    Pune(aero::update::DosarBackup({l.rad, l.date}) + L"\\0.0\\AeroGame.exe", "MZ the old launcher (not a program)");
    Pune(l.date + L"\\settings.json", Setari(l, "off", true));
    Pune(l.date + L"\\library.json", Biblioteca(l, 3));
}

CerereLive Cerere(const Loc& l) {
    CerereLive c;
    c.loc = {l.rad, l.date};
    c.setari = l.date + L"\\settings.json";
    c.biblioteca = l.date + L"\\library.json";
    c.eticheta = kDupa;
    c.build = 0;
    c.rev = 1;
    c.arch = "x64";
    c.shaExe = Sha(FisiereNoi()[0].date);
    c.cheie = l.publica;
    c.online = false;
    return c;
}

// the names of the checks that failed, in order ("" = all passed)
std::string Picate(const std::vector<VerificareUpdate>& v) {
    std::string s;
    for (const VerificareUpdate& x : v)
        if (!x.ok) s += (s.empty() ? "" : " ") + x.nume;
    return s;
}

void Arata(const char* caz, const std::vector<VerificareUpdate>& v, const std::string& asteptat) {
    if (Picate(v) == asteptat) return;
    std::printf("  upd.live, %s: failed \"%s\", expected \"%s\"\n", caz, Picate(v).c_str(), asteptat.c_str());
    for (const VerificareUpdate& x : v) std::printf("    %s %s: %s\n", x.ok ? "ok" : "NU", x.nume.c_str(), x.detaliu.c_str());
}

void Caz(const char* caz, const CerereLive& c, const std::string& asteptat, std::size_t cate = 4) {
    const std::vector<VerificareUpdate> v = aero::launcher::TesteLive(c);
    Arata(caz, v, asteptat);
    AERO_CHECK(v.size() == cate && Picate(v) == asteptat);
}

}  // namespace

void TestLive() {
    aero::fs::Reseteaza();
    Loc l;
    l.baza = DosarExe() + L"\\teste_live_tmp";
    l.rad = l.baza + L"\\rad";
    l.date = l.baza + L"\\rad\\data";
    l.jocuri = l.baza + L"\\Jocuri de test";
    aero::fs::PermiteDosar(l.baza);
    std::uint8_t samanta[32];
    for (int i = 0; i < 32; ++i) samanta[i] = static_cast<std::uint8_t>(7 * i + 3);
    aero::ed25519::Pereche(samanta, l.secreta, l.publica);
    Pregateste(l);
    const std::wstring upd = aero::update::DosarUpdate({l.rad, l.date});

    // the update as it should be: every check passes
    Caz("the good update", Cerere(l), "");
    {
        const std::vector<VerificareUpdate> v = aero::launcher::TesteLive(Cerere(l));
        AERO_CHECK(v.size() == 4 && v[0].nume == "upd.live.label" && v[1].nume == "upd.live.files" && v[2].nume == "upd.live.kept" &&
                   v[3].nume == "upd.live.backup");
    }

    // the label: the old one still running; an exe that is not the one the manifest lists; a version not newer than before
    {
        CerereLive c = Cerere(l);
        c.eticheta = kInainte;
        Caz("the old label still running", c, "upd.live.label");
        c = Cerere(l);
        c.shaExe = Sha("another exe");
        Caz("an exe the manifest does not list", c, "upd.live.label");
        // before: 0.1 already, as now (its copy is there, so nothing else fails)
        std::string s = Setari(l, "off", true);
        const std::size_t p = s.find("\"before_rev\""), cifra = s.find('0', p);
        AERO_CHECK(p != std::string::npos && cifra != std::string::npos);
        if (cifra != std::string::npos) s[cifra] = '1';
        const std::wstring copie = aero::update::DosarBackup({l.rad, l.date}) + L"\\0.1\\AeroGame.exe";
        Pune(l.date + L"\\settings.json", s);
        Pune(copie, "MZ the old launcher (not a program)");
        Caz("a version not newer than before", Cerere(l), "upd.live.label");
        Sterge(copie);
        Pune(l.date + L"\\settings.json", Setari(l, "off", true));
    }

    // the files: one changed after the install; a transaction leftover; result.json nobody showed
    Pune(l.rad + L"\\lang\\ro.json", "{\"test\": 2}");
    Caz("a file changed after the install", Cerere(l), "upd.live.files");
    Pune(l.rad + L"\\lang\\ro.json", FisiereNoi()[2].date);
    Pune(l.rad + L"\\.aero-old\\AeroGame.exe", "left");
    Caz("a transaction leftover (.aero-old)", Cerere(l), "upd.live.files");
    std::string e;
    aero::fs::StergeArbore(l.rad + L"\\.aero-old", &e);
    Pune(aero::update::FisierJurnal({l.rad, l.date}), "{}");
    Caz("the journal still there", Cerere(l), "upd.live.files");
    Sterge(aero::update::FisierJurnal({l.rad, l.date}));
    Pune(aero::update::FisierRezultat({l.rad, l.date}), "{\"ok\": true}");
    Caz("result.json not shown", Cerere(l), "upd.live.files");
    Sterge(aero::update::FisierRezultat({l.rad, l.date}));
    // the installed package left in download\ (the restart did not tidy it)
    const std::wstring descarcat =
        aero::update::DosarDescarcari({l.rad, l.date}) + L"\\AeroGameLauncher_V0.9_Build0.1_ALEXANDRIA_x64.agupdate";
    Pune(descarcat, "PK the installed package");
    Caz("the installed package left in download", Cerere(l), "upd.live.files");
    Sterge(descarcat);

    // the signature of the installed manifest broken: neither the label nor the files can be trusted
    {
        std::string s(reinterpret_cast<const char*>(l.sig), sizeof l.sig);
        s[5] = static_cast<char>(s[5] ^ 0x01);
        Pune(upd + L"\\installed.sig", s);
        Caz("the installed manifest's signature broken", Cerere(l), "upd.live.label upd.live.files");
        Pune(upd + L"\\installed.sig", std::string(reinterpret_cast<const char*>(l.sig), sizeof l.sig));
    }

    // kept: a setting reset to its default; a game gone from the library
    Pune(l.date + L"\\settings.json", Setari(l, "auto", true));
    Caz("updates reset to auto", Cerere(l), "upd.live.kept");
    Pune(l.date + L"\\settings.json", Setari(l, "off", true));
    Pune(l.date + L"\\library.json", Biblioteca(l, 2));
    Caz("a game gone from the library", Cerere(l), "upd.live.kept");
    Pune(l.date + L"\\library.json", Biblioteca(l, 3));

    // the backup: the old exe changed, then gone
    Pune(aero::update::DosarBackup({l.rad, l.date}) + L"\\0.0\\AeroGame.exe", "MZ something else");
    Caz("the backup is not the old exe", Cerere(l), "upd.live.backup");
    Sterge(aero::update::DosarBackup({l.rad, l.date}) + L"\\0.0\\AeroGame.exe");
    Caz("no backup", Cerere(l), "upd.live.backup");
    Pune(aero::update::DosarBackup({l.rad, l.date}) + L"\\0.0\\AeroGame.exe", "MZ the old launcher (not a program)");
    Caz("the good update, again", Cerere(l), "");

    // no marker (not prepared, or the update dropped the unknown key): every check fails, none passes by accident
    Pune(l.date + L"\\settings.json", Setari(l, "off", false));
    Caz("no marker", Cerere(l), "upd.live.label upd.live.files upd.live.kept upd.live.backup");
    Pune(l.date + L"\\settings.json", Setari(l, "off", true));

    // the selftest's run (online): without the local feed the broken package's check cannot pass
    {
        CerereLive c = Cerere(l);
        c.online = true;
        const std::vector<VerificareUpdate> v = aero::launcher::TesteLive(c);
        AERO_CHECK(v.size() == 5 && v[4].nume == "upd.live.bad_refused" && !v[4].ok && Picate(v) == "upd.live.bad_refused");
    }

    aero::fs::StergeArbore(l.baza, &e);
    AERO_CHECK(!Exista(l.baza));
    aero::fs::Reseteaza();
}

}  // namespace aero::test
