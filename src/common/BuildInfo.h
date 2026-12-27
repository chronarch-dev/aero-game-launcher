// Aero Game Launcher - build information: the label shown in the launcher's corner, the version numbers and the commit.
// The values come from msbuild\Aero.targets (out\obj\<Platform>\<Configuration>\AeroCore\gen\AeroBuildInfo.h), filled from
// /p:AeroLabel and git. Only this file reads the generated header; everything else asks here.
#pragma once
#include <cstdint>

namespace aero::build {

struct Version {
    unsigned major;
    unsigned minor;
    unsigned build;
    unsigned rev;  // 0 for a normal build, 1+ for a bugfix or security update (Build 35.1)
};

const wchar_t* Label() noexcept;      // "V0.9 Build 0 (ALEXANDRIA) Pre-release"
const char* LabelA() noexcept;        // the same, ASCII (the label is ASCII by rule)
const char* Canal() noexcept;         // the update channel: "stable", "beta" or "alpha" (/p:AeroChannel, checked against the label)
Version Ver() noexcept;
const wchar_t* Commit() noexcept;     // 7 hex characters, or "local" when built without git
std::int64_t CommitTime() noexcept;   // Unix seconds of the commit, 0 when unknown
const wchar_t* Arch() noexcept;       // "x64" or "x86"

}  // namespace aero::build
