// Aero Game Launcher - which DirectX this PC has, for the version card. Asked of Windows and of the card's driver, never worked out from the card's name or from
// what the launcher draws with (Motor.h asks for no more than 11_0, so its own answer is 11_0 on the newest card too)
#pragma once
#include <windows.h>

#include <string>

namespace aero::gfx {

struct DirectX {
    int versiune = 0;  // 12 or 11: the newest one that starts on this Windows, with this card and this driver; 0 = none answered
    int nivel = 0;     // the highest feature level that the card says it has (0xc200 = 12_2)
};

// `placa` = the card (Motor::PlacaLuid); 0 = the first one, which is what Windows itself draws with. `cu12` = this Windows has DirectX 12 in it (10 and newer). On
// Windows 7 it is not asked for even when a d3d12.dll is there: that is a library that some games bring along, not the PC's DirectX.
// The driver is started for it, and not all of its memory comes back: the launcher asks from a process apart (app/DirectXAparte.h)
DirectX IntreabaDirectX(LUID placa, bool cu12);

std::wstring TextNivel(int nivel);  // 0xc200 -> "12_2"

}  // namespace aero::gfx
