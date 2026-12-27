// Aero Game Launcher - two of the selftest's verdicts, alone so AeroTests can feed them what must not pass.
// mem.cycle: `esantioane` = the private memory (MB) after the warm-up and after every 10 cycles. The end must stay within 5 MB of the lowest sample before it: a
// fall at the start (buffers from earlier checks released) cannot hide a rise later.
// net.window: the window is drawn all the time while the online check runs on its own thread.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace aero::launcher::mem {

inline constexpr double kMarjaMb = 5.0, kLaFelMb = 1.0;
inline constexpr std::size_t kDupaCadere = 6, kCelMult = 20;  // tens of cycles

// Must it go on? 60 cycles are needed once the memory is as low as it gets, and a leak of 0.1 MB in each is then over the 5 MB even when the first of them came down a little
// more: after a fall in the middle, what is left would be too few for a leak to show. 200 at most
inline bool MaiTrebuie(const std::vector<double>& esantioane) {
    if (esantioane.size() <= kDupaCadere) return true;
    if (esantioane.size() > kCelMult) return false;
    const double jos = *std::min_element(esantioane.begin(), esantioane.end()) + kLaFelMb;
    const auto primul = std::find_if(esantioane.begin(), esantioane.end(), [jos](double x) { return x <= jos; });
    return static_cast<std::size_t>(esantioane.end() - primul) <= kDupaCadere;
}

inline bool FaraScurgere(const std::vector<double>& esantioane, double* baza = nullptr) {
    if (esantioane.size() < 2) return false;  // nothing measured: not a pass
    const double b = *std::min_element(esantioane.begin(), esantioane.end() - 1);
    if (baza) *baza = b;
    return esantioane.back() < b + kMarjaMb;
}

// What mem.cycle says. What is not drawn takes no memory: a cycle without its frames shows no leak either. `amanate` = the frames that Windows put off because a full-screen game has the
// screen (Direct3D 9): not the window's fault, but the check has not been made
enum class Ciclu { Bun, Rau, Sarit };
inline Ciclu CumE(bool faraScurgere, int nedesenate, int amanate) {
    return !faraScurgere || nedesenate ? Ciclu::Rau : amanate ? Ciclu::Sarit : Ciclu::Bun;
}

}  // namespace aero::launcher::mem

namespace aero::launcher {

// `ture` = how many times a frame was asked for, `cadre` = how many of them were drawn: a window that draws nothing has no long pause either
inline bool FereastraVie(int ture, int cadre, std::int64_t pauzaMs) { return ture > 0 && cadre == ture && pauzaMs <= 250; }

}  // namespace aero::launcher
