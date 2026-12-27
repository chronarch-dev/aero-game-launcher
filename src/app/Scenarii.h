// Aero Game Launcher - what the requirements tool has the launcher do while it measures it, and for how long. One table, for the tool, for the launcher that is
// measured and for the command line; how long everything takes is reckoned from it, never written by hand.
#pragma once
#include <cstdint>
#include <string_view>

namespace aero::app {

struct Scenariu {
    const wchar_t* nume;
    unsigned secunde;  // after its first image
    unsigned dela;     // the processor and the writes are counted from this second to the end; the memory, all the time
};
//  start  it starts, and that is all
//  rest   its window is open and nobody touches anything. Counted in the last 30 s, once everything from the start is over
//  use    the library, the version card, the menu, the settings (launcher/Drum.h): the first half drawn as fast as it can be, for what a frame costs; the second
//         half as a person sees it, waiting for the screen, for the processor
//  game   a game runs beside it. The tool starts that game itself, or its memory and its processor would be counted as the launcher's
inline constexpr Scenariu kScenarii[] = {{L"start", 5, 0}, {L"rest", 90, 60}, {L"use", 20, 11}, {L"game", 20, 5}};
inline constexpr unsigned kRulari = 3;  // each scenario, at each level
// How long the frames are timed, from its first image on: the first half of "use"; 0 = none are. What the video card does for others counts in that time. It ends
// before the processor begins to be counted (`dela`)
inline constexpr unsigned CadreMs(const Scenariu& s) { return std::wstring_view(s.nume) == L"use" ? s.secunde * 500 : 0; }
// When its time is over, the launcher does nothing for so long before it writes its answer: that writing is not one of those that are counted
inline constexpr unsigned kPauzaLaCapatMs = 1500;

struct Marime {
    int w, h;
    bool inAfaraEcranului;  // no monitor of ours is that big: drawn where nobody sees it
    int dpi;                // the scale of the interface, in percent: a screen of 3840 x 2160 is used at 200%
};
inline constexpr Marime kFullHd{1920, 1080, false, 100}, k4K{3840, 2160, true, 200};
// Not a level: one window as big as the monitor of the PC for the recommended ones, once (cerinte::ProbaFereastra)
inline constexpr Marime kProba{2560, 1440, false, 100};

inline constexpr unsigned SecundePeNivel() {
    unsigned s = 0;
    for (const Scenariu& x : kScenarii) s += x.secunde;
    return s * kRulari;
}

}  // namespace aero::app
