// Aero Game Launcher - the selftest: "one run, hits everything and exits".
// It starts the real window (the same Aplicatie as a normal start), drives it without the mouse, reads every frame back from the
// graphics engine, saves the screenshots, writes the JSON report and closes itself. Nothing waits for a click, nothing is saved
// in the person's settings or library cache, nothing touches the registry. Exit code: 0 = all OK, 1 = something failed,
// 2 = the test could not run.
#pragma once
#include <cstdint>

#include "app/Argumente.h"
#include "app/Locuri.h"
#include "common/WindowsVersion.h"

namespace aero::launcher {

// the folders the net and perf groups make in the data folder, and remove (fs.cleanup); AeroTests writes in them where the path is longest
inline constexpr wchar_t kDosarRetea[] = L"selftest_net", kDosarPerf[] = L"selftest_perf";
// its library cache and its settings (data\library.json and data\settings.json are the person's)
inline constexpr wchar_t kCacheSelftest[] = L"sl_cache.json", kSetariSelftest[] = L"sl_settings.json";
// lib.wiring: the folder that stands for a drive, and the game deepest in it (deeper than a folder's own search goes)
inline constexpr wchar_t kDosarDisc[] = L"sd", kJocAdanc[] = L"C\\1\\2\\3\\4\\G";

int RuleazaSelftest(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, std::uint32_t cheie);

// --dummy-game N: the selftest's stand-in for a game (perf.locked): an empty window for N seconds, then it closes. Nothing written,
// no network, no data folder.
int RuleazaJocFals(int secunde);

}  // namespace aero::launcher
