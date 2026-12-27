// Aero Game Launcher - the selftest's gfx.d3d9 while a game holds the whole screen. Windows then gives nobody else a Direct3D 9
// device: "device lost". That is the game's doing, not a fault of the engine, so the check is skipped - but only when both are true.
// And its gfx.window: which engine the window itself has got.
#pragma once
#include <optional>
#include <string>

#include "gfx/Motor.h"

namespace aero::launcher {

// QUNS_RUNNING_D3D_FULL_SCREEN: what SHQueryUserNotificationState says while a game is in exclusive full screen
inline constexpr int kJocPeTotEcranul = 3;

// `eroare` = why the engine did not start; `stare` = SHQueryUserNotificationState right after
inline bool EcranulLaUnJoc(gfx::TipMotor tip, const std::string& eroare, int stare) {
    return tip == gfx::TipMotor::D3D9 && stare == kJocPeTotEcranul && eroare.find("CreateDevice (0x88760868)") != std::string::npos;
}

struct MotorPornit {
    gfx::TipMotor tip = gfx::TipMotor::Software;
    int nivel = 0;
    bool software = false;  // Motor::PlacaSoftware
};
// Where Direct3D 11 starts on the video card (`d3d11`, off-screen; nullopt = it does not), the window has it too, at the same level. A window that has fallen
// to another engine still draws everything, and every check that asks only the window would take a good card for one that is under Aero Modern's minimum
inline bool FereastraPeCelMaiBun(const MotorPornit& fereastra, const std::optional<MotorPornit>& d3d11) {
    return !d3d11 || d3d11->software || (fereastra.tip == gfx::TipMotor::D3D11 && fereastra.nivel == d3d11->nivel);
}

}  // namespace aero::launcher
