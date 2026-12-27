// Aero Game Launcher - see DirectX.h.
#include "gfx/DirectX.h"

#include <d3d11.h>
#include <d3d12.h>
#include <dxgi.h>

#include <iterator>

#include "common/Dll.h"

namespace aero::gfx {
namespace {

// a DLL of Windows' for as long as it is asked something
class Biblioteca {
public:
    explicit Biblioteca(const wchar_t* nume) : dll_(IncarcaDllSistem(nume)) {}
    ~Biblioteca() {
        if (dll_) FreeLibrary(dll_);
    }
    Biblioteca(const Biblioteca&) = delete;
    Biblioteca& operator=(const Biblioteca&) = delete;
    template <class F>
    F Ia(const char* nume) const {
        return Functie<F>(dll_, nume);
    }

private:
    HMODULE dll_;
};

using PFabrica = HRESULT(WINAPI*)(REFIID, void**);

// the card with this LUID; nullptr = it is not there (any more), or none was asked for
IDXGIAdapter1* Placa(const Biblioteca& dxgi, LUID care) {
    if (care.LowPart == 0 && care.HighPart == 0) return nullptr;
    const auto fabrica = dxgi.Ia<PFabrica>("CreateDXGIFactory1");
    IDXGIFactory1* f = nullptr;
    if (!fabrica || FAILED(fabrica(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f)))) return nullptr;
    IDXGIAdapter1 *a = nullptr, *gasita = nullptr;
    for (UINT i = 0; !gasita && f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND && a; ++i) {
        DXGI_ADAPTER_DESC1 d{};
        if (SUCCEEDED(a->GetDesc1(&d)) && d.AdapterLuid.LowPart == care.LowPart && d.AdapterLuid.HighPart == care.HighPart) gasita = a;
        else a->Release();
        a = nullptr;
    }
    f->Release();
    return gasita;
}

// DirectX 12 (https://learn.microsoft.com/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_feature_levels). 0 = it does not start here
int Nivel12(IDXGIAdapter1* placa) {
    const Biblioteca d3d12(L"d3d12.dll");
    const auto creeaza = d3d12.Ia<PFN_D3D12_CREATE_DEVICE>("D3D12CreateDevice");
    ID3D12Device* dev = nullptr;
    // 11_0 is the lowest that DirectX 12 runs at
    if (!creeaza || FAILED(creeaza(placa, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&dev))) || !dev) return 0;
    int nivel = D3D_FEATURE_LEVEL_11_0;
    const D3D_FEATURE_LEVEL niveluri[] = {D3D_FEATURE_LEVEL_12_2, D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0, D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    // a Windows 10 from before one of them may refuse the whole list for it: then without that one
    for (UINT de = 0; de < std::size(niveluri); ++de) {
        D3D12_FEATURE_DATA_FEATURE_LEVELS f{static_cast<UINT>(std::size(niveluri)) - de, niveluri + de, D3D_FEATURE_LEVEL_11_0};
        if (FAILED(dev->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &f, sizeof f))) continue;
        nivel = f.MaxSupportedFeatureLevel;
        break;
    }
    dev->Release();
    return nivel;
}

// DirectX 11 (https://learn.microsoft.com/windows/win32/direct3d11/overviews-direct3d-11-devices-downlevel-intro). 0 = it does not start here
int Nivel11(IDXGIAdapter1* placa) {
    const Biblioteca d3d11(L"d3d11.dll");
    const auto creeaza = d3d11.Ia<PFN_D3D11_CREATE_DEVICE>("D3D11CreateDevice");
    if (!creeaza) return 0;
    const D3D_FEATURE_LEVEL niveluri[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
                                          D3D_FEATURE_LEVEL_9_3,  D3D_FEATURE_LEVEL_9_2,  D3D_FEATURE_LEVEL_9_1};
    HRESULT hr = E_INVALIDARG;
    D3D_FEATURE_LEVEL nivel{};
    // Windows 7 without the platform update does not know 11_1 and refuses the whole list for it
    for (UINT de = 0; hr == E_INVALIDARG && de < 2; ++de)
        hr = creeaza(placa, placa ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, niveluri + de, static_cast<UINT>(std::size(niveluri)) - de, D3D11_SDK_VERSION,
                     nullptr, &nivel, nullptr);
    return SUCCEEDED(hr) ? static_cast<int>(nivel) : 0;
}

}  // namespace

DirectX IntreabaDirectX(LUID placa, bool cu12) {
    const Biblioteca dxgi(L"dxgi.dll");
    IDXGIAdapter1* const a = Placa(dxgi, placa);
    DirectX r;
    if (cu12) r = {12, Nivel12(a)};
    if (r.nivel == 0) r = {11, Nivel11(a)};
    if (r.nivel == 0) r = {};
    if (a) a->Release();
    return r;
}

std::wstring TextNivel(int nivel) { return std::to_wstring((nivel >> 12) & 0xF) + L"_" + std::to_wstring((nivel >> 8) & 0xF); }

}  // namespace aero::gfx
