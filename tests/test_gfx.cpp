// Aero Game Launcher - tests for the graphics core: the draw list, the atlas, the software rasterizer (the reference picture of
// the selftest's `gfx` check, so its rules are tested pixel by pixel) and PNG through WIC.
#include <windows.h>
#include <objbase.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "Test.h"
#include "gfx/Atlas.h"
#include "gfx/Desen.h"
#include "gfx/Png.h"
#include "gfx/Raster.h"

namespace aero::test {
namespace {

using namespace aero::gfx;

constexpr Culoare kNegru = Rgba(0, 0, 0);
constexpr Culoare kRosu = Rgba(255, 0, 0);

std::uint32_t Px(const Imagine& img, int x, int y) { return img.pixeli[static_cast<std::size_t>(y) * img.latime + x]; }

// every pixel of [x0, x1) x [y0, y1) has exactly this value
bool Toti(const Imagine& img, int x0, int y0, int x1, int y1, std::uint32_t v) {
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (Px(img, x, y) != v) return false;
    return true;
}

// the sum of one channel over the picture, in pixels (255 = one whole pixel)
double Acoperire(const Imagine& img, int canal) {
    double s = 0;
    for (std::uint32_t p : img.pixeli) s += static_cast<double>((p >> (8 * canal)) & 0xFF) / 255.0;
    return s;
}

Imagine Oglinda(const Imagine& img, bool orizontal) {
    Imagine o;
    o.Redimensioneaza(img.latime, img.inaltime);
    for (int y = 0; y < img.inaltime; ++y)
        for (int x = 0; x < img.latime; ++x) {
            const int sx = orizontal ? img.latime - 1 - x : x, sy = orizontal ? y : img.inaltime - 1 - y;
            o.pixeli[static_cast<std::size_t>(y) * o.latime + x] = Px(img, sx, sy);
        }
    return o;
}

void TestCulori() {
    AERO_CHECK(Rgba(255, 0, 0) == 0xFFFF0000u);
    AERO_CHECK(Rgba(255, 255, 255, 128) == 0x80808080u);
    AERO_CHECK(Rgba(10, 20, 30, 0) == 0u);
    AERO_CHECK(Opacitate(0xFFFFFFFFu, 0.5f) == 0x80808080u);
    AERO_CHECK(Opacitate(0xFFFFFFFFu, 2.0f) == 0xFFFFFFFFu);
    AERO_CHECK(Opacitate(0xFFFFFFFFu, -1.0f) == 0u);
    AERO_CHECK(Amesteca(0u, 0xFFFFFFFFu, 0.5f) == 0x80808080u);
    AERO_CHECK(Amesteca(kRosu, kNegru, 0.0f) == kRosu);
    AERO_CHECK(Amesteca(kRosu, kNegru, 1.0f) == kNegru);
}

void TestAtlas() {
    Atlas a;
    AERO_CHECK(a.Goliri() == 0);
    AERO_CHECK(a.Pixeli()[0] == 0xFFFFFFFFu && a.Pixeli()[3 * Atlas::kLatura + 3] == 0xFFFFFFFFu);  // the white block
    AERO_CHECK(a.Pixeli()[4] == 0u);
    // the white texel the plain shapes sample is inside the block
    AERO_CHECK(static_cast<int>(a.UAlb() * Atlas::kLatura) >= 1 && static_cast<int>(a.UAlb() * Atlas::kLatura) <= 2);

    RegiuneAtlas r;
    AERO_CHECK(a.Aloca(0, 5, r) && r.w == 0 && r.h == 0);  // a space: nothing stored
    AERO_CHECK(!a.Aloca(Atlas::kLatura - 1, 1, r));        // larger than the atlas allows
    AERO_CHECK(!a.Aloca(1, Atlas::kLatura - 1, r));

    // regions never overlap each other or the white block, and stay inside the atlas
    std::vector<RegiuneAtlas> toate;
    const std::uint64_t v0 = a.Versiune();
    for (int i = 0; i < 4000; ++i) {
        const int w = 3 + (i * 7) % 29, h = 5 + (i * 11) % 23;
        if (!a.Aloca(w, h, r)) break;
        toate.push_back(r);
    }
    AERO_CHECK(toate.size() > 500);
    bool inauntru = true, suprapus = false, peAlb = false;
    for (std::size_t i = 0; i < toate.size(); ++i) {
        const RegiuneAtlas& p = toate[i];
        if (p.x < 0 || p.y < 0 || p.x + p.w > Atlas::kLatura || p.y + p.h > Atlas::kLatura) inauntru = false;
        if (p.x < 4 && p.y < 4) peAlb = true;
        for (std::size_t j = i + 1; j < toate.size() && !suprapus; ++j) {
            const RegiuneAtlas& q = toate[j];
            if (p.x < q.x + q.w && q.x < p.x + p.w && p.y < q.y + q.h && q.y < p.y + p.h) suprapus = true;
        }
    }
    AERO_CHECK(inauntru);
    AERO_CHECK(!suprapus);
    AERO_CHECK(!peAlb);
    AERO_CHECK(a.Versiune() == v0);  // allocating alone does not change the texture

    // full: a big region no longer fits, but the refusal wastes nothing (a small one still fits on the current shelf)
    RegiuneAtlas ultima = toate.back();
    AERO_CHECK(!a.Aloca(500, 500, r));
    if (ultima.x + ultima.w + 3 < Atlas::kLatura) AERO_CHECK(a.Aloca(1, 1, r) && r.y == ultima.y);
    // emptying makes room again and changes the version
    a.Glife()[42] = toate[0];
    a.Goleste();
    AERO_CHECK(a.Goliri() == 1);
    AERO_CHECK(a.Versiune() != v0);
    AERO_CHECK(a.Glife().empty());
    AERO_CHECK(a.Aloca(500, 500, r) && r.w == 500 && !(r.x < 4 && r.y < 4));

    // writing: the pixels land where the region says, the version changes
    const std::uint32_t pix[6] = {1, 2, 3, 4, 5, 6};
    RegiuneAtlas mic;
    AERO_CHECK(a.Aloca(3, 2, mic));
    const std::uint64_t v1 = a.Versiune();
    a.Scrie(mic, pix, 3);
    AERO_CHECK(a.Versiune() != v1);
    AERO_CHECK(a.Pixeli()[static_cast<std::size_t>(mic.y) * Atlas::kLatura + mic.x] == 1u);
    AERO_CHECK(a.Pixeli()[static_cast<std::size_t>(mic.y + 1) * Atlas::kLatura + mic.x + 2] == 6u);
    RegiuneAtlas afara{Atlas::kLatura - 1, 0, 3, 2, 0, 0};  // outside: ignored, no crash
    a.Scrie(afara, pix, 3);
    AERO_CHECK(a.Pixeli()[Atlas::kLatura - 1] == 0u);
}

// a rectangle on whole pixels is crisp: exactly its pixels, the full colour, nothing outside
void TestDreptunghi() {
    Atlas a;
    ListaDesen l(a);
    l.Incepe(32, 24, kNegru);
    l.Dreptunghi({4, 4, 10, 8}, kRosu);
    Imagine img;
    Rasterizeaza(l, a, img);
    AERO_CHECK(img.latime == 32 && img.inaltime == 24);
    AERO_CHECK(Toti(img, 4, 4, 14, 12, kRosu));
    AERO_CHECK(Toti(img, 0, 0, 32, 4, kNegru));
    AERO_CHECK(Toti(img, 0, 12, 32, 24, kNegru));
    AERO_CHECK(Toti(img, 0, 4, 4, 12, kNegru));
    AERO_CHECK(Toti(img, 14, 4, 32, 12, kNegru));

    // half-transparent: every pixel blended exactly once, also on the shared edges (the fan's diagonal, fan vs fringe):
    // the top-left rule. Twice would give 0xC0 instead of 0x80.
    l.Incepe(32, 24, kNegru);
    l.Dreptunghi({4, 4, 12, 12}, Rgba(255, 255, 255, 128));
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 4, 4, 16, 16, 0xFF808080u));
    AERO_CHECK(Toti(img, 0, 0, 32, 4, kNegru));
    AERO_CHECK(Toti(img, 16, 4, 32, 24, kNegru));

    // on half pixels: anti-aliased, and the covered area is the rectangle's (10 x 8)
    l.Incepe(32, 24, Rgba(0, 0, 0, 0));
    l.Dreptunghi({4.5f, 4.25f, 10, 8}, Rgba(255, 255, 255));
    Rasterizeaza(l, a, img);
    const double arie = Acoperire(img, 3);
    AERO_CHECK(std::fabs(arie - 80.0) < 0.8);
    const std::uint32_t margine = Px(img, 4, 8);
    AERO_CHECK(margine > 0x60000000u && margine < 0xA0000000u);  // half covered: about half the alpha
    AERO_CHECK(Px(img, 8, 8) == 0xFFFFFFFFu);

    // nothing drawn for empty or transparent shapes; the background fills everything
    l.Incepe(8, 8, Rgba(1, 2, 3));
    l.Dreptunghi({1, 1, 0, 5}, kRosu);
    l.Dreptunghi({1, 1, 5, -1}, kRosu);
    l.Dreptunghi({1, 1, 5, 5}, 0u);
    AERO_CHECK(l.Triunghiuri() == 0);
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 0, 0, 8, 8, Rgba(1, 2, 3)));

    // a shape partly or wholly outside the picture: clipped, no crash
    l.Incepe(16, 16, kNegru);
    l.Dreptunghi({-5, -5, 10, 10}, kRosu);
    l.Dreptunghi({12, 12, 100, 100}, kRosu);
    l.Dreptunghi({-1000, 30, 5, 5}, kRosu);
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 0, 0, 5, 5, kRosu));
    AERO_CHECK(Toti(img, 12, 12, 16, 16, kRosu));
    AERO_CHECK(Px(img, 6, 6) == kNegru && Px(img, 11, 11) == kNegru);
}

void TestDecupaj() {
    Atlas a;
    ListaDesen l(a);
    l.Incepe(32, 32, kNegru);
    l.Decupeaza({0, 0, 8, 32});
    l.Dreptunghi({4, 4, 10, 10}, kRosu);
    l.Decupeaza({6.5f, 0, 100, 100});  // the intersection, widened to whole pixels: x 6..7
    AERO_CHECK(l.DecupajCurent().x0 == 6 && l.DecupajCurent().x1 == 8);
    l.Dreptunghi({0, 20, 32, 4}, Rgba(0, 255, 0));
    l.GataDecupaj();
    l.GataDecupaj();
    l.GataDecupaj();  // one too many: ignored, the whole picture stays the clip
    AERO_CHECK(l.DecupajCurent().x0 == 0 && l.DecupajCurent().x1 == 32 && l.DecupajCurent().y1 == 32);
    l.Decupeaza({100, 100, 5, 5});  // outside the picture: an empty clip, nothing drawn
    AERO_CHECK(l.DecupajCurent().Gol());
    const std::size_t inainte = l.Triunghiuri();
    l.Dreptunghi({0, 0, 32, 32}, kRosu);
    AERO_CHECK(l.Triunghiuri() == inainte);
    l.GataDecupaj();
    Imagine img;
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 4, 4, 8, 14, kRosu));
    AERO_CHECK(Toti(img, 8, 4, 14, 14, kNegru));
    AERO_CHECK(Toti(img, 6, 20, 8, 24, Rgba(0, 255, 0)));
    AERO_CHECK(Toti(img, 0, 20, 6, 24, kNegru));
    AERO_CHECK(Toti(img, 8, 20, 32, 24, kNegru));
    // a clip change starts a new batch
    AERO_CHECK(l.Loturi().size() == 2);
}

void TestForme() {
    Atlas a;
    ListaDesen l(a);
    Imagine img;

    // a rounded rectangle is symmetric and its corners are cut
    l.Incepe(40, 40, kNegru);
    l.Rotunjit({6, 6, 28, 28}, 8, Rgba(255, 255, 255));
    Rasterizeaza(l, a, img);
    AERO_CHECK(Compara(img, Oglinda(img, true), 2).pixeliPestePrag == 0);
    AERO_CHECK(Compara(img, Oglinda(img, false), 2).pixeliPestePrag == 0);
    AERO_CHECK(Px(img, 6, 6) == kNegru);              // the corner, outside the arc
    AERO_CHECK(Px(img, 20, 6) == 0xFFFFFFFFu);        // the middle of the top edge
    AERO_CHECK(Px(img, 20, 20) == 0xFFFFFFFFu);
    const double ariePlina = 28.0 * 28.0 - (4.0 - 3.14159265) * 64.0;
    AERO_CHECK(std::fabs(Acoperire(img, 0) - ariePlina) < ariePlina * 0.01);

    // a circle covers pi r^2
    l.Incepe(48, 48, kNegru);
    l.Cerc(24, 24, 15, Rgba(255, 255, 255));
    Rasterizeaza(l, a, img);
    AERO_CHECK(std::fabs(Acoperire(img, 1) - 3.14159265 * 225.0) < 3.14159265 * 225.0 * 0.01);
    AERO_CHECK(Px(img, 24, 24) == 0xFFFFFFFFu && Px(img, 2, 2) == kNegru);
    AERO_CHECK(Compara(img, Oglinda(img, true), 2).pixeliPestePrag == 0);

    // a horizontal line 2 px thick on whole pixels: rows 9 and 10, crisp; drawn backwards it is the same picture
    l.Incepe(32, 20, kNegru);
    l.Linie(2, 10, 30, 10, 2, kRosu);
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 2, 9, 30, 11, kRosu));
    AERO_CHECK(Toti(img, 0, 0, 32, 9, kNegru));
    AERO_CHECK(Toti(img, 0, 11, 32, 20, kNegru));
    Imagine inapoi;
    l.Incepe(32, 20, kNegru);
    l.Linie(30, 10, 2, 10, 2, kRosu);
    Rasterizeaza(l, a, inapoi);
    AERO_CHECK(Compara(img, inapoi, 0).pixeliPestePrag == 0);
    // a diagonal line covers about length x thickness
    l.Incepe(64, 64, kNegru);
    l.Linie(10, 10, 50, 40, 3, Rgba(255, 255, 255));
    Rasterizeaza(l, a, img);
    AERO_CHECK(std::fabs(Acoperire(img, 2) - 150.0) < 3.0);
    l.Linie(10, 10, 10, 10, 3, kRosu);  // zero length: nothing
    l.Linie(10, 10, 20, 10, 0, kRosu);  // zero thickness: nothing
    AERO_CHECK(l.Loturi().size() == 1);

    // a border 1 px and 2 px thick: the ring only, crisp; half-transparent: blended once
    l.Incepe(32, 32, kNegru);
    l.Contur({4, 4, 10, 10}, 0, 1, Rgba(255, 255, 255, 128));
    l.Contur({16, 16, 12, 12}, 0, 2, kRosu);
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 4, 4, 14, 5, 0xFF808080u));
    AERO_CHECK(Toti(img, 4, 13, 14, 14, 0xFF808080u));
    AERO_CHECK(Toti(img, 4, 5, 5, 13, 0xFF808080u));
    AERO_CHECK(Toti(img, 13, 5, 14, 13, 0xFF808080u));
    AERO_CHECK(Toti(img, 5, 5, 13, 13, kNegru));
    AERO_CHECK(Toti(img, 16, 16, 28, 18, kRosu));
    AERO_CHECK(Toti(img, 16, 18, 18, 28, kRosu));
    AERO_CHECK(Toti(img, 18, 18, 26, 26, kNegru));
    // a rounded border: symmetric, the inside empty
    l.Incepe(40, 40, kNegru);
    l.Contur({4, 4, 32, 32}, 9, 2, Rgba(255, 255, 255));
    Rasterizeaza(l, a, img);
    AERO_CHECK(Compara(img, Oglinda(img, true), 2).pixeliPestePrag == 0);
    AERO_CHECK(Compara(img, Oglinda(img, false), 2).pixeliPestePrag == 0);
    AERO_CHECK(Px(img, 20, 4) == 0xFFFFFFFFu && Px(img, 20, 5) == 0xFFFFFFFFu && Px(img, 20, 6) == kNegru);
    AERO_CHECK(Toti(img, 10, 10, 30, 30, kNegru));
    // thicker than half: a filled shape; a pill exactly 2 x radius wide: still drawn
    l.Incepe(40, 40, kNegru);
    l.Contur({4, 4, 6, 6}, 0, 4, kRosu);
    l.Contur({20, 4, 10, 30}, 5, 2, kRosu);
    Rasterizeaza(l, a, img);
    AERO_CHECK(Toti(img, 4, 4, 10, 10, kRosu));
    AERO_CHECK(Px(img, 25, 20) == kNegru && Px(img, 20, 20) == kRosu && Px(img, 29, 20) == kRosu);

    // a vertical gradient: the top row close to the top colour, the bottom row to the bottom one, monotonic in between
    l.Incepe(16, 34, kNegru);
    l.Degrade({0, 1, 16, 32}, Rgba(255, 0, 0), Rgba(0, 0, 255));
    Rasterizeaza(l, a, img);
    const auto R = [&](int y) { return static_cast<int>((Px(img, 8, y) >> 16) & 0xFF); };
    const auto B = [&](int y) { return static_cast<int>(Px(img, 8, y) & 0xFF); };
    AERO_CHECK(R(1) >= 245 && B(1) <= 10);
    AERO_CHECK(R(32) <= 10 && B(32) >= 245);
    bool monoton = true;
    for (int y = 2; y <= 32; ++y)
        if (R(y) > R(y - 1) || B(y) < B(y - 1)) monoton = false;
    AERO_CHECK(monoton);
    AERO_CHECK((Px(img, 8, 16) >> 24) == 0xFF);  // opaque all the way
}

// an atlas region drawn at whole pixels: exactly its texels; scaled by 2: each texel 2 x 2; tinted
void TestImagine() {
    Atlas a;
    RegiuneAtlas reg;
    AERO_CHECK(a.Aloca(3, 2, reg));
    const std::uint32_t pix[6] = {0xFF112233u, 0xFF445566u, 0x80404040u, 0xFF000000u, 0x00000000u, 0xFFFFFFFFu};
    a.Scrie(reg, pix, 3);
    ListaDesen l(a);
    l.Incepe(20, 20, Rgba(0, 0, 255));
    l.Imagine({2, 3, 3, 2}, reg, 0xFFFFFFFFu);
    l.Imagine({10, 10, 6, 4}, reg, 0xFFFFFFFFu);
    l.Imagine({2, 15, 3, 2}, reg, Rgba(255, 0, 0));
    l.Imagine({2, 2, 0, 5}, reg, 0xFFFFFFFFu);  // empty: nothing
    Imagine img;
    Rasterizeaza(l, a, img);
    AERO_CHECK(Px(img, 2, 3) == 0xFF112233u);
    AERO_CHECK(Px(img, 3, 3) == 0xFF445566u);
    AERO_CHECK(Px(img, 4, 3) == 0xFF4040BFu);  // half-transparent grey over blue: 0x40 + 0xFF * 0x7F / 0xFF
    AERO_CHECK(Px(img, 2, 4) == 0xFF000000u);
    AERO_CHECK(Px(img, 3, 4) == Rgba(0, 0, 255));  // transparent: the background stays
    AERO_CHECK(Px(img, 4, 4) == 0xFFFFFFFFu);
    AERO_CHECK(Px(img, 5, 3) == Rgba(0, 0, 255));
    bool dublu = true;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 6; ++x) {
            const std::uint32_t t = pix[(y / 2) * 3 + x / 2];
            if (t == 0x80404040u || t == 0u) continue;  // blended with the background, checked above
            if (Px(img, 10 + x, 10 + y) != t) dublu = false;
        }
    AERO_CHECK(dublu);
    AERO_CHECK(Px(img, 2, 15) == 0xFF000000u + 0x00110000u);  // tinted red: only the red channel of 0x112233 stays
    AERO_CHECK(Px(img, 4, 16) == Rgba(255, 0, 0));
}

// more vertices than one batch can hold: several batches, every index inside its batch
void TestLoturi() {
    Atlas a;
    ListaDesen l(a);
    l.Incepe(256, 256, kNegru);
    for (int i = 0; i < 1500; ++i) l.Cerc(static_cast<float>(10 + i % 230), static_cast<float>(10 + (i / 230) * 30), 9, kRosu);
    AERO_CHECK(l.Loturi().size() >= 2);
    bool bune = true;
    for (const Lot& lot : l.Loturi()) {
        if (lot.varfuri.size() > 65535 || lot.indici.size() % 3 != 0) bune = false;
        for (std::uint16_t i : lot.indici)
            if (i >= lot.varfuri.size()) bune = false;
    }
    AERO_CHECK(bune);
    Imagine img;
    Rasterizeaza(l, a, img);
    AERO_CHECK(Px(img, 10, 10) == kRosu && Px(img, 239, 160) == kRosu);
}

void TestCompara() {
    Imagine a, b;
    a.Redimensioneaza(4, 4);
    b.Redimensioneaza(4, 4);
    Diferenta d = Compara(a, b, 0);
    AERO_CHECK(d.aceeasiMarime && d.maxima == 0 && d.pixeliPestePrag == 0);
    b.pixeli[5] = 0x00000003u;
    b.pixeli[6] = 0x10000000u;
    d = Compara(a, b, 3);
    AERO_CHECK(d.maxima == 16 && d.pixeliPestePrag == 1);
    b.Redimensioneaza(4, 5);
    AERO_CHECK(!Compara(a, b, 0).aceeasiMarime);
    b.Redimensioneaza(-3, 2);
    AERO_CHECK(b.latime == 0 && b.pixeli.empty());
}

void TestPng() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Atlas a;
    ListaDesen l(a);
    l.Incepe(37, 23, Rgba(10, 20, 30));
    l.Rotunjit({3, 3, 30, 15}, 5, Rgba(200, 100, 50));
    l.Cerc(30, 18, 4, Rgba(255, 255, 255, 100));
    Imagine img;
    Rasterizeaza(l, a, img);
    std::vector<std::uint8_t> png;
    std::string eroare;
    AERO_CHECK(CodificaPng(img, png, &eroare));
    AERO_CHECK(png.size() > 8 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
    Imagine inapoi;
    AERO_CHECK(DecodificaPng(png.data(), png.size(), inapoi, &eroare));
    const Diferenta d = Compara(img, inapoi, 0);
    AERO_CHECK(d.aceeasiMarime && d.maxima == 0);

    // an empty picture, no data, garbage, a cut PNG: refused with a reason, no crash
    Imagine gol;
    eroare.clear();
    AERO_CHECK(!CodificaPng(gol, png, &eroare) && !eroare.empty() && png.empty());
    eroare.clear();
    AERO_CHECK(!DecodificaPng(nullptr, 0, inapoi, &eroare) && !eroare.empty());
    const std::uint8_t gunoi[64] = {1, 2, 3, 4, 5};
    eroare.clear();
    AERO_CHECK(!DecodificaPng(gunoi, sizeof gunoi, inapoi, &eroare) && !eroare.empty());
    std::vector<std::uint8_t> bun;
    AERO_CHECK(CodificaPng(img, bun, nullptr));
    eroare.clear();
    AERO_CHECK(!DecodificaPng(bun.data(), bun.size() / 2, inapoi, &eroare) && !eroare.empty());  // WIC alone would accept it
    AERO_CHECK(!DecodificaPng(bun.data(), bun.size() - 1, inapoi, nullptr));                       // the last CRC byte missing
    std::vector<std::uint8_t> stricat = bun;
    stricat[stricat.size() / 2] ^= 0x01;  // one bit inside the picture data: the chunk's CRC no longer matches
    AERO_CHECK(!DecodificaPng(stricat.data(), stricat.size(), inapoi, nullptr));
    std::vector<std::uint8_t> coada = bun;
    coada.push_back(0);  // something after IEND
    AERO_CHECK(!DecodificaPng(coada.data(), coada.size(), inapoi, nullptr));
    AERO_CHECK(DecodificaPng(bun.data(), bun.size(), inapoi, nullptr) && Compara(img, inapoi, 0).maxima == 0);
    if (SUCCEEDED(com)) CoUninitialize();
}

}  // namespace

void TestGfx() {
    TestCulori();
    TestAtlas();
    TestDreptunghi();
    TestDecupaj();
    TestForme();
    TestImagine();
    TestLoturi();
    TestCompara();
    TestPng();
}

}  // namespace aero::test
