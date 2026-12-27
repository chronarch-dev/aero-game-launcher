// Aero Game Launcher - the draw list. The interface describes a frame here once; the three engines (Direct3D 11, Direct3D 9,
// software) draw exactly the same triangles with the same atlas, so their screenshots can be compared pixel by pixel (the
// selftest's `gfx` check). Everything is in physical pixels; colours are premultiplied, 0xAARRGGBB (in memory B, G, R, A: the
// layout of DXGI_FORMAT_B8G8R8A8_UNORM, D3DCOLOR and the screenshot buffer).
// Shapes get a 1-pixel anti-aliased fringe (the shape's colour fading to transparent), so no engine needs multisampling.
#pragma once
#include <cstdint>
#include <vector>

#include "gfx/Atlas.h"

namespace aero::gfx {

using Culoare = std::uint32_t;

// a straight (not premultiplied) colour, premultiplied here
constexpr Culoare Rgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return (static_cast<Culoare>(a) << 24) | (static_cast<Culoare>((r * a + 127) / 255) << 16) |
           (static_cast<Culoare>((g * a + 127) / 255) << 8) | static_cast<Culoare>((b * a + 127) / 255);
}
// the same colour with its opacity multiplied by `f` (0..1)
Culoare Opacitate(Culoare c, float f);
Culoare Amesteca(Culoare a, Culoare b, float t);  // a -> b, t in 0..1 (premultiplied)

struct Varf {
    float x, y;  // pixels; a pixel's centre is at +0.5
    float u, v;  // atlas, 0..1
    Culoare c;
};

struct Drept {
    float x = 0, y = 0, w = 0, h = 0;
    float Dreapta() const { return x + w; }
    float Jos() const { return y + h; }
    bool Contine(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Drept Micsorat(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
};

struct Decupaj {  // whole pixels, x1 / y1 excluded
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Gol() const { return x1 <= x0 || y1 <= y0; }
};

// One batch: at most 65535 vertices (16-bit indices, which every Direct3D 9 card can draw) and one clip rectangle.
struct Lot {
    std::vector<Varf> varfuri;
    std::vector<std::uint16_t> indici;
    Decupaj decupaj;
};

class ListaDesen {
public:
    explicit ListaDesen(Atlas& atlas) : atlas_(atlas) {}

    void Incepe(int latime, int inaltime, Culoare fundal);
    int Latime() const { return latime_; }
    int Inaltime() const { return inaltime_; }
    Culoare Fundal() const { return fundal_; }
    const std::vector<Lot>& Loturi() const { return loturi_; }
    Atlas& atlas() { return atlas_; }
    const Atlas& atlas() const { return atlas_; }
    std::size_t Triunghiuri() const;

    // clipping: the intersection with the current one; every Decupeaza() has its GataDecupaj()
    void Decupeaza(const Drept& r);
    void GataDecupaj();
    const Decupaj& DecupajCurent() const { return decupaje_.back(); }

    void Dreptunghi(const Drept& r, Culoare c);
    void Degrade(const Drept& r, Culoare sus, Culoare jos, float raza = 0);  // vertical gradient, rounded corners
    void Rotunjit(const Drept& r, float raza, Culoare c) { Degrade(r, c, c, raza); }
    void Contur(const Drept& r, float raza, float grosime, Culoare c);       // a border inside r
    void Cerc(float cx, float cy, float raza, Culoare c);
    void Linie(float x0, float y0, float x1, float y1, float grosime, Culoare c);
    // an atlas region (glyph, icon) at whole pixels, tinted by `c` (white = as it is)
    void Imagine(const Drept& r, const RegiuneAtlas& reg, Culoare c);

private:
    Lot& LotPentru(std::size_t varfuriNoi);
    void Poligon(const std::vector<float>& xy, float ySus, float h, Culoare sus, Culoare jos);  // convex, anti-aliased
    void Inel(const std::vector<float>& exterior, const std::vector<float>& interior, Culoare c);

    Atlas& atlas_;
    int latime_ = 0, inaltime_ = 0;
    Culoare fundal_ = 0;
    std::vector<Lot> loturi_;
    std::vector<Decupaj> decupaje_;
};

}  // namespace aero::gfx
