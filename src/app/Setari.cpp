// Aero Game Launcher - see Setari.h.
#include "app/Setari.h"

#include <windows.h>

#include <algorithm>

#include "common/Fs.h"
#include "common/I18n.h"

namespace aero::app {
namespace {

constexpr std::size_t kMaxFisier = 1024 * 1024;
constexpr std::size_t kMaxDosare = 500;
// The person has chosen something about updates, and it can no longer be read: only told about them, until they choose again. Somebody who had turned them off
// does not find a download
constexpr ModUpdate kUpdateuriNestiute = ModUpdate::Notifica;
constexpr const char* kCunoscute[] = {"v", "language", "graphics", "updates", "channel", "folders", "excluded", "through_store", "window"};
constexpr std::size_t kMaxPrinMagazin = 5000;

bool Cunoscuta(const std::string& k) {
    for (const char* c : kCunoscute)
        if (k == c) return true;
    return false;
}

void Avert(std::vector<std::string>* a, const std::string& m) {
    if (a) a->push_back(m);
}

std::vector<std::wstring>::iterator Cauta(std::vector<std::wstring>& v, const std::wstring& cale) {
    return std::find_if(v.begin(), v.end(), [&](const std::wstring& x) { return CompareStringOrdinal(x.c_str(), -1, cale.c_str(), -1, TRUE) == CSTR_EQUAL; });
}

// a list of folders: each once, only paths that can be used
void Dosare(const json::Valoare& v, const char* cheie, std::vector<std::wstring>& out, std::vector<std::string>* av) {
    const json::Valoare* p = v.Cauta(cheie);
    if (!p) return;
    if (!p->EsteLista()) Avert(av, std::string("settings: ") + cheie);
    for (std::size_t i = 0; p->EsteLista() && i < p->Marime() && out.size() < kMaxDosare; ++i) {
        const json::Valoare& d = (*p)[i];
        const std::wstring cale = d.EsteText() ? fs::CaleCompleta(json::Utf16(d.CaText())) : L"";
        if (cale.empty()) Avert(av, "settings: a folder that is not a usable path");
        else if (Cauta(out, cale) == out.end()) out.push_back(cale);
    }
}

}  // namespace

bool AdaugaDosar(Setari& s, const std::wstring& cale) {
    if (const auto e = Cauta(s.excluse, cale); e != s.excluse.end()) s.excluse.erase(e);
    if (Cauta(s.dosare, cale) != s.dosare.end()) return false;
    s.dosare.push_back(cale);
    return true;
}

bool EliminaDosar(Setari& s, std::size_t index) {
    if (index >= s.dosare.size()) return false;
    if (Cauta(s.excluse, s.dosare[index]) == s.excluse.end()) s.excluse.push_back(s.dosare[index]);
    if (s.excluse.size() > kMaxDosare) s.excluse.erase(s.excluse.begin());  // the oldest
    s.dosare.erase(s.dosare.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool ScoateReadaugate(Setari& s, const CaiReale& cai) {
    const auto EPus = [&](const std::wstring& scos) {
        return std::any_of(s.dosare.begin(), s.dosare.end(), [&](const std::wstring& d) { return cai.Aceeasi(d, scos); });
    };
    const auto deAici = std::remove_if(s.excluse.begin(), s.excluse.end(), EPus);
    const bool erau = deAici != s.excluse.end();
    s.excluse.erase(deAici, s.excluse.end());
    return erau;
}

void SchimbaPrinMagazin(Setari& s, const std::string& cheie) {
    if (cheie.empty()) return;
    std::vector<std::string>& v = s.prinMagazin;
    if (const auto e = std::find(v.begin(), v.end(), cheie); e != v.end()) v.erase(e);
    else v.push_back(cheie);
    if (v.size() > kMaxPrinMagazin) v.erase(v.begin());  // the oldest
}

const char* Cod(ModGrafic m) {
    for (const NumeMod& x : kModuriGrafice)
        if (x.mod == m) return x.cod;
    return "auto";
}
bool DinCod(std::string_view cod, ModGrafic& m) {
    for (const NumeMod& x : kModuriGrafice)
        if (cod == x.cod) {
            m = x.mod;
            return true;
        }
    return false;
}
std::vector<NumeMod> NiveluriGrafice() {
    std::vector<NumeMod> r;
    for (const NumeMod& x : kModuriGrafice)
        if (x.mod != ModGrafic::Auto) r.push_back(x);
    return r;
}
const char* Cod(ModUpdate m) { return m == ModUpdate::Notifica ? "notify" : m == ModUpdate::Oprit ? "off" : "auto"; }
const char* Cod(Canal c) { return c == Canal::Beta ? "beta" : c == Canal::Alpha ? "alpha" : "stable"; }

Setari DinJson(std::string_view text, std::vector<std::string>* av) {
    Setari s;
    json::Valoare v;
    std::string eroare;
    if (!json::Parseaza(text, v, &eroare) || !v.EsteObiect()) {
        s.updateuri = kUpdateuriNestiute;
        Avert(av, "settings: not a JSON object (" + eroare + "), defaults used");
        return s;
    }
    std::string t;
    if (const json::Valoare* p = v.Cauta("language")) {
        // "" = the one Windows shows, or one of the launcher's own
        const bool buna = p->EsteText() && (p->CaText().empty() || std::any_of(std::begin(i18n::kLimbi), std::end(i18n::kLimbi), [&](i18n::Limba l) { return p->CaText() == i18n::Cod(l); }));
        if (buna) s.limba = p->CaText();
        else Avert(av, "settings: language");
    }
    if (const json::Valoare* p = v.Cauta("graphics"); p && !DinCod(p->EsteText() ? p->CaText() : "", s.modGrafic)) Avert(av, "settings: graphics");
    if (const json::Valoare* p = v.Cauta("updates")) {
        t = p->EsteText() ? p->CaText() : "";
        if (t == "auto") s.updateuri = ModUpdate::Automat;
        else if (t == "notify") s.updateuri = ModUpdate::Notifica;
        else if (t == "off") s.updateuri = ModUpdate::Oprit;
        else {
            s.updateuri = kUpdateuriNestiute;
            Avert(av, "settings: updates");
        }
    }
    if (const json::Valoare* p = v.Cauta("channel")) {
        t = p->EsteText() ? p->CaText() : "";
        if (t == "stable") s.canal = Canal::Stabil;
        else if (t == "beta") s.canal = Canal::Beta;
        else if (t == "alpha") s.canal = Canal::Alpha;
        else Avert(av, "settings: channel");
    }
    Dosare(v, "folders", s.dosare, av);
    Dosare(v, "excluded", s.excluse, av);
    if (const json::Valoare* p = v.Cauta("through_store")) {
        bool bun = p->EsteLista();
        for (std::size_t i = 0; p->EsteLista() && i < p->Marime() && s.prinMagazin.size() < kMaxPrinMagazin; ++i) {
            const json::Valoare& c = (*p)[i];
            const bool cheie = c.EsteText() && !c.CaText().empty() && c.CaText().size() <= 400;
            bun = bun && cheie;
            if (cheie && std::find(s.prinMagazin.begin(), s.prinMagazin.end(), c.CaText()) == s.prinMagazin.end()) s.prinMagazin.push_back(c.CaText());
        }
        if (!bun) Avert(av, "settings: through_store");
    }
    if (const json::Valoare* p = v.Cauta("window"); p && p->EsteObiect()) {
        std::int64_t x = 0, y = 0, w = 0, h = 0;
        const json::Valoare* m = p->Cauta("maximized");
        if (p->Intreg("x", x) && p->Intreg("y", y) && p->Intreg("w", w) && p->Intreg("h", h) && w >= 200 && h >= 200 && w <= 32768 &&
            h <= 32768 && x > -32768 && y > -32768 && x < 32768 && y < 32768) {
            s.fereastra.x = static_cast<int>(x);
            s.fereastra.y = static_cast<int>(y);
            s.fereastra.w = static_cast<int>(w);
            s.fereastra.h = static_cast<int>(h);
            s.fereastra.maximizata = m && m->EsteBool() && m->CaBool();
            std::int64_t dpi = 0;
            if (p->Intreg("dpi", dpi) && dpi >= 48 && dpi <= 960) s.fereastra.dpi = static_cast<int>(dpi);
        } else {
            Avert(av, "settings: window");
        }
    }
    for (std::size_t i = 0; i < v.Marime(); ++i)
        if (!Cunoscuta(v.Cheie(i))) s.necunoscute.Pune(v.Cheie(i), v.ValoareLa(i));
    return s;
}

std::string InJson(const Setari& s) {
    json::Valoare v = json::Valoare::Obiect();
    v.Pune("v", json::Valoare::Intreg(1));
    v.Pune("language", json::Valoare::Text(s.limba));
    v.Pune("graphics", json::Valoare::Text(Cod(s.modGrafic)));
    v.Pune("updates", json::Valoare::Text(Cod(s.updateuri)));
    v.Pune("channel", json::Valoare::Text(Cod(s.canal)));
    json::Valoare d = json::Valoare::Lista();
    for (const std::wstring& x : s.dosare) d.Adauga(json::Valoare::Text(json::Utf8(x)));
    v.Pune("folders", std::move(d));
    if (!s.excluse.empty()) {
        json::Valoare x = json::Valoare::Lista();
        for (const std::wstring& c : s.excluse) x.Adauga(json::Valoare::Text(json::Utf8(c)));
        v.Pune("excluded", std::move(x));
    }
    if (!s.prinMagazin.empty()) {
        json::Valoare x = json::Valoare::Lista();
        for (const std::string& c : s.prinMagazin) x.Adauga(json::Valoare::Text(c));
        v.Pune("through_store", std::move(x));
    }
    if (s.fereastra.w > 0 && s.fereastra.h > 0) {
        json::Valoare f = json::Valoare::Obiect();
        f.Pune("x", json::Valoare::Intreg(s.fereastra.x));
        f.Pune("y", json::Valoare::Intreg(s.fereastra.y));
        f.Pune("w", json::Valoare::Intreg(s.fereastra.w));
        f.Pune("h", json::Valoare::Intreg(s.fereastra.h));
        f.Pune("maximized", json::Valoare::Bool(s.fereastra.maximizata));
        if (s.fereastra.dpi > 0) f.Pune("dpi", json::Valoare::Intreg(s.fereastra.dpi));
        v.Pune("window", std::move(f));
    }
    for (std::size_t i = 0; i < s.necunoscute.Marime(); ++i)
        if (!Cunoscuta(s.necunoscute.Cheie(i))) v.Pune(s.necunoscute.Cheie(i), s.necunoscute.ValoareLa(i));
    return json::Scrie(v, true) + "\n";
}

StareSetari Incarca(const std::wstring& fisier, Setari& out, std::vector<std::string>* av, std::string* eroare) {
    out = Setari{};
    std::string e;
    const auto Necitite = [&] {
        Avert(av, "settings: cannot read (" + e + "), defaults used");
        if (eroare) *eroare = e;
        out = Setari{};
        out.necitite = true;
        out.updateuri = ModUpdate::Oprit;  // they may have turned the internet off: nothing goes there until that is known
        return StareSetari::Necitite;
    };
    if (GetFileAttributesW(fisier.c_str()) == INVALID_FILE_ATTRIBUTES) {
        const DWORD de = GetLastError();
        if (de == ERROR_FILE_NOT_FOUND || de == ERROR_PATH_NOT_FOUND) return StareSetari::Citite;  // first start: the defaults
        e = "cannot open the file (error " + std::to_string(de) + ")";
        return Necitite();
    }
    std::vector<std::uint8_t> date;
    if (!fs::CitesteFisier(fisier, date, kMaxFisier, &e)) return Necitite();
    std::vector<std::string> a;
    out = DinJson(std::string_view(reinterpret_cast<const char*>(date.data()), date.size()), &a);
    if (av) av->insert(av->end(), a.begin(), a.end());
    if (a.empty() || a.front().rfind("settings: not a JSON object", 0) != 0) return StareSetari::Citite;
    // a file that is not JSON at all is kept aside before it is overwritten with the defaults; when that cannot be done, it is not overwritten
    return fs::ScrieFisier(fisier + L".damaged", date.data(), date.size(), &e) ? StareSetari::Deteriorate : Necitite();
}

bool Salveaza(const std::wstring& fisier, const Setari& s, std::string* eroare) {
    if (s.necitite) return true;
    const std::string t = InJson(s);
    return fs::ScrieFisier(fisier, t.data(), t.size(), eroare);
}

}  // namespace aero::app
