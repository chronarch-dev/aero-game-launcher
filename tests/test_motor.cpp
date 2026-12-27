// Aero Game Launcher - tests for the three graphics engines, off-screen: each draws the same scenes (shapes, half-transparent
// layers, clipping, gradients, text, a list bigger than one batch) and its screenshot is compared with the software rasterizer's
// picture: the selftest's `gfx` check, here on every build. Direct3D 11 runs on the card, or on WARP where there is none (GitHub's
// machines); Direct3D 9 needs a card: where it cannot start, its checks are counted as skipped on the last line. The screenshots are
// written next to AeroTests.exe (mostre_gfx\motor_*.png) for the eyes.
#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "FalsLauncher.h"
#include "Test.h"
#include "app/Cifre.h"
#include "app/DirectXAparte.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/WindowsVersion.h"
#include "gfx/ContorVideo.h"
#include "gfx/DirectX.h"
#include "gfx/Motor.h"
#include "gfx/Octeti3D.h"
#include "gfx/Png.h"
#include "gfx/Text.h"
#include "launcher/SelftestGfx.h"

namespace aero::test {
namespace {

using namespace aero::gfx;

constexpr int kW = 360, kH = 240;
constexpr int kVerificariPlaca = 23;  // the checks of an engine that draws with the card (TestUnMotor)

void Scena(ListaDesen& l, gfx::Text& t, int varianta) {
    l.Incepe(kW, kH, Rgba(28, 36, 48));
    l.Degrade({8, 8, 200, 150}, Rgba(224, 236, 248), Rgba(190, 210, 232), 10);
    l.Contur({8, 8, 200, 150}, 10, 1, Rgba(110, 140, 185));
    l.Rotunjit({20, 100, 90, 28}, 6, Rgba(40, 120, 220));
    l.Dreptunghi({30.5f, 40.25f, 60, 30}, Rgba(255, 255, 255, 140));  // half-transparent on half pixels
    l.Cerc(160, 60, 22.5f, Rgba(255, 180, 40, 200));
    l.Linie(220, 20, 350, 120, 3, Rgba(240, 80, 80));
    l.Decupeaza({220, 130, 60, 60});
    l.Cerc(250, 160, 40, Rgba(80, 200, 120));
    l.GataDecupaj();
    t.Scrie(l, varianta == 0 ? L"Aero Game Launcher" : L"Fișa versiunii · Joacă", Font{15, false}, {20, 14, 180, 24}, Rgba(20, 30, 45));
    t.Scrie(l, L"Play", Font{13, true}, {20, 100, 90, 28}, Rgba(255, 255, 255), {ModText::Eticheta, Aliniere::Centru, true});
    OptiuniText date;
    date.mod = ModText::Date;
    t.Scrie(l, L"A game with a very long name that does not fit", Font{13, false}, {220, 200, 130, 20}, Rgba(235, 240, 248), date);
    for (int i = 0; i < 12; ++i)
        l.Contur({222.0f + i * 11.0f, 180, 9, 9}, 2.5f, 1.5f, Rgba(200, 220, 255, static_cast<std::uint8_t>(90 + i * 12)));
}

std::wstring CaleExe() {
    wchar_t buf[MAX_PATH] = {};
    return std::wstring(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
}

void Salveaza(const Imagine& img, const wchar_t* nume) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring dosar(buf, n);
    dosar = dosar.substr(0, dosar.find_last_of(L'\\')) + L"\\mostre_gfx";
    fs::PermiteDosar(dosar);
    std::string e;
    std::vector<std::uint8_t> png;
    if (fs::CreeazaDosare(dosar, &e) && CodificaPng(img, png, &e)) fs::ScrieFisier(dosar + L"\\" + nume + L".png", png.data(), png.size(), &e);
}

// a picture's difference from the software rasterizer's, printed so the margins below can be read on every build
bool Aproape(const Imagine& a, const Imagine& ref, const char* cine, int pragCanal, double procentMax) {
    const Diferenta d = Compara(a, ref, pragCanal);
    const double procent = ref.pixeli.empty() ? 100.0 : 100.0 * static_cast<double>(d.pixeliPestePrag) / static_cast<double>(ref.pixeli.size());
    std::printf("info: %s vs software: largest channel difference %d, %.3f%% of pixels over %d\n", cine, d.maxima, procent, pragCanal);
    return d.aceeasiMarime && procent <= procentMax;
}

void TestUnMotor(TipMotor tip, bool warp, gfx::Text& t) {
    OptiuniMotor o;
    o.latime = kW;
    o.inaltime = kH;
    o.warp = warp;
    std::string e;
    std::unique_ptr<Motor> m = CreeazaMotor(tip, o, &e);
    const std::string cine = std::string(Nume(tip)) + (warp ? " (WARP)" : "");
    if (!m) {
        // the software engine always starts, and so does Direct3D 11 on WARP: it comes with every Windows 10 and 11, and these tests run on nothing older
        if (tip == TipMotor::Software || warp) AERO_CHECK(m != nullptr);
        else Sarite(kVerificariPlaca, (cine + " did not start here: " + e).c_str());
        return;
    }
    const int inainte = Rulate();
    AERO_CHECK(m->Tip() == tip);
    AERO_CHECK(m->Latime() == kW && m->Inaltime() == kH);
    AERO_CHECK(!m->Pierdut());
    // never 11_1, on any card: a Windows 7 without its Platform Update refuses the whole list that asks for it, and Direct3D 11 with it
    if (tip == TipMotor::D3D11) AERO_CHECK(m->Nivel() >= 0x9100 && m->Nivel() <= 0xb000 && !m->Placa().empty());
    if (tip == TipMotor::D3D9) AERO_CHECK(!m->Placa().empty());
    if (tip == TipMotor::Software) AERO_CHECK(m->Placa().empty() && m->Nivel() == 0);

    Atlas a;
    ListaDesen l(a);
    Imagine ref, cap;
    // the scene; then a second one with new glyphs (the atlas changed: uploaded again)
    for (int v = 0; v < 2; ++v) {
        Scena(l, t, v);
        Rasterizeaza(l, a, ref);
        AERO_CHECK(m->Deseneaza(l, &cap));
        // edges may land a pixel apart where a GPU rounds differently, colours a step apart: a few pixels, a little
        AERO_CHECK(Aproape(cap, ref, cine.c_str(), 3, tip == TipMotor::D3D9 ? 0.5 : 0.2));
        if (tip == TipMotor::Software) AERO_CHECK(Compara(cap, ref, 0).maxima == 0);
        if (v == 0) {
            std::wstring nume = tip == TipMotor::D3D11 ? (warp ? L"motor_d3d11_warp" : L"motor_d3d11") : tip == TipMotor::D3D9 ? L"motor_d3d9" : L"motor_software";
            Salveaza(cap, nume.c_str());
        }
    }
    // drawing again without changes: the same picture
    Imagine din;
    AERO_CHECK(m->Deseneaza(l, &din) && Compara(din, cap, 0).maxima == 0);

    // a list bigger than one batch (several batches, more than 65535 triangles in total)
    l.Incepe(kW, kH, Rgba(0, 0, 0));
    for (int i = 0; i < 1500; ++i) l.Cerc(static_cast<float>(10 + i % 340), static_cast<float>(10 + (i / 340) * 45), 9, Rgba(255, 60, 60, 160));
    AERO_CHECK(l.Loturi().size() >= 2 && l.Triunghiuri() > 65535);
    Rasterizeaza(l, a, ref);
    AERO_CHECK(m->Deseneaza(l, &cap));
    AERO_CHECK(Aproape(cap, ref, (cine + ", many batches").c_str(), 3, tip == TipMotor::D3D9 ? 1.0 : 0.5));

    // another size; the wrong size is refused; minimized draws nothing and is not an error
    AERO_CHECK(m->Redimensioneaza(200, 120));
    AERO_CHECK(m->Latime() == 200 && m->Inaltime() == 120);
    l.Incepe(200, 120, Rgba(255, 255, 255));
    l.Rotunjit({10, 10, 180, 100}, 12, Rgba(0, 90, 200));
    t.Scrie(l, L"Settings", Font{14, false}, {20, 20, 160, 24}, Rgba(255, 255, 255));
    Rasterizeaza(l, a, ref);
    AERO_CHECK(m->Deseneaza(l, &cap));
    AERO_CHECK(cap.latime == 200 && cap.inaltime == 120);
    AERO_CHECK(Aproape(cap, ref, (cine + ", resized").c_str(), 3, tip == TipMotor::D3D9 ? 0.5 : 0.2));
    ListaDesen gresit(a);
    gresit.Incepe(kW, kH, 0);
    AERO_CHECK(!m->Deseneaza(gresit, nullptr));
    AERO_CHECK(m->Redimensioneaza(0, 0));
    AERO_CHECK(m->Deseneaza(gresit, nullptr));
    AERO_CHECK(m->Redimensioneaza(200, 120));
    AERO_CHECK(m->Deseneaza(l, nullptr));
    AERO_CHECK(!m->Pierdut());
    // the number said when they are skipped is the number that run
    if (tip != TipMotor::Software && Rulate() - inainte != kVerificariPlaca) AERO_CHECK(Rulate() - inainte == kVerificariPlaca);
}

// The size of what Direct3D made, from its description. All the numbers here and in TestContor are reckoned by hand
void TestOcteti() {
    DXGI_SWAP_CHAIN_DESC s{};
    s.BufferDesc.Width = 1920;
    s.BufferDesc.Height = 1080;
    s.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    s.BufferCount = s.SampleDesc.Count = 1;
    AERO_CHECK(Octeti(s) == 8294400);
    s.BufferCount = 2;
    AERO_CHECK(Octeti(s) == 16588800);
    s.SampleDesc.Count = 4;
    AERO_CHECK(Octeti(s) == 66355200);
    s.BufferDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    AERO_CHECK(Octeti(s) == 132710400);
    s.BufferDesc.Format = DXGI_FORMAT_BC1_UNORM;
    AERO_CHECK(Octeti(s) == 0);  // not known here

    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = 4096;
    t.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    t.MipLevels = t.ArraySize = t.SampleDesc.Count = 1;
    AERO_CHECK(Octeti(t) == 67108864);  // 64 MB
    t.Width = 4;
    t.Height = 2;
    t.MipLevels = 3;  // 4 x 2, 2 x 1, 1 x 1: 11 pixels
    t.ArraySize = 6;
    AERO_CHECK(Octeti(t) == 264);
    t.SampleDesc.Count = 8;
    AERO_CHECK(Octeti(t) == 2112);

    D3DPRESENT_PARAMETERS p{};
    p.BackBufferWidth = 1920;
    p.BackBufferHeight = 1080;
    p.BackBufferCount = 1;
    p.BackBufferFormat = D3DFMT_X8R8G8B8;
    AERO_CHECK(Octeti(p) == 8294400);
    p.BackBufferCount = 3;
    p.BackBufferFormat = D3DFMT_R5G6B5;
    AERO_CHECK(Octeti(p) == 12441600);
    p.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
    AERO_CHECK(Octeti(p) == 49766400);
    p.MultiSampleType = D3DMULTISAMPLE_NONMASKABLE;
    AERO_CHECK(Octeti(p) == 0);
    p.MultiSampleType = D3DMULTISAMPLE_NONE;
    p.BackBufferFormat = D3DFMT_UNKNOWN;
    AERO_CHECK(Octeti(p) == 0);

    // the count itself: another one in the same place takes the place of the first; the engine that goes takes all of its own with it, and only that
    const std::uint64_t inainte = ContorVideo::Acum();
    ContorVideo::ReiaVarful();
    {
        ContorVideo a;
        a.Are(Resursa::Atlas, 100);
        a.Are(Resursa::Tinta, 10);
        {
            ContorVideo b;
            b.Are(Resursa::Atlas, 1000);
            AERO_CHECK(ContorVideo::Acum() == inainte + 1110);
            b.Are(Resursa::Atlas, 500);
            AERO_CHECK(ContorVideo::Acum() == inainte + 610 && ContorVideo::Varf() == inainte + 1110);
        }
        AERO_CHECK(ContorVideo::Acum() == inainte + 110);
        a.Elibereaza(Resursa::Tinta);
        a.Elibereaza(Resursa::Tinta);
        AERO_CHECK(ContorVideo::Acum() == inainte + 100 && ContorVideo::Varf() == inainte + 1110);
        a.Are(Resursa::Tinta, 0);  // of a size nobody knows: the peak is not a figure any more
        a.Are(Resursa::Tinta, 10);
        AERO_CHECK(!ContorVideo::Varf());
        ContorVideo::ReiaVarful();
        AERO_CHECK(ContorVideo::Varf() == inainte + 110);
    }
    AERO_CHECK(ContorVideo::Acum() == inainte);
}

// `n` rectangles: 8 vertices and 30 indices each
void Dreptunghiuri(ListaDesen& l, int w, int h, int n) {
    l.Incepe(w, h, 0);
    for (int i = 0; i < n; ++i) l.Dreptunghi({static_cast<float>(i % 300), 10, 20, 20}, Rgba(255, 255, 255));
}

// What the engines ask for is counted, all of it, and taken off when it goes
void TestContor(TipMotor tip, bool warp) {
    constexpr int kVerificari = 14;
    constexpr std::uint64_t kAtlas = 4194304, kConstante = 16;
    const std::string cine = std::string(Nume(tip)) + (warp ? " (WARP)" : "");
    const std::uint64_t inainte = ContorVideo::Acum();
    const auto Acum = [&] { return ContorVideo::Acum() - inainte; };
    const auto Varf = [&] { return ContorVideo::Varf().value_or(0) - inainte; };
    OptiuniMotor o;
    o.latime = kW;
    o.inaltime = kH;
    o.warp = warp;
    std::string e;
    ContorVideo::ReiaVarful();
    std::unique_ptr<Motor> m = CreeazaMotor(tip, o, &e);
    if (!m) return Sarite(kVerificari, (cine + " did not start here, its video memory was not counted: " + e).c_str());
    const int rulate = Rulate();
    const bool d11 = tip == TipMotor::D3D11;
    Atlas a;
    ListaDesen l(a);
    Imagine cap;
    // the image off the screen (360 x 240), the atlas, the constants. Direct3D 9 has no buffers of ours
    const std::uint64_t baza = kAtlas + (d11 ? kConstante : 0);
    AERO_CHECK(Acum() == baza + 345600);
    Dreptunghiuri(l, kW, kH, 1);  // the smallest buffers: 4096 vertices of 20 bytes, 8192 indices of 2
    AERO_CHECK(m->Deseneaza(l, nullptr) && Acum() == baza + 345600 + (d11 ? 81920 + 16384 : 0));
    Dreptunghiuri(l, kW, kH, 600);  // 4800 vertices: twice the room, 8192; 18000 indices: more than twice, so just those
    const std::uint64_t buffere = d11 ? 163840 + 36000 : 0;
    AERO_CHECK(m->Deseneaza(l, nullptr) && Acum() == baza + 345600 + buffere);
    AERO_CHECK(m->Deseneaza(l, &cap) && Acum() == baza + 345600 + buffere);  // a screenshot goes through the RAM
    AERO_CHECK(m->Redimensioneaza(200, 120) && Acum() == baza + 96000 + buffere && Varf() == baza + 345600 + buffere);
    // a texture of 64 MB. The old one goes before the new one is asked for: they are never there together
    ContorVideo::ReiaVarful();
    AERO_CHECK(m->Redimensioneaza(4096, 4096) && Acum() == baza + 67108864 + buffere && Varf() == Acum());
    AERO_CHECK(m->Redimensioneaza(kW, kH) && Acum() == baza + 345600 + buffere && Varf() == baza + 67108864 + buffere);
    // one that no card can make: not counted, and the old one is gone
    AERO_CHECK(!m->Redimensioneaza(40000, 40000) && Acum() == baza + buffere && Varf() == baza + 67108864 + buffere);
    if (d11) AERO_CHECK(m->Redimensioneaza(kW, kH) && m->Deseneaza(l, nullptr) && Acum() == baza + 345600 + buffere);
    else AERO_CHECK(m->Pierdut());  // the owner makes another engine
    m.reset();
    AERO_CHECK(Acum() == 0);

    // in a window (nobody sees it): the swap chain's image, once, although the engine draws right into it
    const HWND f = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, -32000, -32000, 640, 480, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    o.fereastra = f;
    o.latime = 640;
    o.inaltime = 480;
    m = CreeazaMotor(tip, o, &e);
    AERO_CHECK(m && Acum() == baza + 1228800);
    AERO_CHECK(m && m->Redimensioneaza(800, 600) && Acum() == baza + 1920000);
    AERO_CHECK(ContorVideo::Varf().has_value());  // every size was known
    m.reset();
    if (f) DestroyWindow(f);
    AERO_CHECK(Acum() == 0);
    if (Rulate() - rulate != kVerificari) AERO_CHECK(Rulate() - rulate == kVerificari);  // the number said when they are skipped is the number that run
}

double Milisecunde() {
    LARGE_INTEGER f{}, t{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

// The time the card works at a frame. How much that is nobody can say beforehand; what can be said: all of them together fit in the clock's time, they are
// not thousands of times less, and a hundred full layers take longer than a small rectangle
void TestTimpiPlaca(TipMotor tip, bool warp) {
    constexpr int kVerificari = 6, kCadre = 20;  // more than the frames that can wait at once
    const std::string cine = std::string(Nume(tip)) + (warp ? " (WARP)" : "");
    OptiuniMotor o;
    o.latime = o.inaltime = 1024;
    o.warp = warp;
    std::string e;
    std::unique_ptr<Motor> m = CreeazaMotor(tip, o, &e);
    if (!m) return Sarite(kVerificari, (cine + " did not start here, the card's time was not read: " + e).c_str());
    const int rulate = Rulate();
    Atlas a;
    ListaDesen usoara(a), grea(a);
    Dreptunghiuri(usoara, 1024, 1024, 1);
    grea.Incepe(1024, 1024, 0);
    for (int i = 0; i < 100; ++i) grea.Dreptunghi({0, 0, 1024, 1024}, Rgba(255, 60, 60, 10));
    AERO_CHECK(m->Deseneaza(usoara, nullptr) && m->TimpiPlaca(true).empty());  // nobody has asked yet
    if (!m->CronometreazaPlaca()) return Sarite(kVerificari - 1, (cine + ": this card does not tell its time").c_str());
    const auto Masoara = [&](const ListaDesen& l, double* ceas) {
        const double t = Milisecunde();
        bool ok = true;
        for (int i = 0; i < kCadre; ++i) ok = m->Deseneaza(l, nullptr) && ok;
        const std::vector<double> r = m->TimpiPlaca(true);
        *ceas = Milisecunde() - t;
        // A frame during which the card changed its clock is left out; most are not. A small one may be shorter than one step of that clock: 0
        AERO_CHECK(ok && r.size() > kCadre / 2 && r.size() <= kCadre && *std::min_element(r.begin(), r.end()) >= 0);
        if (r.empty()) std::printf("  %s: not one of the %d frames has a time: the card changed its clock during each of them, or gave no answer\n", cine.c_str(), kCadre);
        return r;
    };
    double ceasUsor = 0, ceasGreu = 0, tot = 0;
    const std::vector<double> u = Masoara(usoara, &ceasUsor), g = Masoara(grea, &ceasGreu);
    for (const double x : g) tot += x;
    const auto usor = app::cifre::Rezuma(u), greu = app::cifre::Rezuma(g);  // without a time there is nothing to compare: these fail, they are not read
    if (greu)
        std::printf("info: %s, the card's own time: %zu small frames, %zu heavy ones of %.3f ms on average, %.0f%% of the clock's\n", cine.c_str(), u.size(), g.size(),
                    tot / static_cast<double>(g.size()), 100 * tot / ceasGreu);
    AERO_CHECK(greu && tot <= ceasGreu && tot > ceasGreu / 100);
    AERO_CHECK(usor && greu && greu->mediana > usor->mediana);
    AERO_CHECK(m->TimpiPlaca(true).empty());  // each is given once
    if (Rulate() - rulate != kVerificari) AERO_CHECK(Rulate() - rulate == kVerificari);
}

// A texture asked for from the card without the engine, so without the count (B8G8R8A8, `latura` x `latura`)
class TexturaStraina {
public:
    explicit TexturaStraina(UINT latura) {
        const auto creeaza = Functie<PFN_D3D11_CREATE_DEVICE>(IncarcaDllSistem(L"d3d11.dll"), "D3D11CreateDevice");
        D3D_FEATURE_LEVEL nivel{};
        if (!creeaza || FAILED(creeaza(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev_, &nivel, &ctx_))) return;
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = latura;
        d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.BindFlags = D3D11_BIND_RENDER_TARGET;
        ID3D11RenderTargetView* v = nullptr;
        if (SUCCEEDED(dev_->CreateTexture2D(&d, nullptr, &t_)) && SUCCEEDED(dev_->CreateRenderTargetView(t_, nullptr, &v))) {
            const float alb[4] = {1, 1, 1, 1};  // drawn on once, or it may not be there yet
            ctx_->ClearRenderTargetView(v, alb);
            ctx_->Flush();
        }
        if (v) v->Release();
    }
    ~TexturaStraina() {
        if (t_) t_->Release();
        if (ctx_) ctx_->Release();
        if (dev_) dev_->Release();
    }
    TexturaStraina(const TexturaStraina&) = delete;
    TexturaStraina& operator=(const TexturaStraina&) = delete;
    bool Buna() const { return t_ != nullptr; }

private:
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11Texture2D* t_ = nullptr;
};

// Our count beside what Windows says: they fit, and a texture of 64 MB that was asked for past the count is seen
void TestMemorieWindows() {
    constexpr int kVerificari = 6;
    OptiuniMotor o;
    o.latime = o.inaltime = 1024;
    std::string e;
    const std::uint64_t alte = ContorVideo::Acum();
    std::unique_ptr<Motor> m = CreeazaMotor(TipMotor::D3D11, o, &e);
    if (!m || m->PlacaSoftware()) return Sarite(kVerificari, "no video card here: Windows has nothing to say about its memory");
    if (!m->MemorieWindows()) return Sarite(kVerificari, "this Windows does not say how much of the card's memory a program uses");
    Atlas a;
    ListaDesen l(a);
    m->CronometreazaPlaca();
    const auto Citeste = [&](int latura) {
        AERO_CHECK(m->Redimensioneaza(latura, latura));
        Dreptunghiuri(l, latura, latura, 1);
        for (int i = 0; i < 3; ++i) m->Deseneaza(l, nullptr);
        m->TimpiPlaca(true);  // the card has really done it
        const auto w = m->MemorieWindows();
        if (!w) std::printf("  Windows said it a moment ago, and does not say any more how much of the card's memory this program uses\n");
        return app::cifre::Mb(w.value_or(0));  // 0: it fits nothing below
    };
    const double mic = Citeste(1024), contorMic = app::cifre::Mb(ContorVideo::Acum() - alte);
    const double mare = Citeste(4096), contorMare = app::cifre::Mb(ContorVideo::Acum() - alte);
    std::printf("info: the card's memory, counted and as Windows says: %.1f and %.1f MB; with a texture of 64 MB: %.1f and %.1f\n", contorMic, mic, contorMare, mare);
    // 1024 x 1024 to 4096 x 4096 is 60 MB more, for both
    AERO_CHECK(std::fabs(contorMare - contorMic - 60) < 0.01 && std::fabs(mare - mic - 60) < 8);
    AERO_CHECK(app::cifre::SePotrivescVideo(contorMare, mare));
    const TexturaStraina straina(4096);
    const double cuStraina = Citeste(4096);
    std::printf("info: ... and with another 64 MB asked for past the count: %.1f and %.1f\n", app::cifre::Mb(ContorVideo::Acum() - alte), cuStraina);
    AERO_CHECK(straina.Buna() && cuStraina > contorMare && !app::cifre::SePotrivescVideo(contorMare, cuStraina));
}

// Which DirectX this PC has (the version card): the card and Windows are asked, beside an engine that draws, as in the launcher
void TestDirectX() {
    AERO_CHECK(TextNivel(0xc200) == L"12_2" && TextNivel(0xb000) == L"11_0" && TextNivel(0xa100) == L"10_1" && TextNivel(0x9300) == L"9_3");
    OptiuniMotor o;
    o.latime = o.inaltime = 64;
    std::string e;
    const std::unique_ptr<Motor> m = CreeazaMotor(TipMotor::D3D11, o, &e);
    if (!m) return Sarite(5, "Direct3D 11 did not start here");
    const LUID luid = m->PlacaLuid();
    AERO_CHECK(luid.LowPart != 0 || luid.HighPart != 0);
    const bool are12 = os::Verifica().build >= 10240;
    const DirectX d = IntreabaDirectX(luid, are12), fara12 = IntreabaDirectX(luid, false), prima = IntreabaDirectX({}, are12), nicio = IntreabaDirectX({0x7fffffff, 0x7fffffff}, are12);
    std::printf("info: %ls: DirectX %d (%ls); by DirectX 11 alone: %ls\n", m->Placa().c_str(), d.versiune, TextNivel(d.nivel).c_str(), TextNivel(fara12.nivel).c_str());
    // the engine asks for no more than 11_0; what it got is what the card has, up to there. On Windows 7 (`are12` false) the answer is never 12
    AERO_CHECK(fara12.versiune == 11 && std::min(fara12.nivel, 0xb000) == m->Nivel() && fara12.nivel <= 0xb100);
    AERO_CHECK(are12 ? (d.versiune == 12 && d.nivel >= std::max(fara12.nivel, 0xb000) && d.nivel <= 0xc200) || (d.versiune == 11 && d.nivel == fara12.nivel) : d.versiune == 11);
    // none asked for, or one that is not there any more: the first card, which is the one that the engine starts on
    AERO_CHECK(prima.versiune == d.versiune && prima.nivel == d.nivel && nicio.versiune == d.versiune && nicio.nivel == d.nivel);
    // the same from a process apart, as the launcher asks
    const std::uint64_t placa = std::uint64_t{static_cast<std::uint32_t>(luid.HighPart)} << 32 | luid.LowPart;
    const DirectX aparte = app::IntreabaAparte(CaleExe(), placa, [] { return false; });
    AERO_CHECK(aparte.versiune == d.versiune && aparte.nivel == d.nivel);
}

// The process apart: it is waited for, what it answers is read with care, and it never stays behind (FalsLauncher.h: a copy of this program that does each thing)
void TestDirectXAparte() {
    std::uint64_t x = 0;
    AERO_CHECK(app::PlacaInText(0x1a2b3) == L"000000000001a2b3" && app::PlacaDinText(L"800000010000abcd", x) && x == 0x800000010000abcdull && app::PlacaInText(x) == L"800000010000abcd");
    for (const wchar_t* rau : {L"", L"1", L"000000000001a2b", L"000000000001a2b34", L"000000000001A2B3", L"0x0000000001a2b3", L"-00000000001a2b3"}) AERO_CHECK(!app::PlacaDinText(rau, x));
    for (const int nivel : {0x9100, 0x9200, 0x9300, 0xa000, 0xa100, 0xb000, 0xb100, 0xc000, 0xc100, 0xc200})
        for (const int versiune : {11, 12}) {
            const DirectX d = app::DinCod(static_cast<unsigned long>(app::InCod({versiune, nivel})));
            const bool poate = versiune == 12 ? nivel >= 0xb000 : nivel <= 0xb100;  // DirectX 12 starts at 11_0; DirectX 11 ends at 11_1
            AERO_CHECK(poate ? d.versiune == versiune && d.nivel == nivel : d.versiune == 0 && d.nivel == 0);
        }
    for (const unsigned long rau : {0ul, 1ul, 2ul, 259ul, 0xC0000005ul, 0xC0000409ul, 0x000d'c200ul, 0x000c'c210ul, 0x000a'b000ul}) AERO_CHECK(app::DinCod(rau).versiune == 0);

    const auto Nu = [] { return false; };
    const DirectX tarziu = app::IntreabaAparte(CaleExe(), kPlacaCareIntarzie, Nu);
    AERO_CHECK(tarziu.versiune == 12 && tarziu.nivel == 0xc100);
    AERO_CHECK(app::IntreabaAparte(CaleExe(), kPlacaCareCrapa, Nu).versiune == 0 && app::IntreabaAparte(CaleExe(), kPlacaCareMinte, Nu).versiune == 0);
    AERO_CHECK(app::IntreabaAparte(CaleExe() + L".gone.exe", 0, Nu).versiune == 0);
    // one that does not answer: let go of after the time it has, or as soon as the launcher closes; and it is gone
    for (const bool inchide : {false, true}) {
        bool aFost = false;
        const auto Semn = [] {
            const HANDLE h = OpenEventW(SYNCHRONIZE, FALSE, SemnDirectX().c_str());
            if (h) CloseHandle(h);
            return h != nullptr;
        };
        const ULONGLONG t0 = GetTickCount64();
        const DirectX d = app::IntreabaAparte(CaleExe(), kPlacaCareAsteapta, [&] { return (aFost = aFost || Semn()) && inchide; }, inchide ? 20000 : 1500);
        const ULONGLONG ms = GetTickCount64() - t0;
        AERO_CHECK(d.versiune == 0 && aFost && !Semn() && (inchide ? ms < 15000 : ms >= 1500 && ms < 15000));
    }
}

// gfx.d3d9 in the selftest is skipped only for a game that holds the whole screen: that error and that state, both
void TestEcranulLaUnJoc() {
    using aero::launcher::EcranulLaUnJoc;
    const std::string pierdut = "CreateDevice (0x88760868)";
    AERO_CHECK(EcranulLaUnJoc(TipMotor::D3D9, pierdut, 3));
    for (const int stare : {-1, 0, 1, 2, 4, 5, 6, 7}) AERO_CHECK(!EcranulLaUnJoc(TipMotor::D3D9, pierdut, stare));  // no game there
    for (const char* e : {"CreateDevice (0x8876086A)", "no Direct3D 9 device (0x88760868)", "d3d9.dll is missing (0x80004002)", ""})
        AERO_CHECK(!EcranulLaUnJoc(TipMotor::D3D9, e, 3));
    AERO_CHECK(!EcranulLaUnJoc(TipMotor::D3D11, pierdut, 3) && !EcranulLaUnJoc(TipMotor::Software, pierdut, 3));
}

// gfx.window in the selftest: a window that has fallen to another engine than the one the card starts is not "a card under the minimum"
void TestFereastraPeCelMaiBun() {
    using aero::launcher::FereastraPeCelMaiBun;
    using aero::launcher::MotorPornit;
    const MotorPornit bun{TipMotor::D3D11, 0xb000, false}, vechi{TipMotor::D3D11, 0x9300, false}, warp{TipMotor::D3D11, 0xb000, true}, noua{TipMotor::D3D9, 0, false},
        software{TipMotor::Software, 0, true};
    AERO_CHECK(FereastraPeCelMaiBun(bun, bun) && FereastraPeCelMaiBun(vechi, vechi));
    AERO_CHECK(!FereastraPeCelMaiBun(noua, bun) && !FereastraPeCelMaiBun(software, bun) && !FereastraPeCelMaiBun(vechi, bun) && !FereastraPeCelMaiBun(noua, vechi));
    AERO_CHECK(FereastraPeCelMaiBun(noua, std::nullopt) && FereastraPeCelMaiBun(software, std::nullopt));  // no Direct3D 11 here at all
    AERO_CHECK(FereastraPeCelMaiBun(noua, warp));  // only Windows' own drawing: any engine will do
}

// The engines, made up: which start, and how many frames each of them draws before it fails (the window makes another one then). Which ones were made, in 20 frames
void TestRandul() {
    struct Inchipuit {
        bool porneste;
        int cadre;
    };
    const auto Porniri = [](const std::vector<Inchipuit>& m) {
        RandulMotoarelor r;
        std::optional<TipMotor> acum;
        std::vector<TipMotor> porniri;
        for (int cadru = 0, facute = 0; cadru < 20; ++cadru) {
            for (const TipMotor t : {TipMotor::D3D11, TipMotor::D3D9, TipMotor::Software})
                if (!acum && m[static_cast<std::size_t>(t)].porneste && std::find(r.Fara().begin(), r.Fara().end(), t) == r.Fara().end()) acum = t;
            if (!acum) return std::vector<TipMotor>{};  // nobody left: the launcher would close
            if (facute == 0) {
                r.Pornit();
                porniri.push_back(*acum);
            }
            const bool da = facute < m[static_cast<std::size_t>(*acum)].cadre;
            r.Cadru(*acum, *acum == TipMotor::Software, da);
            facute = da ? facute + 1 : 0;
            if (!da) acum.reset();
        }
        return porniri;
    };
    using V = std::vector<TipMotor>;
    constexpr int kMereu = 1000;
    const TipMotor unsprezece = TipMotor::D3D11, noua = TipMotor::D3D9, soft = TipMotor::Software;
    AERO_CHECK((Porniri({{true, kMereu}, {true, kMereu}, {true, kMereu}}) == V{unsprezece}));
    AERO_CHECK((Porniri({{true, 0}, {true, kMereu}, {true, kMereu}}) == V{unsprezece, noua}));  // it starts and draws nothing: the next one's turn, once and for all
    AERO_CHECK((Porniri({{true, 0}, {true, 0}, {true, kMereu}}) == V{unsprezece, noua, soft}));
    AERO_CHECK((Porniri({{true, 0}, {false, 0}, {true, kMereu}}) == V{unsprezece, soft}));
    AERO_CHECK((Porniri({{true, 9}, {true, kMereu}, {true, kMereu}}) == V{unsprezece, unsprezece}));  // it has drawn, and then the driver was updated: the same one again
    // it draws the first frame and fails at the second, always: three of them, and then it is the next one's turn
    AERO_CHECK((Porniri({{true, 1}, {true, kMereu}, {true, kMereu}}) == V{unsprezece, unsprezece, unsprezece, noua}));
    const V niciunul = Porniri({{true, 0}, {true, 0}, {true, 0}});  // nobody draws (the screen is locked): the one that needs no card is asked again and again
    AERO_CHECK(niciunul.size() == 20 && niciunul[2] == soft && niciunul.back() == soft);
    // Fallen to a weaker one than it had: that is asked for again when it may be back. One that is all this PC has is not weaker than anything, and it is never made again for nothing
    RandulMotoarelor r;
    AERO_CHECK(!r.MaiSlab(soft, true));
    r.Pornit();
    r.Cadru(noua, false, true);
    AERO_CHECK(!r.MaiSlab(noua, false) && r.MaiSlab(soft, true) && r.MaiSlab(unsprezece, true));  // Direct3D 11 on Windows' basic driver: the processor draws
    r.Pornit();
    r.Cadru(unsprezece, false, false);  // it started, and never drew: it is not what this window had
    AERO_CHECK(!r.MaiSlab(noua, false));
    r.Pornit();
    r.Cadru(unsprezece, false, true);
    AERO_CHECK(r.MaiSlab(noua, false) && r.MaiSlab(unsprezece, true) && !r.MaiSlab(unsprezece, false));
    // three falls are counted only when they come one after another: a second of frames between them, and the count begins again
    RandulMotoarelor cade;
    for (int k = 0; k < 6; ++k) {
        cade.Pornit();
        for (int i = 0; i < 60; ++i) cade.Cadru(unsprezece, false, true);
        cade.Cadru(unsprezece, false, false);
        AERO_CHECK(cade.Fara().empty());
    }
    // the screen itself has changed (a driver has just been installed): the best one is asked for even when this window has never had it
    const RandulMotoarelor nou;
    AERO_CHECK(nou.MaiSlab(soft, true, true) && nou.MaiSlab(noua, false, true) && nou.MaiSlab(unsprezece, true, true) && !nou.MaiSlab(unsprezece, false, true));
    // ... and Direct3D 11 tells it the truth: only a success has shown the frame. 0x087A0001 = nobody sees the window (another one covers it), which is a success; 0x887A0005 and 0x887A0007 =
    // the device is gone; the others = no memory, a fault in the driver, a wrong call
    for (const HRESULT hr : {S_OK, static_cast<HRESULT>(0x087A0001L)}) AERO_CHECK(RaspunsPresent(hr) == Aratat::Da);
    for (const unsigned long hr : {0x887A0005UL, 0x887A0007UL}) AERO_CHECK(RaspunsPresent(static_cast<HRESULT>(hr)) == Aratat::Pierdut);
    for (const unsigned long hr : {0x8007000EUL, 0x887A0020UL, 0x887A0001UL, 0x887A0006UL, 0x80004005UL}) AERO_CHECK(RaspunsPresent(static_cast<HRESULT>(hr)) == Aratat::Nu);
    OptiuniMotor o;
    std::string jurnal;
    const std::unique_ptr<Motor> m = CreeazaPrimulMotor(o, &jurnal, {unsprezece, noua});
    AERO_CHECK(m && m->Tip() == soft && jurnal.empty());
}

}  // namespace

void TestMotoare() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gfx::Text t;
    std::string e;
    AERO_CHECK(t.Porneste(&e));
    AERO_CHECK(std::string(Nume(TipMotor::D3D11)) == "Direct3D 11" && std::string(Nume(TipMotor::Software)) == "software");

    OptiuniMotor o;
    o.latime = 64;
    o.inaltime = 64;
    std::string jurnal;
    std::unique_ptr<Motor> primul = CreeazaPrimulMotor(o, &jurnal);
    AERO_CHECK(primul != nullptr);
    if (primul) std::printf("info: the first engine that starts here: %s (%ls)\n", Nume(primul->Tip()), primul->Placa().c_str());
    primul.reset();

    TestUnMotor(TipMotor::D3D11, false, t);
    TestUnMotor(TipMotor::D3D11, true, t);  // WARP: the Direct3D 11 path also where there is no card (GitHub), same checks
    TestUnMotor(TipMotor::D3D9, false, t);
    TestUnMotor(TipMotor::Software, false, t);
    TestOcteti();
    TestContor(TipMotor::D3D11, false);
    TestContor(TipMotor::D3D11, true);
    TestContor(TipMotor::D3D9, false);
    {
        const std::uint64_t inainte = ContorVideo::Acum();
        OptiuniMotor so;
        so.latime = so.inaltime = 1000;
        AERO_CHECK(CreeazaMotor(TipMotor::Software, so, &e) && ContorVideo::Acum() == inainte);  // it draws in the RAM
    }
    TestTimpiPlaca(TipMotor::D3D11, false);
    TestTimpiPlaca(TipMotor::D3D11, true);
    TestMemorieWindows();
    for (const TipMotor tip : {TipMotor::D3D9, TipMotor::Software}) {  // they cannot say either of them, and do not make a figure up
        OptiuniMotor mic;
        mic.latime = mic.inaltime = 64;
        const std::unique_ptr<Motor> m = CreeazaMotor(tip, mic, &e);
        if (!m) Sarite(1, "Direct3D 9 did not start here");
        else AERO_CHECK(!m->CronometreazaPlaca() && m->TimpiPlaca(true).empty() && !m->MemorieWindows());
    }
    TestDirectX();
    TestDirectXAparte();
    TestEcranulLaUnJoc();
    TestFereastraPeCelMaiBun();
    TestRandul();
    if (SUCCEEDED(com)) CoUninitialize();
}

}  // namespace aero::test
