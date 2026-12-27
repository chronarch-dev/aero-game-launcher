// Aero Game Launcher - which DirectX this PC has (gfx/DirectX.h), asked by a short process of the launcher's own: the card's driver starts for the question, and in the
// launcher itself about 23 MB of it stayed until it was closed (measured on Windows 11). There it goes with the process. And a driver that breaks at it breaks nothing else
#pragma once
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "gfx/DirectX.h"

namespace aero::app {

// "--directx <the card, 16 hexadecimal digits>": what the launcher starts itself with. No window, no data folder, no file; the answer is the exit code
inline constexpr const wchar_t* kDirectX = L"--directx";
std::wstring PlacaInText(std::uint64_t placa);
bool PlacaDinText(const std::wstring& s, std::uint64_t& placa);
int RaspundeDirectX(std::uint64_t placa, bool cu12);  // that process, whole

// 12 at 12_2 = 0x000cc200. DinCod: a code that is no such answer (it was closed, the driver broke) -> none
int InCod(const gfx::DirectX& d);
gfx::DirectX DinCod(unsigned long cod);

// Starts `exe` so and waits for it, `rabdare` ms at the most, or until `renunta`. No answer in that time, or none that makes sense: versiune 0. It never stays behind
gfx::DirectX IntreabaAparte(const std::wstring& exe, std::uint64_t placa, const std::function<bool()>& renunta, DWORD rabdare = 10000);

}  // namespace aero::app
