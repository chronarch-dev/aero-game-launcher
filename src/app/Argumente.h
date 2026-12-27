// Aero Game Launcher - the launcher's command line.
// Unknown options are errors (a mistyped --portble must not silently start the installed mode and touch the registry).
// A single argument that is not an option is a file to open: an .agupdate (double-click in Explorer).
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aero::app {

struct Argumente {
    bool portabil = false;  // --portable (also --selftest, and portable.flag next to the exe: decided in Locuri.h)
    bool selftest = false;
    bool scanReal = false;  // --scan-real: the real disks and Desktop\Games, read-only (never on the development PC)
    bool perf = false, jocuri = false;
    std::wstring raport, capturi, biblioteca, doar, limba, asteptat, sysinfo, istoric, rezultat, rezumat;
    int dpi = 0;           // --dpi 100|125|150|200 (selftest), 0 = the monitor's
    int jocFalsSec = -1;   // --dummy-game N: an empty window for N seconds (the selftest's "locked while playing")
    std::wstring updateFeed;  // --update-feed http://127.0.0.1:...: only the UpdateTest build understands it
    bool dupaUpdate = false;  // --after-update: the updater started us and could not leave its result (update/Updater.h, TrebuieReluat)
    std::wstring fisier;      // an .agupdate given to open
    // --requirements: measures what the launcher uses, from a process of its own (launcher/RulareCerinte.h). Only with --portable, and --role minimum|recommended: which
    // of the two PCs this is. --only-check: is the PC free now, and nothing else. --level: only that one of the graphics levels (app::NiveluriGrafice)
    bool cerinte = false, doarVerifica = false;
    std::wstring rol, nivel;
    // --scenario: the launcher that is measured, started by that process (launcher/Scenariu.h): one of app/Scenarii.h, at one level. --offscreen: 3840 x 2160,
    // drawn where nobody sees it; --window-probe: a window of app::kProba. One of the two at the most
    std::wstring scenariu;
    bool inAfaraEcranului = false, probaFereastra = false;
    // --directx: the launcher asks itself, in a process apart, which DirectX the PC has (app/DirectXAparte.h). The card; alone on the line
    std::optional<std::uint64_t> directx;
    // nobody is in front of it (a test, a measurement): no message that waits for a click, no updates, nothing of the person's settings, its window under all others
    bool FaraOm() const { return selftest || !scenariu.empty(); }
};

inline constexpr const wchar_t* kRoluri[] = {L"minimum", L"recommended"};

// --only's groups. "lib", "reg", "fs" and "perf" run only the checks every run has (the start, the
// library, the version card, the registry and the files), "start" those and the second start (app.single); anything else is refused, so a
// typo cannot pass as "OK".
inline constexpr const wchar_t* kGrupuriSelftest[] = {L"os",       L"start",    L"lib", L"ui",  L"gfx", L"mem",  L"exe",       L"upd",
                                                      L"upd.over", L"upd.live", L"net", L"reg", L"fs",  L"perf", L"perf.start"};

// `args` without the program name. false and the reason (in the current language, for the message box) on a bad command line.
// --lang takes only a language the launcher has (i18n::kLimbi); --only only a group above. --requirements and --scenario take only their own options: a run that
// measures something else than it says is worse than none.
bool Citeste(const std::vector<std::wstring>& args, Argumente& out, std::wstring* eroare);
// the process's own command line (CommandLineToArgvW), without the program name
std::vector<std::wstring> ArgumenteProces();

}  // namespace aero::app
