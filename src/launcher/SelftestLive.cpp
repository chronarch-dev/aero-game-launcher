// Aero Game Launcher - see SelftestLive.h.
#include "launcher/SelftestLive.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>

#include "app/Biblioteca.h"
#include "app/Setari.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Sha256.h"
#include "update/AgUpdate.h"
#include "update/Http.h"
#include "update/Instalator.h"
#include "update/Online.h"
#include "update/Updater.h"

namespace aero::launcher {
namespace {

using json::Valoare;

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

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool CitesteTot(const std::wstring& c, std::vector<std::uint8_t>& b, std::size_t maxim) {
    std::string e;
    return fs::CitesteFisier(c, b, maxim, &e);
}

std::string ShaFisier(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    if (!CitesteTot(c, b, std::size_t{1} << 31)) return "";
    try {
        return sha256::Hex(sha256::Calculeaza(b.data(), b.size()));
    } catch (...) {
        return "";
    }
}

std::wstring Cale(const std::wstring& dosar, const std::string& rel) {
    std::wstring w = json::Utf16(rel);
    for (wchar_t& ch : w)
        if (ch == L'/') ch = L'\\';
    return dosar + L"\\" + w;
}

bool AcelasiDosar(const std::wstring& a, const std::wstring& b) {
    std::wstring x = a, y = b;
    while (!x.empty() && x.back() == L'\\') x.pop_back();
    while (!y.empty() && y.back() == L'\\') y.pop_back();
    return CompareStringOrdinal(x.c_str(), static_cast<int>(x.size()), y.c_str(), static_cast<int>(y.size()), TRUE) == CSTR_EQUAL;
}

// a folder with no file left in it (a missing folder counts as empty)
bool FaraFisiere(const std::wstring& dosar) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileExW((dosar + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return true;
    bool gol = true;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        gol = false;
    } while (gol && FindNextFileW(h, &f));
    FindClose(h);
    return gol;
}

// the marker the preparation wrote into settings.json ("upd_live")
struct Marcaj {
    bool complet = false;
    std::string inainte, dupa, shaVechi, token, dosar, limba, grafic, updateuri;
    std::int64_t buildVechi = -1, revVechi = -1;
    std::vector<std::string> jocuri;
};

Marcaj CitesteMarcaj(const app::Setari& s) {
    Marcaj m;
    const Valoare* v = s.necunoscute.Cauta("upd_live");
    if (!v || !v->EsteObiect()) return m;
    v->Text("before_label", m.inainte);
    v->Text("after_label", m.dupa);
    v->Text("before_sha256", m.shaVechi);
    v->Text("token", m.token);
    v->Text("folder", m.dosar);
    v->Text("language", m.limba);
    v->Text("graphics", m.grafic);
    v->Text("updates", m.updateuri);
    v->Intreg("before_build", m.buildVechi);
    v->Intreg("before_rev", m.revVechi);
    if (const Valoare* j = v->Cauta("games"); j && j->EsteLista())
        for (std::size_t i = 0; i < j->Marime(); ++i)
            if ((*j)[i].EsteText() && !(*j)[i].CaText().empty()) m.jocuri.push_back((*j)[i].CaText());
    m.complet = !m.inainte.empty() && !m.dupa.empty() && m.shaVechi.size() == 64 && m.token.size() >= 16 && !m.dosar.empty() &&
                !m.grafic.empty() && !m.updateuri.empty() && m.buildVechi >= 0 && m.revVechi >= 0 && !m.jocuri.empty();
    return m;
}

const char* NumeStare(update::StareOnline s) {
    switch (s) {
        case update::StareOnline::LaZi: return "up to date (the feed offers nothing newer)";
        case update::StareOnline::Disponibil: return "available (not downloaded)";
        case update::StareOnline::Gata: return "downloaded and ACCEPTED";
        case update::StareOnline::FaraConexiune: return "no connection (is the local server running?)";
        case update::StareOnline::FaraTls: return "no secure connection";
        case update::StareOnline::Deteriorat: return "refused as damaged";
        case update::StareOnline::Refuzat: return "refused (does not fit this launcher)";
        case update::StareOnline::EroareDisc: return "could not be written";
        case update::StareOnline::Oprita: return "stopped";
    }
    return "unknown";
}

}  // namespace

std::vector<VerificareUpdate> TesteLive(const CerereLive& c) {
    std::vector<VerificareUpdate> r;
    auto adauga = [&r](const char* nume, bool ok, const Ceas& t, std::string d) { r.push_back({nume, ok, t.Ms(), std::move(d)}); };

    const Ceas t0;
    app::Setari s;
    std::vector<std::string> avertismente;
    const bool setariCitite = app::Incarca(c.setari, s, &avertismente) != app::StareSetari::Necitite;
    const Marcaj m = CitesteMarcaj(s);
    if (!m.complet) {  // nothing to compare with: every check says why (an update that dropped the unknown key lands here too)
        const std::string d = "no complete \"upd_live\" marker in settings.json: the live test was not prepared "
                              "(its marker is written before the update), or the update lost the settings' unknown keys";
        for (const char* n : {"upd.live.label", "upd.live.files", "upd.live.kept", "upd.live.backup", "upd.live.bad_refused"})
            if (c.online || std::string(n) != "upd.live.bad_refused") adauga(n, false, t0, d);
        return r;
    }

    // the label: the running launcher, the signed installed manifest and the exe itself agree, and it is newer than before
    {
        const Ceas t;
        const update::Instalat i = update::CeEInstalat(c.loc, c.cheie);
        const int oficial = update::PotrivireOficiala(c.loc, c.shaExe, c.cheie);
        const bool ok = c.eticheta == m.dupa && m.dupa != m.inainte && i.exista && i.build == c.build && i.rev == c.rev &&
                        i.eticheta == m.dupa && oficial == 1 && update::MaiNou(c.build, c.rev, m.buildVechi, m.revVechi);
        adauga("upd.live.label", ok, t,
               "running \"" + c.eticheta + "\" (expected \"" + m.dupa + "\", before \"" + m.inainte + "\") · installed manifest: " +
                   (i.exista ? "\"" + i.eticheta + "\" " + F("%lld.%lld", static_cast<long long>(i.build), static_cast<long long>(i.rev))
                             : std::string("none")) +
                   " · the exe " +
                   (oficial == 1 ? "is the one it lists" : oficial == 0 ? "DIFFERS from the one it lists" : "has no valid signed manifest"));
    }

    // the files: every file of the signed installed manifest, with its SHA-256; nothing of the transaction left; the result shown
    {
        const Ceas t;
        const std::wstring upd = update::DosarUpdate(c.loc);
        std::vector<std::uint8_t> mb, sig;
        update::Rezultat v;
        bool ok = CitesteTot(upd + L"\\installed.json", mb, 16u << 20) && CitesteTot(upd + L"\\installed.sig", sig, 1024);
        if (ok) {
            v = update::VerificaManifest(mb, sig, c.cheie);
            ok = v.Ok();
        }
        std::string d;
        if (!ok) {
            d = "the signed installed manifest is missing or not valid" + (v.detaliu.empty() ? std::string() : ": " + v.detaliu);
        } else {
            std::size_t bune = 0;
            std::string primulRau;
            for (const update::FisierManifest& f : v.manifest.fisiere) {
                if (ShaFisier(Cale(c.loc.radacina, f.cale)) == f.sha256) ++bune;
                else if (primulRau.empty()) primulRau = f.cale;
            }
            ok = !v.manifest.fisiere.empty() && bune == v.manifest.fisiere.size();
            d = F("%zu of %zu files with the manifest's SHA-256", bune, v.manifest.fisiere.size());
            if (!primulRau.empty()) d += " (first wrong or missing: " + primulRau + ")";
        }
        const update::Resturi rt = update::ResturiTranzactie(c.loc);
        std::vector<std::wstring> resturi = rt.dosare;
        resturi.insert(resturi.end(), rt.fisiere.begin(), rt.fisiere.end());
        std::string ramase;
        for (const std::wstring& x : resturi)
            if (Exista(x)) ramase += (ramase.empty() ? "" : ", ") + json::Utf8(x.substr(x.find_last_of(L'\\') + 1));
        // the package that was just installed: the restarted launcher tidies download\ at start, whatever the update mode
        if (!FaraFisiere(update::DosarDescarcari(c.loc))) ramase += std::string(ramase.empty() ? "" : ", ") + "a file in update\\download";
        if (!ramase.empty()) {
            ok = false;
            d += " · left behind: " + ramase;
        } else {
            d += " · no transaction leftovers";
        }
        if (Exista(update::FisierRezultat(c.loc))) {
            ok = false;
            d += " · update\\result.json is still there (the restarted launcher did not show the result)";
        } else {
            d += " · result.json shown by the restarted launcher";
        }
        adauga("upd.live.files", ok, t, d);
    }

    // kept: the settings the preparation chose (none of them a default) and every test game in the library
    {
        const Ceas t;
        std::string d;
        bool ok = setariCitite && avertismente.empty();
        if (!ok) d = "settings.json was not read cleanly" + (avertismente.empty() ? std::string() : " (" + avertismente[0] + ")") + " · ";
        const bool valori = s.limba == m.limba && m.grafic == app::Cod(s.modGrafic) && m.updateuri == app::Cod(s.updateuri);
        bool dosar = false;
        for (const std::wstring& x : s.dosare)
            if (AcelasiDosar(x, json::Utf16(m.dosar))) dosar = true;
        d += F("language \"%s\", graphics %s, updates %s (expected \"%s\", %s, %s) · the games' folder %s", s.limba.c_str(),
               app::Cod(s.modGrafic), app::Cod(s.updateuri), m.limba.c_str(), m.grafic.c_str(), m.updateuri.c_str(),
               dosar ? "kept" : "MISSING");
        std::vector<std::uint8_t> b;
        std::vector<app::Joc> jocuri;
        const bool bib = CitesteTot(c.biblioteca, b, 64u << 20) &&
                         app::DinJson(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), jocuri);
        std::size_t gasite = 0;
        std::string lipsa;
        for (const std::string& j : m.jocuri) {
            const std::wstring w = json::Utf16(j);
            bool e = false;
            for (const app::Joc& x : jocuri)
                if (x.nume == w) e = true;
            if (e) ++gasite;
            else if (lipsa.empty()) lipsa = j;
        }
        d += bib ? F(" · library: %zu of %zu test games", gasite, m.jocuri.size()) : std::string(" · library.json missing or not readable");
        if (!lipsa.empty()) d += " (first missing: " + lipsa + ")";
        ok = ok && valori && dosar && bib && gasite == m.jocuri.size();
        adauga("upd.live.kept", ok, t, d);
    }

    // the rollback copy: backup\<old build>.<old rev>\AeroGame.exe is exactly the exe that was there before
    {
        const Ceas t;
        const std::wstring nume = std::to_wstring(m.buildVechi) + L"." + std::to_wstring(m.revVechi);
        const std::string sha = ShaFisier(update::DosarBackup(c.loc) + L"\\" + nume + L"\\" AERO_EXE);
        const std::string unde = "backup\\" + json::Utf8(nume) + "\\" AERO_EXE;
        adauga("upd.live.backup", sha == m.shaVechi, t,
               sha.empty() ? unde + " is missing" : sha == m.shaVechi ? unde + " is exactly the old exe" : unde + " DIFFERS from the old exe");
    }

    // the broken package: the local feed now offers a newer package whose signature is wrong; it must be refused as damaged
    // and nothing of it may stay in the download folder (the person saw the same refusal after their second "Check for updates")
    if (c.online) {
        const Ceas t;
        if (c.feed.empty()) {
            adauga("upd.live.bad_refused", false, t,
                   "no local feed: run the UpdateTest build with --update-feed http://127.0.0.1:<port>/latest-test.json");
        } else {
            update::Anulare anulare;
            update::CerereOnline o;
            o.feed = c.feed;
            o.prefix = update::OrigineLocala(json::Utf8(c.feed));
            o.httpLocal = true;
            o.descarca = true;
            o.arch = c.arch;
            o.build = c.build;
            o.rev = c.rev;
            o.loc = c.loc;
            o.cheie = c.cheie;
            o.anulare = &anulare;
            const update::RezultatOnline x = update::VerificaOnline(o);
            const bool gol = FaraFisiere(update::DosarDescarcari(c.loc));
            adauga("upd.live.bad_refused", x.stare == update::StareOnline::Deteriorat && gol, t,
                   std::string("the feed's \"") + x.eticheta + "\": " + NumeStare(x.stare) +
                       (x.detaliu.empty() ? std::string() : " (" + x.detaliu + ")") +
                       (gol ? " · nothing kept in update\\download" : " · something was LEFT in update\\download"));
        }
    }
    return r;
}

}  // namespace aero::launcher
