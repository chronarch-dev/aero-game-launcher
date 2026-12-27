// Aero Game Launcher - the Direct3D 11 engine. d3d11.dll is loaded at run time from the system folder; feature levels 11_0
// down to 9_1 (11_1 is left out: Windows 7 without the platform update refuses the whole list if it is in it). The shaders are
// compiled at build time for 4.0_level_9_1 (VarfVS.hlsl, PixelPS.hlsl) and embedded. BGRA support is asked for at creation, so a
// card without it fails here and the launcher moves on to Direct3D 9.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "PixelPS.h"
#include "VarfVS.h"
#include "common/Dll.h"
#include "gfx/ContorVideo.h"
#include "gfx/Motor.h"
#include "gfx/Octeti3D.h"

namespace aero::gfx {
namespace {

template <class T>
void Elibereaza(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

bool Esec(std::string* e, const char* ce, HRESULT hr) {
    if (e) {
        char buf[128];
        wsprintfA(buf, "%s (0x%08lX)", ce, static_cast<unsigned long>(hr));
        *e = buf;
    }
    return false;
}

class MotorD3D11 final : public Motor {
public:
    ~MotorD3D11() override {
        if (ctx_) ctx_->ClearState();
        FaraCronometre();
        Elibereaza(adaptor3_);
        Elibereaza(staging_);
        Elibereaza(srv_);
        Elibereaza(atlas_);
        Elibereaza(rs_);
        Elibereaza(blend_);
        Elibereaza(sam_);
        Elibereaza(cb_);
        Elibereaza(ib_);
        Elibereaza(vb_);
        Elibereaza(il_);
        Elibereaza(ps_);
        Elibereaza(vs_);
        Elibereaza(rtv_);
        Elibereaza(tinta_);
        Elibereaza(sc_);
        Elibereaza(ctx_);
        Elibereaza(dev_);
        if (dll_) FreeLibrary(dll_);
    }

    bool Porneste(const OptiuniMotor& o, std::string* e) {
        fereastra_ = o.fereastra;
        vsync_ = o.vsync;
        latime_ = std::max(1, o.latime);
        inaltime_ = std::max(1, o.inaltime);
        dll_ = IncarcaDllSistem(L"d3d11.dll");
        const auto creeaza = Functie<PFN_D3D11_CREATE_DEVICE>(dll_, "D3D11CreateDevice");
        if (!creeaza) return Esec(e, "d3d11.dll is missing", E_NOINTERFACE);
        const D3D_FEATURE_LEVEL niveluri[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
                                              D3D_FEATURE_LEVEL_9_3,  D3D_FEATURE_LEVEL_9_2,  D3D_FEATURE_LEVEL_9_1};
        const UINT flaguri = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED;
        HRESULT hr = creeaza(nullptr, o.warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, flaguri, niveluri,
                             static_cast<UINT>(std::size(niveluri)), D3D11_SDK_VERSION, &dev_, &nivel_, &ctx_);
        if (FAILED(hr) || !dev_ || !ctx_) return Esec(e, "D3D11CreateDevice", hr);
        // feature level 9_1 draws at most 65535 primitives per call; the others far more
        maxTriunghiuri_ = nivel_ <= D3D_FEATURE_LEVEL_9_1 ? 65535u : 1048575u;

        UINT suport = 0;
        dev_->CheckFormatSupport(DXGI_FORMAT_B8G8R8A8_UNORM, &suport);
        const UINT trebuie = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE |
                             D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
        if ((suport & trebuie) != trebuie) return Esec(e, "no BGRA render target", E_FAIL);

        IDXGIDevice* dxgi = nullptr;
        IDXGIAdapter* adaptor = nullptr;
        if (SUCCEEDED(dev_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) &&
            SUCCEEDED(dxgi->GetAdapter(&adaptor))) {
            DXGI_ADAPTER_DESC d{};
            if (SUCCEEDED(adaptor->GetDesc(&d))) {
                placa_ = d.Description;
                luid_ = d.AdapterLuid;
                memorie_ = static_cast<unsigned long long>(d.DedicatedVideoMemory);
                // Microsoft Basic Render Driver (vendor 0x1414, device 0x8c) or WARP: Windows drawing on the CPU
                software_ = o.warp || (d.VendorId == 0x1414 && (d.DeviceId == 0x8c || d.DeviceId == 0x8d));
            }
            adaptor->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&adaptor3_));  // Windows 10 and 11: there is none on 7
        }
        if (fereastra_ && adaptor) {
            IDXGIFactory* fab = nullptr;
            hr = adaptor->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&fab));
            if (SUCCEEDED(hr)) {
                DXGI_SWAP_CHAIN_DESC sd{};
                sd.BufferDesc.Width = static_cast<UINT>(latime_);
                sd.BufferDesc.Height = static_cast<UINT>(inaltime_);
                sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                sd.SampleDesc.Count = 1;
                sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                sd.BufferCount = 1;
                sd.OutputWindow = fereastra_;
                sd.Windowed = TRUE;
                sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                hr = Cere(Resursa::Imagini, sc_, [&] { return fab->CreateSwapChain(dev_, &sd, &sc_); });
                if (SUCCEEDED(hr)) fab->MakeWindowAssociation(fereastra_, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
                fab->Release();
            }
        } else if (fereastra_) {
            hr = E_NOINTERFACE;
        }
        Elibereaza(adaptor);
        Elibereaza(dxgi);
        if (fereastra_ && (FAILED(hr) || !sc_)) return Esec(e, "CreateSwapChain", hr);
        if (!Tinta(e)) return false;

        hr = dev_->CreateVertexShader(g_VarfVS, sizeof(g_VarfVS), nullptr, &vs_);
        if (SUCCEEDED(hr)) hr = dev_->CreatePixelShader(g_PixelPS, sizeof(g_PixelPS), nullptr, &ps_);
        const D3D11_INPUT_ELEMENT_DESC el[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Varf, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Varf, u), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(Varf, c), D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        if (SUCCEEDED(hr)) hr = dev_->CreateInputLayout(el, 3, g_VarfVS, sizeof(g_VarfVS), &il_);
        if (FAILED(hr)) return Esec(e, "shaders", hr);

        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = 16;
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        hr = Cere(Resursa::Constante, cb_, [&] { return dev_->CreateBuffer(&bd, nullptr, &cb_); });
        if (FAILED(hr)) return Esec(e, "constant buffer", hr);

        D3D11_SAMPLER_DESC sm{};
        sm.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sm.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sm.MaxLOD = D3D11_FLOAT32_MAX;
        hr = dev_->CreateSamplerState(&sm, &sam_);
        D3D11_BLEND_DESC bl{};
        bl.RenderTarget[0].BlendEnable = TRUE;
        bl.RenderTarget[0].SrcBlend = bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        bl.RenderTarget[0].DestBlend = bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        bl.RenderTarget[0].BlendOp = bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (SUCCEEDED(hr)) hr = dev_->CreateBlendState(&bl, &blend_);
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        rd.ScissorEnable = TRUE;
        if (SUCCEEDED(hr)) hr = dev_->CreateRasterizerState(&rd, &rs_);
        D3D11_TEXTURE2D_DESC td{};
        td.Width = td.Height = Atlas::kLatura;
        td.MipLevels = td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (SUCCEEDED(hr)) hr = Cere(Resursa::Atlas, atlas_, [&] { return dev_->CreateTexture2D(&td, nullptr, &atlas_); });
        if (SUCCEEDED(hr)) hr = dev_->CreateShaderResourceView(atlas_, nullptr, &srv_);
        if (FAILED(hr)) return Esec(e, "states", hr);
        return true;
    }

    TipMotor Tip() const override { return TipMotor::D3D11; }
    std::wstring Placa() const override { return placa_; }
    int Nivel() const override { return static_cast<int>(nivel_); }
    LUID PlacaLuid() const override { return luid_; }
    unsigned long long MemorieVideo() const override { return memorie_; }
    bool PlacaSoftware() const override { return software_; }
    bool Pierdut() const override { return pierdut_; }

    bool Redimensioneaza(int w, int h) override {
        if (w <= 0 || h <= 0) {  // minimized: keep the buffers, draw nothing
            minimizat_ = true;
            return true;
        }
        minimizat_ = false;
        if (w == latime_ && h == inaltime_ && rtv_) return true;
        latime_ = w;
        inaltime_ = h;
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        Elibereaza(rtv_);
        Elibereaza(tinta_);
        Elibereaza(staging_);
        contor_.Elibereaza(Resursa::Tinta);
        if (sc_) {
            contor_.Elibereaza(Resursa::Imagini);
            const HRESULT hr = sc_->ResizeBuffers(0, static_cast<UINT>(w), static_cast<UINT>(h), DXGI_FORMAT_UNKNOWN, 0);
            if (FAILED(hr)) {
                Pierde(hr);
                return false;
            }
            contor_.Are(Resursa::Imagini, Octeti(sc_));
        }
        return Tinta(nullptr);
    }

    bool Deseneaza(const ListaDesen& l, Imagine* captura) override {
        if (pierdut_) return false;
        if (minimizat_) return true;
        if (l.Latime() != latime_ || l.Inaltime() != inaltime_ || !rtv_) return false;
        const Atlas& atlas = l.atlas();
        Cronometru* const ceas = PornesteCronometru();
        if (atlas.Versiune() != versiuneAtlas_) {
            ctx_->UpdateSubresource(atlas_, 0, nullptr, atlas.Pixeli(), Atlas::kLatura * 4, 0);
            versiuneAtlas_ = atlas.Versiune();
        }
        const Culoare f = l.Fundal();
        const float fundal[4] = {static_cast<float>((f >> 16) & 0xFF) / 255.0f, static_cast<float>((f >> 8) & 0xFF) / 255.0f,
                                 static_cast<float>(f & 0xFF) / 255.0f, static_cast<float>(f >> 24) / 255.0f};
        ctx_->OMSetRenderTargets(1, &rtv_, nullptr);
        ctx_->ClearRenderTargetView(rtv_, fundal);
        D3D11_VIEWPORT vp{0, 0, static_cast<float>(latime_), static_cast<float>(inaltime_), 0, 1};
        ctx_->RSSetViewports(1, &vp);
        ctx_->RSSetState(rs_);
        const float factor[4] = {0, 0, 0, 0};
        ctx_->OMSetBlendState(blend_, factor, 0xFFFFFFFFu);
        ctx_->IASetInputLayout(il_);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->VSSetShader(vs_, nullptr, 0);
        ctx_->PSSetShader(ps_, nullptr, 0);
        ctx_->PSSetShaderResources(0, 1, &srv_);
        ctx_->PSSetSamplers(0, 1, &sam_);
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(ctx_->Map(cb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {  // as in Incarca: the scale of another size would be drawn with
            OpresteCronometru(ceas);
            return false;
        }
        const float scara[4] = {2.0f / static_cast<float>(latime_), -2.0f / static_cast<float>(inaltime_), 0, 0};
        std::memcpy(m.pData, scara, sizeof scara);
        ctx_->Unmap(cb_, 0);
        ctx_->VSSetConstantBuffers(0, 1, &cb_);

        for (const Lot& lot : l.Loturi()) {
            if (lot.decupaj.Gol() || lot.indici.size() < 3 || lot.varfuri.empty()) continue;
            if (!Incarca(lot)) {
                OpresteCronometru(ceas);
                return false;
            }
            const D3D11_RECT sc{lot.decupaj.x0, lot.decupaj.y0, lot.decupaj.x1, lot.decupaj.y1};
            ctx_->RSSetScissorRects(1, &sc);
            const UINT total = static_cast<UINT>(lot.indici.size() / 3 * 3), pas = maxTriunghiuri_ * 3;
            for (UINT start = 0; start < total; start += pas) ctx_->DrawIndexed(std::min(pas, total - start), start, 0);
        }
        OpresteCronometru(ceas);  // before the screenshot and before the frame is shown: neither is the frame's own cost
        if (captura && !Citeste(*captura)) return false;
        if (sc_) {
            const Aratat r = RaspunsPresent(sc_->Present(vsync_ ? 1 : 0, 0));
            if (r == Aratat::Pierdut) pierdut_ = true;
            return r == Aratat::Da;
        }
        return true;
    }

    bool CronometreazaPlaca() override {
        if (!cronometre_.empty()) return true;
        cronometre_.resize(kCronometre);
        for (Cronometru& c : cronometre_) {
            const D3D11_QUERY_DESC sigur{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}, moment{D3D11_QUERY_TIMESTAMP, 0};
            if (FAILED(dev_->CreateQuery(&sigur, &c.sigur)) || FAILED(dev_->CreateQuery(&moment, &c.inceput)) || FAILED(dev_->CreateQuery(&moment, &c.sfarsit))) {
                FaraCronometre();
                return false;
            }
        }
        return true;
    }
    std::vector<double> TimpiPlaca(bool toate) override {
        while (CitesteCronometru(toate)) {}
        return std::exchange(timpi_, {});
    }
    std::optional<unsigned long long> MemorieWindows() const override {
        DXGI_QUERY_VIDEO_MEMORY_INFO v{};
        if (!adaptor3_ || software_ || FAILED(adaptor3_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v))) return std::nullopt;
        return v.CurrentUsage;
    }

private:
    void Pierde(HRESULT) { pierdut_ = true; }

    // The card's clock, read by the card itself before and after a frame. `sigur` says whether that clock kept its pace meanwhile, and what the pace is.
    // The answers come later, so there are more of them than the frames that can wait to be shown
    static constexpr std::size_t kCronometre = 8;
    struct Cronometru {
        ID3D11Query *sigur = nullptr, *inceput = nullptr, *sfarsit = nullptr;
    };
    Cronometru* PornesteCronometru() {
        if (cronometre_.empty()) return nullptr;
        if (inLucru_ == kCronometre) CitesteCronometru(true);
        Cronometru& c = cronometre_[(primul_ + inLucru_) % kCronometre];
        ctx_->Begin(c.sigur);
        ctx_->End(c.inceput);
        return &c;
    }
    void OpresteCronometru(Cronometru* c) {
        if (!c) return;
        ctx_->End(c->sfarsit);
        ctx_->End(c->sigur);
        ++inLucru_;
    }
    // the oldest frame that is waited for; false = there is none, or it is not ready
    bool CitesteCronometru(bool asteapta) {
        if (inLucru_ == 0) return false;
        const Cronometru& c = cronometre_[primul_];
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT s{};
        UINT64 a = 0, b = 0;
        const auto Citeste = [&](ID3D11Query* q, void* unde, UINT cat) {
            HRESULT hr;
            while ((hr = ctx_->GetData(q, unde, cat, 0)) == S_FALSE && asteapta) SwitchToThread();
            return hr;
        };
        const HRESULT hr = Citeste(c.sigur, &s, sizeof s);
        if (hr == S_FALSE) return false;
        const bool bun = hr == S_OK && Citeste(c.inceput, &a, sizeof a) == S_OK && Citeste(c.sfarsit, &b, sizeof b) == S_OK;
        if (bun && !s.Disjoint && s.Frequency && b >= a) timpi_.push_back(static_cast<double>(b - a) * 1000.0 / static_cast<double>(s.Frequency));
        primul_ = (primul_ + 1) % kCronometre;
        --inLucru_;
        return true;
    }
    void FaraCronometre() {
        for (Cronometru& c : cronometre_) {
            Elibereaza(c.sigur);
            Elibereaza(c.inceput);
            Elibereaza(c.sfarsit);
        }
        cronometre_.clear();
        primul_ = inLucru_ = 0;
    }

    // The one way anything in the video memory is made, or made again: what was in its place goes first, and only what was really made is counted
    template <class T, class F>
    HRESULT Cere(Resursa r, T*& p, F creeaza) {
        Elibereaza(p);
        contor_.Elibereaza(r);
        const HRESULT hr = creeaza();
        if (SUCCEEDED(hr) && p) contor_.Are(r, Octeti(p));
        return hr;
    }

    // the render target: the swap chain's buffer (counted with it), or an off-screen texture
    bool Tinta(std::string* e) {
        HRESULT hr;
        if (sc_) {
            hr = sc_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tinta_));
        } else {
            D3D11_TEXTURE2D_DESC td{};
            td.Width = static_cast<UINT>(latime_);
            td.Height = static_cast<UINT>(inaltime_);
            td.MipLevels = td.ArraySize = 1;
            td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_RENDER_TARGET;
            hr = Cere(Resursa::Tinta, tinta_, [&] { return dev_->CreateTexture2D(&td, nullptr, &tinta_); });
        }
        if (SUCCEEDED(hr)) hr = dev_->CreateRenderTargetView(tinta_, nullptr, &rtv_);
        if (FAILED(hr)) return Esec(e, "render target", hr);
        return true;
    }

    // the batch's vertices and indices into dynamic buffers (grown when needed)
    bool Incarca(const Lot& lot) {
        const UINT nv = static_cast<UINT>(lot.varfuri.size()), ni = static_cast<UINT>(lot.indici.size());
        if (nv > capVarfuri_ || !vb_) {
            capVarfuri_ = std::max<UINT>(nv, std::min<UINT>(capVarfuri_ * 2, 65536u));
            capVarfuri_ = std::max<UINT>(capVarfuri_, 4096u);
            D3D11_BUFFER_DESC bd{capVarfuri_ * static_cast<UINT>(sizeof(Varf)), D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER,
                                 D3D11_CPU_ACCESS_WRITE, 0, 0};
            if (FAILED(Cere(Resursa::Varfuri, vb_, [&] { return dev_->CreateBuffer(&bd, nullptr, &vb_); }))) return false;
        }
        if (ni > capIndici_ || !ib_) {
            capIndici_ = std::max<UINT>(ni, std::max<UINT>(capIndici_ * 2, 8192u));
            D3D11_BUFFER_DESC bd{capIndici_ * 2u, D3D11_USAGE_DYNAMIC, D3D11_BIND_INDEX_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
            if (FAILED(Cere(Resursa::Indici, ib_, [&] { return dev_->CreateBuffer(&bd, nullptr, &ib_); }))) return false;
        }
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(ctx_->Map(vb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
        std::memcpy(m.pData, lot.varfuri.data(), nv * sizeof(Varf));
        ctx_->Unmap(vb_, 0);
        if (FAILED(ctx_->Map(ib_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
        std::memcpy(m.pData, lot.indici.data(), ni * 2u);
        ctx_->Unmap(ib_, 0);
        const UINT pas = sizeof(Varf), offset = 0;
        ctx_->IASetVertexBuffers(0, 1, &vb_, &pas, &offset);
        ctx_->IASetIndexBuffer(ib_, DXGI_FORMAT_R16_UINT, 0);
        return true;
    }

    // the frame back to the CPU, through a staging copy (not counted: a staging texture is not in the video memory, and only a screenshot makes one)
    bool Citeste(Imagine& out) {
        if (!staging_) {
            D3D11_TEXTURE2D_DESC td{};
            tinta_->GetDesc(&td);
            td.Usage = D3D11_USAGE_STAGING;
            td.BindFlags = 0;
            td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            td.MiscFlags = 0;
            if (FAILED(dev_->CreateTexture2D(&td, nullptr, &staging_))) return false;
        }
        ctx_->CopyResource(staging_, tinta_);
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(ctx_->Map(staging_, 0, D3D11_MAP_READ, 0, &m))) return false;
        out.Redimensioneaza(latime_, inaltime_);
        for (int y = 0; y < inaltime_; ++y)
            std::memcpy(&out.pixeli[static_cast<std::size_t>(y) * latime_], static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch,
                        static_cast<std::size_t>(latime_) * 4);
        ctx_->Unmap(staging_, 0);
        return true;
    }

    HMODULE dll_ = nullptr;
    HWND fereastra_ = nullptr;
    bool vsync_ = true, pierdut_ = false, minimizat_ = false;
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    IDXGISwapChain* sc_ = nullptr;
    ID3D11Texture2D* tinta_ = nullptr;
    ID3D11RenderTargetView* rtv_ = nullptr;
    ID3D11VertexShader* vs_ = nullptr;
    ID3D11PixelShader* ps_ = nullptr;
    ID3D11InputLayout* il_ = nullptr;
    ID3D11Buffer* vb_ = nullptr;
    ID3D11Buffer* ib_ = nullptr;
    ID3D11Buffer* cb_ = nullptr;
    ID3D11SamplerState* sam_ = nullptr;
    ID3D11BlendState* blend_ = nullptr;
    ID3D11RasterizerState* rs_ = nullptr;
    ID3D11Texture2D* atlas_ = nullptr;
    ID3D11ShaderResourceView* srv_ = nullptr;
    ID3D11Texture2D* staging_ = nullptr;
    ContorVideo contor_;
    IDXGIAdapter3* adaptor3_ = nullptr;
    std::vector<Cronometru> cronometre_;  // empty = not asked for
    std::size_t primul_ = 0, inLucru_ = 0;
    std::vector<double> timpi_;
    UINT capVarfuri_ = 0, capIndici_ = 0, maxTriunghiuri_ = 65535;
    std::uint64_t versiuneAtlas_ = 0;
    D3D_FEATURE_LEVEL nivel_ = D3D_FEATURE_LEVEL_9_1;
    std::wstring placa_;
    LUID luid_{};
    unsigned long long memorie_ = 0;
    bool software_ = false;
};

}  // namespace

Aratat RaspunsPresent(HRESULT hr) {
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) return Aratat::Pierdut;
    return SUCCEEDED(hr) ? Aratat::Da : Aratat::Nu;
}

std::unique_ptr<Motor> CreeazaMotorD3D11(const OptiuniMotor& o, std::string* eroare) {
    auto m = std::make_unique<MotorD3D11>();
    if (!m->Porneste(o, eroare)) return nullptr;
    return m;
}

}  // namespace aero::gfx
