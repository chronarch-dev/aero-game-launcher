#include "BuildInfo.h"

#include "AeroBuildInfo.h"

namespace aero::build {

const wchar_t* Label() noexcept { return AERO_LABEL; }
const char* LabelA() noexcept { return AERO_LABEL_A; }
const char* Canal() noexcept { return AERO_CHANNEL_A; }
Version Ver() noexcept { return Version{AERO_VER_MAJOR, AERO_VER_MINOR, AERO_VER_BUILD, AERO_VER_REV}; }
const wchar_t* Commit() noexcept { return AERO_COMMIT; }
std::int64_t CommitTime() noexcept { return AERO_COMMIT_TIME; }

const wchar_t* Arch() noexcept {
#if defined(_M_X64)
    return L"x64";
#elif defined(_M_IX86)
    return L"x86";
#else
#error "Aero Game Launcher is built only for x64 and x86 (Windows 7 SP1, 10, 11)."
#endif
}

}  // namespace aero::build
