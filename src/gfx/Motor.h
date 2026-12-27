// Aero Game Launcher - the graphics engines. All three draw the same ListaDesen with the same atlas:
//   Direct3D 11 (feature level 9_1 and up, d3d11.dll loaded at run time), Direct3D 9 (fixed function, any DirectX 9 card),
//   software (Raster.cpp, shown with SetDIBitsToDevice; needs nothing but the CPU).
// The launcher starts the first that works, in that order; the selftest's `gfx` check forces each one and compares their
// screenshots with the software picture (they must differ only by rounding). Aero Modern needs Direct3D 11 at feature level
// 11_0; Aero Classic runs on any of the three.
#pragma once
#include <windows.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gfx/Raster.h"

namespace aero::gfx {

enum class TipMotor { D3D11, D3D9, Software };
const char* Nume(TipMotor t);  // "Direct3D 11", "Direct3D 9", "software"

struct OptiuniMotor {
    HWND fereastra = nullptr;  // nullptr: off-screen, nothing shown (tests, the selftest's comparison)
    int latime = 1, inaltime = 1;
    bool warp = false;  // Direct3D 11 on WARP, Windows' own software device (tests on a machine without a video card)
    bool vsync = true;
};

class Motor {
public:
    virtual ~Motor() = default;
    virtual TipMotor Tip() const = 0;
    virtual std::wstring Placa() const = 0;  // the video card's name, for the version card ("" for software)
    // Direct3D 11: the feature level it draws at (0xb000 = 11_0, 0x9100 = 9_1); others 0. It asks for no more than 11_0: what the card has is another question (DirectX.h)
    virtual int Nivel() const { return 0; }
    virtual LUID PlacaLuid() const { return {}; }  // Direct3D 11: which card it draws with (DXGI); others 0
    // Direct3D 11: the card's own video memory in bytes (DXGI); 0 when unknown (Direct3D 9, software)
    virtual unsigned long long MemorieVideo() const { return 0; }
    // the "card" is Windows' software renderer (Microsoft Basic Render Driver, WARP): a CPU, not a video card
    virtual bool PlacaSoftware() const { return Tip() == TipMotor::Software; }
    int Latime() const { return latime_; }
    int Inaltime() const { return inaltime_; }

    // the client area's new size in physical pixels (0 x 0 when minimized: nothing is drawn until it is back)
    virtual bool Redimensioneaza(int w, int h) = 0;
    // Draws the list and shows it. The list must have the engine's size. With `captura`, the frame is also read back
    // (before it is shown: the selftest's screenshots and the comparison).
    virtual bool Deseneaza(const ListaDesen& l, Imagine* captura) = 0;
    // the device is gone (driver update or reset, card removed): the owner makes a new engine
    virtual bool Pierdut() const = 0;
    // the last frame could not be shown (Direct3D 9, while a full-screen game has the card): nothing says when it can, so the owner draws again a little later
    virtual bool Amanat() const { return false; }

    // For the requirements report. The time the video card itself works at each frame: from now on it is kept. Never otherwise: it costs a little.
    // false = nobody can say it here (Direct3D 9, software, a card of an old feature level)
    virtual bool CronometreazaPlaca() { return false; }
    // The frames that have ended since the last call, in ms; they come a few frames late. With `toate`, it waits for all of them
    virtual std::vector<double> TimpiPlaca(bool toate) {
        (void)toate;
        return {};
    }
    // What this process uses of the card's memory, as Windows 10 and 11 say it, bytes: with what the driver took for itself, which ContorVideo cannot know.
    // nullopt = Windows 7, no Direct3D 11, or no card
    virtual std::optional<unsigned long long> MemorieWindows() const { return std::nullopt; }

protected:
    int latime_ = 0, inaltime_ = 0;
};

// Which engines are left out of the next choice. One that has started and has not drawn a single frame: made again at every frame, it would fail at every frame, and the
// others would never have their turn. The same for one that draws a little and fails, three times with less than 60 frames between them. Until another one draws; and never the software one,
// which needs no card
class RandulMotoarelor {
public:
    void Pornit() { aDesenat_ = false, cadre_ = 0; }  // a new engine
    void Cadru(TipMotor tip, bool software, bool desenat);  // `software` = Motor::PlacaSoftware
    const std::vector<TipMotor>& Fara() const { return fara_; }
    // Has a better one drawn in this window before? The card was away for a while (its driver was updated, a game had all its memory) and may be back. `ecranSchimbat` = Windows
    // says that the screen has changed: is there a better one at all? The launcher may have been started while the driver was being installed
    bool MaiSlab(TipMotor tip, bool software, bool ecranSchimbat = false) const;

private:
    std::vector<TipMotor> fara_;
    bool aDesenat_ = false;
    int cadre_ = 0, cazute_ = 0;  // the frames this one has drawn; how many have failed one after another
    int celMaiBun_ = 3;  // the best one that has drawn, 0 = Direct3D 11 on a card
};

std::unique_ptr<Motor> CreeazaMotor(TipMotor tip, const OptiuniMotor& o, std::string* eroare);
// D3D11 -> D3D9 -> software, the first that starts, without those in `fara`; `jurnal` gets one line per engine that did not ("Direct3D 11: ...")
std::unique_ptr<Motor> CreeazaPrimulMotor(const OptiuniMotor& o, std::string* jurnal, const std::vector<TipMotor>& fara = {});

// What Direct3D 11 answers when a frame is shown (Present). Only a success has shown it, "nobody sees the window" too; after two of the errors the device is gone, and after any other the
// frame was not shown and the owner has to know it (RandulMotoarelor)
enum class Aratat { Da, Nu, Pierdut };
Aratat RaspunsPresent(HRESULT hr);

// the engines themselves (MotorD3D11.cpp, MotorD3D9.cpp, Motor.cpp)
std::unique_ptr<Motor> CreeazaMotorD3D11(const OptiuniMotor& o, std::string* eroare);
std::unique_ptr<Motor> CreeazaMotorD3D9(const OptiuniMotor& o, std::string* eroare);
std::unique_ptr<Motor> CreeazaMotorSoftware(const OptiuniMotor& o, std::string* eroare);

}  // namespace aero::gfx
