// Aero Game Launcher - the draw list: shapes become triangles with a 1-pixel anti-aliased fringe (the technique of most
// immediate-mode interfaces): every outline point gets an inner vertex (the colour, 0.5 px inside) and an outer one (transparent,
// 0.5 px outside). A shape whose edges fall on whole pixels comes out crisp: the pixel centres sit exactly at the two ends.
#include "gfx/Desen.h"

#include <algorithm>
#include <cmath>

namespace aero::gfx {
namespace {

constexpr float kPi = 3.14159265358979f;

std::uint32_t Canal(Culoare c, int s) { return (c >> s) & 0xFF; }

// the outline of a rounded rectangle, clockwise on screen (y down), without repeated points
void ConturRotunjit(std::vector<float>& p, const Drept& r, float raza, int segmente) {
    p.clear();
    const float rr = std::max(0.0f, std::min(raza, std::min(r.w, r.h) * 0.5f));
    const float cx[4] = {r.x + rr, r.Dreapta() - rr, r.Dreapta() - rr, r.x + rr};
    const float cy[4] = {r.y + rr, r.y + rr, r.Jos() - rr, r.Jos() - rr};
    const int n = rr > 0 ? segmente : 0;
    for (int k = 0; k < 4; ++k) {
        const float a0 = kPi * (1.0f + 0.5f * static_cast<float>(k));  // 180, 270, 360, 450 degrees
        for (int i = 0; i <= n; ++i) {
            const float a = a0 + (n ? 0.5f * kPi * static_cast<float>(i) / static_cast<float>(n) : 0.0f);
            const float x = cx[k] + rr * std::cos(a), y = cy[k] + rr * std::sin(a);
            const std::size_t m = p.size();
            if (m >= 2 && std::fabs(p[m - 2] - x) < 0.01f && std::fabs(p[m - 1] - y) < 0.01f) continue;
            p.push_back(x);
            p.push_back(y);
        }
    }
    const std::size_t m = p.size();
    if (m >= 4 && std::fabs(p[0] - p[m - 2]) < 0.01f && std::fabs(p[1] - p[m - 1]) < 0.01f) p.resize(m - 2);
}

int Segmente(float raza) { return std::max(2, std::min(24, static_cast<int>(raza / 1.5f) + 2)); }

// the vertex normals of a closed clockwise outline (outward, scaled so a 0.5 offset is 0.5 px from both edges)
void Normale(const std::vector<float>& p, std::vector<float>& dm) {
    const std::size_t n = p.size() / 2;
    std::vector<float> e(n * 2);
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t j = (i + 1) % n;
        float dx = p[2 * j] - p[2 * i], dy = p[2 * j + 1] - p[2 * i + 1];
        const float l = std::sqrt(dx * dx + dy * dy);
        if (l > 1e-6f) {
            dx /= l;
            dy /= l;
        }
        e[2 * i] = dy;  // outward for a clockwise outline with y down
        e[2 * i + 1] = -dx;
    }
    dm.assign(n * 2, 0.0f);
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t h = (i + n - 1) % n;
        float x = (e[2 * h] + e[2 * i]) * 0.5f, y = (e[2 * h + 1] + e[2 * i + 1]) * 0.5f;
        const float d2 = x * x + y * y;
        if (d2 > 1e-6f) {
            const float inv = std::min(1.0f / d2, 100.0f);
            x *= inv;
            y *= inv;
        }
        dm[2 * i] = x;
        dm[2 * i + 1] = y;
    }
}

}  // namespace

Culoare Opacitate(Culoare c, float f) {
    f = std::max(0.0f, std::min(1.0f, f));
    Culoare r = 0;
    for (int s = 0; s < 32; s += 8) r |= static_cast<Culoare>(std::lround(static_cast<float>(Canal(c, s)) * f)) << s;
    return r;
}

Culoare Amesteca(Culoare a, Culoare b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    Culoare r = 0;
    for (int s = 0; s < 32; s += 8) {
        const float v = static_cast<float>(Canal(a, s)) + (static_cast<float>(Canal(b, s)) - static_cast<float>(Canal(a, s))) * t;
        r |= static_cast<Culoare>(std::lround(v)) << s;
    }
    return r;
}

void ListaDesen::Incepe(int latime, int inaltime, Culoare fundal) {
    latime_ = std::max(0, latime);
    inaltime_ = std::max(0, inaltime);
    fundal_ = fundal;
    loturi_.clear();
    decupaje_.assign(1, Decupaj{0, 0, latime_, inaltime_});
}

std::size_t ListaDesen::Triunghiuri() const {
    std::size_t n = 0;
    for (const Lot& l : loturi_) n += l.indici.size() / 3;
    return n;
}

void ListaDesen::Decupeaza(const Drept& r) {
    const Decupaj& c = decupaje_.back();
    Decupaj d{static_cast<int>(std::floor(r.x)), static_cast<int>(std::floor(r.y)), static_cast<int>(std::ceil(r.Dreapta())),
              static_cast<int>(std::ceil(r.Jos()))};
    d.x0 = std::max(d.x0, c.x0);
    d.y0 = std::max(d.y0, c.y0);
    d.x1 = std::min(d.x1, c.x1);
    d.y1 = std::min(d.y1, c.y1);
    if (d.Gol()) d = Decupaj{c.x0, c.y0, c.x0, c.y0};
    decupaje_.push_back(d);
}

void ListaDesen::GataDecupaj() {
    if (decupaje_.size() > 1) decupaje_.pop_back();
}

Lot& ListaDesen::LotPentru(std::size_t varfuriNoi) {
    const Decupaj& d = decupaje_.back();
    if (loturi_.empty() || loturi_.back().varfuri.size() + varfuriNoi > 65535 || loturi_.back().decupaj.x0 != d.x0 ||
        loturi_.back().decupaj.y0 != d.y0 || loturi_.back().decupaj.x1 != d.x1 || loturi_.back().decupaj.y1 != d.y1) {
        loturi_.emplace_back();
        loturi_.back().decupaj = d;
    }
    return loturi_.back();
}

void ListaDesen::Poligon(const std::vector<float>& p, float ySus, float h, Culoare sus, Culoare jos) {
    const std::size_t n = p.size() / 2;
    if (n < 3 || decupaje_.back().Gol()) return;
    std::vector<float> dm;
    Normale(p, dm);
    Lot& lot = LotPentru(n * 2);
    const auto baza = static_cast<std::uint16_t>(lot.varfuri.size());
    const float u = atlas_.UAlb(), v = atlas_.VAlb();
    for (std::size_t i = 0; i < n; ++i) {
        const float x = p[2 * i], y = p[2 * i + 1];
        const Culoare c = sus == jos || h <= 0 ? sus : Amesteca(sus, jos, (y - ySus) / h);
        lot.varfuri.push_back({x - dm[2 * i] * 0.5f, y - dm[2 * i + 1] * 0.5f, u, v, c});
        lot.varfuri.push_back({x + dm[2 * i] * 0.5f, y + dm[2 * i + 1] * 0.5f, u, v, 0u});
    }
    auto I = [&](std::size_t k) { return static_cast<std::uint16_t>(baza + k); };
    for (std::size_t i = 2; i < n; ++i) {  // the inside: a fan over the inner vertices
        lot.indici.push_back(I(0));
        lot.indici.push_back(I(2 * (i - 1)));
        lot.indici.push_back(I(2 * i));
    }
    for (std::size_t i = 0; i < n; ++i) {  // the fringe
        const std::size_t j = (i + 1) % n;
        lot.indici.insert(lot.indici.end(), {I(2 * i), I(2 * j), I(2 * j + 1), I(2 * i), I(2 * j + 1), I(2 * i + 1)});
    }
}

void ListaDesen::Inel(const std::vector<float>& ext, const std::vector<float>& in, Culoare c) {
    const std::size_t n = ext.size() / 2;
    if (n < 3 || in.size() != ext.size() || decupaje_.back().Gol()) return;
    std::vector<float> de, di;
    Normale(ext, de);
    Normale(in, di);
    Lot& lot = LotPentru(n * 4);
    const auto baza = static_cast<std::uint16_t>(lot.varfuri.size());
    const float u = atlas_.UAlb(), v = atlas_.VAlb();
    for (std::size_t i = 0; i < n; ++i) {  // per point: outer fringe, outer edge, inner edge, inner fringe
        lot.varfuri.push_back({ext[2 * i] + de[2 * i] * 0.5f, ext[2 * i + 1] + de[2 * i + 1] * 0.5f, u, v, 0u});
        lot.varfuri.push_back({ext[2 * i] - de[2 * i] * 0.5f, ext[2 * i + 1] - de[2 * i + 1] * 0.5f, u, v, c});
        lot.varfuri.push_back({in[2 * i] + di[2 * i] * 0.5f, in[2 * i + 1] + di[2 * i + 1] * 0.5f, u, v, c});
        lot.varfuri.push_back({in[2 * i] - di[2 * i] * 0.5f, in[2 * i + 1] - di[2 * i + 1] * 0.5f, u, v, 0u});
    }
    auto I = [&](std::size_t k) { return static_cast<std::uint16_t>(baza + k); };
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t j = (i + 1) % n;
        for (std::size_t b = 0; b < 3; ++b)  // three bands between the four rings
            lot.indici.insert(lot.indici.end(),
                              {I(4 * i + b), I(4 * j + b), I(4 * j + b + 1), I(4 * i + b), I(4 * j + b + 1), I(4 * i + b + 1)});
    }
}

void ListaDesen::Dreptunghi(const Drept& r, Culoare c) { Degrade(r, c, c, 0); }

void ListaDesen::Degrade(const Drept& r, Culoare sus, Culoare jos, float raza) {
    if (r.w <= 0 || r.h <= 0 || (sus == 0 && jos == 0)) return;
    std::vector<float> p;
    ConturRotunjit(p, r, raza, Segmente(raza));
    Poligon(p, r.y, r.h, sus, jos);
}

void ListaDesen::Contur(const Drept& r, float raza, float grosime, Culoare c) {
    if (r.w <= 0 || r.h <= 0 || c == 0) return;
    if (grosime < 1.0f) {  // thinner than a pixel: a 1-pixel border, fainter
        c = Opacitate(c, grosime);
        grosime = 1.0f;
    }
    if (grosime * 2 >= std::min(r.w, r.h)) {
        Degrade(r, c, c, raza);
        return;
    }
    // a radius not larger than the thickness would leave the inside with sharp corners and fewer points: square corners
    // for both outlines then (at these sizes the difference is a pixel)
    if (raza <= grosime) raza = 0;
    const int seg = Segmente(raza);
    std::vector<float> ext, in;
    ConturRotunjit(ext, r, raza, seg);
    ConturRotunjit(in, r.Micsorat(grosime), raza > 0 ? raza - grosime : 0.0f, seg);
    if (ext.size() == in.size()) {
        Inel(ext, in, c);
        return;
    }
    if (raza > 0) Contur(r, 0, grosime, c);  // a point merged on one outline only (a pill exactly 2 x radius wide)
}

void ListaDesen::Cerc(float cx, float cy, float raza, Culoare c) {
    if (raza <= 0) return;
    std::vector<float> p;
    ConturRotunjit(p, {cx - raza, cy - raza, 2 * raza, 2 * raza}, raza, std::max(4, std::min(32, static_cast<int>(raza) + 4)));
    Poligon(p, cy - raza, 2 * raza, c, c);
}

void ListaDesen::Linie(float x0, float y0, float x1, float y1, float grosime, Culoare c) {
    float dx = x1 - x0, dy = y1 - y0;
    const float l = std::sqrt(dx * dx + dy * dy);
    if (l < 1e-4f || grosime <= 0) return;
    dx /= l;
    dy /= l;
    const float nx = -dy * grosime * 0.5f, ny = dx * grosime * 0.5f;
    // the four corners; the outline must be clockwise on screen (positive signed area with y down), reversed if not
    std::vector<float> p = {x0 - nx, y0 - ny, x1 - nx, y1 - ny, x1 + nx, y1 + ny, x0 + nx, y0 + ny};
    float arie = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        const std::size_t j = (i + 1) % 4;
        arie += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
    }
    if (arie < 0) {
        std::swap(p[2], p[6]);
        std::swap(p[3], p[7]);
    }
    Poligon(p, std::min(y0, y1), std::fabs(y1 - y0), c, c);
}

void ListaDesen::Imagine(const Drept& r, const RegiuneAtlas& reg, Culoare c) {
    if (reg.w <= 0 || reg.h <= 0 || r.w <= 0 || r.h <= 0 || decupaje_.back().Gol()) return;
    Lot& lot = LotPentru(4);
    const auto b = static_cast<std::uint16_t>(lot.varfuri.size());
    const float k = 1.0f / Atlas::kLatura;
    const float u0 = static_cast<float>(reg.x) * k, v0 = static_cast<float>(reg.y) * k;
    const float u1 = static_cast<float>(reg.x + reg.w) * k, v1 = static_cast<float>(reg.y + reg.h) * k;
    lot.varfuri.push_back({r.x, r.y, u0, v0, c});
    lot.varfuri.push_back({r.Dreapta(), r.y, u1, v0, c});
    lot.varfuri.push_back({r.Dreapta(), r.Jos(), u1, v1, c});
    lot.varfuri.push_back({r.x, r.Jos(), u0, v1, c});
    lot.indici.insert(lot.indici.end(), {b, static_cast<std::uint16_t>(b + 1), static_cast<std::uint16_t>(b + 2), b,
                                         static_cast<std::uint16_t>(b + 2), static_cast<std::uint16_t>(b + 3)});
}

}  // namespace aero::gfx
