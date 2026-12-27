// Aero Game Launcher - --requirements: starts this launcher again and again (--scenario), reads it from outside (app/Masurator.h) and writes the report
// (app/Cerinte.h): the .json that --report says (else data\requirements.json) and a .txt with the same name beside it, at the end, in the place of the ones that
// were there. When it cannot measure, those stay as they are: why is said on the screen it was started from, and in "..._refuz" beside them (in the data folder,
// when --report leads nowhere). So is a run that does not have all its figures. --only-check writes in "..._check". No window, no internet, no registry.
// Exit code: 0 = measured (--only-check: the PC is free), 1 = something failed or is not stable, 2 = it could not measure
#pragma once
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "app/Argumente.h"
#include "app/Cerinte.h"
#include "app/Locuri.h"
#include "app/PlacaPc.h"
#include "app/Scenarii.h"
#include "app/TimpiPc.h"
#include "common/WindowsVersion.h"

namespace aero::launcher {

// Everything the tool reads of the PC, and nothing of it anywhere else. As it is made here, it asks Windows. AeroTests puts in it a PC whose figures are known: so
// what becomes of a reading is tried, and not only what comes after it
struct CitirePc {
    CitirePc();
    std::function<int()> ecran;                      // SHQueryUserNotificationState; 0 = Windows does not say
    std::function<std::string()> program;            // which one has the whole screen (app/Ecran.h)
    std::function<app::Marime()> marime;             // of the main screen
    std::function<std::optional<unsigned>()> protectie;  // app::ProtectiaEcranului
    std::function<std::uint64_t()> memorieLiberaMb;  // 0 = Windows does not say
    std::function<std::optional<std::uint64_t>()> memorieInstalataMb;
    std::function<app::cerinte::Frecventa()> frecventa;
    std::function<app::TimpiPc()> procesor;
    std::function<std::optional<app::TimpiPlaca>()> placa;             // for everybody
    std::function<std::optional<app::TimpiPlaca>(HANDLE)> placaUnuia;  // for a program of ours
    std::function<bool(HANDLE)> placaRaspunde;                         // does Windows say anything of what that program does on the card yet?
    std::function<std::optional<app::TimpiPlaca>(DWORD)> placaDwm;     // for dwm.exe, by its number
    std::function<std::string(int, std::uint32_t)> felulMotorului;     // of which card, from 1, and which engine: "VideoDecode" (app::FelulMotorului)
    std::function<void(unsigned ms)> dormi;                            // between two looks at a busy PC
};

// What AeroTests changes to try this without a free PC, without a video card and in seconds. The launcher itself always runs it as it is here
struct ProbaCerinte {
    std::vector<app::Scenariu> scenarii{std::begin(app::kScenarii), std::end(app::kScenarii)};
    unsigned clipaMs = 1000;  // between the first two looks at the PC; the game beside the launcher gets two of them
    unsigned primulRaspunsMs = 500;  // how long the launcher that was just started is waited for, until Windows says what it does on the card
    bool faraJob = false;     // app::CerereMasurare::faraJob
    // While it measures, the console it was started from is put down, and brought back at the end: it would stand over the window that is measured. Not in AeroTests: that console is theirs
    bool consolaJos = true;
    CitirePc pc;
    std::function<void(const std::string&)> peEcran;                              // nullptr = the console it was started from
    std::function<void(app::cerinte::Situatie&)> situatie;                        // what was read of the PC before a start: looked at, or changed
    std::function<void(const app::Scenariu&, app::cerinte::InTimpul&)> inTimpul;  // ... and while the launcher ran
};

// `folosit` = another launcher has this data folder, or an update is changing the program
int RuleazaCerinte(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, bool folosit, const ProbaCerinte& proba = {});

}  // namespace aero::launcher
