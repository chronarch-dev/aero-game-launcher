// Aero Game Launcher - the update transaction. See Tranzactie.h.
#include "update/Tranzactie.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <utility>

#include "common/Dll.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Sha256.h"

namespace aero::update {
namespace {

using json::Valoare;

constexpr std::size_t kBackupuri = 3;  // the last 3 builds are kept
constexpr std::size_t kJurnalMaxim = 16u << 20;
constexpr std::int64_t kFormatJurnal = 1;

struct Intrare {
    std::string cale;  // relative, '/' separators (as in the manifest)
    bool exista = false;  // a file of that name was there before the update
    bool nou = false;     // the package brings it
};

struct Jurnal {
    std::string stare;  // "swap" (files are being swapped) or "commit" (the new version is in place)
    std::int64_t dinBuild = 0, dinRev = 0, laBuild = 0, laRev = 0;
    bool reparatie = false;  // the full installer's repair: no backup is made, the parked update goes when it succeeds
    bool pierdut = false;    // an old file is nowhere any more: never rolled back nor finished again, only the installer can repair it
    bool anuntat = false;    // "commit": the person was told already
    std::vector<Intrare> plan;
};

// a working folder and the name it is parked under
struct Dosar {
    std::wstring aici, parcat;
};

std::vector<Dosar> Dosarele(const Loc& l) {
    const std::wstring nou = l.radacina + L"\\.aero-new", vechi = l.radacina + L"\\.aero-old", next = DosarNext(l);
    return {{nou, nou + L"-prev"}, {vechi, vechi + L"-prev"}, {next, next + L"-prev"}};
}

std::string Mici(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::wstring Cale(const std::wstring& dosar, const std::string& rel) {
    std::wstring w = json::Utf16(rel);
    std::replace(w.begin(), w.end(), L'/', L'\\');
    return dosar + L"\\" + w;
}

bool EsteFisier(const std::wstring& c) {
    const DWORD a = GetFileAttributesW(c.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool ExistaCeva(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string ShaFisier(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(c, b, 1ull << 31, &e)) return "";
    try {
        return sha256::Hex(sha256::Calculeaza(b.data(), b.size()));
    } catch (...) {
        return "";
    }
}

bool Citeste(const std::wstring& c, std::vector<std::uint8_t>& b) {
    std::string e;
    return fs::CitesteFisier(c, b, 16u << 20, &e);
}

bool Scrie(const std::wstring& c, const std::vector<std::uint8_t>& b, std::string* e) { return fs::ScrieFisier(c, b.data(), b.size(), e); }

bool ScrieJurnal(const std::wstring& cale, const Jurnal& j, std::string* e) {
    Valoare v = Valoare::Obiect();
    v.Pune("format", Valoare::Intreg(kFormatJurnal));
    v.Pune("state", Valoare::Text(j.stare));
    v.Pune("from_build", Valoare::Intreg(j.dinBuild));
    v.Pune("from_rev", Valoare::Intreg(j.dinRev));
    v.Pune("to_build", Valoare::Intreg(j.laBuild));
    v.Pune("to_rev", Valoare::Intreg(j.laRev));
    if (j.reparatie) v.Pune("reparatie", Valoare::Bool(true));
    if (j.pierdut) v.Pune("pierdut", Valoare::Bool(true));
    if (j.anuntat) v.Pune("anuntat", Valoare::Bool(true));
    Valoare lista = Valoare::Lista();
    for (const Intrare& i : j.plan) {
        Valoare x = Valoare::Obiect();
        x.Pune("path", Valoare::Text(i.cale));
        x.Pune("existed", Valoare::Bool(i.exista));
        x.Pune("new", Valoare::Bool(i.nou));
        lista.Adauga(std::move(x));
    }
    v.Pune("files", std::move(lista));
    const std::string s = json::Scrie(v, true);
    return fs::ScrieFisier(cale, s.data(), s.size(), e);
}

bool ParseazaJurnal(const std::vector<std::uint8_t>& b, Jurnal& j) {
    Valoare v;
    if (!json::Parseaza(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), v, nullptr) || !v.EsteObiect()) return false;
    // a later version's journal (this updater may be the old copy in <data>\update): not understood, so not touched. None = 1
    std::int64_t format = 0;
    if (v.Cauta("format") && (!v.Intreg("format", format) || format != kFormatJurnal)) return false;
    const Valoare* f = v.Cauta("files");
    if (!v.Text("state", j.stare) || !v.Intreg("from_build", j.dinBuild) || !v.Intreg("from_rev", j.dinRev) || !v.Intreg("to_build", j.laBuild) ||
        !v.Intreg("to_rev", j.laRev) || !f || !f->EsteLista())
        return false;
    const std::pair<const char*, bool*> semne[] = {{"reparatie", &j.reparatie}, {"pierdut", &j.pierdut}, {"anuntat", &j.anuntat}};
    for (const auto& [nume, unde] : semne) {
        const Valoare* x = v.Cauta(nume);
        if (x && !x->EsteBool()) return false;
        *unde = x && x->CaBool();
    }
    for (std::size_t i = 0; i < f->Marime(); ++i) {
        const Valoare& x = (*f)[i];
        Intrare in;
        const Valoare* ex = x.Cauta("existed");
        const Valoare* nu = x.Cauta("new");
        if (!x.Text("path", in.cale) || !ex || !ex->EsteBool() || !nu || !nu->EsteBool() || !CaleSigura(in.cale) || CaleRezervata(in.cale))
            return false;
        in.exista = ex->CaBool();
        in.nou = nu->CaBool();
        j.plan.push_back(std::move(in));
    }
    return j.stare == "swap" || j.stare == "commit";
}

enum class StareJurnal {
    Lipsa,
    Bun,
    Stricat,  // read, and not a journal this version understands
    Tinut,    // it cannot be read now: another program holds it, or the disk fails
};

StareJurnal CitesteJurnal(const std::wstring& cale, Jurnal& j) {
    std::vector<std::uint8_t> b;
    std::string e;
    for (const ULONGLONG t0 = GetTickCount64();;) {  // an antivirus or a backup program holds a file for a moment: up to 2 s, by the clock (the reading has a patience of its own)
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (GetFileAttributesExW(cale.c_str(), GetFileExInfoStandard, &a)) {
            if (a.nFileSizeHigh != 0 || a.nFileSizeLow > kJurnalMaxim) return StareJurnal::Stricat;
            if (fs::CitesteFisier(cale, b, kJurnalMaxim, &e)) break;
        } else if (const DWORD c = GetLastError(); c == ERROR_FILE_NOT_FOUND || c == ERROR_PATH_NOT_FOUND) {
            return StareJurnal::Lipsa;
        }
        if (GetTickCount64() - t0 >= 2000) return StareJurnal::Tinut;
        Sleep(100);
    }
    j = {};
    return ParseazaJurnal(b, j) ? StareJurnal::Bun : StareJurnal::Stricat;
}

enum class Intors {
    Gata,     // the state of before the swap is back, the journal is gone
    Tinut,    // something could not be moved or written: nothing deleted, tried again later
    Pierdut,  // everything there is came back, but an old file is nowhere any more
};

// Every old file is in its place: the signed manifest of the installed version says what each one must be. Without a valid one, or with a
// file in the plan that version did not bring, nothing is proven
bool EVersiuneaVeche(const Loc& l, const Jurnal& j, const std::uint8_t* cheie) {
    std::vector<std::uint8_t> mb, sig;
    if (!cheie || !Citeste(DosarUpdate(l) + L"\\installed.json", mb) || !Citeste(DosarUpdate(l) + L"\\installed.sig", sig)) return false;
    const Rezultat v = VerificaManifest(mb, sig, cheie);
    if (!v.Ok()) return false;
    const std::vector<FisierManifest>& f = v.manifest.fisiere;
    for (const Intrare& i : j.plan)
        if (i.exista && std::none_of(f.begin(), f.end(), [&](const FisierManifest& x) { return Mici(x.cale) == Mici(i.cale); })) return false;
    return std::all_of(f.begin(), f.end(), [&](const FisierManifest& x) { return ShaFisier(Cale(l.radacina, x.cale)) == x.sha256; });
}

// Puts the previous version back, from what is on the disk (not from a list of steps: a power cut may have come between a move
// and the journal). For each file: a new one that was moved in goes back to .aero-new; an old one in .aero-old comes back. An old file
// that is nowhere any more (an antivirus took it) is lost: the rest comes back, the journal stays, and nobody is told "restored".
// In a repair the folder was a mix before it began, so a lost file ends the rollback too; the parked journal is told first ("pierdut"),
// so that the update it describes is never called restored or installed.
Intors Inapoi(const Loc& l, const Jurnal& j, const std::uint8_t* cheie, std::string* detaliu, std::string* fisier) {
    const std::vector<Dosar> d = Dosarele(l);
    const std::wstring &nou = d[0].aici, &vechi = d[1].aici;
    const bool areVechi = ExistaCeva(vechi);  // there since before the journal, the first to go in the cleanup below
    std::string e, pierdut, tinut;
    for (auto it = j.plan.rbegin(); it != j.plan.rend(); ++it) {
        const std::wstring aici = Cale(l.radacina, it->cale), inNou = Cale(nou, it->cale), inVechi = Cale(vechi, it->cale);
        const bool eNou = EsteFisier(inNou), eVechi = EsteFisier(inVechi);
        // replaced, and the old one is no longer in .aero-old: what is in its place is the new file, not the old one
        const bool inlocuit = it->exista && it->nou && areVechi && !eVechi && !eNou && EsteFisier(aici);
        // the new file is in place when its copy is no longer in .aero-new and the place is not held by the old file
        if (it->nou && (!it->exista || eVechi) && !eNou && EsteFisier(aici) && !fs::Muta(aici, inNou, &e)) tinut = it->cale;
        if (it->exista && eVechi && !ExistaCeva(aici) && !fs::Muta(inVechi, aici, &e)) {
            // held for now: the new one takes the place again (the swap's own state), so that there is a launcher to start and try again
            std::string e2;
            if (it->nou && EsteFisier(inNou)) fs::Muta(inNou, aici, &e2);
            tinut = it->cale;
        }
        if (inlocuit || (it->exista && !eVechi && !EsteFisier(aici))) pierdut = it->cale;
        else if (it->exista && !EsteFisier(aici)) tinut = it->cale;  // an old file that is not back
        else if (eVechi && EsteFisier(inVechi) && tinut.empty()) {
            // neither the old file nor the new one: somebody put another there after the power cut. The old one is not thrown away for it
            tinut = it->cale;
            e = "another file is in its place";
        }
    }
    const auto stai = [&](const std::string& f, const std::string& de) {
        if (fisier) *fisier = f;
        if (detaliu) *detaliu = de + " (" + f + ": " + e + "): it is tried again at the next start";
        return Intors::Tinut;
    };
    if (!tinut.empty()) return stai(tinut, "the rollback is not complete");
    if (!pierdut.empty() && EVersiuneaVeche(l, j, cheie)) pierdut.clear();  // it was a new file that vanished, before its turn came
    if (!pierdut.empty()) {
        Jurnal p;
        const StareJurnal sp = j.reparatie ? CitesteJurnal(FisierJurnalPrev(l), p) : StareJurnal::Lipsa;
        if (sp == StareJurnal::Lipsa) {
            if (detaliu) *detaliu = "the rollback is not complete: the previous version's " + pierdut + " is gone";
            return Intors::Pierdut;
        }
        if (sp == StareJurnal::Tinut) {
            e = "cannot be read";
            return stai("journal_prev.json", "the parked journal is held");
        }
        // one that cannot be understood is never rolled back nor finished anyway
        p.pierdut = true;
        if (sp == StareJurnal::Bun && !ScrieJurnal(FisierJurnalPrev(l), p, &e)) return stai("journal_prev.json", "the parked journal cannot be written");
    }
    // .aero-old first: while it is there, a file missing from both folders means a lost one (above), so .aero-new must still be whole
    if (fs::StergeArbore(vechi, &e)) fs::StergeArbore(nou, &e);
    fs::StergeArbore(d[2].aici, &e);
    if (!fs::StergeFisier(FisierJurnal(l), &e)) return stai("journal.json", "the journal of a finished rollback could not be deleted");
    return Intors::Gata;
}

// keeps backup\<build>.<rev> for the 3 newest builds
void TaieBackupuri(const Loc& l) {
    struct B {
        std::int64_t build, rev;
        std::wstring nume;
    };
    std::vector<B> b;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileExW((DosarBackup(l) + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchLimitToDirectories, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        unsigned long long x = 0, y = 0;
        wchar_t rest = 0;
        if (swscanf_s(f.cFileName, L"%llu.%llu%c", &x, &y, &rest, 1) == 2)
            b.push_back({static_cast<std::int64_t>(x), static_cast<std::int64_t>(y), f.cFileName});
    } while (FindNextFileW(h, &f));
    FindClose(h);
    std::sort(b.begin(), b.end(), [](const B& p, const B& q) { return p.build != q.build ? p.build > q.build : p.rev > q.rev; });
    std::string e;
    for (std::size_t i = kBackupuri; i < b.size(); ++i) fs::StergeArbore(DosarBackup(l) + L"\\" + b[i].nume, &e);
}

// installed.* <- next\* (each replaced as a whole; one already moved by an interrupted run is skipped)
bool PuneInstalat(const Loc& l, std::string* e) {
    const std::wstring upd = DosarUpdate(l), next = DosarNext(l);
    const wchar_t* perechi[][2] = {{L"changelog.json", L"changelog.json"}, {L"manifest.sig", L"installed.sig"}, {L"manifest.json", L"installed.json"}};
    for (const auto& p : perechi) {
        const std::wstring din = next + L"\\" + p[0], la = upd + L"\\" + p[1];
        if (EsteFisier(din) && (!fs::StergeFisier(la, e) || !fs::Muta(din, la, e))) return false;
    }
    return fs::StergeArbore(next, e);
}

// backup\<build>.<rev> <- .aero-old, file by file: what an interrupted run already moved there stays
bool PuneCopia(const Loc& l, const Jurnal& j, std::string* e) {
    const std::wstring vechi = Dosarele(l)[1].aici, tinta = DosarCopie(l, j.dinBuild, j.dinRev);
    if (j.reparatie) return fs::StergeArbore(vechi, e);  // a mix, not a version: it must not replace the good copy of that build
    for (const Intrare& i : j.plan) {
        const std::wstring din = Cale(vechi, i.cale), la = Cale(tinta, i.cale);
        if (EsteFisier(din) && (!fs::StergeFisier(la, e) || !fs::Muta(din, la, e))) return false;
    }
    return fs::StergeArbore(vechi, e);
}

// the new version is in place: the signed manifest and the changelog become the installed ones, the old files become a backup, the
// journal goes last, and only when all the rest went (else the next start tries again). A backup that cannot be written does not hold
// the first part back: the launcher must know which version it is. After a repair the parked journal goes before the parked folders:
// without it they are only leftovers.
bool Finalizeaza(const Loc& l, const Jurnal& j, std::string* detaliu) {
    std::string d, e;
    bool ok = true;
    const auto pas = [&](bool bun, const char* ce) {
        if (!bun) d += (d.empty() ? "" : "; ") + std::string(ce) + ": " + e;
        ok = ok && bun;
    };
    const std::vector<Dosar> dosare = Dosarele(l);
    pas(PuneInstalat(l, &e), "installed manifest");
    pas(PuneCopia(l, j, &e), "backup");
    pas(fs::StergeArbore(dosare[0].aici, &e), "staging folder");
    if (j.reparatie) {
        pas(fs::StergeFisier(FisierJurnalPrev(l), &e), "parked journal");
        for (const Dosar& x : dosare)
            if (ok) pas(fs::StergeArbore(x.parcat, &e), "parked folder");
    }
    if (ok) {
        if (!j.reparatie) TaieBackupuri(l);
        pas(fs::StergeFisier(FisierJurnal(l), &e), "journal");
    }
    if (detaliu) *detaliu = d;
    return ok;
}

// the repair's first step: the journal first (journal_prev.json = begun), then the folders. A folder that is not there is parked as an
// empty one, so that putting it back removes what the repair made in its place
bool Parcheaza(const Loc& l, std::string* e) {
    if (!fs::Muta(FisierJurnal(l), FisierJurnalPrev(l), e)) return false;
    for (const Dosar& d : Dosarele(l))
        if (ExistaCeva(d.aici) ? !fs::MutaDosar(d.aici, d.parcat, e) : !fs::CreeazaDosare(d.parcat, e)) return false;
    return true;
}

// The reverse, the journal last. Repeated after a power cut it gives the same result: a folder already put back has no parked one
bool Intoarce(const Loc& l, std::string* e) {
    for (const Dosar& d : Dosarele(l))
        if (ExistaCeva(d.parcat) && (!fs::StergeArbore(d.aici, e) || !fs::MutaDosar(d.parcat, d.aici, e))) return false;
    return fs::Muta(FisierJurnalPrev(l), FisierJurnal(l), e);
}

// the package's files, plus the files of the installed version the new one no longer has. A repair also reads the parked update's manifest
// (`parcat` = its folder): a file only that update had must go too. A power cut may have separated a manifest from its signature (one
// moved, the other not), so each is tried with each; only a valid pair counts
std::vector<Intrare> Planul(const Loc& l, const Manifest& m, const std::uint8_t cheie[32], const std::wstring& parcat) {
    std::vector<Intrare> plan;
    for (const FisierManifest& f : m.fisiere) plan.push_back({f.cale, EsteFisier(Cale(l.radacina, f.cale)), true});
    std::vector<std::vector<std::uint8_t>> manifeste, semnaturi;
    const auto ia = [](const std::wstring& c, std::vector<std::vector<std::uint8_t>>& unde) {
        std::vector<std::uint8_t> b;
        if (Citeste(c, b)) unde.push_back(std::move(b));
    };
    ia(DosarUpdate(l) + L"\\installed.json", manifeste);
    ia(DosarUpdate(l) + L"\\installed.sig", semnaturi);
    if (!parcat.empty()) {
        ia(parcat + L"\\manifest.json", manifeste);
        ia(parcat + L"\\manifest.sig", semnaturi);
    }
    for (const auto& mb : manifeste)
        for (const auto& sig : semnaturi) {
            const Rezultat v = VerificaManifest(mb, sig, cheie);
            if (!v.Ok()) continue;  // not validly signed: its files just stay
            for (const FisierManifest& f : v.manifest.fisiere) {
                const std::string mic = Mici(f.cale);
                const bool inPlan = std::any_of(plan.begin(), plan.end(), [&](const Intrare& i) { return Mici(i.cale) == mic; });
                if (!inPlan && !CaleRezervata(f.cale) && EsteFisier(Cale(l.radacina, f.cale))) plan.push_back({f.cale, true, false});
            }
        }
    // the launcher's own exe last: a failure before it leaves the old launcher able to start
    std::stable_partition(plan.begin(), plan.end(), [](const Intrare& i) { return Mici(i.cale) != Mici(AERO_EXE); });
    return plan;
}

bool CaiBune(const Manifest& m, RezultatInstalare& r) {
    for (const FisierManifest& f : m.fisiere)
        if (!CaleSigura(f.cale) || CaleRezervata(f.cale)) {
            r.motiv = Motiv::Manifest;
            r.detaliu = "the package writes a reserved path: " + f.cale;
            return false;
        }
    return true;
}

RezultatInstalare Pune(const std::wstring& pachet, const Manifest& m, const Loc& l, const std::uint8_t cheie[32], bool reparatie) {
    RezultatInstalare r;
    if (!CaiBune(m, r)) return r;
    if (EsteFisier(FisierJurnal(l)) || (!reparatie && EsteFisier(FisierJurnalPrev(l)))) {
        r.detaliu = "an unfinished update is still there (Reia first)";
        return r;
    }
    const std::vector<Dosar> d = Dosarele(l);
    const std::wstring &nou = d[0].aici, &vechi = d[1].aici, &next = d[2].aici;
    std::string e;
    Jurnal j;
    j.reparatie = reparatie;
    if (!VersiuneInstalata(l, j.dinBuild, j.dinRev)) j.dinBuild = j.dinRev = 0;  // no launcher there yet (a new installation)
    j.laBuild = m.build;
    j.laRev = m.rev;

    // 1. leftovers of an earlier attempt (no journal: nothing was swapped) go; the package goes into .aero-new. .aero-old is made now,
    //    before the journal: Inapoi reads its presence
    const auto renunta = [&](const std::string& de, Motiv motiv) {  // nothing was swapped: no trace stays
        r.detaliu = de;
        r.motiv = motiv;
        for (const Dosar& x : d) fs::StergeArbore(x.aici, &e);
        return r;
    };
    for (const Dosar& x : d)
        if (!fs::StergeArbore(x.aici, &e)) return renunta("staging: " + e, Motiv::Scriere);
    for (const Dosar& x : d)
        if (!fs::CreeazaDosare(x.aici, &e)) return renunta("staging: " + e, Motiv::Scriere);
    std::vector<std::uint8_t> mb, sig, cl;
    Motiv motiv = Motiv::Niciunul;
    if (!CitesteSemnat(pachet, m, cheie, mb, sig, cl, &e, &motiv)) return renunta("extract: " + e, motiv);
    if (cl.empty()) cl = {'{', '}'};  // no changelog: an empty one replaces the old version's (never shown as the new one's)
    if (!Scrie(next + L"\\manifest.json", mb, &e) || !Scrie(next + L"\\manifest.sig", sig, &e) || !Scrie(next + L"\\changelog.json", cl, &e))
        return renunta("extract: " + e, Motiv::Scriere);
    if (!Extrage(pachet, m, nou, &e, &motiv)) return renunta("extract: " + e, motiv);

    // 2. the plan
    j.plan = Planul(l, m, cheie, reparatie ? d[2].parcat : std::wstring());
    j.stare = "swap";
    if (!ScrieJurnal(FisierJurnal(l), j, &e)) return renunta("journal: " + e, Motiv::Scriere);
    r.schimbat = true;

    // 3. the swap, then every new file read back
    bool bun = true;
    for (const Intrare& i : j.plan) {
        const std::wstring aici = Cale(l.radacina, i.cale), inNou = Cale(nou, i.cale);
        std::wstring dinLoc = aici;
        if (i.exista && !fs::Muta(aici, Cale(vechi, i.cale), &e)) bun = false;
        if (bun && i.nou && !fs::Muta(inNou, aici, &e)) {
            bun = false;
            dinLoc = inNou;
        }
        if (!bun) {
            r.detaliu = "swap " + i.cale + ": " + e;
            if (fs::EFolosit(dinLoc)) r.fisier = i.cale;
            break;
        }
    }
    for (std::size_t k = 0; bun && k < m.fisiere.size(); ++k)
        if (ShaFisier(Cale(l.radacina, m.fisiere[k].cale)) != m.fisiere[k].sha256) {
            bun = false;
            r.detaliu = "check after the swap: " + m.fisiere[k].cale;
        }
    // 4. committed: from here on the new version stays, whatever happens
    if (bun) {
        j.stare = "commit";
        if (!ScrieJurnal(FisierJurnal(l), j, &e)) {
            bun = false;
            r.detaliu = "journal (commit): " + e;
        }
    }
    std::string dt;
    if (!bun) {
        std::string tinut;
        r.restaurat = Inapoi(l, j, cheie, &dt, &tinut) == Intors::Gata;
        if (!r.restaurat) {
            r.detaliu += "; " + dt;
            if (r.fisier.empty()) r.fisier = tinut;
        } else if (std::none_of(j.plan.begin(), j.plan.end(), [](const Intrare& i) { return i.exista; })) {
            r.restaurat = r.schimbat = false;  // a first installation: there was no version to restore, and nothing of this one is left
        }
        return r;
    }
    r.ok = true;
    r.detaliu = Finalizeaza(l, j, &dt) ? "installed" : "installed; the cleanup is finished at the next start (" + dt + ")";
    return r;
}

// the first file in the folder (or below) that another program holds, named from `nume`; "" = none
std::string FolositIn(const std::wstring& dosar, const std::string& nume) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileExW((dosar + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return {};
    std::string gasit;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        const std::wstring p = dosar + L"\\" + n;
        const std::string np = nume + "/" + json::Utf8(n);
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            if (fs::EFolosit(p)) gasit = np;
        } else if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
            gasit = FolositIn(p, np);
        }
    } while (gasit.empty() && FindNextFileW(h, &f));
    FindClose(h);
    return gasit;
}

// the same over everything a repair is about to move or replace: the plan's files, the working folders, the parked ones, the journals
std::string PrimulFolosit(const Loc& l, const std::vector<Intrare>& plan) {
    for (const Intrare& i : plan)
        if (i.exista && fs::EFolosit(Cale(l.radacina, i.cale))) return i.cale;
    for (const Dosar& d : Dosarele(l))
        for (const std::wstring& c : {d.aici, d.parcat})
            if (const std::string f = FolositIn(c, json::Utf8(c.substr(c.find_last_of(L'\\') + 1))); !f.empty()) return f;
    for (const std::wstring& c : {FisierJurnal(l), FisierJurnalPrev(l)})
        if (fs::EFolosit(c)) return json::Utf8(c.substr(c.find_last_of(L'\\') + 1));
    return {};
}

}  // namespace

std::wstring DosarUpdate(const Loc& l) { return l.date + L"\\update"; }
std::wstring DosarBackup(const Loc& l) { return l.date + L"\\backup"; }
std::wstring DosarCopie(const Loc& l, std::int64_t build, std::int64_t rev) {
    return DosarBackup(l) + L"\\" + std::to_wstring(build) + L"." + std::to_wstring(rev);
}
std::wstring DosarNext(const Loc& l) { return DosarUpdate(l) + L"\\next"; }
std::wstring FisierJurnal(const Loc& l) { return DosarUpdate(l) + L"\\journal.json"; }
std::wstring FisierJurnalPrev(const Loc& l) { return DosarUpdate(l) + L"\\journal_prev.json"; }
std::wstring FisierChangelog(const Loc& l) { return DosarUpdate(l) + L"\\changelog.json"; }

bool ExistaNeterminat(const Loc& l) { return EsteFisier(FisierJurnal(l)) || EsteFisier(FisierJurnalPrev(l)); }

Resturi ResturiTranzactie(const Loc& l) {
    Resturi r;
    for (const Dosar& d : Dosarele(l)) {
        r.dosare.push_back(d.aici);
        r.dosare.push_back(d.parcat);
    }
    r.fisiere = {FisierJurnal(l), FisierJurnalPrev(l)};
    return r;
}

void StergeTemporare(const Loc& l) {
    fs::StergeTemporare(DosarUpdate(l));
    fs::StergeTemporare(l.radacina);
}

bool RamasDoarCuratenia(const Loc& l) {
    Jurnal j;
    StareJurnal s = CitesteJurnal(FisierJurnal(l), j);
    if (s == StareJurnal::Lipsa) s = CitesteJurnal(FisierJurnalPrev(l), j);  // a repair that had not touched the program folder yet
    return s == StareJurnal::Bun && j.stare == "commit" && !j.pierdut;
}

bool CaleRezervata(const std::string& cale) {
    const std::string c = Mici(cale);
    for (const char* r : {"data", "portable.flag", ".aero-new", ".aero-old", ".aero-new-prev", ".aero-old-prev"}) {
        const std::size_t n = std::strlen(r);
        if (c == r || (c.size() > n && c.compare(0, n, r) == 0 && c[n] == '/')) return true;
    }
    return false;
}

bool VersiuneInstalata(const Loc& l, std::int64_t& build, std::int64_t& rev) {
    const FunctiiVersiuneDll* v = FunctiiVersiune();
    if (!v) return false;
    const std::wstring exe = l.radacina + L"\\" AERO_EXE;
    DWORD x = 0;
    const DWORD n = v->marime(exe.c_str(), &x);
    if (n == 0) return false;
    std::vector<std::uint8_t> b(n);
    if (!v->citeste(exe.c_str(), 0, n, b.data())) return false;
    VS_FIXEDFILEINFO* f = nullptr;
    UINT m = 0;
    if (!v->cauta(b.data(), L"\\", reinterpret_cast<void**>(&f), &m) || !f || m < sizeof *f || f->dwSignature != 0xFEEF04BDu) return false;
    build = HIWORD(f->dwFileVersionLS);
    rev = LOWORD(f->dwFileVersionLS);
    return true;
}

RezultatInstalare Instaleaza(const std::wstring& pachet, const Manifest& m, const Loc& l, const std::uint8_t cheie[32]) {
    return Pune(pachet, m, l, cheie, false);
}

RezultatInstalare Repara(const std::wstring& pachet, const Manifest& m, const Loc& l, const std::uint8_t cheie[32]) {
    RezultatInstalare r;
    if (!CaiBune(m, r)) return r;
    std::string e;
    std::vector<Intrare> plan = Planul(l, m, cheie, DosarNext(l));
    const auto folosit = [&](std::string f, const std::string& de) {
        if (const std::string g = PrimulFolosit(l, plan); !g.empty()) f = g;
        r.fisier = f;
        r.detaliu = de + ": " + f + (e.empty() ? "" : " (" + e + ")");
        return r;
    };
    Jurnal j;
    const StareJurnal s = CitesteJurnal(FisierJurnal(l), j);
    if (s == StareJurnal::Tinut) return folosit("journal.json", "the journal cannot be read");
    if (EsteFisier(FisierJurnalPrev(l))) {
        // an earlier repair that Reia() could neither finish nor undo: something is held. Only when that repair's own journal cannot be
        // understood is the parked one given up (the folder is repaired from the package either way)
        if (s != StareJurnal::Stricat) return folosit("journal_prev.json", "an earlier repair is not finished");
        if (!fs::StergeFisier(FisierJurnalPrev(l), &e)) return folosit("journal_prev.json", "the parked journal");
    }
    for (const Dosar& d : Dosarele(l))  // without journal_prev.json, a parked folder is only a leftover
        if (!fs::StergeArbore(d.parcat, &e)) return folosit(json::Utf8(d.parcat.substr(d.parcat.find_last_of(L'\\') + 1)), "a leftover folder");
    if (const std::string f = PrimulFolosit(l, plan); !f.empty()) return folosit(f, "in use");
    if (!Parcheaza(l, &e)) {
        std::string e2;
        Intoarce(l, &e2);
        return folosit("journal.json", "the unfinished update could not be set aside");
    }
    r = Pune(pachet, m, l, cheie, true);
    if (!r.ok && !EsteFisier(FisierJurnal(l)) && !Intoarce(l, &e)) r.detaliu += "; the unfinished update is put back at the next start (" + e + ")";
    r.restaurat = false;  // not a version: the unfinished update is what came back
    return r;
}

bool Reia(const Loc& l, RezultatInstalare* r, const std::uint8_t* cheie) {
    if (!ExistaNeterminat(l)) return false;
    RezultatInstalare x;
    const auto gata = [&] {
        if (r) *r = x;
        return true;
    };
    const auto blocat = [&](const std::string& de) {  // the program folder may be a mix, and it stays so for now
        x.schimbat = true;
        x.detaliu = de;
        return gata();
    };
    // at most: the repair rolled back, the parked update put back, then itself rolled back or finished
    for (int pas = 0; pas < 8; ++pas) {
        Jurnal j;
        const StareJurnal s = CitesteJurnal(FisierJurnal(l), j);
        std::string d;
        if (s == StareJurnal::Tinut) {
            x.fisier = "journal.json";
            return blocat("the journal of an unfinished update cannot be read now");
        }
        if (s == StareJurnal::Stricat) {
            x.jurnal = true;
            x.detaliu = "the journal of an unfinished update cannot be understood: nothing was changed";
            return gata();
        }
        if (s == StareJurnal::Bun) {
            if (j.pierdut) return blocat("an old file of an unfinished update is gone: only the full installer can repair it");
            if (j.stare == "commit") {
                x.ok = true;
                x.anuntat = j.anuntat;
                x.detaliu = Finalizeaza(l, j, &d) ? "finished an update that was installed" : "installed; the cleanup failed: " + d;
                return gata();
            }
            if (Inapoi(l, j, cheie, &d, &x.fisier) != Intors::Gata) return blocat(d);
            if (EsteFisier(FisierJurnalPrev(l))) continue;
            x.restaurat = true;
            x.detaliu = "an unfinished update was rolled back";
            return gata();
        }
        // only the parked journal: a repair that did not get far, or was just rolled back
        if (Intoarce(l, &d)) continue;
        if (EsteFisier(FisierJurnal(l))) continue;
        const StareJurnal sp = CitesteJurnal(FisierJurnalPrev(l), j);
        const std::string de = "an unfinished repair could not be undone (" + d + "): it is tried again at the next start";
        if (sp == StareJurnal::Stricat) {
            x.jurnal = true;
            x.detaliu = de;
            return gata();
        }
        if (sp == StareJurnal::Bun && j.stare == "commit" && !j.pierdut) {  // that update is in place; only its cleanup waits
            x.ok = x.anuntat = true;
            x.detaliu = de;
            return gata();
        }
        return blocat(de);
    }
    return blocat("the journals keep changing");
}

void MarcheazaAnuntat(const Loc& l) {
    Jurnal j;
    std::string e;
    if (CitesteJurnal(FisierJurnal(l), j) != StareJurnal::Bun || j.stare != "commit" || j.anuntat) return;
    j.anuntat = true;
    ScrieJurnal(FisierJurnal(l), j, &e);
}

int PotrivireOficiala(const Loc& l, const std::string& shaExe, const std::uint8_t cheie[32]) {
    std::vector<std::uint8_t> mb, sig;
    if (!Citeste(DosarUpdate(l) + L"\\installed.json", mb) || !Citeste(DosarUpdate(l) + L"\\installed.sig", sig)) return 2;
    const Rezultat v = VerificaManifest(mb, sig, cheie);
    if (!v.Ok()) return 2;
    for (const FisierManifest& f : v.manifest.fisiere)
        if (Mici(f.cale) == Mici(AERO_EXE)) return f.sha256 == shaExe ? 1 : 0;
    return 0;
}

}  // namespace aero::update
