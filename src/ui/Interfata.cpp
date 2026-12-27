// Aero Game Launcher - see Interfata.h.
#include "ui/Interfata.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <utility>

#include "app/Legaturi.h"
#include "common/Json.h"

namespace aero::ui {

using gfx::Culoare;
using gfx::Drept;
using gfx::Font;
using gfx::Rgba;
using i18n::T;
using i18n::Text;

namespace {

// "2 GB": a 2 GB card reports a little under 2048 MB of its own memory with some drivers
constexpr unsigned long long kMemorieModern = 1900ull << 20;

struct Tema {
    Culoare fundalSus, fundalJos;
    Culoare baraSus, baraJos, baraLinie, baraLuciu, baraText;
    Culoare text, text2, panou, panouMargine;
    Culoare accent, accentSus, accentJos, accentMargine;
    Culoare butonSus, butonJos, butonMargine, butonHoverSus, butonHoverJos, butonHoverMargine, butonApasatSus, butonApasatJos;
    Culoare selSus, selJos, selMargine, hoverRand, hoverMargine;
    Culoare legatura;
    Culoare tabAles, tabHover, tabMargine;
    Culoare pista, degetar;
    Culoare josSus, josJos, josLinie;
    float raza;
};

// Aero Classic: the light glass of Windows 7 (Explorer's selection, the glossy buttons)
const Tema kClassic = {
    Rgba(0xF4, 0xF8, 0xFC), Rgba(0xE6, 0xEE, 0xF7),
    Rgba(0xE4, 0xEF, 0xFB), Rgba(0xBC, 0xD5, 0xF0), Rgba(0x8E, 0xB1, 0xD8), Rgba(255, 255, 255, 110), Rgba(0x10, 0x2F, 0x55),
    Rgba(0x1B, 0x1B, 0x1B), Rgba(0x55, 0x65, 0x76), Rgba(255, 255, 255), Rgba(0xC4, 0xD4, 0xE6),
    Rgba(0x26, 0x76, 0xCC), Rgba(0x5C, 0xA6, 0xEA), Rgba(0x2A, 0x76, 0xC6), Rgba(0x1D, 0x5A, 0x9A),
    Rgba(0xF6, 0xF6, 0xF6), Rgba(0xD8, 0xD8, 0xD8), Rgba(0x8A, 0x8A, 0x8A), Rgba(0xEA, 0xF6, 0xFD), Rgba(0xBE, 0xE6, 0xFD),
    Rgba(0x3C, 0x7F, 0xB1), Rgba(0xC4, 0xE5, 0xF6), Rgba(0x98, 0xD1, 0xEF),
    Rgba(0xDC, 0xEB, 0xFC), Rgba(0xC1, 0xDC, 0xFC), Rgba(0x7D, 0xA2, 0xCE), Rgba(0xE8, 0xF3, 0xFD), Rgba(0xB8, 0xD6, 0xFB),
    Rgba(0x00, 0x66, 0xCC),
    Rgba(255, 255, 255, 170), Rgba(255, 255, 255, 90), Rgba(0x8E, 0xB1, 0xD8),
    Rgba(0xEE, 0xF2, 0xF6), Rgba(0xB9, 0xC6, 0xD4),
    Rgba(0xEE, 0xF3, 0xF9), Rgba(0xE0, 0xE9, 0xF3), Rgba(0xC4, 0xD4, 0xE6),
    3.0f,
};

// Aero Modern: deeper glass, cards with soft shadows
const Tema kModern = {
    Rgba(0xEC, 0xF3, 0xFA), Rgba(0xD5, 0xE3, 0xF1),
    Rgba(0x2D, 0x74, 0xBE), Rgba(0x15, 0x48, 0x80), Rgba(0x0D, 0x33, 0x5C), Rgba(255, 255, 255, 40), Rgba(255, 255, 255),
    Rgba(0x14, 0x22, 0x36), Rgba(0x52, 0x63, 0x77), Rgba(255, 255, 255), Rgba(0xD3, 0xDF, 0xEC),
    Rgba(0x23, 0x74, 0xD0), Rgba(0x44, 0x93, 0xE6), Rgba(0x1F, 0x68, 0xC0), Rgba(0x18, 0x58, 0xA6),
    Rgba(255, 255, 255), Rgba(0xF1, 0xF5, 0xFA), Rgba(0xC3, 0xD2, 0xE3), Rgba(0xF4, 0xF9, 0xFF), Rgba(0xE1, 0xEE, 0xFC),
    Rgba(0x6F, 0xA8, 0xE6), Rgba(0xD9, 0xE9, 0xFB), Rgba(0xC9, 0xDF, 0xF8),
    Rgba(0x23, 0x74, 0xD0, 40), Rgba(0x23, 0x74, 0xD0, 40), Rgba(0x23, 0x74, 0xD0, 110), Rgba(0x23, 0x74, 0xD0, 18),
    Rgba(0x23, 0x74, 0xD0, 40),
    Rgba(0x1A, 0x6F, 0xD1),
    Rgba(255, 255, 255, 48), Rgba(255, 255, 255, 24), Rgba(255, 255, 255, 70),
    Rgba(0, 0, 0, 0), Rgba(0x8F, 0xA6, 0xBF, 170),
    Rgba(255, 255, 255, 120), Rgba(255, 255, 255, 90), Rgba(0x0D, 0x33, 0x5C, 30),
    6.0f,
};

const Tema& Tm(bool modern) { return modern ? kModern : kClassic; }

constexpr Culoare kAlb = Rgba(255, 255, 255);

float R(float v) { return std::round(v); }
float Plafon(float v) { return std::ceil(v); }

Drept Intersectie(const Drept& a, const Drept& b) {
    const float x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.Dreapta(), b.Dreapta()), y1 = std::min(a.Jos(), b.Jos());
    return {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

std::uint64_t Cheie(Interfata::Id id, int index) {
    return (static_cast<std::uint64_t>(id) << 32) | static_cast<std::uint32_t>(index + 1);
}

Text TextInsigna(pe::Tip t) {
    switch (t) {
        case pe::Tip::Biti16: return Text::Badge16;
        case pe::Tip::Biti32: return Text::Badge32;
        case pe::Tip::Biti64: return Text::Badge64;
        case pe::Tip::Arm64: return Text::BadgeArm64;
        case pe::Tip::NetAnyCpu: return Text::BadgeNetAnyCpu;
        case pe::Tip::Net32Preferat: return Text::BadgeNet32Preferred;
        case pe::Tip::MsDos: return Text::BadgeMsDos;
        default: return Text::BadgeOther;
    }
}

Culoare CuloareInsigna(pe::Tip t) {
    switch (t) {
        case pe::Tip::Biti64: return Rgba(0x25, 0x63, 0xB0);
        case pe::Tip::Biti32: return Rgba(0x2F, 0x7D, 0x4F);
        case pe::Tip::Biti16: return Rgba(0xB4, 0x5A, 0x16);
        case pe::Tip::MsDos: return Rgba(0x5E, 0x50, 0x44);
        case pe::Tip::NetAnyCpu:
        case pe::Tip::Net32Preferat: return Rgba(0x6B, 0x46, 0xC1);
        case pe::Tip::Arm64: return Rgba(0x1F, 0x75, 0x76);
        default: return Rgba(0x6B, 0x72, 0x80);
    }
}

float Netezit(float a) { return 1.0f - (1.0f - a) * (1.0f - a); }  // ease-out

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------
// the video card

bool ModernPermis(const Placa& p) { return p.motor == gfx::TipMotor::D3D11 && p.nivel >= 0xb000; }

bool ModernRecomandat(const Placa& p) { return ModernPermis(p) && !p.software && p.memorie >= kMemorieModern; }

bool EsteModern(app::ModGrafic ales, const Placa& p) {
    switch (ales) {
        case app::ModGrafic::Modern: return ModernPermis(p);
        case app::ModGrafic::Classic: return false;
        default: return ModernRecomandat(p);
    }
}

void Markdown(std::wstring_view in, std::wstring& text, std::vector<gfx::Stil>& stiluri, std::vector<std::wstring>& legaturi) {
    text.clear();
    stiluri.clear();
    legaturi.clear();
    std::size_t i = 0;
    while (i < in.size()) {
        if (in.compare(i, 2, L"**") == 0) {
            const std::size_t e = in.find(L"**", i + 2);
            if (e != std::wstring_view::npos) {
                gfx::Stil s;
                s.inceput = static_cast<std::uint32_t>(text.size());
                text.append(in.substr(i + 2, e - i - 2));
                s.lungime = static_cast<std::uint32_t>(text.size()) - s.inceput;
                s.aldin = true;
                stiluri.push_back(s);
                legaturi.emplace_back();
                i = e + 2;
                continue;
            }
        }
        if (in[i] == L'[') {
            const std::size_t e = in.find(L"](", i);
            const std::size_t f = e == std::wstring_view::npos ? e : in.find(L')', e + 2);
            if (e != std::wstring_view::npos && f != std::wstring_view::npos) {
                gfx::Stil s;
                s.inceput = static_cast<std::uint32_t>(text.size());
                text.append(in.substr(i + 1, e - i - 1));
                s.lungime = static_cast<std::uint32_t>(text.size()) - s.inceput;
                s.legatura = true;
                stiluri.push_back(s);
                legaturi.emplace_back(in.substr(e + 2, f - e - 2));
                i = f + 1;
                continue;
            }
        }
        text.push_back(in[i]);
        ++i;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------
// small things

float Interfata::Px() const { return std::max(1.0f, std::floor(s_)); }

void Interfata::ArataPagina(Pagina p) {
    if (p == pagina_) return;
    pagina_ = p;
    paginaT0_ = kLaCadru;
    meniu_ = false;
    trage_ = false;
}

void Interfata::Selecteaza(int index) {
    const int n = static_cast<int>(date_.jocuri.size());
    selectat_ = index < 0 ? -1 : std::min(index, n - 1);
}

void Interfata::Adauga(Id id, int index, const Drept& r, bool activ) {
    const Drept x = decupaje_.empty() ? r : Intersectie(r, decupaje_.back());
    if (x.w <= 0 || x.h <= 0) return;
    zone_.push_back({x, id, index, activ});
}

void Interfata::Decupeaza(gfx::ListaDesen& l, const Drept& r) {
    l.Decupeaza(r);
    decupaje_.push_back(decupaje_.empty() ? r : Intersectie(r, decupaje_.back()));
}

void Interfata::GataDecupaj(gfx::ListaDesen& l) {
    l.GataDecupaj();
    if (!decupaje_.empty()) decupaje_.pop_back();
}

float Interfata::Hover(Id id, int index) const {
    const auto it = hover_.find(Cheie(id, index));
    return it == hover_.end() ? 0.0f : it->second;
}

bool Interfata::Apasat(Id id, int index) const {
    return jos_ == id && josIndex_ == index && subMouse_ == Cheie(id, index);
}

float Interfata::Lat(std::wstring_view s, const Font& f) {
    gfx::OptiuniText o;
    return text_.Masoara(s, f, o, 1.0e6f).latime;
}

bool Interfata::Scrie(gfx::ListaDesen& l, std::wstring_view s, const Font& f, const Drept& r, Culoare c, gfx::ModText mod,
                      gfx::Aliniere a, bool centruV) {
    gfx::OptiuniText o;
    o.mod = mod;
    o.aliniere = a;
    o.centruVertical = centruV;
    return text_.Scrie(l, s, f, r, C(c), o);
}

void Interfata::Umbra(gfx::ListaDesen& l, const Drept& r, float raza) {
    if (!modern_) return;
    for (int i = 4; i >= 1; --i) {
        const float d = static_cast<float>(i) * 1.5f * s_;
        const Drept u{r.x - d * 0.5f, r.y - d * 0.5f + 2.0f * s_, r.w + d, r.h + d};
        l.Rotunjit(u, raza + d * 0.5f, C(Rgba(0x10, 0x30, 0x60, 10)));
    }
}

void Interfata::Panou(gfx::ListaDesen& l, const Drept& r) {
    const Tema& t = Tm(modern_);
    const float raza = (t.raza + (modern_ ? 2.0f : 0.0f)) * s_;
    Umbra(l, r, raza);
    l.Rotunjit(r, raza, C(t.panou));
    l.Contur(r, raza, Px(), C(t.panouMargine));
}

float Interfata::LatimeButon(std::wstring_view s, float latimeMinima) {
    return std::max(R(latimeMinima), Plafon(Lat(s, Font{12.0f * s_, false})) + R(28.0f * s_));
}

float Interfata::Buton(gfx::ListaDesen& l, Id id, int index, float x, float y, std::wstring_view s, bool principal, bool activ,
                       float latimeMinima) {
    const Tema& t = Tm(modern_);
    const Font f{12.0f * s_, false};
    const float w = LatimeButon(s, latimeMinima);
    const Drept r{R(x), R(y), w, R(28.0f * s_)};
    const float hv = activ ? Hover(id, index) : 0.0f;
    const bool ap = activ && Apasat(id, index);
    const float raza = t.raza * s_;
    Culoare sus, jos, margine, culoareText;
    if (principal) {
        sus = gfx::Amesteca(t.accentSus, kAlb, 0.16f * hv);
        jos = gfx::Amesteca(t.accentJos, kAlb, 0.10f * hv);
        margine = t.accentMargine;
        culoareText = kAlb;
        if (ap) std::swap(sus, jos);
    } else {
        sus = gfx::Amesteca(t.butonSus, t.butonHoverSus, hv);
        jos = gfx::Amesteca(t.butonJos, t.butonHoverJos, hv);
        margine = gfx::Amesteca(t.butonMargine, t.butonHoverMargine, hv);
        culoareText = t.text;
        if (ap) {
            sus = t.butonApasatSus;
            jos = t.butonApasatJos;
        }
    }
    if (!activ) {
        sus = gfx::Opacitate(t.butonSus, 0.6f);
        jos = gfx::Opacitate(t.butonJos, 0.6f);
        margine = gfx::Opacitate(t.butonMargine, 0.5f);
        culoareText = t.text2;
    }
    if (modern_ && activ) l.Rotunjit({r.x, r.y + Px(), r.w, r.h}, raza, C(Rgba(0x10, 0x30, 0x60, 22)));
    l.Degrade(r, C(sus), C(jos), raza);
    if (!modern_) {  // the Aero gloss on the upper half
        const float p = Px();
        l.Degrade({r.x + p, r.y + p, r.w - 2 * p, R(r.h * 0.5f) - p}, C(Rgba(255, 255, 255, principal ? 70 : 120)),
                  C(Rgba(255, 255, 255, principal ? 20 : 40)), std::max(0.0f, raza - p));
    }
    l.Contur(r, raza, Px(), C(margine));
    Scrie(l, s, f, r, culoareText, gfx::ModText::Eticheta, gfx::Aliniere::Centru, true);
    Adauga(id, index, r, activ);
    return w;
}

void Interfata::Bifa(gfx::ListaDesen& l, float x, float y, float m, Culoare c) {
    const float g = std::max(1.5f, 1.8f * s_);
    l.Linie(x + m * 0.12f, y + m * 0.52f, x + m * 0.40f, y + m * 0.80f, g, C(c));
    l.Linie(x + m * 0.40f, y + m * 0.80f, x + m * 0.90f, y + m * 0.22f, g, C(c));
}

float Interfata::LatimeCasuta(std::wstring_view s) { return R(8.0f * s_) + R(14.0f * s_) + R(7.0f * s_) + Plafon(Lat(s, Font{12.0f * s_, false})) + 1 + R(8.0f * s_); }

void Interfata::Casuta(gfx::ListaDesen& l, Id id, int index, float x, float y, std::wstring_view s, bool bifata) {
    const Tema& t = Tm(modern_);
    const Drept r{R(x), R(y), LatimeCasuta(s), R(28.0f * s_)};
    if (const float hv = Hover(id, index); hv > 0) l.Rotunjit(r, t.raza * s_, C(gfx::Opacitate(t.hoverRand, hv)));
    const float d = R(14.0f * s_);
    const Drept cutie{r.x + R(8.0f * s_), r.y + R((r.h - d) / 2), d, d};
    l.Rotunjit(cutie, 2.0f * s_, C(t.panou));
    l.Contur(cutie, 2.0f * s_, std::max(Px(), R(1.2f * s_)), C(bifata ? t.accent : t.butonMargine));
    if (bifata) Bifa(l, cutie.x + R(1.0f * s_), cutie.y + R(1.0f * s_), d - R(2.0f * s_), t.accent);
    const float tx = cutie.Dreapta() + R(7.0f * s_);
    Scrie(l, s, Font{12.0f * s_, false}, {tx, r.y, r.Dreapta() - R(8.0f * s_) - tx, r.h}, t.text);
    Adauga(id, index, r);
}

bool Interfata::SePoatePrinMagazin(int joc) const {
    return date_.magazinePornesc && joc >= 0 && joc < static_cast<int>(date_.jocuri.size()) && !app::CheieMagazin(date_.jocuri[static_cast<std::size_t>(joc)]).empty();
}

void Interfata::Avertisment(gfx::ListaDesen& l, float x, float y, float m, Culoare c) {
    const float cx = x + m / 2, cy = y + m / 2;
    l.Cerc(cx, cy, m / 2, C(c));
    const float g = std::max(1.5f, m * 0.13f);
    l.Linie(cx, y + m * 0.22f, cx, y + m * 0.60f, g, C(kAlb));
    l.Cerc(cx, y + m * 0.76f, g * 0.6f, C(kAlb));
}

void Interfata::Rotita(gfx::ListaDesen& l, float cx, float cy, float raza) {
    const Tema& t = Tm(modern_);
    const int cap = static_cast<int>(std::floor(timp_ * 10.0)) % 8;
    for (int i = 0; i < 8; ++i) {
        const float u = static_cast<float>(i) * 3.14159265f / 4.0f;
        const int dist = (cap - i + 8) % 8;
        const float a = modern_ && !faraAnimatii_ ? 1.0f - static_cast<float>(dist) / 9.0f : 0.6f;
        l.Cerc(cx + std::cos(u) * raza, cy + std::sin(u) * raza, raza * 0.22f, C(gfx::Opacitate(t.accent, a)));
    }
}

float Interfata::Radio(gfx::ListaDesen& l, Id id, int index, float x, float y, float latime, std::wstring_view s,
                       std::wstring_view indiciu, bool ales, bool activ) {
    const Tema& t = Tm(modern_);
    const float h = R(28.0f * s_);
    const Drept r{R(x), R(y), R(latime), h};
    const float hv = activ ? Hover(id, index) : 0.0f;
    if (hv > 0) l.Rotunjit(r, t.raza * s_, C(gfx::Opacitate(t.hoverRand, hv)));
    const float d = R(14.0f * s_);
    const float cx = r.x + R(8.0f * s_) + d / 2, cy = r.y + h / 2;
    l.Cerc(cx, cy, d / 2, C(activ ? (ales ? t.accent : t.butonMargine) : t.panouMargine));
    l.Cerc(cx, cy, d / 2 - std::max(1.0f, R(1.2f * s_)), C(t.panou));
    if (ales) l.Cerc(cx, cy, d / 2 - R(4.0f * s_), C(activ ? t.accent : t.text2));
    const float tx = r.x + R(8.0f * s_) + d + R(8.0f * s_);
    const Font f{12.0f * s_, false};
    const float lw = Plafon(Lat(s, f)) + 1;
    Scrie(l, s, f, {tx, r.y, lw, h}, activ ? t.text : t.text2);
    if (!indiciu.empty()) {
        const std::wstring ind = L"— " + std::wstring(indiciu);
        const float ix = tx + lw + R(6.0f * s_);
        Scrie(l, ind, Font{11.0f * s_, false}, {ix, r.y, r.Dreapta() - ix, h}, t.text2);
    }
    Adauga(id, index, r, activ);
    return h;
}

std::wstring Interfata::EtichetaMod() const {
    const std::wstring nume = T(Modern() ? Text::GfxModern : Text::GfxClassic);
    if (date_.modAles == app::ModGrafic::Auto) return i18n::F(Text::GfxAutoNow, {{L"mode", nume}});
    return nume;
}

std::wstring Interfata::TextMotor() const {
    const char* n = gfx::Nume(date_.placa.motor);
    return std::wstring(n, n + std::strlen(n));
}

std::wstring Interfata::TextDirectX() const {
    if (!date_.directxGata) return T(Text::Computing);
    if (date_.directx.versiune == 0) return T(Text::GfxDirectXUnknown);
    return L"DirectX " + std::to_wstring(date_.directx.versiune) + L" (Feature Level " + gfx::TextNivel(date_.directx.nivel) + L")";  // the same words in every language, as on the cards' boxes
}

std::wstring Interfata::TextWindows() const {
    std::wstring s = date_.windows.nume;
    if (date_.windows.build) {
        s += L" · build " + std::to_wstring(date_.windows.build);
        if (date_.ubr) s += L"." + std::to_wstring(date_.ubr);  // installed only (portable reads no registry)
    }
    s += date_.windows64 ? L" · x64" : L" · x86";
    if (X86PeX64()) return s;
    s += L" · ";
    s += T(date_.windows.stare == os::Stare::Oficial ? Text::Supported : Text::Unofficial);
    return s;
}

std::wstring Interfata::TextCanal() const {
    // what the label above it says after the version's name ("V0.9 Build 0 (ALEXANDRIA) Pre-release"): one version is never called two things on one card
    if (const std::size_t p = date_.eticheta.rfind(L") "); p != std::wstring::npos && p + 2 < date_.eticheta.size()) return date_.eticheta.substr(p + 2);
    if (date_.canal == "beta") return T(Text::ChannelBeta);
    if (date_.canal == "alpha") return T(Text::ChannelAlpha);
    return T(Text::ChannelStable);
}

std::wstring Interfata::TextPotrivire() const {
    switch (date_.potrivire) {
        case 0: return T(Text::NotMatchesOfficial);
        case 1: return T(Text::MatchesOfficial);
        case 2: return T(Text::UnofficialBuild);
        default: return date_.shaGata ? L"—" : T(Text::Computing);
    }
}

std::wstring Interfata::TextSha() const { return !date_.sha256.empty() ? date_.sha256 : date_.shaGata ? L"—" : T(Text::Computing); }

std::wstring Interfata::TextScanare() const {
    const int u = date_.scanareUnde;
    if (!date_.scaneaza || u < 0 || u >= static_cast<int>(date_.scanareLocuri.size())) return {};
    return i18n::F(Text::LibraryScanning, {{L"where", date_.scanareLocuri[static_cast<std::size_t>(u)]},
                                           {L"n", std::to_wstring(date_.scanareDosare)}});
}

// ---------------------------------------------------------------------------------------------------------------------------
// the parts of the frame

float Interfata::BaraSus(gfx::ListaDesen& l) {
    const Tema& t = Tm(modern_);
    const float h = R(44.0f * s_);
    const float W = static_cast<float>(w_);
    l.Degrade({0, 0, W, h}, t.baraSus, t.baraJos);
    l.Degrade({0, 0, W, R(h * 0.48f)}, t.baraLuciu, gfx::Opacitate(t.baraLuciu, 0.4f));
    l.Dreptunghi({0, h - Px(), W, Px()}, t.baraLinie);
    if (!modern_) l.Dreptunghi({0, 0, W, Px()}, Rgba(255, 255, 255, 160));

    const Font ft{15.0f * s_, true};
    float x = R(16.0f * s_);
    const std::wstring nume = T(Text::AppName);
    const float lw = Plafon(Lat(nume, ft)) + 1;
    Scrie(l, nume, ft, {x, 0, lw, h}, t.baraText);
    x += lw + R(22.0f * s_);

    const Text taburi[] = {Text::Library, Text::Settings, Text::VersionCard};
    const Font f{12.5f * s_, false};
    const float th = R(30.0f * s_);
    const float ty = R((h - th) / 2);
    for (int i = 0; i < 3; ++i) {
        const std::wstring s = T(taburi[i]);
        const float tw = Plafon(Lat(s, f)) + R(24.0f * s_);
        const Drept tr{x, ty, tw, th};
        const bool ales = static_cast<int>(pagina_) == i;
        const float hv = Hover(Id::Tab, i);
        if (ales) {
            l.Rotunjit(tr, t.raza * s_, t.tabAles);
            l.Contur(tr, t.raza * s_, Px(), t.tabMargine);
            if (modern_) l.Rotunjit({tr.x + R(10.0f * s_), tr.Jos() - R(3.0f * s_), tr.w - R(20.0f * s_), R(2.0f * s_)}, s_, Rgba(0x8C, 0xCB, 0xFF));
        } else if (hv > 0) {
            l.Rotunjit(tr, t.raza * s_, gfx::Opacitate(t.tabHover, hv));
        }
        Scrie(l, s, f, tr, t.baraText, gfx::ModText::Eticheta, gfx::Aliniere::Centru, true);
        Adauga(Id::Tab, i, tr);
        x += tw + R(4.0f * s_);
    }

    // "Graphics mode: Auto: Aero Classic" on the right; in a narrow window only the mode
    std::wstring m = std::wstring(T(Text::GraphicsMode)) + L": " + EtichetaMod();
    float bw = Plafon(Lat(m, f)) + R(40.0f * s_);
    if (W - R(12.0f * s_) - bw < x + R(8.0f * s_)) {
        m = EtichetaMod();
        bw = Plafon(Lat(m, f)) + R(40.0f * s_);
    }
    const Drept br{W - R(12.0f * s_) - bw, ty, bw, th};
    const float hv = std::max(Hover(Id::ButonMod, 0), meniu_ ? 1.0f : 0.0f);
    l.Rotunjit(br, t.raza * s_, gfx::Amesteca(t.tabHover, t.tabAles, hv));
    l.Contur(br, t.raza * s_, Px(), t.tabMargine);
    Scrie(l, m, f, {br.x + R(12.0f * s_), br.y, br.w - R(36.0f * s_), br.h}, t.baraText);
    const float cx = br.Dreapta() - R(16.0f * s_), cy = br.y + br.h / 2;
    const float g = std::max(1.2f, 1.5f * s_);
    l.Linie(cx - 4.0f * s_, cy - 2.0f * s_, cx, cy + 2.0f * s_, g, t.baraText);
    l.Linie(cx, cy + 2.0f * s_, cx + 4.0f * s_, cy - 2.0f * s_, g, t.baraText);
    butonMod_ = br;
    Adauga(Id::ButonMod, 0, br);
    return h;
}

void Interfata::BaraJos(gfx::ListaDesen& l) {
    const Tema& t = Tm(modern_);
    const float h = R(26.0f * s_);
    const float y = static_cast<float>(h_) - h;
    const float W = static_cast<float>(w_);
    l.Degrade({0, y, W, h}, t.josSus, t.josJos);
    l.Dreptunghi({0, y, W, Px()}, t.josLinie);
    const Font f{11.0f * s_, false};
    // the version label in the corner
    const float ew = Plafon(Lat(date_.eticheta, f)) + 1;
    Scrie(l, date_.eticheta, f, {W - R(12.0f * s_) - ew, y, ew, h}, t.text2);
    if (!date_.mesaj.empty()) Scrie(l, date_.mesaj, f, {R(12.0f * s_), y, LocMesaj(W), h}, t.text, gfx::ModText::Date);
}

void Interfata::Taci(std::wstring& al) {
    if (!al.empty() && date_.mesaj == al) date_.mesaj.clear();
    al.clear();
}

void Interfata::Spune(const std::wstring& m, std::wstring& al, const std::wstring& titlu) {
    Taci(al);
    if (IncapeMesaj(m) || dialogDeschis_) {  // never over a window that waits for an answer
        date_.mesaj = al = m;
        return;
    }
    Dialog d;
    d.bun = false;
    d.titlu = titlu;
    d.text = m;
    ArataDialog(std::move(d));
}

float Interfata::LocMesaj(float latimeFereastra) {
    return latimeFereastra - (Plafon(Lat(date_.eticheta, {11.0f * s_, false})) + 1) - R(36.0f * s_);
}

void Interfata::BaraDerulare(gfx::ListaDesen& l, const Drept& r, float continut, int p) {
    // the one that scrolls now (the page, or the update window over it) is the one the mouse drags
    const bool activa = p == Derulabil();
    const int index = p == kDialog ? 1 : 0;
    const float viz = vizibilH_[p];
    if (activa) {
        pista_ = {};
        degetar_ = {};
    }
    if (continut <= viz + 0.5f || r.h <= 0) return;
    const Tema& t = Tm(modern_);
    const float dh = std::max(R(28.0f * s_), r.h * viz / continut);
    const float maxD = continut - viz;
    const float ty = r.y + (r.h - dh) * std::clamp(derulare_[p] / maxD, 0.0f, 1.0f);
    if (!modern_) l.Dreptunghi(r, C(t.pista));
    const Drept d{r.x + R(2.0f * s_), ty, r.w - R(4.0f * s_), dh};
    const float hv = std::max(Hover(Id::Degetar, index), activa && trage_ ? 1.0f : 0.0f);
    l.Rotunjit(d, d.w / 2, C(gfx::Amesteca(t.degetar, t.accent, 0.4f * hv)));
    if (!activa) return;  // the page's bar under the update window: drawn, not clickable
    pista_ = r;
    degetar_ = d;
    Adauga(Id::Pista, index, r);
    Adauga(Id::Degetar, index, d);
}

void Interfata::PaginaBiblioteca(gfx::ListaDesen& l, const Drept& r) {
    const Tema& t = Tm(modern_);
    const float m = R(16.0f * s_);
    float y = r.y + R(12.0f * s_);
    const int n = static_cast<int>(date_.jocuri.size());

    const std::wstring adauga = T(Text::AddFolder);
    const float bw = LatimeButon(adauga);
    const float bh = R(28.0f * s_);
    const Font fh{13.5f * s_, true};
    const std::wstring titlu = i18n::F(Text::LibraryCount, {{L"n", std::to_wstring(n)}});
    const float tw = Plafon(Lat(titlu, fh)) + 1;
    Scrie(l, titlu, fh, {r.x + m, y, tw, bh}, t.text);
    if (date_.scaneaza) {
        const float rx = r.x + m + tw + R(16.0f * s_);
        Rotita(l, rx, y + bh / 2, R(6.0f * s_));
        const std::wstring stop = T(Text::LibraryStop);
        const float ox = r.Dreapta() - m - bw - R(8.0f * s_) - LatimeButon(stop);
        Buton(l, Id::OpresteScanarea, 0, ox, y, stop, false);
        const float sx = rx + R(14.0f * s_);
        const float sw = ox - R(12.0f * s_) - sx;
        if (sw > 0) Scrie(l, TextScanare(), Font{12.0f * s_, false}, {sx, y, sw, bh}, t.text2, gfx::ModText::Date);
    }
    Buton(l, Id::AdaugaDosar, 0, r.Dreapta() - m - bw, y, adauga, false);
    y += bh + R(10.0f * s_);

    const Drept lista{r.x + m, y, r.w - 2 * m, std::max(0.0f, r.Jos() - m - y)};
    Panou(l, lista);
    lista_ = lista;
    const float bara = R(12.0f * s_);
    const Drept randuri{lista.x + Px(), lista.y + Px(), std::max(0.0f, lista.w - 2 * Px() - bara), std::max(0.0f, lista.h - 2 * Px())};
    vizibilH_[0] = randuri.h;
    randH_ = R(48.0f * s_);
    if (n == 0) {
        continutH_[0] = 0;
        if (!date_.scaneaza) {
            Drept cutie = lista.Micsorat(R(24.0f * s_));
            const Font f{13.0f * s_, false};
            if (cutie.w > 0 && cutie.h > 0 && date_.portabil) {  // the text, and the button it speaks of right under it
                gfx::OptiuniText o;
                o.mod = gfx::ModText::Paragraf;
                const float ht = Plafon(text_.Masoara(T(Text::LibraryEmpty), f, o, cutie.w).inaltime) + 1;
                cutie.y += std::max(0.0f, R((cutie.h - ht - R(12.0f * s_) - bh) / 2));
                cutie.h = ht;
                Buton(l, Id::AdaugaDosar, 1, cutie.x + (cutie.w - bw) / 2, cutie.y + ht + R(12.0f * s_), adauga, true);
            }
            if (cutie.w > 0 && cutie.h > 0)
                Scrie(l, T(Text::LibraryEmpty), f, cutie, t.text2, gfx::ModText::Paragraf, gfx::Aliniere::Centru, true);
        }
        return;
    }
    continutH_[0] = static_cast<float>(n) * randH_ + R(8.0f * s_);
    Limiteaza();

    const Font fb{11.0f * s_, true};
    // the badge column is as wide as the widest badge IN THIS LIST (it used to reserve the widest of all seven, so a list
    // without any .NET game still had a wide gap); the names stay in one column, as in Explorer
    std::vector<Text> insigne;  // the badge texts this list shows (a handful, whatever the number of games)
    for (const app::Joc& j : date_.jocuri) {
        const Text x = TextInsigna(j.tip);
        if (std::find(insigne.begin(), insigne.end(), x) == insigne.end()) insigne.push_back(x);
    }
    float colInsigna = 0;
    for (const Text x : insigne) colInsigna = std::max(colInsigna, Plafon(Lat(T(x), fb)));
    colInsigna += R(14.0f * s_);
    const std::wstring joaca = T(Text::Play);
    const float pw = LatimeButon(joaca, 76.0f * s_);
    const Font fn{13.0f * s_, false}, fc{11.0f * s_, false};

    Decupeaza(l, randuri);
    const float d = derulare_[0];
    const int prim = std::max(0, static_cast<int>(std::floor((d - R(4.0f * s_)) / randH_)));
    const int ultim = std::min(n - 1, static_cast<int>(std::floor((d + randuri.h) / randH_)));
    for (int i = prim; i <= ultim; ++i) {
        const app::Joc& j = date_.jocuri[static_cast<std::size_t>(i)];
        const float ry = R(randuri.y + R(4.0f * s_) + static_cast<float>(i) * randH_ - d);
        const Drept rr{randuri.x + R(4.0f * s_), ry, randuri.w - R(8.0f * s_), randH_ - R(4.0f * s_)};
        const bool sel = i == selectat_;
        const float hv = std::max({Hover(Id::Joc, i), Hover(Id::Joaca, i), Hover(Id::PrinMagazin, i)});
        const float raza = t.raza * s_;
        if (sel) {
            l.Degrade(rr, C(t.selSus), C(t.selJos), raza);
            l.Contur(rr, raza, Px(), C(t.selMargine));
        } else if (hv > 0) {
            l.Rotunjit(rr, raza, C(gfx::Opacitate(t.hoverRand, hv)));
            l.Contur(rr, raza, Px(), C(gfx::Opacitate(t.hoverMargine, hv)));
        }
        Adauga(Id::Joc, i, rr);
        // the architecture badge
        const std::wstring bt = T(TextInsigna(j.tip));
        const float bwid = Plafon(Lat(bt, fb)) + R(12.0f * s_);
        const float bhh = R(20.0f * s_);
        const Drept bd{rr.x + R(10.0f * s_), rr.y + R((rr.h - bhh) / 2), bwid, bhh};
        l.Rotunjit(bd, bhh / 2, C(CuloareInsigna(j.tip)));
        Scrie(l, bt, fb, bd, kAlb, gfx::ModText::Eticheta, gfx::Aliniere::Centru, true);
        const float nx = rr.x + R(10.0f * s_) + colInsigna + R(8.0f * s_);
        const float px = rr.Dreapta() - R(10.0f * s_) - pw;
        float dr = px;  // where the name has to end
        // the game's store starts it: offered on the chosen row, and shown wherever it is so
        if (SePoatePrinMagazin(i) && (sel || j.prinMagazin)) {
            const std::wstring prin = i18n::F(Text::PlayThrough, {{L"store", app::magazine::Nume(j.magazin)}});
            dr = px - R(6.0f * s_) - LatimeCasuta(prin);
            Casuta(l, Id::PrinMagazin, i, dr, rr.y + R((rr.h - R(28.0f * s_)) / 2), prin, j.prinMagazin);
        }
        const float nw = std::max(0.0f, dr - nx - R(10.0f * s_));
        Scrie(l, j.nume, fn, {nx, rr.y + R(4.0f * s_), nw, R(20.0f * s_)}, t.text, gfx::ModText::Date);
        float dupa = 0;  // the store's name, only where two rows are called the same
        if (j.cuMagazin) {
            const std::wstring al = app::magazine::Nume(j.magazin);
            const float mw = std::min(nw, Plafon(Lat(al, fb)) + 1);
            Scrie(l, al, fb, {nx, rr.y + R(23.0f * s_), mw, R(17.0f * s_)}, t.text2, gfx::ModText::Date);
            dupa = std::min(nw, mw + R(8.0f * s_));
        }
        Scrie(l, j.exe, fc, {nx + dupa, rr.y + R(23.0f * s_), nw - dupa, R(17.0f * s_)}, t.text2, gfx::ModText::Cale);  // the exe's name stays
        Buton(l, Id::Joaca, i, px, rr.y + R((rr.h - R(28.0f * s_)) / 2), joaca, sel || hv > 0.5f, true, 76.0f * s_);
    }
    GataDecupaj(l);
    BaraDerulare(l, {lista.Dreapta() - Px() - bara, lista.y + Px(), bara, std::max(0.0f, lista.h - 2 * Px())}, continutH_[0], 0);
}

void Interfata::PaginaSetari(gfx::ListaDesen& l, const Drept& r) {
    const Tema& t = Tm(modern_);
    const float bara = R(12.0f * s_);
    const float m = R(24.0f * s_);
    const float lat = std::max(0.0f, std::min(r.w - 2 * m - bara, R(720.0f * s_)));
    vizibilH_[1] = r.h;
    Limiteaza();
    Decupeaza(l, r);
    const float x = r.x + m;
    const float margine = R(16.0f * s_);
    const float y0 = r.y + margine - derulare_[1];
    float y = y0;
    const float pad = R(10.0f * s_);
    const float rand = R(28.0f * s_);
    const Font fs{13.5f * s_, true};
    const auto Bloc = [&](Text titlu, float continut) {
        Scrie(l, T(titlu), fs, {x, y, lat, R(24.0f * s_)}, t.text);
        y += R(28.0f * s_);
        Panou(l, {x, y, lat, continut + 2 * pad});
        const float interior = y + pad;
        y += continut + 2 * pad + R(18.0f * s_);
        return interior;
    };
    const float xi = x + pad, li = lat - 2 * pad;

    // the language
    float yi = Bloc(Text::Language, 2 * rand);
    for (int i = 0; i < 2; ++i) {
        const i18n::Limba lb = i18n::kLimbi[i];
        Radio(l, Id::Limba, i, xi, yi, li, i18n::NumeNativ(lb), {}, i18n::Curenta() == lb);
        yi += rand;
    }

    // the graphics mode (the same choice as the top bar's menu)
    yi = Bloc(Text::GraphicsMode, 3 * rand);
    const bool permis = ModernPermis(date_.placa);
    Radio(l, Id::ModOpt, 0, xi, yi, li, T(Text::GfxAuto), T(Text::GfxAutoHint), date_.modAles == app::ModGrafic::Auto);
    Radio(l, Id::ModOpt, 1, xi, yi + rand, li, T(Text::GfxClassic), T(Text::GfxClassicHint), date_.modAles == app::ModGrafic::Classic);
    Radio(l, Id::ModOpt, 2, xi, yi + 2 * rand, li, T(Text::GfxModern), T(permis ? Text::GfxModernHint : Text::GfxModernNeeds),
          date_.modAles == app::ModGrafic::Modern, permis);

    // updates
    yi = Bloc(Text::Updates, 3 * rand + R(8.0f * s_) + R(28.0f * s_));
    for (int i = 0; i < static_cast<int>(std::size(kModuriUpdate)); ++i) {
        Radio(l, Id::UpdOpt, i, xi, yi, li, T(kModuriUpdate[i].text), {}, date_.updateuri == kModuriUpdate[i].mod);
        yi += rand;
    }
    yi += R(8.0f * s_);
    const float b1 = Buton(l, Id::CautaUpd, 0, xi + R(8.0f * s_), yi, T(Text::CheckForUpdates), false);
    Buton(l, Id::DinFisier, 0, xi + R(8.0f * s_) + b1 + R(8.0f * s_), yi, T(Text::InstallFromFile), false);

    // the library's folders
    const int nd = static_cast<int>(date_.dosare.size());
    const float randDosar = R(34.0f * s_);
    const float continut = static_cast<float>(nd) * randDosar + R(6.0f * s_) + R(28.0f * s_);
    yi = Bloc(Text::LibraryFolders, continut);
    const Font f{12.0f * s_, false};
    const std::wstring sterge = T(Text::Remove);
    const float sw = LatimeButon(sterge);
    for (int i = 0; i < nd; ++i) {
        const float tx = xi + R(8.0f * s_);
        Scrie(l, date_.dosare[static_cast<std::size_t>(i)], f, {tx, yi, std::max(0.0f, li - sw - R(28.0f * s_)), randDosar}, t.text,
              gfx::ModText::Cale);  // a folder: its last part stays
        Buton(l, Id::StergeDosar, i, xi + li - R(8.0f * s_) - sw, yi + R((randDosar - R(28.0f * s_)) / 2), sterge, false);
        yi += randDosar;
    }
    yi += R(6.0f * s_);
    Buton(l, Id::AdaugaDosar, 0, xi + R(8.0f * s_), yi, T(Text::AddFolder), false);

    continutH_[1] = margine * 2 + (y - R(18.0f * s_)) - y0;  // the same margin under the last panel as above the first
    GataDecupaj(l);
    BaraDerulare(l, {r.Dreapta() - bara, r.y, bara, r.h}, continutH_[1], 1);
}

float Interfata::Paragraf(gfx::ListaDesen& l, std::wstring_view markdown, float x, float y, float latime) {
    const Tema& t = Tm(modern_);
    std::wstring s;
    std::vector<gfx::Stil> st;
    std::vector<std::wstring> leg;
    Markdown(markdown, s, st, leg);
    const Font f{12.0f * s_, false};
    gfx::OptiuniText om;
    om.mod = gfx::ModText::Paragraf;
    om.stiluri = &st;
    const float h = Plafon(text_.Masoara(s, f, om, latime).inaltime) + 1;
    std::vector<gfx::ZonaLegatura> zl;
    gfx::OptiuniText o = om;
    o.culoareLegatura = C(t.legatura);
    o.zoneLegaturi = &zl;
    text_.Scrie(l, s, f, {x, y, latime, h}, C(t.text), o);
    for (const gfx::ZonaLegatura& z : zl) {
        if (z.stil < 0 || static_cast<std::size_t>(z.stil) >= leg.size()) continue;
        std::wstring adresa = app::LegaturaParagraf(leg[static_cast<std::size_t>(z.stil)], i18n::Cod(i18n::Curenta()));
        if (adresa.empty()) continue;  // only the site's own pages and Microsoft's two KB3140245 pages (app/Legaturi.h)
        url_.push_back(std::move(adresa));
        Adauga(Id::Legatura, static_cast<int>(url_.size()) - 1, z.r);
    }
    return h;
}

void Interfata::PaginaFisa(gfx::ListaDesen& l, const Drept& r) {
    const Tema& t = Tm(modern_);
    const float bara = R(12.0f * s_);
    const float m = R(24.0f * s_);
    const float lat = std::max(0.0f, std::min(r.w - 2 * m - bara, R(760.0f * s_)));
    vizibilH_[2] = r.h;
    Limiteaza();
    Decupeaza(l, r);
    const float x = r.x + m;
    const float margine = R(16.0f * s_);
    const float y0 = r.y + margine - derulare_[2];
    float y = y0;
    const float pad = R(14.0f * s_);
    const Font f{12.0f * s_, false}, fk{12.0f * s_, true};
    const float rand = R(24.0f * s_);

    // the label, big
    const Font fm{22.0f * s_, true};
    const float hEt = R(34.0f * s_);
    Panou(l, {x, y, lat, hEt + rand + 2 * pad});
    Scrie(l, date_.eticheta, fm, {x + pad, y + pad, lat - 2 * pad, hEt}, t.text);
    const std::wstring canal = std::wstring(T(Text::Channel)) + L": " + TextCanal();
    Scrie(l, canal, f, {x + pad, y + pad + hEt, lat - 2 * pad, rand}, t.text2);
    y += hEt + rand + 2 * pad + R(16.0f * s_);

    // key: value
    struct Rand {
        std::wstring cheie, valoare;
        int extra = 0;  // 1 = the SHA-256 row (Copy + the official check)
        std::wstring sub;
        float hSub = 0;  // the second line's height: one row, or more when the text wraps
    };
    // Each row is a fact, and each says here where it comes from. A new one too
    std::vector<Rand> rr;
    rr.push_back({T(Text::FullVersion), date_.versiuneCompleta});         // written into the program when it was built (BuildInfo.h, the compiler)
    rr.push_back({L"SHA-256", TextSha(), 1, TextPotrivire()});            // worked out from the running file; compared with the signed list of the installed version
    rr.push_back({T(Text::Owner), T(Text::OwnerName)});                   // ours
    // Windows' own answer about itself, and the revision from the registry when installed (WindowsVersion.h, Reg.h)
    std::wstring subWindows = X86PeX64() ? T(Text::X86OnX64) : L"";
    if (date_.windows.compat) subWindows += (subWindows.empty() ? L"" : L"\n") + std::wstring(T(Text::CompatModeOn));
    rr.push_back({L"Windows", TextWindows(), 0, std::move(subWindows)});
    rr.push_back({T(Text::GraphicsMode), EtichetaMod()});                 // what is drawn now
    rr.push_back({T(Text::GfxEngine), TextMotor()});                      // the engine that this window has (gfx::Motor::Tip)
    rr.push_back({T(Text::GfxCard), date_.numePlaca.empty() ? std::wstring(L"—") : date_.numePlaca});  // its name in Windows (DXGI, Direct3D 9)
    rr.push_back({T(Text::GfxDirectX), TextDirectX()});                   // asked of Windows and of the card's driver (gfx/DirectX.h)
    float colK = 0;
    for (const Rand& x2 : rr) colK = std::max(colK, Plafon(Lat(x2.cheie, fk)));
    colK += R(16.0f * s_);
    gfx::OptiuniText op;
    op.mod = gfx::ModText::Paragraf;
    for (Rand& x2 : rr) {
        if (x2.sub.empty()) continue;
        x2.hSub = rand;
        if (x2.extra == 1) continue;  // the official check's short line, with its icon
        const float hText = Plafon(text_.Masoara(x2.sub, f, op, std::max(0.0f, lat - 2 * pad - colK)).inaltime) + 1;
        if (hText > rand) x2.hSub = hText + R(4.0f * s_);
    }
    float hTabel = 0;
    for (const Rand& x2 : rr) hTabel += rand + x2.hSub + R(4.0f * s_);
    hTabel += rand + R(8.0f * s_);  // the links
    // a link at (lx, ly): returns its width
    const auto Leaga = [&](const std::wstring& text, const std::wstring& adresa, float lx, float ly) {
        const float lw = Plafon(Lat(text, f)) + 1;
        url_.push_back(adresa);
        const int idx = static_cast<int>(url_.size()) - 1;
        const Culoare c = gfx::Amesteca(t.legatura, t.text, 0.35f * Hover(Id::Legatura, idx));
        const Drept lr{lx, ly, lw, rand};
        Scrie(l, text, f, lr, c);
        l.Dreptunghi({lx, R(ly + rand / 2 + 7.0f * s_), lw - 1, Px()}, C(c));
        Adauga(Id::Legatura, idx, lr);
        return lw;
    };
    Panou(l, {x, y, lat, hTabel + 2 * pad});
    float yi = y + pad;
    const std::wstring copiaza = T(Text::Copy);
    const float cw = LatimeButon(copiaza);
    for (const Rand& x2 : rr) {
        Scrie(l, x2.cheie, fk, {x + pad, yi, colK, rand}, t.text);
        const float vx = x + pad + colK;
        float vw = lat - 2 * pad - colK;
        if (x2.extra == 1 && !date_.sha256.empty()) {
            vw -= cw + R(8.0f * s_);
            Buton(l, Id::CopiazaSha, 0, vx + vw + R(8.0f * s_), yi + R((rand - R(28.0f * s_)) / 2), copiaza, false);
        }
        Scrie(l, x2.valoare, f, {vx, yi, std::max(0.0f, vw), rand}, t.text, gfx::ModText::Date);
        yi += rand;
        if (!x2.sub.empty()) {
            float sx = vx;
            if (x2.extra == 1 && date_.potrivire >= 0) {
                const float ic = R(14.0f * s_);
                if (date_.potrivire == 1) {
                    l.Cerc(sx + ic / 2, yi + rand / 2, ic / 2, C(Rgba(0x2E, 0x9A, 0x48)));
                    Bifa(l, sx + ic * 0.18f, yi + rand / 2 - ic * 0.32f, ic * 0.64f, kAlb);
                } else {
                    Avertisment(l, sx, yi + R((rand - ic) / 2), ic, Rgba(0xE0, 0x8A, 0x10));
                }
                sx += ic + R(6.0f * s_);
            }
            Scrie(l, x2.sub, f, {sx, yi, std::max(0.0f, x + lat - pad - sx), x2.hSub}, t.text2,
                  x2.hSub > rand ? gfx::ModText::Paragraf : gfx::ModText::Eticheta);
            yi += x2.hSub;
        }
        yi += R(4.0f * s_);
    }
    // the links: the site, the code, the licence
    yi += R(8.0f * s_);
    float lx = x + pad;
    const std::wstring legaturi[] = {T(Text::LinkSite), T(Text::LinkCode), T(Text::LinkLicense)};
    const std::wstring adrese[] = {app::LegaturaSite(L"", ""), app::LegaturaCod(), app::LegaturaLicenta()};
    for (int i = 0; i < 3; ++i) lx += Leaga(legaturi[i], adrese[i], lx, yi) + R(20.0f * s_);
    y += hTabel + 2 * pad + R(16.0f * s_);

    const float lp = lat - 2 * pad;
    std::wstring dummy;
    const Font fs{13.5f * s_, true};
    std::vector<gfx::Stil> st;
    std::vector<std::wstring> leg;
    gfx::OptiuniText om;
    om.mod = gfx::ModText::Paragraf;

    // the last online update check: only on this PC; Delete removes its file.
    // Measured first, then drawn over its panel.
    {
        const auto rv = RanduriVerificare();
        float colV = 0;
        for (const auto& p : rv) colV = std::max(colV, Plafon(Lat(p.first, fk)));
        colV += R(16.0f * s_);
        Markdown(T(Text::LastCheckNote), dummy, st, leg);
        om.stiluri = &st;
        const float hNota = Plafon(text_.Masoara(dummy, f, om, lp).inaltime) + 1;
        const float hRanduri = rv.empty() ? rand + R(4.0f * s_) : static_cast<float>(rv.size()) * (rand + R(4.0f * s_));
        const float hButon = rv.empty() ? 0.0f : R(28.0f * s_) + R(10.0f * s_);
        const float hV = R(28.0f * s_) + hRanduri + R(6.0f * s_) + hNota + R(10.0f * s_) + hButon;
        Panou(l, {x, y, lat, hV + 2 * pad});
        float yv = y + pad;
        Scrie(l, T(Text::LastCheck), fs, {x + pad, yv, lp, R(24.0f * s_)}, t.text);
        yv += R(28.0f * s_);
        if (rv.empty()) {
            Scrie(l, T(Text::LastCheckNone), f, {x + pad, yv, lp, rand}, t.text2);
            yv += rand + R(4.0f * s_);
        }
        for (const auto& p : rv) {
            Scrie(l, p.first, fk, {x + pad, yv, colV, rand}, t.text);
            Scrie(l, p.second, f, {x + pad + colV, yv, std::max(0.0f, lp - colV), rand}, t.text, gfx::ModText::Date);
            yv += rand + R(4.0f * s_);
        }
        yv += R(6.0f * s_);
        yv += Paragraf(l, T(Text::LastCheckNote), x + pad, yv, lp) + R(10.0f * s_);
        if (!rv.empty()) Buton(l, Id::StergeVerificare, 0, x + pad, yv, T(Text::Delete), false);
        y += hV + 2 * pad + R(16.0f * s_);
    }

    // Windows 7 only: updates over the internet need KB3140245's TLS 1.2, with links to
    // Microsoft's own pages. Measured first, then drawn over its panel.
    if (Windows7()) {
        Markdown(T(Text::Win7Help), dummy, st, leg);
        om.stiluri = &st;
        const float hW = R(28.0f * s_) + Plafon(text_.Masoara(dummy, f, om, lp).inaltime) + 1;
        Panou(l, {x, y, lat, hW + 2 * pad});
        float yw = y + pad;
        Scrie(l, T(Text::Win7HelpTitle), fs, {x + pad, yw, lp, R(24.0f * s_)}, t.text);
        yw += R(28.0f * s_);
        Paragraf(l, T(Text::Win7Help), x + pad, yw, lp);
        y += hW + 2 * pad + R(16.0f * s_);
    }

    // About the project: measured first, then drawn over its panel
    const Text despre[] = {Text::AboutWho1, Text::AboutWho2, Text::AboutWho3};
    float hDespre = R(28.0f * s_);
    for (const Text p : despre) {
        Markdown(T(p), dummy, st, leg);
        om.stiluri = &st;
        hDespre += Plafon(text_.Masoara(dummy, f, om, lp).inaltime) + 1 + R(10.0f * s_);
    }
    Panou(l, {x, y, lat, hDespre + 2 * pad});
    float ya = y + pad;
    Scrie(l, T(Text::AboutWhoTitle), fs, {x + pad, ya, lp, R(24.0f * s_)}, t.text);
    ya += R(28.0f * s_);
    for (const Text p : despre) ya += Paragraf(l, T(p), x + pad, ya, lp) + R(10.0f * s_);
    y += hDespre + 2 * pad + R(16.0f * s_);

    Buton(l, Id::CopiazaTot, 0, x, y, T(Text::CopyAll), true);
    y += R(28.0f * s_);

    continutH_[2] = margine * 2 + y - y0;  // the same margin under the last button as above the first panel
    GataDecupaj(l);
    BaraDerulare(l, {r.Dreapta() - bara, r.y, bara, r.h}, continutH_[2], 2);
}

void Interfata::Meniu(gfx::ListaDesen& l) {
    if (!meniu_) return;
    const Tema& t = Tm(modern_);
    const bool instant = faraAnimatii_ || !modern_;
    const float a = instant ? 1.0f : Netezit(std::clamp(static_cast<float>((timp_ - meniuT0_) / 0.12), 0.0f, 1.0f));
    alfa_ = a;
    const Font fn{12.0f * s_, false}, fi{11.0f * s_, false};
    const bool permis = ModernPermis(date_.placa);
    const std::wstring nume[3] = {T(Text::GfxAuto), T(Text::GfxClassic), T(Text::GfxModern)};
    const std::wstring indicii[3] = {T(Text::GfxAutoHint), T(Text::GfxClassicHint), T(permis ? Text::GfxModernHint : Text::GfxModernNeeds)};
    float lat = 0;
    for (int i = 0; i < 3; ++i) lat = std::max({lat, Plafon(Lat(nume[i], fn)), Plafon(Lat(indicii[i], fi))});
    const float stanga = R(30.0f * s_);
    const float w = lat + stanga + R(20.0f * s_);
    const float ih = R(42.0f * s_), pad = R(6.0f * s_);
    const float x = std::max(R(8.0f * s_), butonMod_.Dreapta() - w);
    const float y = butonMod_.Jos() + R(4.0f * s_) - R((1.0f - a) * 6.0f * s_);
    const Drept r{x, y, w, 3 * ih + 2 * pad};

    Adauga(Id::Fundal, 0, {0, 0, static_cast<float>(w_), static_cast<float>(h_)});  // a click outside closes it
    Panou(l, r);
    for (int i = 0; i < 3; ++i) {
        const bool activ = i != 2 || permis;
        const Drept ir{r.x + pad, r.y + pad + static_cast<float>(i) * ih, r.w - 2 * pad, ih};
        const float hv = activ ? Hover(Id::OptiuneMeniu, i) : 0.0f;
        if (hv > 0) l.Rotunjit(ir, t.raza * s_, C(gfx::Opacitate(t.selSus, hv)));
        if (static_cast<int>(date_.modAles) == i) Bifa(l, ir.x + R(8.0f * s_), ir.y + R((ih - 14.0f * s_) / 2), R(14.0f * s_), t.accent);
        Scrie(l, nume[i], fn, {ir.x + stanga, ir.y + R(4.0f * s_), lat + 1, R(18.0f * s_)}, activ ? t.text : t.text2);
        Scrie(l, indicii[i], fi, {ir.x + stanga, ir.y + R(22.0f * s_), lat + 1, R(16.0f * s_)}, t.text2);
        Adauga(Id::OptiuneMeniu, i, ir, activ);
    }
    alfa_ = 1.0f;
}

void Interfata::PuneJocurile(std::vector<app::Joc> jocuri) {
    const bool laFel = std::equal(jocuri.begin(), jocuri.end(), date_.jocuri.begin(), date_.jocuri.end(),
                                  [](const app::Joc& a, const app::Joc& b) { return a.exe == b.exe && a.cheie == b.cheie; });
    date_.jocuri = std::move(jocuri);
    if (laFel) return;
    const auto alListei = [](Id id) { return id == Id::Joc || id == Id::Joaca || id == Id::PrinMagazin; };
    std::erase_if(zone_, [&](const Zona& z) { return alListei(z.id); });
    if (alListei(jos_)) jos_ = Id::Nimic, josIndex_ = -1;
    if (alListei(clic_)) clic_ = Id::Nimic, clicIndex_ = -1;
}

void Interfata::ArataDialog(Dialog d) {
    dialog_ = std::move(d);
    dialogDeschis_ = true;
    dialogT0_ = kLaCadru;
    derulare_[kDialog] = tinta_[kDialog] = continutH_[kDialog] = vizibilH_[kDialog] = 0;
    meniu_ = false;
    trage_ = false;
    jos_ = Id::Nimic;  // a click that began on the page does not end on the window's buttons
    josIndex_ = -1;
}

void Interfata::InchideDialog() {
    dialogDeschis_ = false;
    trage_ = false;
}

// The update window: the page dims behind it; the title with its sign, the message and the changelog scroll; the buttons stay
// at the bottom. Every text gets its whole measured height, so nothing is clipped at any size (ui.no_clipped_text).
void Interfata::DeseneazaDialog(gfx::ListaDesen& l) {
    if (!dialogDeschis_) return;
    const Tema& t = Tm(modern_);
    const bool instant = faraAnimatii_ || !modern_;
    const float a = instant ? 1.0f : Netezit(std::clamp(static_cast<float>((timp_ - dialogT0_) / 0.15), 0.0f, 1.0f));
    const float W = static_cast<float>(w_), H = static_cast<float>(h_);
    alfa_ = a;
    l.Dreptunghi({0, 0, W, H}, C(modern_ ? Rgba(0x0B, 0x1E, 0x36, 110) : Rgba(0x1E, 0x2C, 0x3C, 90)));
    Adauga(Id::DialogFundal, 0, {0, 0, W, H});  // the page behind does not answer while the window waits

    const float m = R(16.0f * s_), pad = R(20.0f * s_), bara = R(12.0f * s_);
    const float pw = std::max(0.0f, std::min(W - 2 * m, R(600.0f * s_)));
    const float lat = std::max(0.0f, pw - 2 * pad - bara);
    const Font ft{15.0f * s_, true}, f{12.0f * s_, false}, fs{12.5f * s_, true};
    gfx::OptiuniText op;
    op.mod = gfx::ModText::Paragraf;
    const auto Inalt = [&](const std::wstring& s, const Font& fo, float w) { return Plafon(text_.Masoara(s, fo, op, w).inaltime) + 1; };

    const float icon = R(22.0f * s_), gIcon = R(10.0f * s_), bulX = R(16.0f * s_);
    const float latTitlu = std::max(0.0f, lat - icon - gIcon);
    const float hTitlu = std::max(icon, Inalt(dialog_.titlu, ft, latTitlu));
    const float hText = dialog_.text.empty() ? 0.0f : Inalt(dialog_.text, f, lat);
    float continut = hTitlu + (hText > 0 ? R(10.0f * s_) + hText : 0.0f) + R(2.0f * s_);
    for (const Dialog::Sectiune& sc : dialog_.sectiuni) {
        continut += R(14.0f * s_) + Inalt(sc.titlu, fs, lat) + R(4.0f * s_);
        for (const std::wstring& r : sc.randuri) continut += Inalt(r, f, lat - bulX) + R(3.0f * s_);
    }
    const float hBut = R(28.0f * s_), gBut = R(16.0f * s_);
    const float vis = std::min(continut, std::max(0.0f, H - 2 * m - 2 * pad - gBut - hBut));
    const float ph = pad + vis + gBut + hBut + pad;
    const float px = R((W - pw) / 2), py = R((H - ph) / 2) - R((1.0f - a) * 8.0f * s_);
    vizibilH_[kDialog] = vis;
    continutH_[kDialog] = continut;
    Limiteaza();

    Panou(l, {px, py, pw, ph});
    const float x = px + pad;
    Decupeaza(l, {x, py + pad, lat, vis});
    float y = py + pad - derulare_[kDialog];
    if (dialog_.bun) {
        l.Rotunjit({x, y, icon, icon}, icon / 2, C(Rgba(0x2E, 0x9D, 0x4A)));
        Bifa(l, x + icon * 0.2f, y + icon * 0.2f, icon * 0.6f, kAlb);
    } else {
        Avertisment(l, x, y, icon, Rgba(0xE0, 0x9A, 0x10));
    }
    Scrie(l, dialog_.titlu, ft, {x + icon + gIcon, y, latTitlu, hTitlu}, t.text, gfx::ModText::Paragraf, gfx::Aliniere::Stanga, true);
    y += hTitlu;
    if (hText > 0) {
        y += R(10.0f * s_);
        Scrie(l, dialog_.text, f, {x, y, lat, hText}, t.text, gfx::ModText::Paragraf, gfx::Aliniere::Stanga, false);
        y += hText;
    }
    for (const Dialog::Sectiune& sc : dialog_.sectiuni) {
        y += R(14.0f * s_);
        const float hs = Inalt(sc.titlu, fs, lat);
        Scrie(l, sc.titlu, fs, {x, y, lat, hs}, t.text, gfx::ModText::Paragraf, gfx::Aliniere::Stanga, false);
        y += hs + R(4.0f * s_);
        for (const std::wstring& r : sc.randuri) {
            const float hr = Inalt(r, f, lat - bulX);
            l.Rotunjit({x + R(4.0f * s_), y + R(6.0f * s_), R(5.0f * s_), R(5.0f * s_)}, R(2.5f * s_), C(t.text2));
            Scrie(l, r, f, {x + bulX, y, lat - bulX, hr}, t.text, gfx::ModText::Paragraf, gfx::Aliniere::Stanga, false);
            y += hr + R(3.0f * s_);
        }
    }
    GataDecupaj(l);
    BaraDerulare(l, {px + pw - R(6.0f * s_) - bara, py + pad, bara, vis}, continut, kDialog);

    // the buttons: Install + Not now, or OK; the first one is what Enter does
    const float by = py + ph - pad - hBut;
    l.Dreptunghi({x, by - R(8.0f * s_) - Px(), pw - 2 * pad, Px()}, C(t.panouMargine));
    const float minB = R(88.0f * s_);
    if (dialog_.instaleaza) {
        const std::wstring nu = T(Text::NotNow), da = T(Text::UpdateInstall);
        const float wNu = LatimeButon(nu, minB), wDa = LatimeButon(da, minB);
        Buton(l, Id::DialogInchide, 0, px + pw - pad - wNu, by, nu, false, true, minB);
        Buton(l, Id::DialogInstaleaza, 0, px + pw - pad - wNu - R(8.0f * s_) - wDa, by, da, true, true, minB);
    } else {
        const std::wstring ok = T(Text::Ok);
        Buton(l, Id::DialogInchide, 0, px + pw - pad - LatimeButon(ok, minB), by, ok, true, true, minB);
    }
    alfa_ = 1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------
// the frame

void Interfata::Anima(double timp) {
    if (timpAnterior_ < 0) timpAnterior_ = timp;
    const float dt = static_cast<float>(std::clamp(timp - timpAnterior_, 0.0, 0.1));
    timpAnterior_ = timp;
    timp_ = timp;
    for (double* t0 : {&paginaT0_, &meniuT0_, &dialogT0_})
        if (*t0 == kLaCadru) *t0 = timp;
    seMisca_ = false;
    const bool instant = faraAnimatii_ || !Modern();
    if (subMouse_ && hover_.find(subMouse_) == hover_.end()) hover_[subMouse_] = instant ? 1.0f : 0.0f;
    for (auto it = hover_.begin(); it != hover_.end();) {
        const float tinta = it->first == subMouse_ ? 1.0f : 0.0f;
        if (instant) {
            it->second = tinta;
        } else {
            const float pas = dt / 0.12f;
            it->second = tinta > it->second ? std::min(tinta, it->second + pas) : std::max(tinta, it->second - pas);
        }
        if (it->second != tinta) seMisca_ = true;
        if (tinta == 0.0f && it->second <= 0.0f) it = hover_.erase(it);
        else ++it;
    }
    for (int p = 0; p <= kDialog; ++p) {
        const float d = tinta_[p] - derulare_[p];
        if (instant || std::fabs(d) < 0.5f) {
            derulare_[p] = tinta_[p];
        } else {
            derulare_[p] += d * std::min(1.0f, dt * 16.0f);
            seMisca_ = true;
        }
    }
    if (!instant && meniu_ && timp_ - meniuT0_ < 0.12) seMisca_ = true;
    if (!instant && dialogDeschis_ && timp_ - dialogT0_ < 0.15) seMisca_ = true;
    // the spinner has 10 steps a second and a scan can take minutes: the window's timer draws it, not every refresh of the screen
}

void Interfata::Limiteaza() {
    for (int p = 0; p <= kDialog; ++p) {
        const float maxD = std::max(0.0f, continutH_[p] - vizibilH_[p]);
        tinta_[p] = std::clamp(tinta_[p], 0.0f, maxD);
        derulare_[p] = std::clamp(derulare_[p], 0.0f, maxD);
    }
}

bool Interfata::Construieste(gfx::ListaDesen& l, int w, int h, float scara, double timp) {
    w_ = std::max(1, w);
    h_ = std::max(1, h);
    s_ = scara >= 0.5f ? scara : 1.0f;
    Anima(timp);
    modern_ = Modern();
    if (dialogDeschis_) meniu_ = false;
    zone_.clear();
    decupaje_.clear();
    url_.clear();
    const int n = static_cast<int>(date_.jocuri.size());
    if (selectat_ >= n) selectat_ = n - 1;

    const Tema& t = Tm(modern_);
    alfa_ = 1.0f;
    l.Incepe(w_, h_, t.fundalJos);
    const float W = static_cast<float>(w_), H = static_cast<float>(h_);
    l.Degrade({0, 0, W, H}, t.fundalSus, t.fundalJos);
    if (modern_) l.Degrade({0, 0, W, R(H * 0.35f)}, Rgba(255, 255, 255, 60), Rgba(255, 255, 255, 0));

    const float y = BaraSus(l);
    const float jos = H - R(26.0f * s_);
    continut_ = {0, y, W, std::max(0.0f, jos - y)};

    float a = 1.0f;
    if (modern_ && !faraAnimatii_ && paginaT0_ >= 0) {
        a = std::clamp(static_cast<float>((timp_ - paginaT0_) / 0.18), 0.0f, 1.0f);
        if (a < 1.0f) seMisca_ = true;
        a = Netezit(a);
    }
    alfa_ = a;
    Drept pagina = continut_;
    pagina.y += R((1.0f - a) * 8.0f * s_);
    Decupeaza(l, continut_);
    switch (pagina_) {
        case Pagina::Biblioteca: PaginaBiblioteca(l, pagina); break;
        case Pagina::Setari: PaginaSetari(l, pagina); break;
        case Pagina::Fisa: PaginaFisa(l, pagina); break;
    }
    GataDecupaj(l);
    alfa_ = 1.0f;
    BaraJos(l);
    Meniu(l);
    DeseneazaDialog(l);

    const Zona* z = inauntru_ ? Gaseste(mx_, my_) : nullptr;
    const std::uint64_t sub = z && z->activ ? Cheie(z->id, z->index) : 0;
    // what is under a mouse that stands still has changed (the wheel, another page, a window that closed): this frame lit up the old one, so there is one more
    if (sub != subMouse_) seMisca_ = true;
    subMouse_ = sub;
    return seMisca_;
}

// ---------------------------------------------------------------------------------------------------------------------------
// input

const Interfata::Zona* Interfata::Gaseste(float x, float y) const {
    for (auto it = zone_.rbegin(); it != zone_.rend(); ++it)
        if (it->r.Contine(x, y)) return &*it;
    return nullptr;
}

bool Interfata::GasesteZona(Id id, int index, gfx::Drept* r) const {
    for (const Zona& z : zone_)
        if (z.id == id && z.index == index) {
            if (r) *r = z.r;
            return true;
        }
    return false;
}

bool Interfata::PesteLegatura() const { return subMouse_ != 0 && (subMouse_ >> 32) == static_cast<std::uint64_t>(Id::Legatura); }

bool Interfata::Misca(float x, float y) {
    mx_ = x;
    my_ = y;
    inauntru_ = true;
    if (trage_) {
        const int p = Derulabil();
        const float maxD = std::max(0.0f, continutH_[p] - vizibilH_[p]);
        const float cursa = pista_.h - degetar_.h;
        if (cursa > 0) {
            const float f = std::clamp((y - trageDy_ - pista_.y) / cursa, 0.0f, 1.0f);
            tinta_[p] = derulare_[p] = f * maxD;
        }
        return true;
    }
    const Zona* z = Gaseste(x, y);
    const std::uint64_t k = z && z->activ ? Cheie(z->id, z->index) : 0;
    if (k == subMouse_) return false;
    subMouse_ = k;
    return true;
}

bool Interfata::Iese() {
    inauntru_ = false;
    const bool era = subMouse_ != 0;
    subMouse_ = 0;
    return era;
}

bool Interfata::Jos(float x, float y) {
    Misca(x, y);
    const Zona* z = Gaseste(x, y);
    clic_ = jos_ = z && z->activ ? z->id : Id::Nimic;
    clicIndex_ = josIndex_ = z && z->activ ? z->index : -1;
    if (!z || !z->activ) return true;
    const int p = Derulabil();
    if (z->id == Id::Joc) selectat_ = z->index;
    if (z->id == Id::Degetar) {
        trage_ = true;
        trageDy_ = y - z->r.y;
    }
    if (z->id == Id::Pista) {
        const float pas = vizibilH_[p] * 0.9f;
        tinta_[p] += y < degetar_.y ? -pas : pas;
        Limiteaza();
    }
    return true;
}

Actiune Interfata::Sus(float x, float y) {
    Actiune a;
    const bool tras = trage_;
    trage_ = false;
    const Zona* z = Gaseste(x, y);
    if (!tras && z && z->activ && z->id == jos_ && z->index == josIndex_) a = Activeaza(*z);
    jos_ = Id::Nimic;
    josIndex_ = -1;
    return a;
}

namespace {
// pressed twice, these only do the same thing again, or go on (the scrollbar's track, page after page). Not here: what removes, installs, starts or opens
// something, and what closes a window or a menu
bool DeDouaOri(Interfata::Id id) {
    using Id = Interfata::Id;
    return id == Id::Tab || id == Id::ModOpt || id == Id::Limba || id == Id::UpdOpt || id == Id::Pista || id == Id::Degetar || id == Id::CopiazaTot || id == Id::CopiazaSha;
}
}  // namespace

Actiune Interfata::DubluClick(float x, float y) {
    const Zona* z = Gaseste(x, y);
    const bool acelasi = z && z->activ && z->id == clic_ && z->index == clicIndex_;
    // the first press chose the row, and its box came under the mouse: the second one is still the row's. What appears on the chosen row never takes it
    const bool peRand = z && z->activ && clic_ == Id::Joc && z->index == clicIndex_ && (z->id == Id::Joc || z->id == Id::PrinMagazin);
    if (acelasi && DeDouaOri(z->id)) {
        Jos(x, y);
        return {};
    }
    Misca(x, y);
    clic_ = jos_ = Id::Nimic;
    clicIndex_ = josIndex_ = -1;
    if (!peRand) return {};
    selectat_ = z->index;
    Actiune a;
    a.ce = Ce::Joaca;
    a.index = z->index;
    return a;
}

Actiune Interfata::Activeaza(const Zona& z) {
    Actiune a;
    switch (z.id) {
        case Id::Fundal: meniu_ = false; break;
        case Id::Tab:
            ArataPagina(static_cast<Pagina>(z.index));
            a.ce = Ce::Pagina;
            a.pagina = pagina_;
            break;
        case Id::ButonMod:
            meniu_ = !meniu_;
            meniuT0_ = kLaCadru;
            break;
        case Id::OptiuneMeniu:
        case Id::ModOpt:
            meniu_ = false;
            a.ce = Ce::ModGrafic;
            a.mod = static_cast<app::ModGrafic>(z.index);
            break;
        case Id::Joaca:
            selectat_ = z.index;
            a.ce = Ce::Joaca;
            a.index = z.index;
            break;
        case Id::PrinMagazin:
            selectat_ = z.index;
            a.ce = Ce::PrinMagazin;
            a.index = z.index;
            break;
        case Id::AdaugaDosar: a.ce = Ce::AdaugaDosar; break;
        case Id::StergeDosar:
            a.ce = Ce::StergeDosar;
            a.index = z.index;
            break;
        case Id::OpresteScanarea: a.ce = Ce::OpresteScanarea; break;
        case Id::Limba:
            if (z.index >= 0 && z.index < static_cast<int>(std::size(i18n::kLimbi))) {
                a.ce = Ce::Limba;
                a.limba = i18n::kLimbi[z.index];
            }
            break;
        case Id::UpdOpt:
            if (z.index >= 0 && z.index < static_cast<int>(std::size(kModuriUpdate))) {
                a.ce = Ce::Updateuri;
                a.updateuri = kModuriUpdate[z.index].mod;
            }
            break;
        case Id::CautaUpd: a.ce = Ce::CautaUpdate; break;
        case Id::DinFisier: a.ce = Ce::UpdateDinFisier; break;
        case Id::CopiazaTot: a.ce = Ce::CopiazaTot; break;
        case Id::CopiazaSha: a.ce = Ce::CopiazaSha; break;
        case Id::StergeVerificare: a.ce = Ce::StergeVerificare; break;
        case Id::Legatura:
            if (z.index >= 0 && static_cast<std::size_t>(z.index) < url_.size()) {
                a.ce = Ce::Deschide;
                a.url = url_[static_cast<std::size_t>(z.index)];
            }
            break;
        case Id::DialogInstaleaza:
            InchideDialog();
            a.ce = Ce::InstaleazaUpdate;
            break;
        case Id::DialogInchide:
            InchideDialog();
            a.ce = Ce::InchideDialog;
            break;
        default: break;  // Id::DialogFundal: the window waits for an answer
    }
    return a;
}

bool Interfata::Roata(float crestaturi) {
    if (meniu_) return false;
    const int p = Derulabil();
    const float pas = p == 0 ? randH_ * 3.0f : R(64.0f * s_);
    tinta_[p] -= crestaturi * pas;
    Limiteaza();
    return true;
}

Actiune Interfata::Tasta(unsigned vk, bool ctrl, bool tinuta, bool shift) {
    Actiune a;
    if (tinuta && (vk == VK_RETURN || vk == VK_ESCAPE)) return a;  // held down on a window's OK, it would start the game behind it
    if (dialogDeschis_) {
        // Esc = Not now / OK, Enter = the first button (Install, or OK); the arrows scroll the changelog
        const float pas = R(40.0f * s_);
        float& tinta = tinta_[kDialog];
        switch (vk) {
            case VK_ESCAPE:
                InchideDialog();
                a.ce = Ce::InchideDialog;
                return a;
            case VK_RETURN:
                a.ce = dialog_.instaleaza ? Ce::InstaleazaUpdate : Ce::InchideDialog;
                InchideDialog();
                return a;
            case VK_UP: tinta -= pas; break;
            case VK_DOWN: tinta += pas; break;
            case VK_PRIOR: tinta -= vizibilH_[kDialog] * 0.9f; break;
            case VK_NEXT: tinta += vizibilH_[kDialog] * 0.9f; break;
            case VK_HOME: tinta = 0; break;
            case VK_END: tinta = continutH_[kDialog]; break;
            default: break;
        }
        Limiteaza();
        return a;
    }
    if (meniu_) {
        if (vk == VK_ESCAPE) meniu_ = false;
        return a;
    }
    if (ctrl && vk == VK_TAB) {
        ArataPagina(static_cast<Pagina>((static_cast<int>(pagina_) + (shift ? 2 : 1)) % 3));
        a.ce = Ce::Pagina;
        a.pagina = pagina_;
        return a;
    }
    const int p = static_cast<int>(pagina_);
    const int n = static_cast<int>(date_.jocuri.size());
    if (pagina_ == Pagina::Biblioteca && n > 0) {
        const int pePagina = std::max(1, static_cast<int>(vizibilH_[0] / std::max(1.0f, randH_)) - 1);
        int sel = selectat_;
        switch (vk) {
            case VK_UP: sel = sel < 0 ? 0 : sel - 1; break;
            case VK_DOWN: sel = sel < 0 ? 0 : sel + 1; break;
            case VK_PRIOR: sel -= pePagina; break;
            case VK_NEXT: sel = sel < 0 ? pePagina : sel + pePagina; break;
            case VK_HOME: sel = 0; break;
            case VK_END: sel = n - 1; break;
            case VK_RETURN:
                if (selectat_ >= 0) {
                    a.ce = Ce::Joaca;
                    a.index = selectat_;
                }
                return a;
            case VK_SPACE:  // the box on the chosen row, once for each press, and only while the person sees it
                if (!tinuta && SePoatePrinMagazin(selectat_) && GasesteZona(Id::PrinMagazin, selectat_, nullptr)) {
                    a.ce = Ce::PrinMagazin;
                    a.index = selectat_;
                }
                return a;
            default: return a;
        }
        selectat_ = std::clamp(sel, 0, n - 1);
        const float sus = static_cast<float>(selectat_) * randH_;
        if (sus < tinta_[0]) tinta_[0] = sus;
        if (sus + randH_ + R(8.0f * s_) > tinta_[0] + vizibilH_[0]) tinta_[0] = sus + randH_ + R(8.0f * s_) - vizibilH_[0];
        Limiteaza();
        return a;
    }
    const float pas = R(40.0f * s_);
    switch (vk) {
        case VK_UP: tinta_[p] -= pas; break;
        case VK_DOWN: tinta_[p] += pas; break;
        case VK_PRIOR: tinta_[p] -= vizibilH_[p] * 0.9f; break;
        case VK_NEXT: tinta_[p] += vizibilH_[p] * 0.9f; break;
        case VK_HOME: tinta_[p] = 0; break;
        case VK_END: tinta_[p] = continutH_[p]; break;
        default: break;
    }
    Limiteaza();
    return a;
}

std::wstring Interfata::TextFisa() const {
    std::wstring s = std::wstring(T(Text::AppName)) + L"\r\n" + date_.eticheta + L"\r\n";
    const auto Rand = [&s](std::wstring_view k, std::wstring_view v) {
        s += k;
        s += L": ";
        s += v;
        s += L"\r\n";
    };
    Rand(T(Text::Channel), TextCanal());
    Rand(T(Text::FullVersion), date_.versiuneCompleta);
    Rand(L"SHA-256", date_.sha256.empty() ? TextSha() : date_.sha256 + L" (" + TextPotrivire() + L")");
    Rand(T(Text::Owner), T(Text::OwnerName));
    Rand(L"Windows", TextWindows() + (X86PeX64() ? L" · " + std::wstring(T(Text::X86OnX64)) : L"") + (date_.windows.compat ? L" (" + std::wstring(T(Text::CompatModeOn)) + L")" : L""));
    Rand(T(Text::GraphicsMode), EtichetaMod());
    Rand(T(Text::GfxEngine), TextMotor());
    Rand(T(Text::GfxCard), date_.numePlaca.empty() ? std::wstring(L"—") : date_.numePlaca);
    Rand(T(Text::GfxDirectX), TextDirectX());
    // the last online check: only when there is one, under its own title (the person decides whether to paste it anywhere)
    const auto rv = RanduriVerificare();
    if (!rv.empty()) {
        s += std::wstring(T(Text::LastCheck)) + L"\r\n";
        for (const auto& p : rv) Rand(p.first, p.second);
    }
    return s;
}

std::vector<std::pair<std::wstring, std::wstring>> Interfata::RanduriVerificare() const {
    std::vector<std::pair<std::wstring, std::wstring>> v;
    if (!date_.areVerificare) return v;
    const update::UltimaVerificare& u = date_.verificare;
    static const std::pair<const char*, Text> kRezultate[] = {
        {"up_to_date", Text::CheckUpToDate},     {"available", Text::CheckAvailable},    {"downloaded", Text::CheckDownloaded},
        {"no_connection", Text::CheckNoConnection}, {"no_secure_connection", Text::CheckNoSecure}, {"damaged", Text::CheckDamaged},
        {"refused", Text::CheckRefused},         {"disk_error", Text::CheckDiskError}};
    std::wstring rez = json::Utf16(u.rezultat);  // a result this version does not know: as written
    for (const auto& p : kRezultate)
        if (u.rezultat == p.first) rez = T(p.second);
    std::wstring pas = u.pas.empty() ? std::wstring(L"—") : json::Utf16(u.pas);
    if (u.cod != 0) pas += L" (" + std::to_wstring(u.cod) + L")";
    if (u.http != 0) pas += L" (HTTP " + std::to_wstring(u.http) + L")";
    v.push_back({T(Text::LastCheckTime), update::OraAfisata(u.ora)});
    v.push_back({T(Text::LastCheckResult), rez});
    v.push_back({T(Text::LastCheckStep), pas});
    if (!u.winhttp.empty()) v.push_back({L"winhttp.dll", json::Utf16(u.winhttp)});
    return v;
}

}  // namespace aero::ui
