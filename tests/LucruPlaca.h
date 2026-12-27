// Tests: work for the video card, as much as it can do: pictures of 64 MB copied from one to the other. Each batch is waited for, so nothing is left behind.
// For the tests that ask whose work it was (test_placa.cpp, FalsLauncher.h).
#pragma once
#include <windows.h>
#include <d3d11.h>

#include "common/Dll.h"

namespace aero::test {

class LucruPlaca {
public:
    explicit LucruPlaca(bool cuPlaca = true) {  // false = as on a PC without a video card
        if (!cuPlaca) return;
        const auto creeaza = Functie<PFN_D3D11_CREATE_DEVICE>(IncarcaDllSistem(L"d3d11.dll"), "D3D11CreateDevice");
        D3D_FEATURE_LEVEL nivel{};
        if (!creeaza || FAILED(creeaza(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev_, &nivel, &ctx_))) return;
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = 4096;
        d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        const D3D11_QUERY_DESC q{D3D11_QUERY_EVENT, 0};
        buna_ = SUCCEEDED(dev_->CreateTexture2D(&d, nullptr, &a_)) && SUCCEEDED(dev_->CreateTexture2D(&d, nullptr, &b_)) && SUCCEEDED(dev_->CreateQuery(&q, &gata_));
    }
    ~LucruPlaca() {
        for (IUnknown* x : {static_cast<IUnknown*>(gata_), static_cast<IUnknown*>(a_), static_cast<IUnknown*>(b_), static_cast<IUnknown*>(ctx_), static_cast<IUnknown*>(dev_)})
            if (x) x->Release();
    }
    LucruPlaca(const LucruPlaca&) = delete;
    LucruPlaca& operator=(const LucruPlaca&) = delete;
    bool Buna() const { return buna_; }  // false = no video card with Direct3D 11 here
    void Lucreaza(ULONGLONG ms) {
        for (const ULONGLONG capat = GetTickCount64() + ms; buna_ && GetTickCount64() < capat;) {
            for (int i = 0; i < 20; ++i) i % 2 ? ctx_->CopyResource(a_, b_) : ctx_->CopyResource(b_, a_);
            ctx_->End(gata_);
            BOOL da = FALSE;
            while (ctx_->GetData(gata_, &da, sizeof da, 0) == S_FALSE) SwitchToThread();
        }
    }
    // for one that has to be there all that time, with a card or without
    void LucreazaSauAsteapta(ULONGLONG ms) {
        const ULONGLONG capat = GetTickCount64() + ms;
        Lucreaza(ms);
        if (const ULONGLONG acum = GetTickCount64(); acum < capat) Sleep(static_cast<DWORD>(capat - acum));
    }

private:
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11Texture2D *a_ = nullptr, *b_ = nullptr;
    ID3D11Query* gata_ = nullptr;
    bool buna_ = false;
};

}  // namespace aero::test
