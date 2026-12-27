// Aero Game Launcher - see Magazine.h.
#include "app/Magazine.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "common/Json.h"

namespace aero::app::magazine {
namespace {

constexpr int kAdanc = 32;               // Steam's own files go four levels deep
constexpr std::size_t kNoduri = 100000;  // a file of kMaxFisier made only of empty pairs has more

bool LaFel(std::string_view a, std::string_view b) {
    const auto mic = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return mic(x) == mic(y); });
}

constexpr struct {
    Magazin m;
    const char* cod;
    const wchar_t* nume;
} kMagazine[] = {{Magazin::Steam, "steam", L"Steam"},     {Magazin::Gog, "gog", L"GOG"},      {Magazin::Epic, "epic", L"Epic Games"},           {Magazin::Ea, "ea", L"EA"},
                 {Magazin::Amazon, "amazon", L"Amazon Games"}, {Magazin::Itch, "itch", L"itch.io"}, {Magazin::BattleNet, "battlenet", L"Battle.net"}, {Magazin::Xbox, "xbox", L"Xbox"}};

class Vdf {
public:
    explicit Vdf(std::string_view t) : t_(t) {
        if (t_.substr(0, 3) == "\xEF\xBB\xBF") p_ = 3;
    }
    bool Grup(Nod& n, int adanc) {
        for (;;) {
            Spatii();
            if (p_ >= t_.size()) return adanc == 0;
            if (t_[p_] == '}') {
                ++p_;
                return adanc > 0;
            }
            Nod c;
            if (adanc >= kAdanc || ++noduri_ > kNoduri || !Cuvant(c.cheie)) return false;
            Spatii();
            if (p_ < t_.size() && t_[p_] == '{') {
                ++p_;
                if (!Grup(c, adanc + 1)) return false;
            } else if (!Cuvant(c.valoare)) {
                return false;
            }
            n.copii.push_back(std::move(c));
        }
    }

private:
    // spaces, "// ..." to the end of the line, and "[$WIN32]", which says for which system the pair before it is
    void Spatii() {
        while (p_ < t_.size()) {
            const char c = t_[p_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++p_;
            else if (t_.substr(p_, 2) == "//") p_ = std::min(t_.find('\n', p_), t_.size());
            else if (c == '[') p_ = std::min(t_.find_first_of("]\n", p_), t_.size() - 1) + 1;
            else return;
        }
    }
    bool Cuvant(std::string& s) {
        if (p_ >= t_.size() || t_[p_] == '{' || t_[p_] == '}') return false;
        if (t_[p_] != '"') {
            const std::size_t q = std::min(t_.find_first_of(" \t\r\n\"{}", p_), t_.size());
            s = t_.substr(p_, q - p_);
            p_ = q;
            return true;
        }
        for (++p_; p_ < t_.size(); ++p_) {
            const char c = t_[p_];
            if (c == '\0') return false;
            if (c == '"') {
                ++p_;
                return true;
            }
            if (c == '\\' && p_ + 1 < t_.size()) {
                const char d = t_[++p_];
                if (d == 'n') s += '\n';
                else if (d == 't') s += '\t';
                else {
                    if (d != '\\' && d != '"') s += '\\';  // no such sign: both are the text
                    s += d;
                }
            } else {
                s += c;
            }
        }
        return false;  // it never ends
    }
    std::string_view t_;
    std::size_t p_ = 0, noduri_ = 0;
};

// one part of a path, as Windows takes it for exactly what is written: it drops a dot or a space at the end, and "." and ".." lead somewhere else
bool Parte(std::wstring_view s) {
    return !s.empty() && s.back() != L'.' && s.back() != L' ' &&
           std::none_of(s.begin(), s.end(), [](wchar_t c) { return c < 0x20 || c == 0xFFFD || std::wstring_view(L"<>:\"/\\|?*").find(c) != std::wstring_view::npos; });
}

}  // namespace

const char* Cod(Magazin m) {
    for (const auto& x : kMagazine)
        if (x.m == m) return x.cod;
    return "";
}
Magazin DinCod(std::string_view cod) {
    for (const auto& x : kMagazine)
        if (cod == x.cod) return x.m;
    return Magazin::Niciunul;
}
const wchar_t* Nume(Magazin m) {
    for (const auto& x : kMagazine)
        if (x.m == m) return x.nume;
    return L"";
}

std::wstring AdresaPornire(Magazin m, std::string_view id) {
    const auto Doar = [](std::string_view s, bool litere) {
        return !s.empty() && s.size() <= 100 && std::all_of(s.begin(), s.end(), [&](char c) {
            return (c >= '0' && c <= '9') || (litere && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_'));
        });
    };
    if (m == Magazin::Steam) return Doar(id, false) && id.size() <= 20 ? L"steam://rungameid/" + json::Utf16(id) : std::wstring();
    if (m != Magazin::Epic) return {};
    const std::size_t a = id.find(':'), b = a == std::string_view::npos ? a : id.find(':', a + 1);
    if (b == std::string_view::npos || !Doar(id.substr(0, a), true) || !Doar(id.substr(a + 1, b - a - 1), true) || !Doar(id.substr(b + 1), true)) return {};
    return L"com.epicgames.launcher://apps/" + json::Utf16(id.substr(0, a)) + L"%3A" + json::Utf16(id.substr(a + 1, b - a - 1)) + L"%3A" + json::Utf16(id.substr(b + 1)) + L"?action=launch&silent=true";
}

bool UrlDeMagazin(std::string_view text) {
    std::string t(text.substr(0, kMaxFisier));
    if (t.rfind("\xFF\xFE", 0) == 0) {  // UTF-16: what is looked for is plain ASCII
        std::string a;
        for (std::size_t i = 2; i + 1 < t.size(); i += 2) a += t[i + 1] == 0 ? t[i] : '?';
        t = std::move(a);
    } else if (t.rfind("\xEF\xBB\xBF", 0) == 0) t.erase(0, 3);
    const auto Curat = [](std::string_view s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
        return s;
    };
    bool aici = false;  // in the section that Windows reads
    for (std::size_t i = 0; i < t.size();) {
        const std::size_t n = std::min(t.find_first_of("\r\n", i), t.size()), e = std::string_view(t).substr(i, n - i).find('='), egal = e == std::string_view::npos ? e : i + e;  // of this line only
        const std::string_view rand = Curat(std::string_view(t).substr(i, n - i));
        const std::string_view cheie = egal < n ? Curat(std::string_view(t).substr(i, egal - i)) : std::string_view(), adresa = egal < n ? Curat(std::string_view(t).substr(egal + 1, n - egal - 1)) : cheie;
        i = n + 1;
        if (!rand.empty() && rand.front() == '[') aici = LaFel(rand, "[InternetShortcut]");
        else if (aici && LaFel(cheie, "URL")) {
            for (const std::string_view p : {std::string_view("com.epicgames.launcher://apps/"), std::string_view("steam://rungameid/")})
                if (adresa.size() > p.size() && LaFel(adresa.substr(0, p.size()), p)) return true;
            return false;
        }
    }
    return false;
}

std::wstring NumeCuminte(std::wstring s) {
    while (!s.empty() && s.back() == L' ') s.pop_back();
    while (!s.empty() && s.front() == L' ') s.erase(0, 1);
    const auto rau = [](wchar_t c) { return c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xFFFD || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0x2028 || c == 0x2029; };
    return s.size() > 200 || std::any_of(s.begin(), s.end(), rau) ? std::wstring() : s;
}

std::wstring CaleInauntru(std::wstring s) {
    std::replace(s.begin(), s.end(), L'/', L'\\');
    if (s.size() > 200) return {};
    for (std::size_t p = 0; p <= s.size();) {
        const std::size_t q = std::min(s.find(L'\\', p), s.size());
        if (!Parte(std::wstring_view(s).substr(p, q - p))) return {};
        p = q + 1;
    }
    return s;
}

std::wstring CaleLocala(std::wstring s) {
    std::replace(s.begin(), s.end(), L'/', L'\\');
    while (s.size() > 3 && s.back() == L'\\') s.pop_back();
    if (s.size() < 3 || s[1] != L':' || s[2] != L'\\' || !((s[0] >= L'a' && s[0] <= L'z') || (s[0] >= L'A' && s[0] <= L'Z'))) return {};
    return s.size() == 3 || !CaleInauntru(s.substr(3)).empty() ? s : std::wstring();
}

const Nod* Nod::Cauta(std::string_view c) const {
    const auto it = std::find_if(copii.begin(), copii.end(), [&](const Nod& n) { return LaFel(n.cheie, c); });
    return it == copii.end() ? nullptr : &*it;
}

bool CitesteVdf(std::string_view text, Nod& radacina) {
    radacina = {};
    return text.size() <= kMaxFisier && Vdf(text).Grup(radacina, 0);
}

std::vector<std::wstring> BiblioteciSteam(std::string_view text) {
    std::vector<std::wstring> r;
    Nod rad;
    if (!CitesteVdf(text, rad)) return r;
    const Nod* const lista = rad.Cauta("libraryfolders");
    if (!lista) return r;
    for (const Nod& n : lista->copii) {
        if (n.cheie.empty() || n.cheie.find_first_not_of("0123456789") != std::string::npos) continue;  // "TimeNextStatsReport" and the like
        const Nod* const cale = n.copii.empty() ? &n : n.Cauta("path");
        if (std::wstring c = cale ? CaleLocala(json::Utf16(cale->valoare)) : std::wstring(); !c.empty() && r.size() < 64) r.push_back(std::move(c));
    }
    return r;
}

bool JocDinManifest(std::string_view text, JocSteam& out) {
    Nod rad;
    if (!CitesteVdf(text, rad)) return false;
    const Nod* const joc = rad.Cauta("AppState");
    const Nod *const nume = joc ? joc->Cauta("name") : nullptr, *const dosar = joc ? joc->Cauta("installdir") : nullptr;
    if (!nume || !dosar) return false;
    const Nod* const nr = joc->Cauta("appid");
    out = {NumeCuminte(json::Utf16(nume->valoare)), CaleInauntru(json::Utf16(dosar->valoare)), nr && !AdresaPornire(Magazin::Steam, nr->valoare).empty() ? nr->valoare : std::string()};
    return !out.nume.empty() && !out.dosar.empty();
}

namespace {
// a path as a person may have written it in the file: "DOSBOX\" and ".\DOSBOX" are "DOSBOX", and "." is the game's own folder
std::wstring CaleScrisa(std::wstring s) {
    std::replace(s.begin(), s.end(), L'/', L'\\');
    while (s.size() > 1 && s.back() == L'\\') s.pop_back();
    while (s.compare(0, 2, L".\\") == 0) s.erase(0, 2);
    return s == L"." ? s : CaleInauntru(s);
}
bool EExe(const std::wstring& s) { return s.size() >= 5 && LaFel(json::Utf8(s.substr(s.size() - 4)), ".exe"); }
// what starts a game, all of it or nothing: the exe without its arguments would start something else
bool Porneste(const std::string& exe, const std::wstring& argumente, const std::string& pornire, JocMagazin& out) {
    const std::wstring e = CaleScrisa(json::Utf16(exe)), d = CaleScrisa(json::Utf16(pornire));
    if (!EExe(e) || (!pornire.empty() && d.empty()) || argumente.size() > 1000 ||
        std::any_of(argumente.begin(), argumente.end(), [](wchar_t c) { return c < 0x20 || c == 0x7F || c == 0xFFFD; }))
        return false;
    out.exe = e;
    out.argumente = argumente;
    out.pornire = d;
    return true;
}
// one argument, as CommandLineToArgvW reads it back: in quotes when it has a space or a quote in it, with the backslashes before a quote doubled
std::wstring UnArgument(const std::wstring& s) {
    if (!s.empty() && s.find_first_of(L" \"") == std::wstring::npos) return s;
    std::wstring r = L"\"";
    std::size_t bare = 0;
    for (const wchar_t c : s) {
        if (c == L'\\') {
            ++bare;
            continue;
        }
        r.append(c == L'"' ? bare * 2 + 1 : bare, L'\\');
        bare = 0;
        r += c;
    }
    r.append(bare * 2, L'\\');
    return r + L"\"";
}
bool Adevarat(const json::Valoare& v, std::string_view cheie) {
    const json::Valoare* const x = v.Cauta(cheie);
    return x && x->EsteBool() && x->CaBool();
}
}  // namespace

bool JocDinGog(std::string_view text, JocMagazin& out) {
    out = {};
    json::Valoare v;
    std::string nume, al, radacina;
    if (text.size() > kMaxFisier || !json::Parseaza(text, v) || !v.Text("name", nume)) return false;
    out.nume = NumeCuminte(json::Utf16(nume));
    if (out.nume.empty()) return false;
    out.extensie = v.Text("gameId", al) && v.Text("rootGameId", radacina) && !radacina.empty() && radacina != al;
    const json::Valoare* const taskuri = v.Cauta("playTasks");
    if (!taskuri || !taskuri->EsteLista()) return true;
    // the one that is marked as the main one, else the first that starts the game
    for (const bool principal : {true, false})
        for (std::size_t i = 0; i < taskuri->Marime() && out.exe.empty(); ++i) {
            const json::Valoare& t = (*taskuri)[i];
            std::string fel, categorie, cale, arg, loc;
            if (!t.Text("type", fel) || fel != "FileTask" || !t.Text("path", cale)) continue;
            if (principal ? !Adevarat(t, "isPrimary") : !t.Text("category", categorie) || categorie != "game") continue;
            (void)t.Text("arguments", arg);
            (void)t.Text("workingDir", loc);
            Porneste(cale, json::Utf16(arg), loc, out);
        }
    return true;
}

bool JocDinItem(std::string_view text, JocEpic& out) {
    out = {};
    json::Valoare v;
    std::string nume, dosar, exe, arg, al, joc;
    if (text.size() > kMaxFisier || !json::Parseaza(text, v) || !v.Text("DisplayName", nume) || !v.Text("InstallLocation", dosar)) return false;
    if (!Adevarat(v, "bIsApplication") || Adevarat(v, "bIsIncompleteInstall")) return false;
    const auto Categoria = [&](std::string_view c) {
        const json::Valoare* const l = v.Cauta("AppCategories");
        for (std::size_t i = 0; l && l->EsteLista() && i < l->Marime(); ++i)
            if ((*l)[i].EsteText() && LaFel((*l)[i].CaText(), c)) return true;
        return false;
    };
    if (!Categoria("games") || Categoria("plugins") || Categoria("plugins/engine")) return false;
    out.nume = NumeCuminte(json::Utf16(nume));
    out.dosar = CaleLocala(json::Utf16(dosar));
    out.extensie = (v.Text("AppName", al) && v.Text("MainGameAppName", joc) && !joc.empty() && joc != al) || (Categoria("addons") && !Categoria("addons/launchable"));
    (void)v.Text("LaunchExecutable", exe);
    (void)v.Text("LaunchCommand", arg);
    Porneste(exe, json::Utf16(arg), "", out);
    if (std::string spatiu, produs; v.Text("CatalogNamespace", spatiu) && v.Text("CatalogItemId", produs))
        if (std::string id = spatiu + ":" + produs + ":" + al; !AdresaPornire(Magazin::Epic, id).empty()) out.id = std::move(id);
    return !out.nume.empty() && !out.dosar.empty();
}

void DinCatalogEpic(std::string_view text, CatalogEpic& out) {
    json::Valoare v;
    if (text.size() > kMaxCatalogEpic || !json::Parseaza(text, v)) return;
    const json::Valoare* const articole = v.Cauta("items");
    for (std::size_t i = 0; articole && articole->EsteObiect() && i < articole->Marime(); ++i) {
        const json::Valoare* const a = articole->ValoareLa(i).Cauta("item");
        if (!a || !a->EsteObiect()) continue;
        ArticolEpic x;
        if (std::string titlu; a->Text("title", titlu)) x.nume = NumeCuminte(json::Utf16(titlu));
        const json::Valoare* const c = a->Cauta("categories");
        bool jocuri = false, altceva = false;
        for (std::size_t k = 0; c && c->EsteLista() && k < c->Marime(); ++k) {  // each one a text, or an object with its path
            std::string cale;
            if ((*c)[k].EsteText()) cale = (*c)[k].CaText();
            else (void)(*c)[k].Text("path", cale);
            (LaFel(cale, "games") ? jocuri : altceva) = true;
        }
        x.joc = jocuri || !altceva;
        out.emplace(articole->Cheie(i), std::move(x));
    }
}

std::vector<JocEpic> JocuriEpicNou(std::string_view lista, const CatalogEpic& catalog) {
    std::vector<JocEpic> r;
    if (lista.size() > kMaxListaEpic) return r;
    std::map<std::string, json::Valoare> acum;  // each installation's last line
    bool antet = false;
    for (std::size_t i = 0; i < lista.size();) {
        const std::size_t n = std::min(lista.find('\n', i), lista.size());
        json::Valoare v;
        std::string id;
        const bool intreg = json::Parseaza(lista.substr(i, n - i), v) && v.EsteObiect();
        i = n + 1;
        if (!antet) {
            std::int64_t forma = 0;
            if (!intreg || !v.Intreg("version", forma) || forma != 1) return r;
            antet = true;
        } else if (intreg && v.Text("installationId", id) && !id.empty() && (acum.count(id) || acum.size() < 20000)) acum[id] = std::move(v);
    }
    for (const auto& [id, v] : acum) {
        std::string dosar, sistem, parinte, spatiu, produs, al, exe, arg;
        if (Adevarat(v, "deleted") || Adevarat(v, "isFab") || !v.Text("dir", dosar) || !v.Text("platform", sistem) || !LaFel(sistem, "Windows")) continue;
        (void)v.Text("artifactId", al);
        (void)v.Text("itemId", produs);
        if ((v.Text("parentInstallationId", parinte) && !parinte.empty()) || al.rfind("UE_", 0) == 0) continue;
        const auto articol = catalog.find(produs);
        if (articol != catalog.end() && !articol->second.joc) continue;
        JocEpic j;
        if (articol != catalog.end()) j.nume = articol->second.nume;
        j.dosar = CaleLocala(json::Utf16(dosar));
        (void)v.Text("launchExecutable", exe);
        (void)v.Text("launchCommand", arg);
        Porneste(exe, json::Utf16(arg), "", j);
        if (v.Text("namespace", spatiu))
            if (std::string nr = spatiu + ":" + produs + ":" + al; !AdresaPornire(Magazin::Epic, nr).empty()) j.id = std::move(nr);
        if (!j.dosar.empty()) r.push_back(std::move(j));
    }
    return r;
}

bool JocDinFuel(std::string_view text, JocMagazin& out) {
    out = {};
    json::Valoare v;
    std::string exe, loc;
    if (text.size() > kMaxFisier || !json::Parseaza(text, v)) return false;
    const json::Valoare* const m = v.Cauta("Main");
    if (!m || !m->Text("Command", exe)) return false;
    (void)m->Text("WorkingSubdirOverride", loc);
    std::wstring arg;
    if (const json::Valoare* const a = m->Cauta("Args"); a && !a->EsteNul()) {
        if (!a->EsteLista()) return false;
        for (std::size_t i = 0; i < a->Marime(); ++i) {  // each one is one argument, also with a space in it
            if (!(*a)[i].EsteText()) return false;
            const std::wstring x = json::Utf16((*a)[i].CaText());
            arg += (i ? L" " : L"") + UnArgument(x);
        }
    }
    return Porneste(exe, arg, loc, out);
}

const Xml* Xml::Copil(std::string_view n) const {
    const auto it = std::find_if(copii.begin(), copii.end(), [&](const Xml& x) { return x.nume == n; });
    return it == copii.end() ? nullptr : &*it;
}
std::string Xml::Atribut(std::string_view n) const {
    const auto it = std::find_if(atribute.begin(), atribute.end(), [&](const auto& x) { return x.first == n; });
    return it == atribute.end() ? std::string() : it->second;
}

namespace {
class CititorXml {
public:
    explicit CititorXml(std::string_view t) : t_(t) {
        if (t_.substr(0, 3) == "\xEF\xBB\xBF") p_ = 3;
    }
    bool Tot(Xml& r) { return DeSarit() && Element(r, 0) && DeSarit() && p_ == t_.size(); }

private:
    static bool ESpatiu(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    static bool EDeNume(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':' || (c & 0x80); }
    void Spatii() {
        while (p_ < t_.size() && ESpatiu(t_[p_])) ++p_;
    }
    bool Este(std::string_view s) const { return t_.substr(p_, s.size()) == s; }
    bool Pana(std::string_view s) {  // after the next `s`; false = there is none
        const std::size_t q = t_.find(s, p_);
        if (q == std::string_view::npos) return false;
        p_ = q + s.size();
        return true;
    }
    // what is not an element: comments and "<?...?>". "<!DOCTYPE" stays, and is no element: the file is refused
    bool DeSarit() {
        for (;;) {
            Spatii();
            const bool comentariu = Este("<!--");
            if (!comentariu && !Este("<?")) return true;
            if (!Pana(comentariu ? "-->" : "?>")) return false;
        }
    }
    bool Nume(std::string& n) {
        const std::size_t q = p_;
        while (p_ < t_.size() && EDeNume(t_[p_])) ++p_;
        n = t_.substr(q, p_ - q);
        return !n.empty();
    }
    // the text up to `capat`, which stays; the entities as what they are
    bool Text(char capat, std::string& s) {
        while (p_ < t_.size() && t_[p_] != capat) {
            if (t_[p_] == '\0' || (t_[p_] == '<' && capat != '<')) return false;
            if (t_[p_] != '&') {
                s += t_[p_++];
                continue;
            }
            const std::size_t q = t_.find(';', p_);
            if (q == std::string_view::npos || q - p_ > 10) return false;
            const std::string_view e = t_.substr(p_ + 1, q - p_ - 1);
            p_ = q + 1;
            if (e == "amp") s += '&';
            else if (e == "lt") s += '<';
            else if (e == "gt") s += '>';
            else if (e == "quot") s += '"';
            else if (e == "apos") s += '\'';
            else if (e.size() >= 2 && e[0] == '#') {
                const bool hex = e[1] == 'x';
                const std::string_view cifre = e.substr(hex ? 2 : 1);
                std::uint32_t n = 0;
                for (const char c : cifre) {
                    const int v = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                    if (v < 0 || n > 0x10FFFF) return false;
                    n = n * (hex ? 16 : 10) + static_cast<std::uint32_t>(v);
                }
                if (cifre.empty() || n == 0 || n > 0x10FFFF || (n >= 0xD800 && n <= 0xDFFF)) return false;
                s += json::Utf8(n < 0x10000 ? std::wstring(1, static_cast<wchar_t>(n)) : std::wstring{static_cast<wchar_t>(0xD7C0 + (n >> 10)), static_cast<wchar_t>(0xDC00 + (n & 0x3FF))});
            } else return false;
        }
        return p_ < t_.size();
    }
    bool Element(Xml& x, int adanc) {
        if (adanc >= kAdanc || ++noduri_ > kNoduri || !Este("<")) return false;
        ++p_;
        if (!Nume(x.nume)) return false;
        for (;;) {
            Spatii();
            if (Este("/>")) {
                p_ += 2;
                return true;
            }
            if (Este(">")) break;
            std::pair<std::string, std::string> a;
            if (++noduri_ > kNoduri || !Nume(a.first)) return false;
            Spatii();
            if (!Este("=")) return false;
            ++p_;
            Spatii();
            if (!Este("\"") && !Este("'")) return false;
            const char g = t_[p_++];
            if (!Text(g, a.second)) return false;
            ++p_;
            x.atribute.push_back(std::move(a));
        }
        ++p_;
        for (;;) {
            if (!Text('<', x.text)) return false;
            if (Este("<![CDATA[")) {
                const std::size_t q = p_ + 9;
                if (!Pana("]]>")) return false;
                x.text += t_.substr(q, p_ - 3 - q);
            } else if (Este("<!--") || Este("<?")) {
                if (!Pana(Este("<?") ? "?>" : "-->")) return false;
            } else if (Este("</")) {
                p_ += 2;
                std::string n;
                if (!Nume(n) || n != x.nume) return false;
                Spatii();
                if (!Este(">")) return false;
                ++p_;
                while (!x.text.empty() && ESpatiu(x.text.back())) x.text.pop_back();
                x.text.erase(0, std::min(x.text.find_first_not_of(" \t\r\n"), x.text.size()));
                return true;
            } else {
                x.copii.emplace_back();
                if (!Element(x.copii.back(), adanc + 1)) return false;
            }
        }
    }
    std::string_view t_;
    std::size_t p_ = 0, noduri_ = 0;
};

// of the same text in many languages, the English one, else the first that has any
std::string InEngleza(const Xml& al, std::string_view element, const char* subelement) {
    std::string prima;
    for (const Xml& x : al.copii) {
        if (x.nume != element) continue;
        const Xml* const t = subelement ? x.Copil(subelement) : &x;
        if (!t || t->text.empty()) continue;
        if (LaFel(x.Atribut("locale"), "en_US")) return t->text;
        if (prima.empty()) prima = t->text;
    }
    return prima;
}
}  // namespace

bool CitesteXml(std::string_view text, Xml& radacina) {
    radacina = {};
    return text.size() <= kMaxFisier && CititorXml(text).Tot(radacina);
}

bool JocDinEa(std::string_view text, bool windows64, JocMagazin& out) {
    out = {};
    Xml rad;
    if (!CitesteXml(text, rad)) return false;
    const Xml *const titluri = rad.Copil("gameTitles"), *const vechi = rad.Copil("metadata"), *const porniri = rad.Copil("runtime");
    std::string nume = titluri ? InEngleza(*titluri, "gameTitle", nullptr) : std::string();
    if (nume.empty() && vechi) nume = InEngleza(*vechi, "localeInfo", "title");
    out.nume = NumeCuminte(json::Utf16(nume));
    if (!porniri) return true;
    const auto Da = [](const Xml& x, const char* n) {
        const Xml* const c = x.Copil(n);
        return c && (c->text == "1" || LaFel(c->text, "true"));
    };
    for (const Xml& l : porniri->copii) {
        const Xml *const cale = l.Copil("filePath"), *const arg = l.Copil("parameters");
        if (l.nume != "launcher" || !cale || Da(l, "trial") || (!windows64 && Da(l, "requires64BitOS"))) continue;
        std::string c = cale->text;
        if (!c.empty() && c[0] == '[') {
            const std::size_t q = c.find(']');
            if (q == std::string::npos) continue;
            c.erase(0, q + 1);
            while (!c.empty() && (c[0] == '\\' || c[0] == '/')) c.erase(0, 1);
        }
        const std::wstring a = json::Utf16(arg ? arg->text : std::string());
        if (arg && !arg->text.empty() && a.empty()) continue;  // not readable: the exe without its arguments would start something else
        if (Porneste(c, a, "", out)) break;
    }
    return true;
}

bool JocDinXbox(std::string_view text, JocMagazin& out) {
    out = {};
    Xml rad;
    if (!CitesteXml(text, rad) || rad.nume != "Game") return false;
    // "ms-resource:..." is a name in a file of its own, in the person's language: not read
    if (const Xml* const v = rad.Copil("ShellVisuals"))
        if (const std::string n = v->Atribut("DefaultDisplayName"); n.compare(0, 12, "ms-resource:") != 0) out.nume = NumeCuminte(json::Utf16(n));
    if (const Xml* const l = rad.Copil("ExecutableList"))
        for (const Xml& x : l->copii) {
            const std::string fel = x.Atribut("TargetDeviceFamily");
            if (x.nume == "Executable" && !LaFel(x.Atribut("IsDevOnly"), "true") && (fel.empty() || LaFel(fel, "PC")) && Porneste(x.Atribut("Name"), L"", "", out)) break;
        }
    return true;
}

}  // namespace aero::app::magazine
