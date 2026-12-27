// Aero Game Launcher - the launcher that is measured (--scenario): the real window (Aplicatie), doing one of app/Scenarii.h and closing itself. What measures
// it is another process (RulareCerinte.h). What only it can know about itself it writes in two small files in its own data folder (app/Cerinte.h).
// Exit code: 0 = done; 2 = it could not run (main.cpp); 3 = it did not start, or could not write
#pragma once
#include <cstdint>

#include "app/Argumente.h"
#include "app/Locuri.h"
#include "common/WindowsVersion.h"

namespace aero::launcher {

int RuleazaScenariu(const app::Argumente& a, const app::Locuri& loc, const os::Decizie& windows, std::uint32_t cheie);

}  // namespace aero::launcher
