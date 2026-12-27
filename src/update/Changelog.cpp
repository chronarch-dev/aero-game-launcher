// Aero Game Launcher - see Changelog.h.
#include "update/Changelog.h"

#include "common/Json.h"

namespace aero::update {
namespace {

constexpr std::size_t kSectiuni = 64, kRanduri = 400, kLungime = 2000;

// cut at kLungime bytes without splitting a UTF-8 character
std::string Scurt(const std::string& s) {
    if (s.size() <= kLungime) return s;
    std::size_t n = kLungime;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    return s.substr(0, n) + "\xE2\x80\xA6";  // "…"
}

// one "sections" list, read into out: empty lines and sections left out, the limits; false = not that shape
bool Sectiuni(const aero::json::Valoare& sec, std::vector<SectiuneChangelog>& out) {
    out.clear();
    if (!sec.EsteLista()) return false;
    std::size_t total = 0;
    for (std::size_t i = 0; i < sec.Marime() && out.size() < kSectiuni && total < kRanduri; ++i) {
        const aero::json::Valoare& x = sec[i];
        const aero::json::Valoare* linii = x.Cauta("lines");
        SectiuneChangelog sc;
        if (!x.EsteObiect() || !x.Text("title", sc.titlu) || linii == nullptr || !linii->EsteLista()) return false;
        sc.titlu = Scurt(sc.titlu);
        for (std::size_t k = 0; k < linii->Marime() && total < kRanduri; ++k) {
            const aero::json::Valoare& r = (*linii)[k];
            if (!r.EsteText()) return false;
            if (r.CaText().empty()) continue;
            sc.randuri.push_back(Scurt(r.CaText()));
            ++total;
        }
        if (!sc.randuri.empty()) out.push_back(std::move(sc));
    }
    return true;
}

// a translation has the English shape, place by place (the changelog rule: the same sections, in the same order, the same number of
// lines): as many sections, as many lines in each, a title that is not empty, and a line that is empty exactly where the English
// one is. Checked on the whole list, past the window's limits too, so the two are cut at the same place.
bool AceeasiForma(const aero::json::Valoare& en, const aero::json::Valoare& tr) {
    if (!en.EsteLista() || !tr.EsteLista() || en.Marime() != tr.Marime()) return false;
    for (std::size_t i = 0; i < en.Marime(); ++i) {
        const aero::json::Valoare* la = en[i].Cauta("lines");
        const aero::json::Valoare* lb = tr[i].Cauta("lines");
        std::string titlu;
        if (la == nullptr || lb == nullptr || !la->EsteLista() || !lb->EsteLista() || la->Marime() != lb->Marime()) return false;
        if (!tr[i].Text("title", titlu) || titlu.empty()) return false;
        for (std::size_t k = 0; k < la->Marime(); ++k) {
            const aero::json::Valoare& a = (*la)[k];
            const aero::json::Valoare& b = (*lb)[k];
            if (!a.EsteText() || !b.EsteText() || a.CaText().empty() != b.CaText().empty()) return false;
        }
    }
    return true;
}

}  // namespace

bool CitesteChangelog(std::string_view json, Changelog& out, std::string_view limba) {
    out = {};
    aero::json::Valoare v;
    if (!aero::json::Parseaza(json, v) || !v.EsteObiect()) return false;
    std::string s;
    if (v.Text("label", s)) out.eticheta = Scurt(s);
    if (v.Text("type", s)) out.tip = Scurt(s);
    if (v.Text("note", s)) out.nota = Scurt(s);
    if (v.Text("tag", s)) out.tag = Scurt(s);
    const aero::json::Valoare* sec = v.Cauta("sections");
    if (sec == nullptr) return true;  // an empty changelog ("{}": a package without one)
    if (!Sectiuni(*sec, out.sectiuni)) {
        out.sectiuni.clear();  // not that shape: the window shows no list (not half of one)
        return false;
    }
    // the launcher's language, from "i18n"; English is the base text and needs nothing more
    if (limba.empty() || limba == "en") return true;
    const aero::json::Valoare* toate = v.Cauta("i18n");
    const aero::json::Valoare* t = toate == nullptr ? nullptr : toate->Cauta(limba);
    const aero::json::Valoare* ts = t == nullptr ? nullptr : t->Cauta("sections");
    if (ts == nullptr || !AceeasiForma(*sec, *ts)) return true;
    std::string nota;
    if (!out.nota.empty() && (!t->Text("note", nota) || nota.empty())) return true;
    std::vector<SectiuneChangelog> tradus;
    if (!Sectiuni(*ts, tradus) || tradus.size() != out.sectiuni.size()) return true;
    for (std::size_t i = 0; i < tradus.size(); ++i)
        if (tradus[i].randuri.size() != out.sectiuni[i].randuri.size()) return true;
    out.sectiuni = std::move(tradus);
    if (!out.nota.empty()) out.nota = Scurt(nota);
    out.limba = std::string(limba);
    return true;
}

}  // namespace aero::update
