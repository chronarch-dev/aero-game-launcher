// Aero Game Launcher - how much of the time the video cards of this PC work, for everybody together and for one program. Windows has kept that count since
// Windows 7 (the graphs of the Task Manager are made of it). Only reads, without administrator rights; what Windows does not say is std::nullopt, never 0.
//
// A frame drawn while somebody else keeps the card busy takes several times longer, with the processor almost free: looking at the processor does not see it.
#pragma once
#include <windows.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace aero::app {

// One engine of a card (drawing, copying, computing, video ...) and how long it has worked, in units of 100 ns
struct MotorPlaca {
    std::uint64_t placa = 0;
    std::uint32_t nod = 0;
    std::uint64_t timp = 0;
    bool stiut = true;  // false = Windows says nothing about it, and `timp` is 0
};
struct TimpiPlaca {
    std::uint64_t ceas = 0;  // the moment, the same units
    std::vector<MotorPlaca> motoare;
};
// Now, for everybody; nullopt = one of the engines could not be read, or there is no video card (a virtual machine, a server)
std::optional<TimpiPlaca> PlacaAcum();
// The same engines, for one program alone. An engine about which Windows does not say anything for it is marked (MotorPlaca::stiut), not taken for one that has not
// worked. nullopt = Windows says nothing about it on any engine
std::optional<TimpiPlaca> PlacaAcum(HANDLE proces);
// ... for one that may not let itself be opened: dwm.exe runs as the person on Windows 7, but as Windows itself on newer ones. There the counters of the Task
// Manager still say it (Windows 10 1709 and later)
std::optional<TimpiPlaca> PlacaProgram(DWORD pid);
std::optional<TimpiPlaca> PlacaDinContoare(DWORD pid);  // only from those counters
// The name of one of those counters: "pid_988_luid_0x00000000_0x00012df5_phys_0_eng_4_engtype_copy". false = not of that form, or a card made of several
bool CitesteContor(const wchar_t* nume, DWORD& pid, MotorPlaca& motor);

// What those ask Windows. Apart from what is made of the answers, so that a PC with two cards, or with an engine that says nothing, can be tried on one that has neither
struct IntrebariPlaca {
    std::vector<std::uint64_t> placi;                                                         // the real cards, as MotorPlaca::placa
    std::function<std::optional<std::uint32_t>(std::uint64_t placa)> motoare;               // how many engines it has
    std::function<std::optional<std::int64_t>(std::uint64_t placa, std::uint32_t nod)> timp;  // how long one of them has worked
};
std::optional<TimpiPlaca> CitestePlaca(const IntrebariPlaca& windows, bool unProgram);

// How much of the time between two moments the busiest engine worked for the others, in percent: all of it, less what our own programs used (their readings
// before and after). Never over 100: Windows counts a long piece of work when it ends, also the part before the first moment. nullopt = not the same engines
// any more, one of them answers at one of the two moments only (what it says then is all its work since the program started), none of them answers, or no time
// between them. One that is silent at both is left out: MotoareMute
std::optional<double> AltiiPlaca(const TimpiPlaca& a, const TimpiPlaca& b, const std::vector<std::pair<TimpiPlaca, TimpiPlaca>>& aleNoastre = {});
// The engines about which Windows says nothing at either moment for that program: so is the PC, nothing was lost on the way. Without them its part is "at least" that much, and
// what is left for the others, with that part taken out, "at most"
std::vector<MotorPlaca> MotoareMute(const TimpiPlaca& a, const TimpiPlaca& b);
// What an engine is for, by the counters of the Task Manager: "3D", "Copy", "VideoDecode". "" = they do not say, or not one of the names that every PC has: whatever a driver
// may call it is not written anywhere
std::string FelulMotorului(std::uint64_t placa, std::uint32_t nod);
std::vector<std::uint64_t> PlacilePc();           // the real cards of this PC, as MotorPlaca::placa, in the order of the readings
std::string FelulDinContor(const wchar_t* nume);  // from the name of a counter
inline constexpr const char* kFeluriMotoare[] = {"3D", "Copy", "VideoDecode", "VideoEncode", "VideoProcessing", "VideoCodec", "SceneAssembly", "Overlay", "LegacyOverlay", "Crypto", "Security", "Compute", "Graphics"};

}  // namespace aero::app
