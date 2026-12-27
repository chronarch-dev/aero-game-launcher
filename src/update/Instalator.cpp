// Aero Game Launcher - see Instalator.h.
#include "update/Instalator.h"

#include <windows.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "app/Locuri.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Sha256.h"
#include "common/Zip.h"
#include "update/Changelog.h"
#include "update/Lacat.h"
#include "update/Online.h"

namespace aero::update {
namespace {

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool Citeste(const std::wstring& c, std::vector<std::uint8_t>& b) {
    std::string e;
    return fs::CitesteFisier(c, b, 16u << 20, &e);
}

// the label in the package's signed changelog (VerificaMemorie checked it against the manifest), else none
std::string EtichetaChangelog(const void* pachet, std::size_t n) {
    zip::Arhiva z;
    std::string e;
    if (!z.DeschideMemorie(pachet, n, &e)) return {};
    const zip::Intrare* i = z.Cauta("changelog.json");
    std::vector<std::uint8_t> b;
    if (!i || !z.CitesteTot(*i, b, 16u << 20, &e)) return {};
    Changelog c;
    if (!CitesteChangelog(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), c)) return {};
    return c.eticheta;
}

}  // namespace

Tinta TintaUtilizator(const std::wstring& localAppData) {
    Tinta t;
    t.loc.radacina = localAppData + L"\\Programs\\AeroGameLauncher";
    t.loc.date = localAppData + L"\\AeroGameLauncher";
    t.portabil = false;
    return t;
}

bool DosarulLauncherului(const std::wstring& dosar) {
    const std::wstring upd = dosar + L"\\data\\update\\";
    return Exista(dosar + L"\\" AERO_EXE) || Exista(dosar + L"\\AeroUpdater.exe") || Exista(upd + L"journal.json") ||
           Exista(upd + L"journal_prev.json") || (Exista(dosar + L"\\portable.flag") && Exista(upd + L"installed.json"));
}

bool EInstalare(const std::wstring& radacina) {
    if (!Exista(radacina + L"\\" AERO_EXE) && !Exista(radacina + L"\\AeroUpdater.exe")) return false;
    const std::wstring upd = radacina + L"\\data\\update\\";
    return !Exista(radacina + L"\\portable.flag") && !Exista(upd + L"journal.json") && !Exista(upd + L"journal_prev.json") &&
           !Exista(upd + L"installed.json");
}

std::vector<std::wstring> DateFolosite(const Tinta& t, const Tinta& utilizator) {
    const auto Acelasi = [](const std::wstring& a, const std::wstring& b) {
        return CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()), b.c_str(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
    };
    std::vector<std::wstring> v = {t.loc.date};
    if (Acelasi(t.loc.radacina, utilizator.loc.radacina) && !Acelasi(t.loc.date, utilizator.loc.date)) v.push_back(utilizator.loc.date);
    if (!t.portabil && Exista(t.loc.radacina + L"\\portable.flag")) v.push_back(t.loc.radacina + L"\\data");
    return v;
}

Tinta TintaPortabila(const std::wstring& ales) {
    Tinta t;
    std::wstring d = ales;
    while (d.size() > 3 && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
    if (!DosarulLauncherului(d)) d += (d.back() == L'\\' ? L"" : L"\\") + std::wstring(L"AeroGameLauncher");
    t.loc.radacina = d;
    t.loc.date = d + L"\\data";
    t.portabil = true;
    return t;
}

Alegere AlegePortabil(const std::wstring& ales, Tinta& t, VerdictCale& cale) {
    t = TintaPortabila(ales);
    cale = VerificaCaile(t.loc);
    return !cale.ok ? Alegere::PreaLunga : EInstalare(t.loc.radacina) ? Alegere::Instalata : Alegere::Buna;
}

std::string EtichetaManifest(const Manifest& m) {
    std::string s = m.versiune + " Build " + std::to_string(m.build);
    if (m.rev) s += "." + std::to_string(m.rev);
    return s + " (" + m.nume + ")";
}

Instalat CeEInstalat(const Loc& l, const std::uint8_t cheie[32]) {
    Instalat r;
    std::vector<std::uint8_t> mb, sig;
    if (Citeste(DosarUpdate(l) + L"\\installed.json", mb) && Citeste(DosarUpdate(l) + L"\\installed.sig", sig)) {
        const Rezultat v = VerificaManifest(mb, sig, cheie);
        if (v.Ok()) {
            r.exista = true;
            r.build = v.manifest.build;
            r.rev = v.manifest.rev;
            r.eticheta = EtichetaManifest(v.manifest);
            std::vector<std::uint8_t> cl;
            Changelog c;
            if (Citeste(FisierChangelog(l), cl) &&
                CitesteChangelog(std::string_view(reinterpret_cast<const char*>(cl.data()), cl.size()), c) && !c.eticheta.empty())
                r.eticheta = c.eticheta;
            return r;
        }
    }
    if (VersiuneInstalata(l, r.build, r.rev)) {  // a launcher nobody installed from a package (a build copied by hand)
        r.exista = true;
        r.eticheta = "Build " + std::to_string(r.build) + (r.rev ? "." + std::to_string(r.rev) : "");
    }
    return r;
}

bool CereConfirmare(const Instalat& i, const Manifest& pachet) { return i.exista && MaiNou(i.build, i.rev, pachet.build, pachet.rev); }

bool CitestePachet(const void* pachet, std::size_t n, const std::uint8_t cheie[32], Manifest& m, std::string& eticheta) {
    const Rezultat v = VerificaMemorie(pachet, n, cheie);
    if (!v.Ok()) return false;
    m = v.manifest;
    eticheta = EtichetaChangelog(pachet, n);
    if (eticheta.empty()) eticheta = EtichetaManifest(m);
    return true;
}

RezultatSetup InstaleazaComplet(const void* pachet, std::size_t n, const Tinta& t, bool windows64, const std::uint8_t cheie[32], const Instalat* stiuta) {
    RezultatSetup r;
    const Loc& l = t.loc;
    std::string e;
    Manifest m;
    if (!CitestePachet(pachet, n, cheie, m, r.eticheta)) {
        const Rezultat v = VerificaMemorie(pachet, n, cheie);
        r.problema = v.problema == Problema::Niciuna ? Problema::Deteriorat : v.problema;
        r.detaliu = "package: " + v.detaliu;
        return r;
    }
    // the installer of the other Windows (Potrivire's architecture rule, against the Windows here: there is no launcher yet)
    if (m.arhitectura != (windows64 ? "x64" : "x86")) {
        r.problema = m.arhitectura == "x86" ? Problema::Pentru32 : Problema::Pentru64;
        r.detaliu = "package for " + m.arhitectura;
        return r;
    }
    if (!MergePe(m, WindowsulDeAcum())) {
        r.problema = Problema::Windows;
        r.detaliu = "needs Windows " + m.minWindows;
        return r;
    }
    if (!fs::CreeazaDosare(l.radacina, &e) || !fs::CreeazaDosare(DosarUpdate(l), &e)) {
        r.detaliu = "folders: " + e;
        return r;
    }
    const Lacat lacat(l, kAsteptareLacat);
    if (!lacat.Luat()) {
        r.detaliu = "an update is still being installed there";
        return r;
    }
    StergeTemporare(l);
    // an update a power cut left unfinished: finished (or rolled back) first, as the updater would. What that leaves is repaired
    RezultatInstalare ri;
    Reia(l, &ri, cheie);
    const bool reparatie = ExistaNeterminat(l);
    // only now is it certain what is there: an update may have ended while the lock was waited for, or just above
    if (const Instalat acum = CeEInstalat(l, cheie);
        CereConfirmare(acum, m) && !(stiuta && stiuta->exista && !MaiNou(acum.build, acum.rev, stiuta->build, stiuta->rev))) {
        r.maiNoua = acum;
        r.detaliu = "a newer version is there";
        return r;
    }
    const std::wstring temporar = DosarUpdate(l) + L"\\setup.agupdate";
    if (!fs::ScrieFisier(temporar, pachet, n, &e)) {
        r.detaliu = "the package could not be written: " + e;
        return r;
    }
    // verified again from the file (what the transaction reads), then installed. The package in memory was good (above), so a bad file is
    // the disk's fault: `problema` stays Niciuna, nobody is told to download the installer again
    const Rezultat v = Verifica(temporar, cheie);
    if (!v.Ok()) {
        fs::StergeFisier(temporar, &e);
        r.detaliu = "written package: " + v.detaliu;
        return r;
    }
    ri = reparatie ? Repara(temporar, v.manifest, l, cheie) : Instaleaza(temporar, v.manifest, l, cheie);
    fs::StergeFisier(temporar, &e);
    r.ok = ri.ok;
    r.restaurat = ri.restaurat;
    r.amestec = !ri.ok && !ri.restaurat && ri.schimbat;
    if (reparatie && !ri.ok) r.fisierFolosit = ri.fisier;
    r.detaliu = ri.detaliu;
    if (r.ok && t.portabil && !Exista(l.radacina + L"\\portable.flag") && !fs::ScrieFisier(l.radacina + L"\\portable.flag", "", 0, &e)) {
        r.ok = false;  // installed, but it would start as an installed launcher: the person is told
        r.detaliu = "portable.flag: " + e;
    }
    // a portable copy lay in the installed launcher's folder: with its flag this one would run as portable too, and could not be uninstalled. What the program knew
    // there about its updates, and its versions before, go with it; the person's files stay. The flag last: while something is held, the next try still finds it
    if (const std::wstring steag = l.radacina + L"\\portable.flag"; r.ok && !t.portabil && Exista(steag)) {
        r.ok = fs::StergeArbore(l.radacina + L"\\data\\update", &e) && fs::StergeArbore(l.radacina + L"\\data\\backup", &e) && fs::StergeFisier(steag, &e);
        if (!r.ok) r.detaliu = "the portable copy: " + e;
    }
    // the installer says "Installed" now: when a cleanup still waits, the launcher must not announce the same thing again, nor how an update before this has ended
    if (r.ok) {
        MarcheazaAnuntat(l);
        fs::StergeFisier(DosarUpdate(l) + L"\\result.json", &e);
    }
    return r;
}

RezultatSetup Dezinstaleaza(const Loc& l, const std::uint8_t cheie[32]) {
    RezultatSetup r;
    std::string e;
    const Lacat lacat(l, kAsteptareLacat);
    if (!lacat.Luat()) {
        r.detaliu = "an update is still being installed there";
        return r;
    }
    StergeTemporare(l);
    // AeroUpdater.exe is not on it: Windows starts that one to uninstall, so it goes last, and only when nothing else is left to try again for
    constexpr const char* kUpdater = "AeroUpdater.exe";
    std::vector<std::string> cai = {AERO_EXE};
    const std::wstring upd = DosarUpdate(l), next = DosarNext(l);
    // the installed version's list and, when an update was left unfinished, that one's too: some of its files may be in place already
    const std::pair<std::wstring, std::wstring> liste[] = {{upd + L"\\installed.json", upd + L"\\installed.sig"},
                                                           {next + L"\\manifest.json", next + L"\\manifest.sig"},
                                                           {next + L"-prev\\manifest.json", next + L"-prev\\manifest.sig"}};
    for (const auto& [lista, semnatura] : liste) {
        std::vector<std::uint8_t> mb, sig;
        if (!Citeste(lista, mb) || !Citeste(semnatura, sig)) continue;
        const Rezultat v = VerificaManifest(mb, sig, cheie);  // an unsigned list deletes nothing more than the two programs
        if (!v.Ok()) continue;
        if (r.eticheta.empty()) r.eticheta = EtichetaManifest(v.manifest);
        for (const FisierManifest& f : v.manifest.fisiere)
            if (CaleSigura(f.cale) && !CaleRezervata(f.cale) && _stricmp(f.cale.c_str(), kUpdater) != 0) cai.push_back(f.cale);
    }
    bool bun = true;
    std::vector<std::wstring> dosare;
    const auto Pleaca = [&](const std::string& c) {
        std::wstring w = json::Utf16(c);
        for (wchar_t& ch : w)
            if (ch == L'/') ch = L'\\';
        const std::wstring f = l.radacina + L"\\" + w;
        if (!fs::StergeFisier(f, &e)) {
            if (bun) {  // the first one is the one to speak of
                r.fisierFolosit = c;
                r.detaliu = "delete " + c + ": " + e;
            }
            bun = false;
        }
        for (std::size_t p = w.find_last_of(L'\\'); p != std::wstring::npos; p = w.find_last_of(L'\\', p - 1)) {
            dosare.push_back(l.radacina + L"\\" + w.substr(0, p));
            if (p == 0) break;
        }
    };
    for (const std::string& c : cai) Pleaca(c);
    // the lists above go last, and only when everything on them went. The journals go in any case: nobody finishes that update any more
    const bool toate = bun;
    const Resturi resturi = ResturiTranzactie(l);
    // all of it before AeroUpdater.exe, so that whatever is held in it, or a power cut here, leaves the uninstaller in its place
    const auto Ramas = [&](const std::string& nume) {
        if (bun) {
            r.fisierFolosit = nume;
            r.detaliu = "delete " + nume + ": " + e;
        }
        bun = false;
    };
    const auto Numele = [](const std::wstring& c) { return json::Utf8(c.substr(c.find_last_of(L'\\') + 1)); };
    for (const std::wstring& d : resturi.dosare)
        if ((toate || (d != next && d != next + L"-prev")) && !fs::StergeArbore(d, &e)) Ramas(Numele(d));
    for (const std::wstring& f : resturi.fisiere)
        if (!fs::StergeFisier(f, &e)) Ramas(Numele(f));
    // the program's part of the data folder
    for (const auto& [d, nume] : {std::pair{DosarBackup(l), "backup"}, std::pair{DosarDescarcari(l), "update/download"}})
        if (!fs::StergeArbore(d, &e)) Ramas(nume);
    if (bun) Pleaca(kUpdater);
    // the deepest folders first; each goes only if nothing else is in it
    std::sort(dosare.begin(), dosare.end(), [](const std::wstring& a, const std::wstring& b) { return a.size() > b.size(); });
    for (const std::wstring& d : dosare) fs::StergeDosarGol(d);
    if (!fs::StergeDosarGol(l.radacina) && Exista(l.radacina) && r.detaliu.empty()) r.detaliu = "the program folder is not empty";
    for (const wchar_t* f : {L"\\changelog.json", L"\\result.json", L"\\setup.agupdate"}) fs::StergeFisier(upd + f, &e);
    if (toate)
        for (const wchar_t* f : {L"\\installed.json", L"\\installed.sig"}) fs::StergeFisier(upd + f, &e);
    r.ok = bun;
    return r;
}

RezultatSetup Dezinstaleaza(const Loc& l, const std::uint8_t cheie[32], const std::function<bool(const std::string& fisier)>& incaOData) {
    RezultatSetup r = Dezinstaleaza(l, cheie);
    while (!r.fisierFolosit.empty() && incaOData(r.fisierFolosit)) r = Dezinstaleaza(l, cheie);
    return r;
}

bool ProgramulAPlecat(const Loc& l) { return !Exista(l.radacina + L"\\AeroUpdater.exe"); }

std::optional<RezultatDezinstalare> DezinstaleazaTot(const Loc& l, const std::uint8_t cheie[32], const PasiDezinstalare& p) {
    std::optional<Lacat> lacat;  // kept until the work is done, not while the last message is read
    while (!lacat.emplace(l, 3000).Luat())
        if (!p.ocupat()) return std::nullopt;
    while (app::SeFoloseste(l.date))  // a launcher makes its sign from the DATA folder
        if (!p.deschis()) return std::nullopt;
    p.legaturi();
    RezultatDezinstalare r;
    r.fisiere = Dezinstaleaza(l, cheie, p.tinut);
    r.intrare = !ProgramulAPlecat(l) || p.intrare();
    return r;
}

std::string EtichetaDeInstalat(const Loc& l, const std::wstring& pachet, const std::uint8_t cheie[32]) {
    std::vector<std::uint8_t> mb, sig, cl;
    if (pachet.empty()) {
        const std::wstring next = DosarNext(l);
        if (!Citeste(next + L"\\manifest.json", mb) || !Citeste(next + L"\\manifest.sig", sig)) return {};
    } else {
        zip::Arhiva z;
        std::string e;
        if (!z.DeschideFisier(pachet, &e)) return {};
        const zip::Intrare *m = z.Cauta("manifest.json"), *s = z.Cauta("manifest.sig"), *c = z.Cauta("changelog.json");
        if (!m || !s || !z.CitesteTot(*m, mb, 16u << 20, &e) || !z.CitesteTot(*s, sig, 16u << 20, &e)) return {};
        if (c && !z.CitesteTot(*c, cl, 16u << 20, &e)) cl.clear();
    }
    const Rezultat v = VerificaManifest(mb, sig, cheie);
    if (!v.Ok()) return {};
    Changelog c;
    if (v.manifest.areChangelog && cl.size() == v.manifest.changelogMarime && sha256::Hex(sha256::Calculeaza(cl.data(), cl.size())) == v.manifest.changelogSha256 &&
        CitesteChangelog(std::string_view(reinterpret_cast<const char*>(cl.data()), cl.size()), c) && !c.eticheta.empty())
        return c.eticheta;
    return EtichetaManifest(v.manifest);
}

}  // namespace aero::update
