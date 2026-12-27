// Aero Game Launcher - the Direct3D 9 engine: fixed function (no shaders), so it runs on any DirectX 9 card and driver.
// d3d9.dll is loaded at run time from the system folder. Vertices are pre-transformed (XYZRHW) and moved by -0.5 px: Direct3D 9
// puts pixel centres on whole coordinates, Direct3D 10+ and our rasterizer at +0.5, and the three must draw the same picture.
// The atlas is a managed texture (it survives a device reset). FPU_PRESERVE keeps the 32-bit build's floating point precise.
#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "common/Dll.h"
#include "gfx/ContorVideo.h"
#include "gfx/Motor.h"
#include "gfx/Octeti3D.h"

namespace aero::gfx {
namespace {

using CreeazaD3D9Fn = IDirect3D9*(WINAPI*)(UINT);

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

struct Varf9 {
    float x, y, z, rhw;
    D3DCOLOR c;  // 0xAARRGGBB, premultiplied: our Culoare as it is
    float u, v;
};
constexpr DWORD kFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

class MotorD3D9 final : public Motor {
public:
    ~MotorD3D9() override {
        Elibereaza(captura_);
        Elibereaza(atlas_);
        Elibereaza(dev_);
        Elibereaza(d3d_);
        if (dll_) FreeLibrary(dll_);
        if (ascunsa_) DestroyWindow(ascunsa_);
    }

    bool Porneste(const OptiuniMotor& o, std::string* e) {
        latime_ = std::max(1, o.latime);
        inaltime_ = std::max(1, o.inaltime);
        fereastra_ = o.fereastra;
        HWND focus = fereastra_;
        if (!focus) {  // off-screen: Direct3D 9 still wants a window; a hidden one that is never shown
            ascunsa_ = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (!ascunsa_) return Esec(e, "hidden window", HRESULT_FROM_WIN32(GetLastError()));
            focus = ascunsa_;
        }
        dll_ = IncarcaDllSistem(L"d3d9.dll");
        const auto creeaza = Functie<CreeazaD3D9Fn>(dll_, "Direct3DCreate9");
        if (!creeaza) return Esec(e, "d3d9.dll is missing", E_NOINTERFACE);
        d3d_ = creeaza(D3D_SDK_VERSION);
        if (!d3d_) return Esec(e, "Direct3DCreate9", E_FAIL);

        D3DCAPS9 caps{};
        HRESULT hr = d3d_->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps);
        if (FAILED(hr)) return Esec(e, "no Direct3D 9 device", hr);
        if (!(caps.RasterCaps & D3DPRASTERCAPS_SCISSORTEST)) return Esec(e, "no scissor test", E_FAIL);
        if (caps.MaxTextureWidth < static_cast<DWORD>(Atlas::kLatura) || caps.MaxTextureHeight < static_cast<DWORD>(Atlas::kLatura))
            return Esec(e, "textures smaller than 1024", E_FAIL);
        if (caps.MaxVertexIndex < 0xFFFF) return Esec(e, "fewer than 65536 vertices per draw", E_FAIL);
        if (!(caps.SrcBlendCaps & D3DPBLENDCAPS_ONE) || !(caps.DestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA))
            return Esec(e, "no premultiplied blending", E_FAIL);
        maxTriunghiuri_ = std::max<DWORD>(1, std::min<DWORD>(caps.MaxPrimitiveCount, 1048575u));

        D3DADAPTER_IDENTIFIER9 id{};
        if (SUCCEEDED(d3d_->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id))) {
            wchar_t buf[512] = {};
            const int n = MultiByteToWideChar(CP_ACP, 0, id.Description, -1, buf, 511);
            if (n > 1) placa_.assign(buf, static_cast<std::size_t>(n - 1));
        }

        pp_.Windowed = TRUE;
        pp_.SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp_.BackBufferFormat = D3DFMT_UNKNOWN;  // the desktop's
        pp_.BackBufferWidth = static_cast<UINT>(latime_);
        pp_.BackBufferHeight = static_cast<UINT>(inaltime_);
        pp_.BackBufferCount = 1;
        pp_.hDeviceWindow = focus;
        pp_.PresentationInterval = o.vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
        const DWORD comport = D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE;
        hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, focus, comport, &pp_, &dev_);
        if (FAILED(hr) || !dev_) return Esec(e, "CreateDevice", hr);
        contor_.Are(Resursa::Imagini, Octeti(pp_));  // CreateDevice has put there the format and the count it really made; without a window too
        hr = dev_->CreateTexture(Atlas::kLatura, Atlas::kLatura, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &atlas_, nullptr);
        if (FAILED(hr)) return Esec(e, "atlas texture", hr);
        contor_.Are(Resursa::Atlas, std::uint64_t{Atlas::kLatura} * Atlas::kLatura * PePixel(D3DFMT_A8R8G8B8));
        return true;
    }

    TipMotor Tip() const override { return TipMotor::D3D9; }
    std::wstring Placa() const override { return placa_; }
    bool Pierdut() const override { return pierdut_; }
    bool Amanat() const override { return amanat_; }

    bool Redimensioneaza(int w, int h) override {
        if (w <= 0 || h <= 0) {
            minimizat_ = true;
            return true;
        }
        minimizat_ = false;
        if (w == latime_ && h == inaltime_) return true;
        latime_ = w;
        inaltime_ = h;
        pp_.BackBufferWidth = static_cast<UINT>(w);
        pp_.BackBufferHeight = static_cast<UINT>(h);
        return Reseteaza();
    }

    bool Deseneaza(const ListaDesen& l, Imagine* captura) override {
        if (pierdut_) return false;
        if (minimizat_) return true;
        if (l.Latime() != latime_ || l.Inaltime() != inaltime_) return false;
        HRESULT hr = dev_->TestCooperativeLevel();
        amanat_ = hr == D3DERR_DEVICELOST;
        if (amanat_) return true;  // another program has the screen (a full-screen game): try next frame
        if (hr == D3DERR_DEVICENOTRESET) {
            if (!Reseteaza()) return false;
            amanat_ = dev_->TestCooperativeLevel() != D3D_OK;
            if (amanat_) return true;  // the reset has to wait: next frame
        } else if (FAILED(hr)) {
            pierdut_ = true;
            return false;
        }
        const Atlas& atlas = l.atlas();
        if (atlas.Versiune() != versiuneAtlas_) {
            D3DLOCKED_RECT lr{};
            if (FAILED(atlas_->LockRect(0, &lr, nullptr, 0))) return false;
            for (int y = 0; y < Atlas::kLatura; ++y)
                std::memcpy(static_cast<std::uint8_t*>(lr.pBits) + static_cast<std::size_t>(y) * lr.Pitch,
                            atlas.Pixeli() + static_cast<std::size_t>(y) * Atlas::kLatura, Atlas::kLatura * 4);
            atlas_->UnlockRect(0);
            versiuneAtlas_ = atlas.Versiune();
        }
        Stari();
        dev_->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);  // Clear obeys the scissor rectangle in Direct3D 9
        dev_->Clear(0, nullptr, D3DCLEAR_TARGET, l.Fundal(), 1.0f, 0);
        dev_->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
        if (FAILED(dev_->BeginScene())) return false;
        bool ok = true;
        for (const Lot& lot : l.Loturi()) {
            if (lot.decupaj.Gol() || lot.indici.size() < 3 || lot.varfuri.empty()) continue;
            varfuri_.resize(lot.varfuri.size());
            for (std::size_t i = 0; i < lot.varfuri.size(); ++i) {
                const Varf& v = lot.varfuri[i];
                varfuri_[i] = {v.x - 0.5f, v.y - 0.5f, 0.0f, 1.0f, v.c, v.u, v.v};
            }
            const RECT sc{lot.decupaj.x0, lot.decupaj.y0, lot.decupaj.x1, lot.decupaj.y1};
            dev_->SetScissorRect(&sc);
            const UINT triunghiuri = static_cast<UINT>(lot.indici.size() / 3);
            for (UINT t = 0; t < triunghiuri && ok; t += maxTriunghiuri_) {
                const UINT n = std::min<UINT>(maxTriunghiuri_, triunghiuri - t);
                ok = SUCCEEDED(dev_->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, static_cast<UINT>(varfuri_.size()), n,
                                                            lot.indici.data() + static_cast<std::size_t>(t) * 3, D3DFMT_INDEX16,
                                                            varfuri_.data(), sizeof(Varf9)));
            }
        }
        dev_->EndScene();
        if (!ok) return false;
        if (captura && !Citeste(*captura)) return false;
        if (!fereastra_) return true;
        hr = dev_->Present(nullptr, nullptr, nullptr, nullptr);
        amanat_ = hr == D3DERR_DEVICELOST;
        if (amanat_) return true;  // reset on the next frame
        if (hr == D3DERR_DEVICEREMOVED || hr == D3DERR_DRIVERINTERNALERROR) {
            pierdut_ = true;
            return false;
        }
        return SUCCEEDED(hr);
    }

private:
    // states are lost on a reset: set every frame (a few calls)
    void Stari() {
        dev_->SetRenderState(D3DRS_LIGHTING, FALSE);
        dev_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        dev_->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        dev_->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        dev_->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        dev_->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
        dev_->SetRenderState(D3DRS_DITHERENABLE, FALSE);
        dev_->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
        dev_->SetRenderState(D3DRS_FOGENABLE, FALSE);
        dev_->SetTexture(0, atlas_);
        dev_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        dev_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        dev_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        dev_->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        dev_->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        dev_->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        dev_->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        dev_->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        dev_->SetFVF(kFvf);
    }

    bool Reseteaza() {
        Elibereaza(captura_);  // default / system memory surfaces go before a reset; the managed atlas stays
        contor_.Elibereaza(Resursa::Imagini);
        const HRESULT hr = dev_->Reset(&pp_);
        if (hr == D3DERR_DEVICELOST) return true;  // not yet: TestCooperativeLevel says when
        if (FAILED(hr)) {
            pierdut_ = true;
            return false;
        }
        contor_.Are(Resursa::Imagini, Octeti(pp_));
        return true;
    }

    bool Citeste(Imagine& out) {
        IDirect3DSurface9* bb = nullptr;
        if (FAILED(dev_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) return false;
        D3DSURFACE_DESC d{};
        bb->GetDesc(&d);
        const bool fara = d.Format == D3DFMT_X8R8G8B8;
        if (!fara && d.Format != D3DFMT_A8R8G8B8) {
            bb->Release();
            return false;
        }
        if (!captura_) {
            if (FAILED(dev_->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &captura_, nullptr))) {
                bb->Release();
                return false;
            }
        }
        D3DSURFACE_DESC dc{};
        captura_->GetDesc(&dc);
        HRESULT hr = dc.Width == d.Width && dc.Height == d.Height && dc.Format == d.Format ? dev_->GetRenderTargetData(bb, captura_) : E_FAIL;
        bb->Release();
        if (FAILED(hr)) {
            Elibereaza(captura_);
            return false;
        }
        D3DLOCKED_RECT lr{};
        if (FAILED(captura_->LockRect(&lr, nullptr, D3DLOCK_READONLY))) return false;
        out.Redimensioneaza(latime_, inaltime_);
        for (int y = 0; y < inaltime_; ++y) {
            const auto* src = reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(lr.pBits) + static_cast<std::size_t>(y) * lr.Pitch);
            std::uint32_t* dst = &out.pixeli[static_cast<std::size_t>(y) * latime_];
            for (int x = 0; x < latime_; ++x) dst[x] = fara ? (src[x] | 0xFF000000u) : src[x];
        }
        captura_->UnlockRect();
        return true;
    }

    HMODULE dll_ = nullptr;
    HWND fereastra_ = nullptr, ascunsa_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    IDirect3DDevice9* dev_ = nullptr;
    IDirect3DTexture9* atlas_ = nullptr;
    IDirect3DSurface9* captura_ = nullptr;
    D3DPRESENT_PARAMETERS pp_{};
    std::vector<Varf9> varfuri_;
    ContorVideo contor_;  // the vertices go with each call: where they pass through is the driver's, and not counted
    UINT maxTriunghiuri_ = 65535;
    std::uint64_t versiuneAtlas_ = 0;
    bool pierdut_ = false, minimizat_ = false, amanat_ = false;
    std::wstring placa_;
};

}  // namespace

std::unique_ptr<Motor> CreeazaMotorD3D9(const OptiuniMotor& o, std::string* eroare) {
    auto m = std::make_unique<MotorD3D9>();
    if (!m->Porneste(o, eroare)) return nullptr;
    return m;
}

}  // namespace aero::gfx
