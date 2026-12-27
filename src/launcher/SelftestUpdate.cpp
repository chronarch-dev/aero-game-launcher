// Aero Game Launcher - see SelftestUpdate.h.
#include "launcher/SelftestUpdate.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <utility>

#include "common/BuildInfo.h"
#include "common/Dll.h"
#include "common/Ed25519.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Sha256.h"
#include "common/Zip.h"
#include "update/AgUpdate.h"
#include "update/Instalator.h"
#include "update/PublicKey.h"
#include "update/Tranzactie.h"

namespace aero::launcher {
namespace {

using json::Valoare;
using update::Problema;

std::string F(const char* format, ...) {
    char b[1024];
    va_list v;
    va_start(v, format);
    const int n = std::vsnprintf(b, sizeof b, format, v);
    va_end(v);
    return n < 0 ? std::string() : std::string(b, static_cast<std::size_t>(n) < sizeof b ? static_cast<std::size_t>(n) : sizeof b - 1);
}

class Ceas {
public:
    Ceas() {
        QueryPerformanceFrequency(&f_);
        QueryPerformanceCounter(&t_);
    }
    std::int64_t Ms() const {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return f_.QuadPart ? (t.QuadPart - t_.QuadPart) * 1000 / f_.QuadPart : 0;
    }

private:
    LARGE_INTEGER f_{}, t_{};
};

// the throw-away key: made when the group starts, wiped when it ends
struct Cheie {
    std::uint8_t secreta[64] = {};
    std::uint8_t publica[32] = {};
    ~Cheie() { SecureZeroMemory(secreta, sizeof secreta); }
};

bool CheieNoua(Cheie& k) {
    // Not advapi32's RtlGenRandom, though it is shorter: an import of it is passed on to cryptbase.dll, which is no KnownDLL, and an import is looked for before
    // the first line of ours runs (DoarDllurileSistemului would come too late)
    const auto genereaza = Functie<decltype(&BCryptGenRandom)>(IncarcaDllSistem(L"bcrypt.dll"), "BCryptGenRandom");
    std::uint8_t s[32] = {};
    if (!genereaza || genereaza(nullptr, s, sizeof s, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return false;
    ed25519::Pereche(s, k.secreta, k.publica);
    SecureZeroMemory(s, sizeof s);
    return true;
}

struct Fisier {
    std::string cale, date;
};

std::string Sha(const std::string& s) { return sha256::Hex(sha256::Calculeaza(s.data(), s.size())); }

const char* Nume(Problema p) {
    switch (p) {
        case Problema::Niciuna: return "accepted";
        case Problema::Deteriorat: return "damaged";
        case Problema::AltProdus: return "another product";
        case Problema::MaiVechi: return "older";
        case Problema::Pentru32: return "for 32-bit";
        case Problema::Pentru64: return "for 64-bit";
        case Problema::BuildMinim: return "needs a newer build first";
        case Problema::Windows: return "needs a newer Windows";
    }
    return "?";
}

std::string Eticheta(std::int64_t build) { return "V0.9 Build " + std::to_string(build) + " (SELFTEST)"; }

std::vector<Fisier> Fisiere(std::int64_t build) {
    const std::string b = std::to_string(build);
    return {{AERO_EXE, "MZ selftest launcher, build " + b + " (not a program)"},
            {"AeroUpdater.exe", "MZ selftest updater, build " + b + " (not a program)"},
            {"lang/ro.json", "{\"selftest\": " + b + "}"}};
}

enum class Stricat { Nu, Semnatura, FisierDupaSemnare };

// a package in tools/agupdate.py's shape (manifest.json, manifest.sig, changelog.json, files/...), signed with `k`
std::string Pachet(const Cheie& k, std::int64_t build, const std::string& arch, Stricat s = Stricat::Nu) {
    const std::vector<Fisier> fisiere = Fisiere(build);
    const std::string cl = "{\"label\": \"" + Eticheta(build) + "\", \"note\": \"\", \"sections\": [{\"title\": \"New\", \"lines\": [\"Selftest package\"]}]}";
    Valoare lista = Valoare::Lista();
    for (const Fisier& f : fisiere) {
        Valoare x = Valoare::Obiect();
        x.Pune("path", Valoare::Text(f.cale));
        x.Pune("sha256", Valoare::Text(Sha(f.date)));
        x.Pune("size", Valoare::Intreg(static_cast<std::int64_t>(f.date.size())));
        lista.Adauga(std::move(x));
    }
    Valoare jc = Valoare::Obiect();
    jc.Pune("sha256", Valoare::Text(Sha(cl)));
    jc.Pune("size", Valoare::Intreg(static_cast<std::int64_t>(cl.size())));
    Valoare m = Valoare::Obiect();
    m.Pune("arch", Valoare::Text(arch));
    m.Pune("build", Valoare::Intreg(build));
    m.Pune("changelog", std::move(jc));
    m.Pune("channel", Valoare::Text("stable"));
    m.Pune("files", std::move(lista));
    m.Pune("format", Valoare::Intreg(1));
    m.Pune("min_build", Valoare::Intreg(0));
    m.Pune("min_windows", Valoare::Text("6.1"));
    m.Pune("name", Valoare::Text("SELFTEST"));
    m.Pune("product", Valoare::Text("Aero Game Launcher"));
    m.Pune("rev", Valoare::Intreg(0));
    m.Pune("version", Valoare::Text("V0.9"));
    const std::string mj = json::Scrie(m, true);
    std::uint8_t sig[64];
    ed25519::Semneaza(sig, k.secreta, mj.data(), mj.size());
    if (s == Stricat::Semnatura) sig[10] ^= 0x01;
    std::vector<zip::IntrareNoua> z = {{"manifest.json", mj}, {"manifest.sig", std::string(reinterpret_cast<const char*>(sig), sizeof sig)},
                                       {"changelog.json", cl}};
    for (const Fisier& f : fisiere) z.push_back({"files/" + f.cale, f.date});
    if (s == Stricat::FisierDupaSemnare) z[3].date[3] ^= 0x01;  // the same size, other bytes: only the SHA-256 can tell
    const std::vector<std::uint8_t> b = zip::Creeaza(z);
    return std::string(b.begin(), b.end());
}

bool Scrie(const std::wstring& cale, const std::string& s, std::string* e) {
    const std::wstring d = cale.substr(0, cale.find_last_of(L'\\'));
    return fs::CreeazaDosare(d, e) && fs::ScrieFisier(cale, s.data(), s.size(), e);
}

std::string Citeste(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(c, b, 1u << 20, &e)) return "<missing>";
    return std::string(b.begin(), b.end());
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool Windows64() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow = FALSE;
    return IsWow64Process(GetCurrentProcess(), &wow) && wow;
#endif
}

class Teste {
public:
    explicit Teste(std::wstring dosar) : d_(std::move(dosar)) {}

    std::vector<VerificareUpdate> Ruleaza(bool upd, bool peste) {
        std::string e;
        const bool permis = fs::PermiteDosar(d_);
        if (permis) fs::StergeArbore(d_, &e);  // what an interrupted earlier run left
        e = permis ? "" : "path too long";
        if (!permis || !CheieNoua(k_) || !fs::CreeazaDosare(d_, &e)) {
            Adauga("upd.good", false, 0, "the test could not start: " + (e.empty() ? std::string("no random bytes for the key") : e));
            return r_;
        }
        if (upd) Upd();
        if (peste) Peste();
        Ceas c;
        const bool curat = fs::StergeArbore(d_, &e) && !Exista(d_);
        Adauga("upd.clean", curat, c.Ms(), curat ? "the test folder was removed" : "the test folder stayed: " + e);
        return r_;
    }

private:
    void Adauga(std::string nume, bool ok, std::int64_t ms, std::string detaliu) { r_.push_back({std::move(nume), ok, ms, std::move(detaliu)}); }

    update::Rezultat Verifica(const std::wstring& nume, const std::string& pachet, const std::uint8_t* cheie) {
        std::string e;
        const std::wstring c = d_ + L"\\" + nume;
        if (!Scrie(c, pachet, &e)) {
            update::Rezultat r;
            r.problema = Problema::Deteriorat;
            r.motiv = update::Motiv::Scriere;
            r.detaliu = "write: " + e;
            return r;
        }
        return update::Verifica(c, cheie);
    }
    // each broken package must be refused for exactly its own reason: one that never reached the disk proves nothing
    void Refuzat(const char* nume, update::Motiv motiv, std::int64_t ms, const std::vector<std::pair<const char*, const update::Rezultat*>>& r) {
        bool ok = true;
        std::string d;
        for (const auto& [ce, x] : r) {
            ok = ok && x->problema == Problema::Deteriorat && x->motiv == motiv;
            d += (d.empty() ? "" : " · ") + std::string(ce) + ": ";
            d += x->motiv == update::Motiv::Scriere ? "the test package could not be written: " + x->detaliu
                                                    : std::string(Nume(x->problema)) + ", " + update::NumeMotiv(x->motiv) + " (" + x->detaliu + ")";
        }
        Adauga(nume, ok, ms, d);
    }

    void Upd();
    void Peste();

    std::wstring d_;
    Cheie k_;
    std::vector<VerificareUpdate> r_;
};

void Teste::Upd() {
    const std::string arch = json::Utf8(build::Arch()), alta = arch == "x64" ? "x86" : "x64";
    const std::string bun = Pachet(k_, 5, arch);

    // a good package: verified, and it fits this launcher (build 5 over build 3)
    Ceas c;
    update::Rezultat v = Verifica(L"bun.agupdate", bun, k_.publica);
    const update::Rezultat vm = update::VerificaMemorie(bun.data(), bun.size(), k_.publica);
    Problema p = v.Ok() ? update::Potrivire(v.manifest, arch.c_str(), 3, 0) : v.problema;
    Adauga("upd.good", v.Ok() && vm.Ok() && p == Problema::Niciuna && v.manifest.build == 5, c.Ms(),
           v.Ok() ? F("signed package (%zu bytes, 3 files + changelog): verified from the file and from memory, build 5 over 3: %s", bun.size(), Nume(p))
                  : "refused: " + v.detaliu);
    const update::Manifest manifest = v.manifest;

    // a bad signature; the good package checked with the key this launcher trusts (it was not signed with it)
    c = Ceas();
    const update::Rezultat s1 = Verifica(L"semnatura.agupdate", Pachet(k_, 5, arch, Stricat::Semnatura), k_.publica);
    const update::Rezultat s2 = Verifica(L"bun.agupdate", bun, update::CheiaDeIncredere());
    Refuzat("upd.bad_signature", update::Motiv::Semnatura, c.Ms(), {{"one bit of the signature changed", &s1}, {"signed with another key", &s2}});

    // a cut file: half of it, and all of it but the last byte
    c = Ceas();
    const update::Rezultat t1 = Verifica(L"jumatate.agupdate", bun.substr(0, bun.size() / 2), k_.publica);
    const update::Rezultat t2 = Verifica(L"minus1.agupdate", bun.substr(0, bun.size() - 1), k_.publica);
    Refuzat("upd.truncated", update::Motiv::Trunchiat, c.Ms(), {{"half", &t1}, {"one byte short", &t2}});

    // a file changed after the manifest was signed (same size)
    c = Ceas();
    const update::Rezultat f1 = Verifica(L"schimbat.agupdate", Pachet(k_, 5, arch, Stricat::FisierDupaSemnare), k_.publica);
    Refuzat("upd.tampered_file", update::Motiv::SumaFisier, c.Ms(), {{"one bit of a file changed", &f1}});

    // an older version and the same version: refused; the other Windows: refused
    c = Ceas();
    const update::Rezultat o1 = Verifica(L"vechi.agupdate", Pachet(k_, 2, arch), k_.publica);
    const update::Rezultat o2 = Verifica(L"acelasi.agupdate", Pachet(k_, 3, arch), k_.publica);
    const Problema po1 = o1.Ok() ? update::Potrivire(o1.manifest, arch.c_str(), 3, 0) : o1.problema;
    const Problema po2 = o2.Ok() ? update::Potrivire(o2.manifest, arch.c_str(), 3, 0) : o2.problema;
    Adauga("upd.older", po1 == Problema::MaiVechi && po2 == Problema::MaiVechi, c.Ms(),
           F("build 2 over 3: %s · build 3 over 3: %s", Nume(po1), Nume(po2)));
    c = Ceas();
    const update::Rezultat a1 = Verifica(L"arhitectura.agupdate", Pachet(k_, 5, alta), k_.publica);
    const Problema pa = a1.Ok() ? update::Potrivire(a1.manifest, arch.c_str(), 3, 0) : a1.problema;
    Adauga("upd.other_arch", pa == (alta == "x86" ? Problema::Pentru32 : Problema::Pentru64), c.Ms(),
           F("an %s package in the %s launcher: %s", alta.c_str(), arch.c_str(), Nume(pa)));

    // the transaction, in a launcher folder of its own: a file in use makes the install fail half-way -> everything comes back;
    // then the install itself (the data folder untouched, the old files in the backup, the signed manifest kept)
    if (!v.Ok()) return;
    std::string e;
    const update::Loc l{d_ + L"\\rad", d_ + L"\\date"};
    const std::wstring exe = l.radacina + L"\\" AERO_EXE, upd = l.radacina + L"\\AeroUpdater.exe",
                       ro = l.radacina + L"\\lang\\ro.json", setari = l.date + L"\\settings.json";
    bool pregatit = Scrie(exe, "old launcher", &e) && Scrie(upd, "old updater", &e) && Scrie(ro, "old ro", &e) &&
                    Scrie(setari, "{\"mine\": true}", &e);
    auto curat = [&] {
        const update::Resturi r = update::ResturiTranzactie(l);
        return std::none_of(r.dosare.begin(), r.dosare.end(), Exista) && std::none_of(r.fisiere.begin(), r.fisiere.end(), Exista);
    };
    c = Ceas();
    const HANDLE h = pregatit ? CreateFileW(ro.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) : INVALID_HANDLE_VALUE;
    update::RezultatInstalare ri;
    if (h != INVALID_HANDLE_VALUE) ri = update::Instaleaza(d_ + L"\\bun.agupdate", manifest, l, k_.publica);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    const bool inapoi = Citeste(exe) == "old launcher" && Citeste(upd) == "old updater" && Citeste(ro) == "old ro";
    Adauga("upd.rollback", h != INVALID_HANDLE_VALUE && !ri.ok && ri.restaurat && inapoi && curat() && Citeste(setari) == "{\"mine\": true}", c.Ms(),
           h == INVALID_HANDLE_VALUE ? "the old version could not be prepared: " + e
                                     : F("lang/ro.json in use: %s · old files back: %s · leftovers: %s · %s", ri.restaurat ? "rolled back" : "NOT rolled back",
                                         inapoi ? "yes" : "NO", curat() ? "none" : "SOME", ri.detaliu.c_str()));

    c = Ceas();
    ri = update::Instaleaza(d_ + L"\\bun.agupdate", manifest, l, k_.publica);
    const std::vector<Fisier> nou = Fisiere(5);
    const bool fisiere = Citeste(exe) == nou[0].date && Citeste(upd) == nou[1].date && Citeste(ro) == nou[2].date;
    const bool backup = Citeste(update::DosarBackup(l) + L"\\0.0\\" AERO_EXE) == "old launcher";
    const int oficial = update::PotrivireOficiala(l, Sha(nou[0].date), k_.publica);
    Adauga("upd.install", ri.ok && fisiere && backup && curat() && oficial == 1 && Citeste(setari) == "{\"mine\": true}", c.Ms(),
           F("installed: %s · files: %s · old ones in backup\\0.0: %s · signed manifest matches the launcher: %s · settings untouched: %s%s%s",
             ri.ok ? "yes" : "NO", fisiere ? "new" : "WRONG", backup ? "yes" : "NO", oficial == 1 ? "yes" : "NO",
             Citeste(setari) == "{\"mine\": true}" ? "yes" : "NO", ri.ok ? "" : " · ", ri.ok ? "" : ri.detaliu.c_str()));
}

void Teste::Peste() {
    const bool w64 = Windows64();
    const std::string arch = w64 ? "x64" : "x86";  // the installer's arch is the Windows one (the 32-bit one is refused on 64-bit)
    const std::string vechi = Pachet(k_, 3, arch), nou = Pachet(k_, 5, arch);
    std::string e;

    // an old portable install in the folder a person chose, with their data
    Ceas c;
    const update::Tinta t = update::TintaPortabila(d_ + L"\\J");
    update::RezultatSetup r = update::InstaleazaComplet(vechi.data(), vechi.size(), t, w64, k_.publica);
    const std::string inainte = update::CeEInstalat(t.loc, k_.publica).eticheta;
    struct Date {
        const wchar_t* nume;
        const char* continut;
    };
    const Date date[] = {{L"settings.json", "{\"language\": \"ro\", \"mode\": \"classic\"}"},
                         {L"library.json", "{\"games\": [{\"name\": \"Selftest Game\"}]}"},
                         {L"collection.json", "{\"badges\": [\"selftest\"]}"},
                         {L"explorator.json", "{\"code\": \"selftest\"}"}};
    bool pregatit = r.ok;
    for (const Date& x : date) pregatit = pregatit && Scrie(t.loc.date + L"\\" + x.nume, x.continut, &e);

    // the installer of a newer version over it
    r = update::InstaleazaComplet(nou.data(), nou.size(), t, w64, k_.publica);
    bool pastrate = true;
    for (const Date& x : date) pastrate = pastrate && Citeste(t.loc.date + L"\\" + x.nume) == x.continut;
    const update::Instalat dupa = update::CeEInstalat(t.loc, k_.publica);
    const bool flag = Exista(t.loc.radacina + L"\\portable.flag"), temporar = Exista(update::DosarUpdate(t.loc) + L"\\setup.agupdate");
    // over a newer version it asks first; over an older one, or the same, it does not
    update::Manifest m4, m6, m5;
    m4.build = 4;
    m6.build = 6;
    m5.build = 5;
    const bool intreaba = update::CereConfirmare(dupa, m4) && !update::CereConfirmare(dupa, m6) && !update::CereConfirmare(dupa, m5);
    Adauga("upd.over", pregatit && r.ok && pastrate && dupa.eticheta == Eticheta(5) && inainte == Eticheta(3) && flag && !temporar && intreaba,
           c.Ms(),
           F("%s -> %s · settings, library, collection, Explorator code kept: %s · portable.flag: %s · temporary package left: %s · "
             "asks before build 4 over 5: %s%s%s",
             inainte.c_str(), dupa.eticheta.c_str(), pastrate ? "yes" : "NO", flag ? "yes" : "NO", temporar ? "YES" : "no",
             intreaba ? "yes" : "NO", r.ok ? "" : " · ", r.ok ? "" : r.detaliu.c_str()));

    // the uninstaller's files, on an install for this Windows user (program and data in two folders): the program goes, the data stays
    c = Ceas();
    update::Tinta u;
    u.loc = update::Loc{d_ + L"\\Programs\\AeroGameLauncher", d_ + L"\\AeroGameLauncher"};
    r = update::InstaleazaComplet(nou.data(), nou.size(), u, w64, k_.publica);
    pregatit = r.ok;
    for (const Date& x : date) pregatit = pregatit && Scrie(u.loc.date + L"\\" + x.nume, x.continut, &e);
    const update::RezultatSetup d = update::Dezinstaleaza(u.loc, k_.publica);
    pastrate = true;
    for (const Date& x : date) pastrate = pastrate && Citeste(u.loc.date + L"\\" + x.nume) == x.continut;
    const bool plecat = !Exista(u.loc.radacina), manifest = !Exista(update::DosarUpdate(u.loc) + L"\\installed.json");
    Adauga("upd.uninstall", pregatit && d.ok && plecat && manifest && pastrate, c.Ms(),
           F("program folder removed: %s · installed manifest removed: %s · settings, library, collection, Explorator code kept: %s%s%s",
             plecat ? "yes" : "NO", manifest ? "yes" : "NO", pastrate ? "yes" : "NO", d.detaliu.empty() ? "" : " · ", d.detaliu.c_str()));
}

}  // namespace

std::vector<VerificareUpdate> TesteUpdate(const std::wstring& dosar, bool upd, bool peste) {
    Teste t(dosar);
    return t.Ruleaza(upd, peste);
}

}  // namespace aero::launcher
