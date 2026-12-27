// Aero Game Launcher - the engine factory and the software engine. See Motor.h.
#include "gfx/Motor.h"

#include <algorithm>

namespace aero::gfx {
namespace {

class MotorSoftware final : public Motor {
public:
    explicit MotorSoftware(const OptiuniMotor& o) : fereastra_(o.fereastra) {
        latime_ = o.latime > 0 ? o.latime : 0;
        inaltime_ = o.inaltime > 0 ? o.inaltime : 0;
    }
    TipMotor Tip() const override { return TipMotor::Software; }
    std::wstring Placa() const override { return L""; }
    bool Pierdut() const override { return false; }

    bool Redimensioneaza(int w, int h) override {
        latime_ = w > 0 ? w : 0;
        inaltime_ = h > 0 ? h : 0;
        return true;
    }

    bool Deseneaza(const ListaDesen& l, Imagine* captura) override {
        if (latime_ == 0 || inaltime_ == 0) return true;  // minimized
        if (l.Latime() != latime_ || l.Inaltime() != inaltime_) return false;
        Rasterizeaza(l, l.atlas(), img_);
        if (captura) *captura = img_;
        if (!fereastra_) return true;
        HDC dc = GetDC(fereastra_);
        if (!dc) return false;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = latime_;
        bi.bmiHeader.biHeight = -inaltime_;  // top row first
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        const int randuri = SetDIBitsToDevice(dc, 0, 0, static_cast<DWORD>(latime_), static_cast<DWORD>(inaltime_), 0, 0, 0,
                                              static_cast<UINT>(inaltime_), img_.pixeli.data(), &bi, DIB_RGB_COLORS);
        ReleaseDC(fereastra_, dc);
        return randuri > 0;
    }

private:
    HWND fereastra_;
    Imagine img_;
};

}  // namespace

const char* Nume(TipMotor t) {
    switch (t) {
        case TipMotor::D3D11: return "Direct3D 11";
        case TipMotor::D3D9: return "Direct3D 9";
        case TipMotor::Software: return "software";
    }
    return "?";
}

std::unique_ptr<Motor> CreeazaMotorSoftware(const OptiuniMotor& o, std::string*) { return std::make_unique<MotorSoftware>(o); }

std::unique_ptr<Motor> CreeazaMotor(TipMotor tip, const OptiuniMotor& o, std::string* eroare) {
    switch (tip) {
        case TipMotor::D3D11: return CreeazaMotorD3D11(o, eroare);
        case TipMotor::D3D9: return CreeazaMotorD3D9(o, eroare);
        case TipMotor::Software: return CreeazaMotorSoftware(o, eroare);
    }
    return nullptr;
}

namespace {
// the best one first: Direct3D 11 on Windows' basic driver is drawn by the processor, and comes after a real card
int Loc(TipMotor tip, bool software) { return tip == TipMotor::D3D11 ? (software ? 2 : 0) : tip == TipMotor::D3D9 ? 1 : 3; }
}  // namespace

bool RandulMotoarelor::MaiSlab(TipMotor tip, bool software, bool ecranSchimbat) const { return Loc(tip, software) > (ecranSchimbat ? 0 : celMaiBun_); }

void RandulMotoarelor::Cadru(TipMotor tip, bool software, bool desenat) {
    if (desenat) {
        aDesenat_ = true;
        if (++cadre_ >= 60) cazute_ = 0;
        celMaiBun_ = std::min(celMaiBun_, Loc(tip, software));
        fara_.clear();
    } else if (tip != TipMotor::Software && (!aDesenat_ || ++cazute_ >= 3)) {
        fara_.push_back(tip);
        cazute_ = 0;
    }
}

std::unique_ptr<Motor> CreeazaPrimulMotor(const OptiuniMotor& o, std::string* jurnal, const std::vector<TipMotor>& fara) {
    for (TipMotor t : {TipMotor::D3D11, TipMotor::D3D9, TipMotor::Software}) {
        if (std::find(fara.begin(), fara.end(), t) != fara.end()) continue;
        std::string e;
        if (auto m = CreeazaMotor(t, o, &e)) return m;
        if (jurnal) *jurnal += std::string(Nume(t)) + ": " + (e.empty() ? "did not start" : e) + "\n";
    }
    return nullptr;
}

}  // namespace aero::gfx
