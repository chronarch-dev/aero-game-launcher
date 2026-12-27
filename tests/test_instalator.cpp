// Tests: the full installer's work (src/update/Instalator) and the commands it writes for Windows (src/app/Integrare), without
// its windows. Installed into a folder next to AeroTests.exe (teste_instalator_tmp\) with the test packages (tests\update, the test
// key), removed at the end. Nothing here writes to the registry or the Start menu: Inregistreaza and CreeazaScurtatura are the
// installer's, checked on the Windows 7 test PC and in a virtual machine.
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <string>
#include <vector>

#include "Test.h"
#include "app/Integrare.h"
#include "app/Locuri.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "update/Instalator.h"
#include "update/Online.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::update::Loc;
using aero::update::Problema;
using aero::update::RezultatSetup;
using aero::update::Tinta;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

std::wstring DosarPachete() { return aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\update"); }

std::string Citeste(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!aero::fs::CitesteFisier(c, b, 64u << 20, &e)) return {};
    return std::string(b.begin(), b.end());
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

void Pune(const std::wstring& c, const std::string& s) {
    std::string e;
    const std::wstring d = c.substr(0, c.find_last_of(L'\\'));
    const bool ok = aero::fs::CreeazaDosare(d, &e) && aero::fs::ScrieFisier(c, s.data(), s.size(), &e);
    if (!ok) std::printf("  cannot write a test file: %s\n", e.c_str());
    AERO_CHECK(ok);
}

bool CheieTest(std::vector<std::uint8_t>& pub) {
    aero::json::Valoare exp;
    std::string hex;
    if (!aero::json::Parseaza(Citeste(DosarPachete() + L"\\expected.json"), exp) || !exp.Text("public_key", hex) || hex.size() != 64)
        return false;
    pub.clear();
    for (std::size_t i = 0; i < 64; i += 2) pub.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return true;
}

std::vector<std::wstring> Argumente(const std::wstring& linie) {
    int n = 0;
    LPWSTR* v = CommandLineToArgvW(linie.c_str(), &n);
    std::vector<std::wstring> r;
    for (int i = 0; v && i < n; ++i) r.emplace_back(v[i]);
    if (v) LocalFree(v);
    return r;
}

// The installer asks first only when it would go back to an older version: the revision counts too, and nothing installed is nothing to ask about
void TestIntreaba() {
    aero::update::Instalat i;
    i.exista = true;
    i.build = 5;
    i.rev = 1;
    const auto Cere = [&i](std::int64_t build, std::int64_t rev) {
        aero::update::Manifest m;
        m.build = build;
        m.rev = rev;
        return aero::update::CereConfirmare(i, m);
    };
    AERO_CHECK(Cere(4, 0) && Cere(4, 9) && Cere(5, 0) && !Cere(5, 1) && !Cere(5, 2) && !Cere(6, 0));
    i.exista = false;
    AERO_CHECK(!Cere(4, 0) && !Cere(5, 0));
}

// where it goes, what it is called, the commands Windows gets (a path with spaces, a drive root)
void TestLocuri() {
    const Tinta u = aero::update::TintaUtilizator(L"C:\\Users\\Ana Maria\\AppData\\Local");
    AERO_CHECK(!u.portabil && u.loc.radacina == L"C:\\Users\\Ana Maria\\AppData\\Local\\Programs\\AeroGameLauncher" &&
               u.loc.date == L"C:\\Users\\Ana Maria\\AppData\\Local\\AeroGameLauncher");
    // portable: a new AeroGameLauncher folder inside the chosen one (the person's folder never gets the program's files)
    for (const wchar_t* ales : {L"X:\\Jocuri vechi", L"X:\\Jocuri vechi\\", L"X:\\Jocuri vechi\\\\"}) {
        const Tinta p = aero::update::TintaPortabila(ales);
        AERO_CHECK(p.portabil && p.loc.radacina == L"X:\\Jocuri vechi\\AeroGameLauncher" && p.loc.date == L"X:\\Jocuri vechi\\AeroGameLauncher\\data");
    }
    const Tinta r = aero::update::TintaPortabila(L"X:\\");
    AERO_CHECK(r.loc.radacina == L"X:\\AeroGameLauncher" && r.loc.date == L"X:\\AeroGameLauncher\\data");

    aero::update::Manifest m;
    m.versiune = "V1.0";
    m.build = 35;
    m.rev = 1;
    m.nume = "DANUBIUS";
    AERO_CHECK(aero::update::EtichetaManifest(m) == "V1.0 Build 35.1 (DANUBIUS)");
    m.rev = 0;
    AERO_CHECK(aero::update::EtichetaManifest(m) == "V1.0 Build 35 (DANUBIUS)");

    // what "Apps & features" is told: the numbers of the exe's own version, and after an update again, but only about this folder
    m.rev = 1;
    m.fisiere = {{"a", 3000, ""}, {"b", 1100, ""}};
    const aero::app::DateIntegrare d = aero::app::DatePentru(m, L"V1.0 Build 35.1 (DANUBIUS)", u.loc);
    AERO_CHECK(d.versiune == L"1.0.35.1" && d.eticheta == L"V1.0 Build 35.1 (DANUBIUS)" && d.marimeKb == 4 && d.radacina == u.loc.radacina && d.date == u.loc.date);
    AERO_CHECK(aero::app::IntrareVeche(L"1.0.34.0", u.loc.radacina, d) && aero::app::IntrareVeche(L"", L"c:\\users\\ana maria\\appdata\\local\\programs\\AEROGAMELAUNCHER", d));
    AERO_CHECK(!aero::app::IntrareVeche(L"1.0.35.1", u.loc.radacina, d) && !aero::app::IntrareVeche(L"1.0.34.0", L"D:\\another\\AeroGameLauncher", d));

    // the double click and the uninstall entry: the paths come back whole from Windows' own command-line rules
    const std::wstring rad = L"C:\\Users\\Ana Maria\\AppData\\Local\\Programs\\AeroGameLauncher",
                       date = L"C:\\Users\\Ana Maria\\AppData\\Local\\AeroGameLauncher";
    std::vector<std::wstring> a = Argumente(aero::app::ComandaDeschide(rad));
    AERO_CHECK(a.size() == 2 && a[0] == rad + L"\\AeroGame.exe" && a[1] == L"%1");
    a = Argumente(aero::app::ComandaDezinstalare(rad, date));
    AERO_CHECK(a.size() == 6 && a[0] == rad + L"\\AeroUpdater.exe" && a[1] == L"--uninstall" && a[2] == L"--root" && a[3] == rad &&
               a[4] == L"--data" && a[5] == date);
    a = Argumente(aero::app::ComandaDezinstalare(L"D:\\", L"D:\\data"));
    AERO_CHECK(a.size() == 6 && a[3] == L"D:\\" && a[5] == L"D:\\data");  // the trailing backslash survives
    // ... and every text as Inregistreaza writes it, in its place: a right command under the wrong folder is an uninstaller that Windows does not find
    aero::app::DateIntegrare di;
    di.radacina = rad;
    di.date = date;
    di.eticheta = L"V1.0 Build 35.1 (DANUBIUS)";
    di.versiune = L"1.0.35.1";
    const std::wstring clase = L"Software\\Classes\\", tip = clase + L"AeroGameLauncher.agupdate",
                       intrare = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AeroGameLauncher", exe = rad + L"\\AeroGame.exe";
    const std::wstring asteptate[][3] = {
        {clase + L".agupdate", L"", L"AeroGameLauncher.agupdate"},
        {tip, L"", aero::i18n::T(aero::i18n::Text::FileTypeUpdate)},
        {tip + L"\\DefaultIcon", L"", L"\"" + exe + L"\",0"},
        {tip + L"\\shell\\open\\command", L"", L"\"" + exe + L"\" \"%1\""},
        {intrare, L"DisplayName", L"Aero Game Launcher"},
        {intrare, L"DisplayVersion", L"1.0.35.1"},
        {intrare, L"Comments", L"V1.0 Build 35.1 (DANUBIUS)"},
        {intrare, L"Publisher", L"Aero Game Launcher"},
        {intrare, L"DisplayIcon", L"\"" + exe + L"\",0"},
        {intrare, L"InstallLocation", rad},
        {intrare, L"URLInfoAbout", L"https://aerogamelauncher.pages.dev"},
        {intrare, L"UninstallString", L"\"" + rad + L"\\AeroUpdater.exe\" --uninstall --root \"" + rad + L"\" --data \"" + date + L"\""}};
    const std::vector<aero::app::ValoareWindows> scrise = aero::app::ValoriIntegrare(di);
    AERO_CHECK(scrise.size() == std::size(asteptate));
    for (std::size_t i = 0; i < scrise.size() && i < std::size(asteptate); ++i) {
        const bool la_fel = scrise[i].cheie == asteptate[i][0] && scrise[i].nume == asteptate[i][1] && scrise[i].text == asteptate[i][2];
        if (!la_fel) std::printf("  in Windows: %s, %s: %s\n", aero::json::Utf8(scrise[i].cheie).c_str(), aero::json::Utf8(scrise[i].nume).c_str(), aero::json::Utf8(scrise[i].text).c_str());
        AERO_CHECK(la_fel);
    }

    // one launcher per data folder: the same folder in another letter case is the same mutex; another folder, another one
    const std::wstring m1 = aero::app::NumeMutex(date), m2 = aero::app::NumeMutex(L"c:\\users\\ana maria\\appdata\\local\\aerogamelauncher"),
                       m3 = aero::app::NumeMutex(L"D:\\Other Folder\\data");
    AERO_CHECK(m1 == m2 && m1 != m3 && m1.rfind(L"Local\\AeroGameLauncher.", 0) == 0);
}

// Whose folder is it: the launcher's own folder is updated in place, whatever an interrupted update left of it; an
// installed launcher's folder is refused to a portable copy; another program's portable.flag means nothing
void TestAlCuiEDosarul() {
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_tinta_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const wchar_t *exe = L"AeroGame.exe", *updater = L"AeroUpdater.exe", *steag = L"portable.flag", *jurnal = L"data\\update\\journal.json",
                  *parcat = L"data\\update\\journal_prev.json", *instalat = L"data\\update\\installed.json";
    const struct {
        const wchar_t* nume;
        std::vector<const wchar_t*> fisiere;
        bool alLauncherului, instalare;
    } cazuri[] = {
        {L"gol", {}, false, false},
        {L"exe", {exe}, true, true},
        {L"updater", {updater}, true, true},  // the exe is the last file an update moves: the installed copy may be without it
        {L"exe_steag", {exe, steag}, true, false},
        {L"jurnal", {jurnal}, true, false},
        {L"parcat", {parcat}, true, false},
        {L"steag_instalat", {steag, instalat}, true, false},
        {L"steag", {steag}, false, false},
        {L"instalat", {instalat}, false, false},
        // our own portable install, stopped before its last step (portable.flag): it can be run again
        {L"exe_jurnal", {exe, jurnal}, true, false},
        {L"exe_parcat", {updater, parcat}, true, false},
        {L"exe_instalat", {exe, updater, instalat}, true, false},
    };
    for (const auto& c : cazuri) {
        const std::wstring d = baza + L"\\" + c.nume;
        AERO_CHECK(aero::fs::CreeazaDosare(d, &e));
        for (const wchar_t* f : c.fisiere) Pune(d + L"\\" + f, "x");
        const bool a = aero::update::DosarulLauncherului(d) == c.alLauncherului, i = aero::update::EInstalare(d) == c.instalare;
        if (!a || !i) std::printf("  the folder \"%s\"\n", aero::json::Utf8(c.nume).c_str());
        AERO_CHECK(a);
        AERO_CHECK(i);
        AERO_CHECK(aero::update::TintaPortabila(d).loc.radacina == (c.alLauncherului ? d : d + L"\\AeroGameLauncher"));
    }
    // what the installer answers to the chosen folder, before it writes anything: also when no update could be installed in it later (one character over)
    {
        using aero::update::Alegere;
        Tinta ta;
        aero::update::VerdictCale cale;
        const std::wstring ocupat = baza + L"\\alege";
        Pune(ocupat + L"\\AeroGame.exe", "x");
        AERO_CHECK(aero::update::AlegePortabil(ocupat, ta, cale) == Alegere::Instalata && ta.loc.radacina == ocupat);
        const std::size_t maxim = aero::update::Limite().radacina, coada = std::wstring(L"\\AeroGameLauncher").size();
        const auto Ales = [&](std::size_t n) { return L"D:\\" + std::wstring(n - coada - 3, L'r'); };  // n = what the program folder's path will be
        AERO_CHECK(aero::update::AlegePortabil(Ales(maxim), ta, cale) == Alegere::Buna && ta.portabil && ta.loc.radacina.size() == maxim);
        AERO_CHECK(aero::update::AlegePortabil(Ales(maxim + 1), ta, cale) == Alegere::PreaLunga && cale.lungime == maxim + 1 && cale.maxim == maxim);
    }
    // the installed copy's PARENT chosen (Programs): the target is the installed copy itself, refused
    Pune(baza + L"\\Programs\\AeroGameLauncher\\AeroGame.exe", "x");
    AERO_CHECK(aero::update::EInstalare(aero::update::TintaPortabila(baza + L"\\Programs").loc.radacina));

    // whose launcher must be closed
    const Tinta u = aero::update::TintaUtilizator(baza);
    Tinta p = aero::update::TintaPortabila(baza + L"\\gol");
    AERO_CHECK(aero::update::DateFolosite(u, u) == std::vector<std::wstring>{u.loc.date});
    AERO_CHECK(aero::update::DateFolosite(p, u) == std::vector<std::wstring>{p.loc.date});
    p.loc.radacina = u.loc.radacina;
    CharUpperBuffW(p.loc.radacina.data(), static_cast<DWORD>(p.loc.radacina.size()));  // the same folder, written another way
    AERO_CHECK((aero::update::DateFolosite(p, u) == std::vector<std::wstring>{p.loc.date, u.loc.date}));

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// A fresh portable install, a newer one over it (settings kept), an older one over that (the window
// asks first; the work itself installs), the other Windows and a damaged package refused before anything is written
void TestInstalare() {
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::string p5 = Citeste(DosarPachete() + L"\\ok_x64.agupdate"), p7 = Citeste(DosarPachete() + L"\\min_build_3.agupdate"),
                      p86 = Citeste(DosarPachete() + L"\\ok_x86.agupdate"), rupt = Citeste(DosarPachete() + L"\\semnatura_stricata.agupdate"),
                      nuZip = Citeste(DosarPachete() + L"\\nu_e_zip.agupdate");
    AERO_CHECK(!p5.empty() && !p7.empty() && !p86.empty() && !rupt.empty() && !nuZip.empty());
    if (p5.empty() || p7.empty() || p86.empty() || rupt.empty() || nuZip.empty()) return;

    // the first window's data: the label from the signed changelog
    aero::update::Manifest m;
    std::string eticheta;
    AERO_CHECK(aero::update::CitestePachet(p5.data(), p5.size(), pub.data(), m, eticheta) && eticheta == "V1.0 Build 5 (ALEXANDRIA)" &&
               m.build == 5 && m.arhitectura == "x64");
    AERO_CHECK(!aero::update::CitestePachet(rupt.data(), rupt.size(), pub.data(), m, eticheta));
    AERO_CHECK(!aero::update::CitestePachet(nuZip.data(), nuZip.size(), pub.data(), m, eticheta));
    std::vector<std::uint8_t> alta = pub;
    alta[0] ^= 1;
    AERO_CHECK(!aero::update::CitestePachet(p5.data(), p5.size(), alta.data(), m, eticheta));  // not signed with the key we trust

    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_instalator_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);  // what an interrupted earlier run left
    AERO_CHECK(aero::fs::CreeazaDosare(baza + L"\\Jocuri", &e));

    // 1. portable, fresh: into Jocuri\AeroGameLauncher, with portable.flag, the signed manifest kept, the temporary package gone
    const Tinta t = aero::update::TintaPortabila(baza + L"\\Jocuri");
    AERO_CHECK(t.loc.radacina == baza + L"\\Jocuri\\AeroGameLauncher");
    AERO_CHECK(!aero::update::CeEInstalat(t.loc, pub.data()).exista);
    RezultatSetup r = aero::update::InstaleazaComplet(p5.data(), p5.size(), t, true, pub.data());
    if (!r.ok) std::printf("  setup: %s\n", r.detaliu.c_str());
    AERO_CHECK(r.ok && !r.restaurat && r.problema == Problema::Niciuna && r.eticheta == "V1.0 Build 5 (ALEXANDRIA)");
    const std::wstring exe = t.loc.radacina + L"\\app\\AeroGame.exe", setari = t.loc.date + L"\\settings.json",
                       temporar = aero::update::DosarUpdate(t.loc) + L"\\setup.agupdate";
    AERO_CHECK(Citeste(exe) == "MZ test launcher (not a program)" && Exista(t.loc.radacina + L"\\portable.flag") && !Exista(temporar));
    aero::update::Instalat i = aero::update::CeEInstalat(t.loc, pub.data());
    AERO_CHECK(i.exista && i.build == 5 && i.rev == 0 && i.eticheta == "V1.0 Build 5 (ALEXANDRIA)");
    // the same folder chosen again: an update in place, not a folder inside it; without the exe at its root too
    AERO_CHECK(aero::update::TintaPortabila(t.loc.radacina).loc.radacina == t.loc.radacina);
    Pune(t.loc.radacina + L"\\AeroGame.exe", "MZ");
    AERO_CHECK(aero::update::TintaPortabila(t.loc.radacina).loc.radacina == t.loc.radacina);

    // 2. a newer version over it: installed, the settings and the library untouched
    Pune(setari, "{\"mine\": true}");
    Pune(t.loc.date + L"\\library.json", "{\"games\": []}");
    r = aero::update::InstaleazaComplet(p7.data(), p7.size(), t, true, pub.data());
    AERO_CHECK(r.ok && Citeste(setari) == "{\"mine\": true}" && Citeste(t.loc.date + L"\\library.json") == "{\"games\": []}");
    i = aero::update::CeEInstalat(t.loc, pub.data());
    AERO_CHECK(i.exista && i.build == 7 && i.rev == 1 && !Exista(temporar));

    // 3. an older one over that (the window asked and the person said yes): installed too, the installer carries the whole program
    r = aero::update::InstaleazaComplet(p5.data(), p5.size(), t, true, pub.data(), &i);
    AERO_CHECK(r.ok && aero::update::CeEInstalat(t.loc, pub.data()).build == 5 && Citeste(setari) == "{\"mine\": true}");

    // 4. refused before anything is written: the 32-bit installer on a 64-bit Windows, the 64-bit one on a 32-bit Windows, damaged
    const Tinta n = aero::update::TintaPortabila(baza + L"\\Nou");
    r = aero::update::InstaleazaComplet(p86.data(), p86.size(), n, true, pub.data());
    AERO_CHECK(!r.ok && r.problema == Problema::Pentru32 && !Exista(n.loc.radacina));
    r = aero::update::InstaleazaComplet(p5.data(), p5.size(), n, false, pub.data());
    AERO_CHECK(!r.ok && r.problema == Problema::Pentru64 && !Exista(n.loc.radacina));
    r = aero::update::InstaleazaComplet(rupt.data(), rupt.size(), n, true, pub.data());
    AERO_CHECK(!r.ok && r.problema != Problema::Niciuna && !Exista(n.loc.radacina));
    r = aero::update::InstaleazaComplet(p5.data(), p5.size(), n, true, alta.data());
    AERO_CHECK(!r.ok && r.problema != Problema::Niciuna && !Exista(n.loc.radacina));
    // and the 32-bit one where it belongs
    r = aero::update::InstaleazaComplet(p86.data(), p86.size(), n, false, pub.data());
    AERO_CHECK(r.ok && aero::update::CeEInstalat(n.loc, pub.data()).build == 5);

    // 5. an empty folder: nothing installed there
    const Loc gol{baza + L"\\Gol", baza + L"\\Gol\\data"};
    AERO_CHECK(!aero::update::CeEInstalat(gol, pub.data()).exista);

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// everything in the folder, path = content: to say "nothing changed" and mean it
void Arbore(const std::wstring& dosar, const std::wstring& rel, std::vector<std::string>& out) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + rel + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        const std::wstring p = rel + L"\\" + n;
        out.push_back(aero::json::Utf8(p) + ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? "\\" : " = " + Citeste(dosar + p)));
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) Arbore(dosar, p, out);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

// An update that can be neither finished nor rolled back (an old file is gone, the journal is damaged): the full installer repairs it. A
// file in use stops it before anything is moved; nothing of the unfinished update is left after it
void TestReparatie() {
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::string p5 = Citeste(DosarPachete() + L"\\ok_x64.agupdate"), p9 = Citeste(DosarPachete() + L"\\fara_lang.agupdate");
    AERO_CHECK(!p5.empty() && !p9.empty());
    if (p5.empty() || p9.empty()) return;
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_reparatie_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    const Tinta t = aero::update::TintaPortabila(baza);
    const std::wstring rad = t.loc.radacina, exe = rad + L"\\app\\AeroGame.exe", upd = rad + L"\\app\\AeroUpdater.exe",
                       jurnal = aero::update::FisierJurnal(t.loc), setari = t.loc.date + L"\\settings.json";
    const auto Instaleaza = [&](const std::string& p) { return aero::update::InstaleazaComplet(p.data(), p.size(), t, true, pub.data()); };
    const auto Curat = [&] {
        const aero::update::Resturi r = aero::update::ResturiTranzactie(t.loc);
        bool ok = true;
        for (const auto* v : {&r.dosare, &r.fisiere})
            for (const std::wstring& c : *v) {
                if (Exista(c)) std::printf("  left behind: %s\n", aero::json::Utf8(c).c_str());
                ok = ok && !Exista(c);
            }
        return ok;
    };
    // build 5 installed, then an update (to a build 6 with app/extra.dll) that lost the old launcher in the middle of the swap
    const auto Strica = [&](const char* continut) {
        AERO_CHECK(aero::fs::StergeArbore(baza, &e));
        AERO_CHECK(Instaleaza(p5).ok);
        Pune(setari, "{\"mine\": true}");
        AERO_CHECK(aero::fs::Muta(upd, rad + L"\\.aero-old\\app\\AeroUpdater.exe", &e));
        Pune(upd, "build 6 updater");
        Pune(exe, "build 6 launcher");
        Pune(rad + L"\\app\\extra.dll", "build 6 extra");
        AERO_CHECK(aero::fs::CreeazaDosare(rad + L"\\.aero-new", &e));
        Pune(aero::update::DosarNext(t.loc) + L"\\manifest.json", "{}");
        Pune(jurnal, continut);
    };
    const char* kPierdut = R"({"format": 1, "state": "swap", "from_build": 5, "from_rev": 0, "to_build": 6, "to_rev": 0, "files": [
        {"path": "app/AeroUpdater.exe", "existed": true, "new": true}, {"path": "app/extra.dll", "existed": false, "new": true},
        {"path": "app/AeroGame.exe", "existed": true, "new": true}]})";

    // 1. it repairs it: exactly build 9, with app/lang/ro.json gone, no backup of the mix over a good one, the settings untouched
    Strica(kPierdut);
    RezultatSetup r = Instaleaza(p9);
    if (!r.ok) std::printf("  repair: %s\n", r.detaliu.c_str());
    AERO_CHECK(r.ok && !r.restaurat && r.fisierFolosit.empty() && Curat());
    AERO_CHECK(Citeste(exe) == "MZ test launcher (not a program)" && Citeste(upd) == "MZ test updater (not a program)" && !Exista(rad + L"\\app\\lang\\ro.json"));
    AERO_CHECK(aero::update::CeEInstalat(t.loc, pub.data()).build == 9 && Citeste(setari) == "{\"mine\": true}");

    // 2. a damaged journal is repaired too
    Strica("half a journ");
    r = Instaleaza(p5);
    AERO_CHECK(r.ok && Curat() && aero::update::CeEInstalat(t.loc, pub.data()).build == 5 && Citeste(exe) == "MZ test launcher (not a program)");

    // 3. a file in use, one at a time: it stops with that file's name, and the folder is exactly as Reia left it; closed, it works
    const struct {
        std::wstring cale;
        const char* nume;
    } folosite[] = {{exe, "app/AeroGame.exe"}, {jurnal, "journal.json"}, {aero::update::DosarNext(t.loc) + L"\\manifest.json", "next/manifest.json"}};
    for (const auto& f : folosite) {
        Strica(kPierdut);
        aero::update::RezultatInstalare ri;
        AERO_CHECK(aero::update::Reia(t.loc, &ri) && !ri.ok && !ri.restaurat);
        const HANDLE h = CreateFileW(f.cale.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        AERO_CHECK(h != INVALID_HANDLE_VALUE);
        std::vector<std::string> inainte, dupa;
        Arbore(rad, L"", inainte);
        r = Instaleaza(p9);
        Arbore(rad, L"", dupa);
        if (r.fisierFolosit != f.nume) std::printf("  in use: \"%s\" (%s), expected %s\n", r.fisierFolosit.c_str(), r.detaliu.c_str(), f.nume);
        AERO_CHECK(!r.ok && !r.restaurat && r.fisierFolosit == f.nume);
        AERO_CHECK(inainte == dupa);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        r = Instaleaza(p9);
        AERO_CHECK(r.ok && Curat() && aero::update::CeEInstalat(t.loc, pub.data()).build == 9);
    }

    // 4. an update that can be rolled back is not repaired: it is rolled back, then the installer installs as always
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && Instaleaza(p5).ok);
    AERO_CHECK(aero::fs::Muta(upd, rad + L"\\.aero-old\\app\\AeroUpdater.exe", &e));
    Pune(upd, "build 6 updater");
    Pune(jurnal, R"({"state": "swap", "from_build": 5, "from_rev": 0, "to_build": 6, "to_rev": 0, "files": [
        {"path": "app/AeroUpdater.exe", "existed": true, "new": true}]})");
    r = Instaleaza(p9);
    AERO_CHECK(r.ok && Curat() && Citeste(aero::update::DosarBackup(t.loc) + L"\\0.0\\app\\AeroUpdater.exe") == "MZ test updater (not a program)");

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// A Windows user who has never installed anything for himself has no %LOCALAPPDATA%\Programs. The installer may write in its two folders only, so the folder
// above them is made on the way, nothing else is written there, and the uninstaller leaves it
void TestFaraPrograms() {
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    const std::string p5 = Citeste(DosarPachete() + L"\\ok_x64.agupdate");
    if (pub.size() != 32 || p5.empty()) return;
    const std::wstring baza = DosarExe() + L"\\teste_fara_programs_tmp", local = baza + L"\\AppData\\Local";
    std::string e;
    aero::fs::Reseteaza();
    aero::fs::PermiteDosar(baza);
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && aero::fs::CreeazaDosare(local, &e));
    aero::fs::Reseteaza();
    const Tinta t = aero::update::TintaUtilizator(local);
    AERO_CHECK(aero::fs::PermiteDosar(t.loc.radacina) && aero::fs::PermiteDosar(t.loc.date) && !Exista(local + L"\\Programs"));
    const RezultatSetup r = aero::update::InstaleazaComplet(p5.data(), p5.size(), t, true, pub.data());
    if (!r.ok) std::printf("  without Programs: %s\n", r.detaliu.c_str());
    AERO_CHECK(r.ok && Exista(t.loc.radacina + L"\\app\\AeroGame.exe"));
    AERO_CHECK(!aero::fs::ScrieFisier(local + L"\\Programs\\x.txt", "x", 1, &e) && !Exista(local + L"\\Programs\\x.txt"));  // the way there, not the place
    AERO_CHECK(aero::fs::Stare().refuzate == 1);
    AERO_CHECK(aero::update::Dezinstaleaza(t.loc, pub.data()).ok && !Exista(t.loc.radacina) && Exista(local + L"\\Programs"));

    // what the updater's window calls it while it works: the package's label, or the one of the update that was cut; only what is signed with our key
    const std::wstring pachet = DosarPachete() + L"\\ok_x64.agupdate";
    std::vector<std::uint8_t> alta = pub;
    alta[0] ^= 1;
    aero::update::Manifest m;
    std::string eticheta;
    AERO_CHECK(aero::update::CitestePachet(p5.data(), p5.size(), pub.data(), m, eticheta) && !eticheta.empty());
    AERO_CHECK(aero::update::EtichetaDeInstalat(t.loc, pachet, pub.data()) == eticheta);
    AERO_CHECK(aero::update::EtichetaDeInstalat(t.loc, pachet, alta.data()).empty() && aero::update::EtichetaDeInstalat(t.loc, pachet + L"x", pub.data()).empty());
    AERO_CHECK(aero::update::EtichetaDeInstalat(t.loc, L"", pub.data()).empty());  // nothing unfinished there
    std::vector<std::uint8_t> mb, sig, cl;
    AERO_CHECK(aero::update::CitesteSemnat(pachet, m, pub.data(), mb, sig, cl, &e));
    Pune(aero::update::DosarNext(t.loc) + L"\\manifest.json", std::string(mb.begin(), mb.end()));
    Pune(aero::update::DosarNext(t.loc) + L"\\manifest.sig", std::string(sig.begin(), sig.end()));
    AERO_CHECK(aero::update::EtichetaDeInstalat(t.loc, L"", pub.data()) == aero::update::EtichetaManifest(m) &&
               aero::update::EtichetaDeInstalat(t.loc, L"", alta.data()).empty());

    aero::fs::Reseteaza();
    aero::fs::PermiteDosar(baza);
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    aero::fs::Reseteaza();
}

// The uninstaller's files (AeroUpdater --uninstall): the program goes, the library and the settings stay; a file the person put in
// the program folder keeps its folder (and the folder it is in)
void TestDezinstalare() {
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::string p5 = Citeste(DosarPachete() + L"\\ok_x64.agupdate"), p7 = Citeste(DosarPachete() + L"\\min_build_3.agupdate");
    AERO_CHECK(!p5.empty() && !p7.empty());
    if (p5.empty() || p7.empty()) return;
    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_dezinstalare_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);
    Tinta t;
    t.loc = Loc{baza + L"\\Programs\\AeroGameLauncher", baza + L"\\AeroGameLauncher"};
    t.portabil = false;

    // 1. installed twice (so there is a backup), with the person's data next to it
    AERO_CHECK(aero::update::InstaleazaComplet(p5.data(), p5.size(), t, true, pub.data()).ok);
    AERO_CHECK(aero::update::InstaleazaComplet(p7.data(), p7.size(), t, true, pub.data()).ok);
    const std::wstring setari = t.loc.date + L"\\settings.json", biblioteca = t.loc.date + L"\\library.json",
                       upd = aero::update::DosarUpdate(t.loc);
    Pune(setari, "{\"mine\": true}");
    Pune(biblioteca, "{\"games\": [1]}");
    Pune(aero::update::DosarDescarcari(t.loc) + L"\\AeroGameLauncher_V1.0_Build9_X_x64.agupdate", "old download");
    Pune(t.loc.radacina + L"\\AeroGame.exe", "MZ root");  // a real package has the launcher at the root
    AERO_CHECK(Exista(aero::update::DosarBackup(t.loc)) && !Exista(t.loc.radacina + L"\\portable.flag"));

    RezultatSetup r = aero::update::Dezinstaleaza(t.loc, pub.data());
    if (!r.ok) std::printf("  uninstall: %s\n", r.detaliu.c_str());
    AERO_CHECK(r.ok && r.detaliu.empty() && r.eticheta == "V1.0 Build 7.1 (ALEXANDRIA)");
    AERO_CHECK(!Exista(t.loc.radacina) && Exista(baza + L"\\Programs"));  // the program folder, and only it
    AERO_CHECK(Citeste(setari) == "{\"mine\": true}" && Citeste(biblioteca) == "{\"games\": [1]}");
    AERO_CHECK(!Exista(aero::update::DosarBackup(t.loc)) && !Exista(aero::update::DosarDescarcari(t.loc)));
    AERO_CHECK(!Exista(upd + L"\\installed.json") && !Exista(upd + L"\\installed.sig") && !Exista(aero::update::FisierChangelog(t.loc)));
    AERO_CHECK(!aero::update::CeEInstalat(t.loc, pub.data()).exista);

    // 2. a file of the person's inside the program folder: it stays, with its folders; everything of ours goes
    AERO_CHECK(aero::update::InstaleazaComplet(p5.data(), p5.size(), t, true, pub.data()).ok);
    Pune(t.loc.radacina + L"\\app\\notite.txt", "mine");
    r = aero::update::Dezinstaleaza(t.loc, pub.data());
    AERO_CHECK(r.ok && !r.detaliu.empty());  // "the program folder is not empty": said, not an error
    AERO_CHECK(Citeste(t.loc.radacina + L"\\app\\notite.txt") == "mine" && !Exista(t.loc.radacina + L"\\app\\AeroGame.exe") &&
               !Exista(t.loc.radacina + L"\\app\\lang"));
    AERO_CHECK(Citeste(setari) == "{\"mine\": true}");

    // 3. an installed manifest that is not signed with our key: only the two programs go, never the files it lists
    Pune(t.loc.radacina + L"\\AeroUpdater.exe", "MZ");
    Pune(upd + L"\\installed.json", R"({"files": [{"path": "app/notite.txt"}]})");
    Pune(upd + L"\\installed.sig", "00");
    r = aero::update::Dezinstaleaza(t.loc, pub.data());
    AERO_CHECK(r.ok && !Exista(t.loc.radacina + L"\\AeroUpdater.exe") && Citeste(t.loc.radacina + L"\\app\\notite.txt") == "mine");

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

}  // namespace

void TestInstalator() {
    TestIntreaba();
    TestLocuri();
    TestAlCuiEDosarul();
    TestInstalare();
    TestReparatie();
    TestDezinstalare();
    TestFaraPrograms();
}

}  // namespace aero::test
