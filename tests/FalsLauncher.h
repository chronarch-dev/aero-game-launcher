// Tests: a copy of this program that stands for the launcher the requirements tool starts (--portable --scenario ..., --dummy-game). It answers as the launcher
// would, with figures that are known, or it lies in the way its folder asks it to ("false.txt": a scenario and what goes wrong in it, on each line):
//   exit_code   it ends with an error, after everything else went well       wrong_size   its window is not as big as it was asked to be
//   wrong_level it draws another level                                        closed       it does not let itself be read by others
//   early       it ends before its time                                       garbage      its answer cannot be read
//   child       it starts another program                                     draws        (no lie) it keeps the video card busy all its time
//   software    (no lie) the processor draws                                  busy         (no lie) it keeps a core of the processor busy all its time
// ("dummy" instead of a scenario: the game beside it. That one can only draw.)
// PornireLauncher.h starts it, and nothing else does.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/Scenarii.h"

namespace aero::test {

// as the real ones, but in seconds. The first one of the tool's list also says what draws
inline const std::vector<app::Scenariu> kScurte = {{L"start", 1, 0}, {L"rest", 2, 1}, {L"use", 2, 1}, {L"game", 1, 0}};
// what it says about itself
inline constexpr double kFalsStartMs = 500, kFalsPlacaMs = 1.5, kFalsCadruMs = 2.5, kFalsPierdute = 0.5, kFalsVideoMb = 64, kFalsVideoWindowsMb = 70;

// Asked which DirectX the PC has ("--directx <card>", app/DirectXAparte.h) it answers as the launcher does; for these cards, which are none of Windows', it never answers,
// breaks, gives a code that is no answer, is slow (then DirectX 12 at 12_1). SemnDirectX: a sign that is there for as long as it is; each folder has its own
inline constexpr std::uint64_t kPlacaCareAsteapta = 0x7ffffff100000001, kPlacaCareCrapa = 0x7ffffff100000002, kPlacaCareMinte = 0x7ffffff100000003, kPlacaCareIntarzie = 0x7ffffff100000004;
std::wstring SemnDirectX();

// Its exit code, once it is done; nullopt = this process was not started as a launcher
std::optional<int> CaLauncher(const std::vector<std::wstring>& argumente);

}  // namespace aero::test
