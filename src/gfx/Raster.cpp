// Aero Game Launcher - the software rasterizer. See Raster.h.
// Edge functions in 24.8 fixed point, exact in 64-bit integers, so the top-left rule is decided exactly like the GPU does.
#include "gfx/Raster.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace aero::gfx {
namespace {

struct Punct {
    std::int64_t x, y;  // 1/256 px
    float u, v;
    float c[4];  // premultiplied B, G, R, A, 0..255
};

Punct Fix(const Varf& v) {
    Punct p;
    p.x = std::llround(static_cast<double>(v.x) * 256.0);
    p.y = std::llround(static_cast<double>(v.y) * 256.0);
    p.u = v.u;
    p.v = v.v;
    for (int k = 0; k < 4; ++k) p.c[k] = static_cast<float>((v.c >> (8 * k)) & 0xFF);
    return p;
}

// edge a->b at point p: > 0 inside for the orientation the triangle is put in
std::int64_t Muchie(const Punct& a, const Punct& b, std::int64_t px, std::int64_t py) {
    return (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
}

// top edge: horizontal, going right; left edge: going up (y down) - for interior on the positive side
bool SusStanga(const Punct& a, const Punct& b) { return (a.y == b.y && b.x > a.x) || b.y < a.y; }

std::uint8_t Octet(float v) {
    const long r = std::lround(v);
    return static_cast<std::uint8_t>(r < 0 ? 0 : r > 255 ? 255 : r);
}

void Triunghi(Punct a, Punct b, Punct c, const Decupaj& d, const Atlas& atlas, Imagine& t, float uAlb, float vAlb) {
    std::int64_t arie = Muchie(a, b, c.x, c.y);
    if (arie == 0) return;
    if (arie < 0) {
        std::swap(b, c);
        arie = -arie;
    }
    const std::int64_t minX = std::min({a.x, b.x, c.x}), maxX = std::max({a.x, b.x, c.x});
    const std::int64_t minY = std::min({a.y, b.y, c.y}), maxY = std::max({a.y, b.y, c.y});
    // the pixels whose centre (px * 256 + 128) can be inside
    int x0 = static_cast<int>((minX - 128 + 255) >> 8), x1 = static_cast<int>((maxX - 128) >> 8);
    int y0 = static_cast<int>((minY - 128 + 255) >> 8), y1 = static_cast<int>((maxY - 128) >> 8);
    x0 = std::max(x0, std::max(d.x0, 0));
    y0 = std::max(y0, std::max(d.y0, 0));
    x1 = std::min(x1, std::min(d.x1, t.latime) - 1);
    y1 = std::min(y1, std::min(d.y1, t.inaltime) - 1);
    if (x0 > x1 || y0 > y1) return;

    const std::int64_t biasA = SusStanga(b, c) ? 0 : 1;  // E >= 0 on a top-left edge, E > 0 (E - 1 >= 0) on the others
    const std::int64_t biasB = SusStanga(c, a) ? 0 : 1;
    const std::int64_t biasC = SusStanga(a, b) ? 0 : 1;
    const float inv = 1.0f / static_cast<float>(arie);
    const bool simplu = a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2] && a.c[3] == b.c[3] && a.c[0] == c.c[0] &&
                        a.c[1] == c.c[1] && a.c[2] == c.c[2] && a.c[3] == c.c[3] && a.u == uAlb && b.u == uAlb && c.u == uAlb &&
                        a.v == vAlb && b.v == vAlb && c.v == vAlb;
    const std::uint32_t* tex = atlas.Pixeli();
    const int L = Atlas::kLatura;

    for (int py = y0; py <= y1; ++py) {
        const std::int64_t cy = static_cast<std::int64_t>(py) * 256 + 128;
        std::uint32_t* rand = &t.pixeli[static_cast<std::size_t>(py) * t.latime];
        for (int px = x0; px <= x1; ++px) {
            const std::int64_t cx = static_cast<std::int64_t>(px) * 256 + 128;
            const std::int64_t ea = Muchie(b, c, cx, cy), eb = Muchie(c, a, cx, cy), ec = Muchie(a, b, cx, cy);
            if (ea - biasA < 0 || eb - biasB < 0 || ec - biasC < 0) continue;
            float s[4];
            if (simplu) {
                for (int k = 0; k < 4; ++k) s[k] = a.c[k];
            } else {
                const float wa = static_cast<float>(ea) * inv, wb = static_cast<float>(eb) * inv, wc = static_cast<float>(ec) * inv;
                const float u = a.u * wa + b.u * wb + c.u * wc, v = a.v * wa + b.v * wb + c.v * wc;
                int tx = static_cast<int>(std::floor(u * L)), ty = static_cast<int>(std::floor(v * L));
                tx = tx < 0 ? 0 : tx >= L ? L - 1 : tx;
                ty = ty < 0 ? 0 : ty >= L ? L - 1 : ty;
                const std::uint32_t tc = tex[static_cast<std::size_t>(ty) * L + tx];
                for (int k = 0; k < 4; ++k)
                    s[k] = (a.c[k] * wa + b.c[k] * wb + c.c[k] * wc) * static_cast<float>((tc >> (8 * k)) & 0xFF) / 255.0f;
            }
            std::uint32_t& dst = rand[px];
            if (s[3] >= 254.5f) {
                dst = static_cast<std::uint32_t>(Octet(s[0])) | (static_cast<std::uint32_t>(Octet(s[1])) << 8) |
                      (static_cast<std::uint32_t>(Octet(s[2])) << 16) | 0xFF000000u;
                continue;
            }
            if (s[3] <= 0.0f && s[0] <= 0.0f && s[1] <= 0.0f && s[2] <= 0.0f) continue;
            const float rest = (255.0f - s[3]) / 255.0f;
            std::uint32_t r = 0;
            for (int k = 0; k < 4; ++k) r |= static_cast<std::uint32_t>(Octet(s[k] + static_cast<float>((dst >> (8 * k)) & 0xFF) * rest)) << (8 * k);
            dst = r;
        }
    }
}

}  // namespace

void Rasterizeaza(const ListaDesen& lista, const Atlas& atlas, Imagine& tinta) {
    if (tinta.latime != lista.Latime() || tinta.inaltime != lista.Inaltime())
        tinta.Redimensioneaza(lista.Latime(), lista.Inaltime());
    std::fill(tinta.pixeli.begin(), tinta.pixeli.end(), lista.Fundal());
    const float uAlb = atlas.UAlb(), vAlb = atlas.VAlb();
    for (const Lot& lot : lista.Loturi()) {
        if (lot.decupaj.Gol()) continue;
        for (std::size_t i = 0; i + 2 < lot.indici.size(); i += 3) {
            const std::size_t i0 = lot.indici[i], i1 = lot.indici[i + 1], i2 = lot.indici[i + 2];
            if (i0 >= lot.varfuri.size() || i1 >= lot.varfuri.size() || i2 >= lot.varfuri.size()) continue;
            Triunghi(Fix(lot.varfuri[i0]), Fix(lot.varfuri[i1]), Fix(lot.varfuri[i2]), lot.decupaj, atlas, tinta, uAlb, vAlb);
        }
    }
}

Diferenta Compara(const Imagine& a, const Imagine& b, int prag) {
    Diferenta d;
    d.aceeasiMarime = a.latime == b.latime && a.inaltime == b.inaltime && a.pixeli.size() == b.pixeli.size();
    if (!d.aceeasiMarime) return d;
    for (std::size_t i = 0; i < a.pixeli.size(); ++i) {
        if (a.pixeli[i] == b.pixeli[i]) continue;
        int m = 0;
        for (int k = 0; k < 32; k += 8) m = std::max(m, std::abs(static_cast<int>((a.pixeli[i] >> k) & 0xFF) - static_cast<int>((b.pixeli[i] >> k) & 0xFF)));
        d.maxima = std::max(d.maxima, m);
        if (m > prag) ++d.pixeliPestePrag;
    }
    return d;
}

}  // namespace aero::gfx
