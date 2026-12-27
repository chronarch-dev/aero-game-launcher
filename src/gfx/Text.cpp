// Aero Game Launcher - text through DirectWrite. See Text.h.
#include "gfx/Text.h"

#include <windows.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <unordered_map>

#include "common/Dll.h"

namespace aero::gfx {
namespace {

using CreeazaFabrica = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);

constexpr std::size_t kMaxLayouturi = 4096;
constexpr std::size_t kMaxTaiate = 200;
// Coverage is blended linearly, which makes dark text on light glass look thinner than GDI's; a mild contrast boost
// (the formula Direct2D uses for grayscale text, a' = a (k + 1) / (a k + 1)) brings it back. Tuned on the screenshots.
constexpr float kContrast = 0.5f;
// up to this size glyphs are hinted like GDI (crisp UI text); larger ones (titles) use the smoother natural rendering
constexpr float kMaxGdi = 20.0f;

template <class T>
void Elibereaza(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

// an object whose identity marks the link runs (SetDrawingEffect); it lives as long as the Text, so Release never frees it
class Marcaj final : public IUnknown {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** p) override {
        if (!p) return E_POINTER;
        if (id == __uuidof(IUnknown)) {
            *p = this;
            return S_OK;
        }
        *p = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
};

struct Context {
    ListaDesen* lista = nullptr;
    Culoare culoare = 0, culoareLegatura = 0;
};

std::wstring Numar(float v) { return std::to_wstring(std::lround(v * 4.0f)); }

constexpr std::size_t kTerminatieScurta = 5;  // "urile", "ului": a Romanian article; "bit", "in", "mail"
bool Litera(wchar_t c) {
    WORD tip = 0;
    return GetStringTypeW(CT_CTYPE1, &c, 1, &tip) && (tip & C1_ALPHA) != 0;
}

}  // namespace

std::wstring CratimeFaraRupere(std::wstring_view s) {
    std::wstring r(s);
    for (std::size_t i = 1; i + 1 < r.size(); ++i) {
        const wchar_t inainte = r[i - 1];
        if (r[i] != L'-' || !(Litera(inainte) || (inainte >= L'0' && inainte <= L'9')) || !Litera(r[i + 1])) continue;
        std::size_t j = i + 1;
        while (j < r.size() && Litera(r[j])) ++j;
        if (j - (i + 1) <= kTerminatieScurta) r[i] = L'\x2011';
    }
    return r;
}

struct Text::Impl {
    class Desenator;

    HMODULE dll = nullptr;
    IDWriteFactory* fab = nullptr;
    std::wstring familie = L"Segoe UI";
    std::wstring limba = L"en-US";
    Marcaj marcaj;
    std::unique_ptr<Desenator> desenator;
    std::unordered_map<std::uint32_t, IDWriteTextFormat*> formate;
    struct Intrare {
        IDWriteTextLayout* layout = nullptr;
        Masura m;
    };
    std::unordered_map<std::wstring, Intrare> layouturi;
    std::unordered_map<IDWriteFontFace*, std::uint16_t> fete;  // held with AddRef, so the pointers stay unique
    std::vector<std::wstring> taiate;
    bool atlasPlin = false;
    bool cratimaFixa = false;  // the font has U+2011 (CratimeFaraRupere); without it the text stays as given
    std::uint8_t lut[256] = {};

    Impl();
    ~Impl();
    void GolesteLayouturi() {
        for (auto& [k, e] : layouturi) Elibereaza(e.layout);
        layouturi.clear();
    }
    void GolesteFormate() {
        for (auto& [k, f] : formate) Elibereaza(f);
        formate.clear();
    }
    IDWriteTextFormat* Format(const Font& f, const OptiuniText& o, std::uint32_t& cheie);
    Intrare* Layout(std::wstring_view s, const Font& f, const OptiuniText& o, float w, float h);
    std::uint16_t IdFata(IDWriteFontFace* fata);
    RegiuneAtlas Glifa(Atlas& atlas, IDWriteFontFace* fata, std::uint16_t idFata, float em, std::uint16_t glifa);
};

// our IDWriteTextRenderer: glyph runs become atlas quads, underlines become rectangles
class Text::Impl::Desenator final : public IDWriteTextRenderer {
public:
    explicit Desenator(Text::Impl& t) : t_(t) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** p) override {
        if (!p) return E_POINTER;
        if (id == __uuidof(IUnknown) || id == __uuidof(IDWritePixelSnapping) || id == __uuidof(IDWriteTextRenderer)) {
            *p = static_cast<IDWriteTextRenderer*>(this);
            return S_OK;
        }
        *p = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }

    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* dezactivat) override {
        *dezactivat = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* m) override {
        *m = DWRITE_MATRIX{1, 0, 0, 1, 0, 0};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* p) override {
        *p = 1.0f;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void* context, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN* run,
                                           const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown* efect) override {
        auto* ctx = static_cast<Context*>(context);
        if (!ctx || !run || !run->fontFace || !run->glyphIndices) return E_INVALIDARG;
        const Culoare c = efect == &t_.marcaj ? ctx->culoareLegatura : ctx->culoare;
        const std::uint16_t id = t_.IdFata(run->fontFace);
        const bool rtl = (run->bidiLevel & 1) != 0;
        float pen = x;
        for (UINT32 i = 0; i < run->glyphCount; ++i) {
            const float adv = run->glyphAdvances ? run->glyphAdvances[i] : 0.0f;
            const float ox = run->glyphOffsets ? run->glyphOffsets[i].advanceOffset : 0.0f;
            const float oy = run->glyphOffsets ? run->glyphOffsets[i].ascenderOffset : 0.0f;
            // right-to-left: the pen moves left and a positive offset moves the glyph left
            const float gx = rtl ? pen - adv - ox : pen + ox;
            const float gy = y - oy;
            const RegiuneAtlas reg = t_.Glifa(ctx->lista->atlas(), run->fontFace, id, run->fontEmSize, run->glyphIndices[i]);
            if (reg.w > 0 && reg.h > 0) {
                const Drept r{std::round(gx) + static_cast<float>(reg.dx), std::round(gy) + static_cast<float>(reg.dy),
                              static_cast<float>(reg.w), static_cast<float>(reg.h)};
                ctx->lista->Imagine(r, reg, c);
            }
            pen += rtl ? -adv : adv;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawUnderline(void* context, FLOAT x, FLOAT y, const DWRITE_UNDERLINE* u, IUnknown* efect) override {
        if (!u) return E_INVALIDARG;
        Linie(context, x, y + u->offset, u->width, u->thickness, u->readingDirection == DWRITE_READING_DIRECTION_RIGHT_TO_LEFT, efect);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void* context, FLOAT x, FLOAT y, const DWRITE_STRIKETHROUGH* s, IUnknown* efect) override {
        if (!s) return E_INVALIDARG;
        Linie(context, x, y + s->offset, s->width, s->thickness, s->readingDirection == DWRITE_READING_DIRECTION_RIGHT_TO_LEFT, efect);
        return S_OK;
    }
    // the only inline object is the ellipsis of a cut data text: it draws itself as a glyph run, back through this renderer
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void* context, FLOAT x, FLOAT y, IDWriteInlineObject* obiect, BOOL lateral, BOOL rtl,
                                               IUnknown* efect) override {
        if (!obiect) return E_INVALIDARG;
        return obiect->Draw(context, this, x, y, lateral, rtl, efect);
    }

private:
    // an underline on whole pixels, at least 1 px thick
    void Linie(void* context, float x, float y, float w, float grosime, bool rtl, IUnknown* efect) {
        auto* ctx = static_cast<Context*>(context);
        if (!ctx) return;
        const float x0 = std::round(rtl ? x - w : x), x1 = std::round(rtl ? x : x + w);
        const float h = std::max(1.0f, std::round(grosime));
        ctx->lista->Dreptunghi({x0, std::round(y), x1 - x0, h}, efect == &t_.marcaj ? ctx->culoareLegatura : ctx->culoare);
    }

    Text::Impl& t_;
};

Text::Impl::Impl() : desenator(std::make_unique<Desenator>(*this)) {
    for (int a = 0; a < 256; ++a) {
        const float x = static_cast<float>(a) / 255.0f;
        lut[a] = static_cast<std::uint8_t>(std::lround(255.0f * x * (kContrast + 1.0f) / (x * kContrast + 1.0f)));
    }
}

Text::Impl::~Impl() {
    GolesteLayouturi();
    GolesteFormate();
    for (auto& [f, id] : fete) f->Release();
    fete.clear();
    Elibereaza(fab);
    if (dll) FreeLibrary(dll);
}

IDWriteTextFormat* Text::Impl::Format(const Font& f, const OptiuniText& o, std::uint32_t& cheie) {
    const std::uint32_t marime = static_cast<std::uint32_t>(std::clamp(std::lround(f.marime * 4.0f), 4L, 4000L));
    cheie = (marime << 8) | (f.aldin ? 0x80u : 0u) | (static_cast<std::uint32_t>(o.mod) << 4) |
            (static_cast<std::uint32_t>(o.aliniere) << 2) | (o.centruVertical ? 1u : 0u);
    if (const auto it = formate.find(cheie); it != formate.end()) return it->second;
    IDWriteTextFormat* fmt = nullptr;
    HRESULT hr = fab->CreateTextFormat(familie.c_str(), nullptr, f.aldin ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                       DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(marime) / 4.0f,
                                       limba.c_str(), &fmt);
    if (FAILED(hr) || !fmt) return nullptr;
    fmt->SetWordWrapping(o.mod == ModText::Paragraf ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    fmt->SetTextAlignment(o.aliniere == Aliniere::Centru    ? DWRITE_TEXT_ALIGNMENT_CENTER
                          : o.aliniere == Aliniere::Dreapta ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                                            : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(o.centruVertical ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    if (EsteDate(o.mod)) {
        IDWriteInlineObject* semn = nullptr;
        if (SUCCEEDED(fab->CreateEllipsisTrimmingSign(fmt, &semn))) {
            // a path keeps what follows its last '\' (the file's name); the "…" goes before it
            const bool cale = o.mod == ModText::Cale;
            const DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER, cale ? static_cast<UINT32>(L'\\') : 0u, cale ? 1u : 0u};
            fmt->SetTrimming(&t, semn);
            semn->Release();  // the format keeps its own reference
        }
    }
    formate[cheie] = fmt;
    return fmt;
}

Text::Impl::Intrare* Text::Impl::Layout(std::wstring_view s, const Font& f, const OptiuniText& o, float w, float h) {
    if (!fab) return nullptr;
    std::uint32_t cf = 0;
    IDWriteTextFormat* fmt = Format(f, o, cf);
    if (!fmt) return nullptr;
    w = std::max(0.0f, std::round(w));
    h = std::max(0.0f, std::round(h));
    std::wstring cheie(s);
    cheie += L'\x1F';
    cheie += std::to_wstring(cf) + L',' + Numar(w) + L',' + Numar(h);
    if (o.stiluri)
        for (const Stil& st : *o.stiluri)
            cheie += L';' + std::to_wstring(st.inceput) + L',' + std::to_wstring(st.lungime) + (st.aldin ? L"b" : L"") + (st.legatura ? L"l" : L"");
    if (const auto it = layouturi.find(cheie); it != layouturi.end()) return &it->second;
    if (layouturi.size() >= kMaxLayouturi) GolesteLayouturi();
    // a paragraph does not break in a word's short ending after a hyphen; the cache key stays the text as given
    std::wstring faraRupere;
    if (o.mod == ModText::Paragraf && cratimaFixa && s.find(L'-') != std::wstring_view::npos) {
        faraRupere = CratimeFaraRupere(s);
        s = faraRupere;
    }

    Intrare e;
    const HRESULT hr = fab->CreateGdiCompatibleTextLayout(s.data(), static_cast<UINT32>(s.size()), fmt, w, h, 1.0f, nullptr, FALSE,
                                                          &e.layout);
    if (FAILED(hr) || !e.layout) return nullptr;
    if (o.stiluri)
        for (const Stil& st : *o.stiluri) {
            if (st.lungime == 0 || st.inceput >= s.size()) continue;
            const DWRITE_TEXT_RANGE r{st.inceput, std::min<UINT32>(st.lungime, static_cast<UINT32>(s.size()) - st.inceput)};
            if (st.aldin) e.layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, r);
            if (st.legatura) {
                e.layout->SetUnderline(TRUE, r);
                e.layout->SetDrawingEffect(&marcaj, r);
            }
        }
    DWRITE_TEXT_METRICS tm{};
    if (FAILED(e.layout->GetMetrics(&tm))) {
        e.layout->Release();
        return nullptr;
    }
    e.m.latime = tm.width;
    e.m.inaltime = tm.height;
    e.m.randuri = static_cast<int>(tm.lineCount);
    const bool latOk = tm.width <= w + 0.01f;
    const bool inaltOk = tm.height <= h + 0.01f;
    e.m.incape = inaltOk && (latOk || EsteDate(o.mod));
    return &layouturi.emplace(std::move(cheie), e).first->second;
}

std::uint16_t Text::Impl::IdFata(IDWriteFontFace* fata) {
    if (const auto it = fete.find(fata); it != fete.end()) return it->second;
    fata->AddRef();
    const auto id = static_cast<std::uint16_t>(fete.size() + 1);
    fete.emplace(fata, id);
    return id;
}

RegiuneAtlas Text::Impl::Glifa(Atlas& atlas, IDWriteFontFace* fata, std::uint16_t idFata, float em, std::uint16_t glifa) {
    const std::uint64_t cheie = (static_cast<std::uint64_t>(idFata) << 48) |
                                (static_cast<std::uint64_t>(std::lround(em * 16.0f) & 0xFFFF) << 32) | glifa;
    auto& glife = atlas.Glife();
    if (const auto it = glife.find(cheie); it != glife.end()) return it->second;

    const FLOAT avans = 0;
    const DWRITE_GLYPH_OFFSET offset{};
    DWRITE_GLYPH_RUN run{};
    run.fontFace = fata;
    run.fontEmSize = em;
    run.glyphCount = 1;
    run.glyphIndices = &glifa;
    run.glyphAdvances = &avans;
    run.glyphOffsets = &offset;
    IDWriteGlyphRunAnalysis* an = nullptr;
    const DWRITE_RENDERING_MODE mod = em <= kMaxGdi ? DWRITE_RENDERING_MODE_CLEARTYPE_GDI_CLASSIC : DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC;
    RegiuneAtlas gol;
    if (FAILED(fab->CreateGlyphRunAnalysis(&run, 1.0f, nullptr, mod, DWRITE_MEASURING_MODE_GDI_CLASSIC, 0.0f, 0.0f, &an)) || !an) return gol;
    RECT b{};
    HRESULT hr = an->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &b);
    const int w = b.right - b.left, h = b.bottom - b.top;
    if (FAILED(hr) || w <= 0 || h <= 0 || w > 1000 || h > 1000) {  // a space (nothing to draw), or a glyph too big to keep
        an->Release();
        if (SUCCEEDED(hr) && (w <= 0 || h <= 0)) glife[cheie] = gol;
        return gol;
    }
    std::vector<BYTE> acoperire(static_cast<std::size_t>(w) * h * 3);
    hr = an->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &b, acoperire.data(), static_cast<UINT32>(acoperire.size()));
    an->Release();
    if (FAILED(hr)) return gol;
    std::vector<std::uint32_t> pix(static_cast<std::size_t>(w) * h);
    for (std::size_t i = 0; i < pix.size(); ++i) {
        const unsigned a = lut[(acoperire[3 * i] + acoperire[3 * i + 1] + acoperire[3 * i + 2] + 1) / 3];
        pix[i] = a * 0x01010101u;  // premultiplied white with that coverage
    }
    RegiuneAtlas reg;
    if (!atlas.Aloca(w, h, reg)) {
        atlasPlin = true;
        return gol;
    }
    atlas.Scrie(reg, pix.data(), w);
    reg.dx = b.left;
    reg.dy = b.top;
    glife[cheie] = reg;
    return reg;
}

Text::Text() : p_(std::make_unique<Impl>()) {}
Text::~Text() = default;

bool Text::Porneste(std::string* eroare) {
    if (p_->fab) return true;
    p_->dll = IncarcaDllSistem(L"dwrite.dll");
    const auto creeaza = Functie<CreeazaFabrica>(p_->dll, "DWriteCreateFactory");
    if (!creeaza) {
        if (eroare) *eroare = "dwrite.dll is missing";
        return false;
    }
    IUnknown* u = nullptr;
    HRESULT hr = creeaza(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &u);
    if (FAILED(hr) || !u) {
        if (eroare) *eroare = "DWriteCreateFactory failed";
        return false;
    }
    hr = u->QueryInterface(__uuidof(IDWriteFactory), reinterpret_cast<void**>(&p_->fab));
    u->Release();
    if (FAILED(hr) || !p_->fab) {
        if (eroare) *eroare = "no IDWriteFactory";
        return false;
    }
    IDWriteFontCollection* col = nullptr;
    if (SUCCEEDED(p_->fab->GetSystemFontCollection(&col, FALSE)) && col) {
        for (const wchar_t* nume : {L"Segoe UI", L"Tahoma", L"Arial"}) {
            UINT32 idx = 0;
            BOOL exista = FALSE;
            if (SUCCEEDED(col->FindFamilyName(nume, &idx, &exista)) && exista) {
                p_->familie = nume;
                break;
            }
        }
        col->Release();
    }
    p_->cratimaFixa = AcoperaTot(L"\x2011");
    return true;
}

bool Text::Pornit() const { return p_->fab != nullptr; }
const std::wstring& Text::Familie() const { return p_->familie; }

void Text::SeteazaLimba(const std::wstring& locale) {
    if (locale == p_->limba || locale.empty() || locale.size() > 84) return;
    p_->limba = locale;
    p_->GolesteLayouturi();
    p_->GolesteFormate();
}

Masura Text::Masoara(std::wstring_view s, const Font& f, const OptiuniText& o, float latime, float inaltime) {
    const Impl::Intrare* e = p_->Layout(s, f, o, latime, inaltime);
    if (!e) {
        Masura m;
        m.incape = false;
        return m;
    }
    return e->m;
}

bool Text::Scrie(ListaDesen& lista, std::wstring_view s, const Font& f, const Drept& r, Culoare c, const OptiuniText& o) {
    if (o.zoneLegaturi) o.zoneLegaturi->clear();
    Impl::Intrare* e = p_->Layout(s, f, o, r.w, r.h);
    if (!e) {
        if (p_->taiate.size() < kMaxTaiate) p_->taiate.push_back(L"(no layout) " + std::wstring(s));
        return false;
    }
    if (!e->m.incape && !EsteDate(o.mod) && p_->taiate.size() < kMaxTaiate) {
        p_->taiate.push_back(L"\"" + std::wstring(s) + L"\" (box " + std::to_wstring(std::lround(r.w)) + L" x " +
                             std::to_wstring(std::lround(r.h)) + L", needs " + std::to_wstring(std::lround(e->m.latime)) + L" x " +
                             std::to_wstring(std::lround(e->m.inaltime)) + L")");
    }
    const float x = std::round(r.x), y = std::round(r.y);
    Context ctx{&lista, c, o.culoareLegatura ? o.culoareLegatura : c};
    // 2 px of room on the sides: a glyph's anti-aliased edge may stand a pixel outside its advance (a text that fits by its
    // advances must not lose that faint column)
    lista.Decupeaza({r.x - 2, r.y, r.w + 4, r.h});
    e->layout->Draw(&ctx, p_->desenator.get(), x, y);
    lista.GataDecupaj();

    if (o.zoneLegaturi && o.stiluri) {
        for (std::size_t i = 0; i < o.stiluri->size(); ++i) {
            const Stil& st = (*o.stiluri)[i];
            if (!st.legatura || st.lungime == 0) continue;
            UINT32 n = 0;
            e->layout->HitTestTextRange(st.inceput, st.lungime, x, y, nullptr, 0, &n);
            if (n == 0) continue;
            std::vector<DWRITE_HIT_TEST_METRICS> hm(n);
            if (FAILED(e->layout->HitTestTextRange(st.inceput, st.lungime, x, y, hm.data(), n, &n))) continue;
            for (UINT32 k = 0; k < n; ++k)
                o.zoneLegaturi->push_back({static_cast<int>(i), Drept{hm[k].left, hm[k].top, hm[k].width, hm[k].height}});
        }
    }
    return e->m.incape || EsteDate(o.mod);
}

bool Text::AcoperaTot(std::wstring_view s) const {
    if (!p_->fab) return false;
    IDWriteFontCollection* col = nullptr;
    if (FAILED(p_->fab->GetSystemFontCollection(&col, FALSE)) || !col) return false;
    bool ok = false;
    UINT32 idx = 0;
    BOOL exista = FALSE;
    IDWriteFontFamily* fam = nullptr;
    IDWriteFont* font = nullptr;
    if (SUCCEEDED(col->FindFamilyName(p_->familie.c_str(), &idx, &exista)) && exista && SUCCEEDED(col->GetFontFamily(idx, &fam)) &&
        SUCCEEDED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font))) {
        ok = true;
        for (std::size_t i = 0; i < s.size() && ok; ++i) {
            UINT32 cp = s[i];
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i + 1] - 0xDC00);
                ++i;
            }
            if (cp < 0x20) continue;  // control characters (line breaks) need no glyph
            BOOL are = FALSE;
            if (FAILED(font->HasCharacter(cp, &are)) || !are) ok = false;
        }
    }
    if (font) font->Release();
    if (fam) fam->Release();
    col->Release();
    return ok;
}

const std::vector<std::wstring>& Text::Taiate() const { return p_->taiate; }
void Text::GolesteTaiate() { p_->taiate.clear(); }
bool Text::AtlasPlin() const { return p_->atlasPlin; }
void Text::ResetAtlasPlin() { p_->atlasPlin = false; }
std::size_t Text::LayouturiInCache() const { return p_->layouturi.size(); }

}  // namespace aero::gfx
