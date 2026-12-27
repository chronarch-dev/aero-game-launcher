// Aero Game Launcher - tests for the text layer (DirectWrite through our renderer): measuring, the three modes, clipped interface
// texts being recorded (ui.no_clipped_text), alignment, links, the glyph cache in the atlas, a full atlas, and that the font has
// every character of every interface text in English and Romanian. Exact pixels are not compared (the font's version differs
// between Windows builds); positions and amounts of ink are.
#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "gfx/Png.h"
#include "gfx/Raster.h"
#include "gfx/Text.h"

namespace aero::test {
namespace {

using gfx::Aliniere;
using gfx::Atlas;
using gfx::Drept;
using gfx::Font;
using gfx::Imagine;
using gfx::ListaDesen;
using gfx::ModText;
using gfx::OptiuniText;
using gfx::Rgba;

constexpr gfx::Culoare kAlb = Rgba(255, 255, 255);
constexpr gfx::Culoare kNegru = Rgba(0, 0, 0);

struct Cerneala {
    double total = 0;  // the sum of darkness, in pixels
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;  // the inked box (pixels darker than a quarter)
    bool Gol() const { return x1 < 0; }
};

// ink of dark text on a white picture, optionally only inside [ax0, ax1) x [ay0, ay1)
Cerneala Masoara(const Imagine& img, int ax0 = 0, int ay0 = 0, int ax1 = -1, int ay1 = -1) {
    if (ax1 < 0) ax1 = img.latime;
    if (ay1 < 0) ay1 = img.inaltime;
    Cerneala c;
    for (int y = ay0; y < ay1; ++y)
        for (int x = ax0; x < ax1; ++x) {
            const std::uint32_t p = img.pixeli[static_cast<std::size_t>(y) * img.latime + x];
            const int g = static_cast<int>((p >> 8) & 0xFF);
            const int d = 255 - g;
            c.total += d / 255.0;
            if (d > 64) {
                c.x0 = std::min(c.x0, x);
                c.y0 = std::min(c.y0, y);
                c.x1 = std::max(c.x1, x);
                c.y1 = std::max(c.y1, y);
            }
        }
    return c;
}

Imagine Deseneaza(gfx::Text& t, Atlas& a, int w, int h, const std::wstring& s, const Font& f, const Drept& r,
                  const OptiuniText& o = {}, gfx::Culoare c = kNegru) {
    ListaDesen l(a);
    l.Incepe(w, h, kAlb);
    t.Scrie(l, s, f, r, c, o);
    Imagine img;
    gfx::Rasterizeaza(l, a, img);
    return img;
}

void TestPornire(gfx::Text& t) {
    std::string eroare;
    AERO_CHECK(t.Porneste(&eroare));
    AERO_CHECK(t.Pornit());
    AERO_CHECK(t.Porneste(&eroare));  // a second call changes nothing
    AERO_CHECK(t.Familie() == L"Segoe UI");
    // the alphabets the launcher has now; a character the font lacks is reported
    AERO_CHECK(t.AcoperaTot(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,;:!?()[]{}<>/\\|@#%&*+-=_\"'"));
    AERO_CHECK(t.AcoperaTot(L"ăâîșțĂÂÎȘȚ…–—§·"));
    AERO_CHECK(!t.AcoperaTot(L"\x4E2D"));
    // every interface text, in both languages
    bool toate = true;
    for (int i = 0; i < static_cast<int>(i18n::Text::Numar_); ++i)
        for (i18n::Limba l : i18n::kLimbi)
            if (!t.AcoperaTot(i18n::T(static_cast<i18n::Text>(i), l))) {
                toate = false;
                std::printf("  no glyph in %ls for: %s\n", t.Familie().c_str(), i18n::Cheie(static_cast<i18n::Text>(i)));
            }
    AERO_CHECK(toate);
}

void TestMasuri(gfx::Text& t) {
    const Font f{12, false}, aldin{12, true}, mare{24, false};
    const OptiuniText o;
    const gfx::Masura a = t.Masoara(L"Aero", f, o, 10000);
    AERO_CHECK(a.latime > 15 && a.latime < 40);
    AERO_CHECK(a.inaltime >= 12 && a.inaltime <= 20);
    AERO_CHECK(a.randuri == 1 && a.incape);
    AERO_CHECK(a.latime == std::round(a.latime));  // GDI-compatible: whole pixels
    const gfx::Masura lung = t.Masoara(L"Aero Game Launcher", f, o, 10000);
    AERO_CHECK(lung.latime > a.latime * 2);
    AERO_CHECK(t.Masoara(L"Aero Game Launcher", aldin, o, 10000).latime >= lung.latime);
    AERO_CHECK(t.Masoara(L"Aero", mare, o, 10000).latime > a.latime * 1.6f);
    AERO_CHECK(!t.Masoara(L"Aero Game Launcher", f, o, 40).incape);   // a label too long for its box
    AERO_CHECK(!t.Masoara(L"Aero", f, o, 100, 6).incape);             // or too tall
    OptiuniText date;
    date.mod = ModText::Date;
    const gfx::Masura taiat = t.Masoara(L"A game with a very long name indeed", f, date, 60, 30);
    AERO_CHECK(taiat.incape && taiat.latime <= 60);  // data: cut with an ellipsis, fits
    OptiuniText par;
    par.mod = ModText::Paragraf;
    const gfx::Masura p = t.Masoara(L"Made by Nobody from Nowhere. This launcher is open source and vibe-coded.", f, par, 120);
    AERO_CHECK(p.randuri >= 3 && p.latime <= 120 && p.incape);
    AERO_CHECK(!t.Masoara(L"Made by Nobody from Nowhere. This launcher is open source and vibe-coded.", f, par, 120, 20).incape);
    const gfx::Masura gol = t.Masoara(L"", f, o, 100);
    AERO_CHECK(gol.latime == 0 && gol.incape);
}

// a paragraph does not break at the hyphen of a short ending ("PC-" at the end of a line, "uri" alone below)
void TestCratime(gfx::Text& t) {
    AERO_CHECK(gfx::CratimeFaraRupere(L"PC-uri, AI-ul, într-un, 64-bit, PC-urile, Ăla-și") ==
               L"PC‑uri, AI‑ul, într‑un, 64‑bit, PC‑urile, Ăla‑și");
    // a long ending, a dash between spaces, a hyphen at the start or the end, between digits, a doubled one: left as they are
    const std::wstring_view neatinse = L"non-breaking, a - b, -ul, x-, 3-4, PC--uri, -";
    AERO_CHECK(gfx::CratimeFaraRupere(neatinse) == neatinse);
    AERO_CHECK(gfx::CratimeFaraRupere(L"").empty());
    AERO_CHECK(t.AcoperaTot(L"\x2011"));  // Segoe UI has it (without it the launcher would leave the text as given)
    const Font f{12, false};
    const OptiuniText eticheta;
    OptiuniText par;
    par.mod = ModText::Paragraf;
    const float cuCratima = t.Masoara(L"Wwwwwwwwww PC-", f, eticheta, 10000).latime;
    const float primulCuvant = t.Masoara(L"Wwwwwwwwww", f, eticheta, 10000).latime;
    // the box takes "Wwwwwwwwww PC-" but not "Wwwwwwwwww PC-uri": the whole word goes to the second line
    const gfx::Masura m = t.Masoara(L"Wwwwwwwwww PC-uri", f, par, cuCratima + 1);
    AERO_CHECK(m.randuri == 2 && m.incape);
    AERO_CHECK(std::abs(m.latime - primulCuvant) < 0.5f && m.latime < cuCratima - 5);
    // a long ending still breaks at its hyphen when it must
    const gfx::Masura lung = t.Masoara(L"Wwwwwwwwww non-breaking", f, par, t.Masoara(L"Wwwwwwwwww non-", f, eticheta, 10000).latime + 1);
    AERO_CHECK(lung.randuri == 2 && std::abs(lung.latime - t.Masoara(L"Wwwwwwwwww non-", f, eticheta, 10000).latime) < 0.5f);
}

void TestTaiate(gfx::Text& t) {
    Atlas a;
    ListaDesen l(a);
    l.Incepe(200, 60, kAlb);
    const Font f{12, false};
    t.GolesteTaiate();
    AERO_CHECK(t.Scrie(l, L"Settings", f, {10, 10, 120, 20}, kNegru));
    AERO_CHECK(t.Taiate().empty());
    AERO_CHECK(!t.Scrie(l, L"Install update from file", f, {10, 30, 50, 20}, kNegru));
    AERO_CHECK(t.Taiate().size() == 1 && t.Taiate()[0].find(L"Install update from file") != std::wstring::npos);
    OptiuniText date;
    date.mod = ModText::Date;
    AERO_CHECK(t.Scrie(l, L"A game with a very long name indeed", f, {10, 30, 50, 20}, kNegru, date));
    AERO_CHECK(t.Taiate().size() == 1);  // data texts are never recorded
    t.GolesteTaiate();
    AERO_CHECK(t.Taiate().empty());
    // an empty text draws nothing and fits
    const std::size_t n = l.Triunghiuri();
    AERO_CHECK(t.Scrie(l, L"", f, {10, 10, 50, 20}, kNegru));
    AERO_CHECK(l.Triunghiuri() == n);
}

void TestDesen(gfx::Text& t) {
    Atlas a;
    const Font f{16, false};
    // the text lands inside its box, at its top-left; outside the box nothing is touched
    Imagine img = Deseneaza(t, a, 200, 60, L"Aero Game", f, {20, 10, 160, 30});
    const Cerneala c = Masoara(img);
    AERO_CHECK(!c.Gol());
    AERO_CHECK(c.x0 >= 20 && c.x0 <= 24 && c.y0 >= 10 && c.y0 <= 18);
    AERO_CHECK(c.x1 < 180 && c.y1 < 40);
    AERO_CHECK(c.total > 30 && c.total < 400);
    AERO_CHECK(Masoara(img, 0, 0, 18, 60).Gol() && Masoara(img, 0, 0, 200, 10).Gol());

    // drawn again: the glyphs are already in the atlas, nothing is uploaded again; the layout is reused
    const std::uint64_t v = a.Versiune();
    const std::size_t layouturi = t.LayouturiInCache();
    Imagine din = Deseneaza(t, a, 200, 60, L"Aero Game", f, {20, 10, 160, 30});
    AERO_CHECK(a.Versiune() == v);
    AERO_CHECK(t.LayouturiInCache() == layouturi);
    AERO_CHECK(gfx::Compara(img, din, 0).maxima == 0);
    // the same text moved by whole pixels is the same picture, moved
    Imagine mutat = Deseneaza(t, a, 200, 60, L"Aero Game", f, {23, 14, 160, 30});
    const Cerneala cm = Masoara(mutat);
    AERO_CHECK(cm.x0 == c.x0 + 3 && cm.y0 == c.y0 + 4 && std::fabs(cm.total - c.total) < 0.01);

    // bold has more ink; a colour tints the glyphs
    const Cerneala aldin = Masoara(Deseneaza(t, a, 200, 60, L"Aero Game", Font{16, true}, {20, 10, 160, 30}));
    AERO_CHECK(aldin.total > c.total * 1.1);
    Imagine rosu = Deseneaza(t, a, 200, 60, L"Aero Game", f, {20, 10, 160, 30}, {}, Rgba(255, 0, 0));
    bool areRosu = false, areAltceva = false;
    for (std::uint32_t p : rosu.pixeli) {
        const int r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
        if (r == 255 && g < 128 && g == b) areRosu = true;
        if (r != 255 || g != b) areAltceva = true;
    }
    AERO_CHECK(areRosu && !areAltceva);  // only shades between red and white

    // centred and right-aligned, centred vertically
    OptiuniText centru;
    centru.aliniere = Aliniere::Centru;
    centru.centruVertical = true;
    const Cerneala cc = Masoara(Deseneaza(t, a, 300, 100, L"Play", f, {0, 0, 300, 100}, centru));
    AERO_CHECK(std::fabs((cc.x0 + cc.x1) * 0.5 - 150.0) <= 2.5);
    AERO_CHECK(std::fabs((cc.y0 + cc.y1) * 0.5 - 50.0) <= 4.0);
    OptiuniText dreapta;
    dreapta.aliniere = Aliniere::Dreapta;
    const Cerneala cd = Masoara(Deseneaza(t, a, 300, 40, L"Play", f, {0, 0, 280, 40}, dreapta));
    AERO_CHECK(cd.x1 >= 274 && cd.x1 <= 281);

    // a label that does not fit is clipped to its box (2 px of room on the sides for anti-aliasing)
    t.GolesteTaiate();
    Imagine taiat = Deseneaza(t, a, 300, 40, L"Install update from file", f, {10, 5, 60, 30});
    AERO_CHECK(Masoara(taiat, 73, 0, 300, 40).Gol());
    AERO_CHECK(!Masoara(taiat).Gol());
    AERO_CHECK(t.Taiate().size() == 1);
    t.GolesteTaiate();
    // a data text is cut with an ellipsis inside its box
    OptiuniText date;
    date.mod = ModText::Date;
    Imagine nume = Deseneaza(t, a, 300, 40, L"A game with a very long name indeed", f, {10, 5, 100, 30}, date);
    AERO_CHECK(Masoara(nume, 111, 0, 300, 40).Gol());
    const Cerneala cn = Masoara(nume);
    AERO_CHECK(cn.x1 > 80);
    // it ends with the ellipsis: three dots on the baseline, so the last 6 columns have no ink in the upper half of the text
    AERO_CHECK(Masoara(nume, cn.x1 - 6, cn.y0, cn.x1 + 1, (cn.y0 + cn.y1) / 2).Gol());
    AERO_CHECK(!Masoara(nume, cn.x1 - 6, (cn.y0 + cn.y1) / 2, cn.x1 + 1, cn.y1 + 1).Gol());
    // the same check on a label that is not cut finds a letter there (the check can tell)
    const Cerneala intreg = Masoara(Deseneaza(t, a, 300, 40, L"A game with", f, {10, 5, 280, 30}, date));
    AERO_CHECK(!Masoara(Deseneaza(t, a, 300, 40, L"A game with", f, {10, 5, 280, 30}, date), intreg.x1 - 6, intreg.y0, intreg.x1 + 1,
                        (intreg.y0 + intreg.y1) / 2)
                    .Gol());

    // a path is cut in the middle and keeps its file's name. The same path in the same box: as data it ends with "…" (no
    // ink in the upper half of its last columns), as a path it ends with the capitals of GAME.EXE (ink there), and the "…" is
    // somewhere in the middle; both stay inside the box, and neither counts as a clipped interface text.
    const std::wstring cale = L"D:\\Games\\A folder with a rather long name\\Binaries\\Win64\\GAME.EXE";
    OptiuniText optCale;
    optCale.mod = ModText::Cale;
    const Imagine caDate = Deseneaza(t, a, 300, 40, cale, f, {10, 5, 160, 30}, date);
    const Imagine caCale = Deseneaza(t, a, 300, 40, cale, f, {10, 5, 160, 30}, optCale);
    const Cerneala inkDate = Masoara(caDate), inkCale = Masoara(caCale);
    AERO_CHECK(!inkDate.Gol() && !inkCale.Gol() && Masoara(caDate, 171, 0, 300, 40).Gol() && Masoara(caCale, 171, 0, 300, 40).Gol());
    AERO_CHECK(Masoara(caDate, inkDate.x1 - 6, inkDate.y0, inkDate.x1 + 1, (inkDate.y0 + inkDate.y1) / 2).Gol());
    AERO_CHECK(!Masoara(caCale, inkCale.x1 - 6, inkCale.y0, inkCale.x1 + 1, (inkCale.y0 + inkCale.y1) / 2).Gol());
    t.GolesteTaiate();
    ListaDesen lc(a);
    lc.Incepe(300, 40, kAlb);
    AERO_CHECK(t.Scrie(lc, cale, f, {10, 5, 160, 30}, kNegru, optCale) && t.Taiate().empty());
    AERO_CHECK(t.Masoara(cale, f, optCale, 160, 30).incape);
}

void TestLegaturi(gfx::Text& t) {
    Atlas a;
    ListaDesen l(a);
    l.Incepe(300, 120, kAlb);
    const std::wstring s = L"Made by Nobody. More on the Transparency page of the site.";
    const auto pozNume = static_cast<std::uint32_t>(s.find(L"Nobody"));
    const auto pozLeg = static_cast<std::uint32_t>(s.find(L"Transparency"));
    std::vector<gfx::Stil> stiluri = {{pozNume, 6, true, false}, {pozLeg, 12, false, true}};
    std::vector<gfx::ZonaLegatura> zone;
    OptiuniText o;
    o.mod = ModText::Paragraf;
    o.stiluri = &stiluri;
    o.culoareLegatura = Rgba(0, 0, 255);
    o.zoneLegaturi = &zone;
    AERO_CHECK(t.Scrie(l, s, Font{14, false}, {10, 10, 200, 100}, kNegru, o));
    AERO_CHECK(!zone.empty());
    bool inauntru = true;
    for (const gfx::ZonaLegatura& z : zone) {
        if (z.stil != 1) inauntru = false;
        if (z.r.x < 10 || z.r.y < 10 || z.r.Dreapta() > 210.5f || z.r.Jos() > 110.5f || z.r.w < 5 || z.r.h < 10) inauntru = false;
    }
    AERO_CHECK(inauntru);
    Imagine img;
    gfx::Rasterizeaza(l, a, img);
    // the link is blue and underlined: a full blue row under it
    bool albastru = false, subliniat = false;
    for (const gfx::ZonaLegatura& z : zone) {
        for (int y = static_cast<int>(z.r.y); y < static_cast<int>(z.r.Jos()) + 3 && y < img.inaltime; ++y) {
            int plini = 0;
            for (int x = static_cast<int>(z.r.x) + 1; x < static_cast<int>(z.r.Dreapta()) - 1; ++x) {
                const std::uint32_t p = img.pixeli[static_cast<std::size_t>(y) * img.latime + x];
                if ((p & 0xFF) > 200 && ((p >> 16) & 0xFF) < 60) {
                    albastru = true;
                    ++plini;
                }
            }
            if (plini >= static_cast<int>(z.r.w) - 3) subliniat = true;
        }
    }
    AERO_CHECK(albastru);
    AERO_CHECK(subliniat);
    // no link styles: no zones; the list is emptied on every call
    OptiuniText fara;
    fara.zoneLegaturi = &zone;
    t.Scrie(l, L"Plain", Font{14, false}, {10, 10, 200, 20}, kNegru, fara);
    AERO_CHECK(zone.empty());
}

void TestAtlasPlin(gfx::Text& t) {
    Atlas a;
    gfx::RegiuneAtlas r;
    while (a.Aloca(200, 200, r)) {
    }
    while (a.Aloca(20, 20, r)) {
    }
    t.ResetAtlasPlin();
    ListaDesen l(a);
    l.Incepe(200, 40, kAlb);
    t.Scrie(l, L"Wxyz", Font{30, false}, {0, 0, 200, 40}, kNegru);
    AERO_CHECK(t.AtlasPlin());
    // emptied and drawn again: everything fits
    a.Goleste();
    t.ResetAtlasPlin();
    Imagine img = Deseneaza(t, a, 200, 40, L"Wxyz", Font{30, false}, {0, 0, 200, 40});
    AERO_CHECK(!t.AtlasPlin());
    AERO_CHECK(!Masoara(img).Gol());
}

void TestLimba(gfx::Text& t) {
    t.Masoara(L"x", Font{}, {}, 100);
    AERO_CHECK(t.LayouturiInCache() > 0);
    t.SeteazaLimba(L"ro-RO");
    AERO_CHECK(t.LayouturiInCache() == 0);  // another language: laid out again
    const gfx::Masura m = t.Masoara(L"Instalare actualizare din fișier", Font{}, {}, 10000);
    AERO_CHECK(m.latime > 100 && m.incape);
    t.SeteazaLimba(L"");  // ignored
    t.SeteazaLimba(L"en-US");
}

// A sample for the eyes (not compared): out\<Platform>\Release\mostre_gfx\text.png, next to AeroTests.exe. Light glass and a
// dark background, the sizes of 100/125/150/200%, English and Romanian, bold, a link, a cut data text.
void ScrieMostra(gfx::Text& t) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring dosar(buf, n);
    dosar = dosar.substr(0, dosar.find_last_of(L'\\')) + L"\\mostre_gfx";
    fs::PermiteDosar(dosar);
    std::string eroare;
    fs::CreeazaDosare(dosar, &eroare);  // if not, the sample is not written, and the check at the end says so
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Atlas a;
    ListaDesen l(a);
    l.Incepe(760, 420, Rgba(32, 40, 52));
    l.Degrade({10, 10, 370, 400}, Rgba(222, 234, 246), Rgba(196, 214, 234), 8);
    l.Contur({10, 10, 370, 400}, 8, 1, Rgba(120, 150, 190));
    const float marimi[4] = {12, 15, 18, 24};
    float y = 20;
    for (float m : marimi) {
        t.Scrie(l, L"Aero Game Launcher · Install update from file", Font{m, false}, {20, y, 355, m * 1.6f}, Rgba(20, 30, 45));
        y += m * 1.5f;
        t.Scrie(l, L"Instalare actualizare din fișier · Setări · Joacă", Font{m, true}, {20, y, 355, m * 1.6f}, Rgba(20, 30, 45));
        y += m * 1.7f;
    }
    const std::wstring despre = L"Made by Nobody from Nowhere. More on the Transparency page.";
    std::vector<gfx::Stil> st = {{static_cast<std::uint32_t>(despre.find(L"Nobody")), 6, true, false},
                                 {static_cast<std::uint32_t>(despre.find(L"Transparency")), 12, false, true}};
    OptiuniText par;
    par.mod = ModText::Paragraf;
    par.stiluri = &st;
    par.culoareLegatura = Rgba(0, 90, 200);
    t.Scrie(l, despre, Font{13, false}, {20, y, 340, 60}, Rgba(20, 30, 45), par);
    y = 20;
    for (float m : marimi) {
        t.Scrie(l, L"Aero Game Launcher · Version card", Font{m, false}, {395, y, 355, m * 1.6f}, Rgba(235, 240, 248));
        y += m * 1.5f;
        t.Scrie(l, L"Fișa versiunii · ă â î ș ț Ă Â Î Ș Ț", Font{m, true}, {395, y, 355, m * 1.6f}, Rgba(235, 240, 248));
        y += m * 1.7f;
    }
    OptiuniText date;
    date.mod = ModText::Date;
    t.Scrie(l, L"A game with a very long name that does not fit its tile", Font{13, false}, {395, y, 200, 20}, Rgba(235, 240, 248), date);
    Imagine img;
    gfx::Rasterizeaza(l, a, img);
    std::vector<std::uint8_t> png;
    AERO_CHECK(gfx::CodificaPng(img, png, &eroare) && fs::ScrieFisier(dosar + L"\\text.png", png.data(), png.size(), &eroare));  // else an old one would be looked at
    if (SUCCEEDED(com)) CoUninitialize();
    t.GolesteTaiate();
}

}  // namespace

void TestText() {
    gfx::Text t;
    AERO_CHECK(!t.Pornit());
    AERO_CHECK(t.Masoara(L"x", Font{}, {}, 100).incape == false);  // not started: nothing measured, nothing claimed to fit
    TestPornire(t);
    AERO_CHECK(t.Pornit());
    if (!t.Pornit()) return;
    TestMasuri(t);
    TestCratime(t);
    TestTaiate(t);
    TestDesen(t);
    TestLegaturi(t);
    TestAtlasPlin(t);
    TestLimba(t);
    ScrieMostra(t);
}

}  // namespace aero::test
