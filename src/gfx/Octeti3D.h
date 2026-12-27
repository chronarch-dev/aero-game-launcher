// Aero Game Launcher - the size of what Direct3D made, from its own description of it: how many images, how many samples and which format are read there, not
// taken for granted. 0 = a format or a kind this does not know (ContorVideo.h).
#pragma once
#include <windows.h>
#include <d3d11.h>
#include <d3d9.h>
#include <dxgi.h>

#include <algorithm>
#include <cstdint>

namespace aero::gfx {

inline std::uint64_t PePixel(DXGI_FORMAT f) {
    switch (f) {
        case DXGI_FORMAT_B8G8R8A8_UNORM:
        case DXGI_FORMAT_R8G8B8A8_UNORM:
        case DXGI_FORMAT_R10G10B10A2_UNORM: return 4;
        case DXGI_FORMAT_R16G16B16A16_FLOAT: return 8;
        default: return 0;
    }
}
inline std::uint64_t PePixel(D3DFORMAT f) {
    switch (f) {
        case D3DFMT_X8R8G8B8:
        case D3DFMT_A8R8G8B8:
        case D3DFMT_A2R10G10B10: return 4;
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5: return 2;
        default: return 0;
    }
}

inline std::uint64_t Octeti(const D3D11_TEXTURE2D_DESC& d) {
    std::uint64_t pixeli = 0;
    for (UINT m = 0; m < d.MipLevels; ++m) pixeli += std::uint64_t{std::max(1u, d.Width >> m)} * std::max(1u, d.Height >> m);
    return pixeli * d.ArraySize * d.SampleDesc.Count * PePixel(d.Format);
}
inline std::uint64_t Octeti(const DXGI_SWAP_CHAIN_DESC& d) {
    return std::uint64_t{d.BufferDesc.Width} * d.BufferDesc.Height * d.BufferCount * d.SampleDesc.Count * PePixel(d.BufferDesc.Format);
}
// after CreateDevice or Reset, which write there what was really made
inline std::uint64_t Octeti(const D3DPRESENT_PARAMETERS& p) {
    // D3DMULTISAMPLE_NONMASKABLE does not say how many samples there are
    const std::uint64_t mostre = p.MultiSampleType == D3DMULTISAMPLE_NONE ? 1 : p.MultiSampleType == D3DMULTISAMPLE_NONMASKABLE ? 0 : p.MultiSampleType;
    return std::uint64_t{p.BackBufferWidth} * p.BackBufferHeight * p.BackBufferCount * mostre * PePixel(p.BackBufferFormat);
}

inline std::uint64_t Octeti(ID3D11Texture2D* t) {
    D3D11_TEXTURE2D_DESC d{};
    t->GetDesc(&d);
    return Octeti(d);
}
inline std::uint64_t Octeti(ID3D11Buffer* b) {
    D3D11_BUFFER_DESC d{};
    b->GetDesc(&d);
    return d.ByteWidth;
}
inline std::uint64_t Octeti(IDXGISwapChain* s) {
    DXGI_SWAP_CHAIN_DESC d{};
    return SUCCEEDED(s->GetDesc(&d)) ? Octeti(d) : 0;
}

}  // namespace aero::gfx
