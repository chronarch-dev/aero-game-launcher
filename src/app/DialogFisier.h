// Aero Game Launcher - the options of every Windows "open" dialog the launcher and the installer show.
// FOS_DONTADDTORECENT: what the person picks does not go into Windows' recent items or a jump list. What no option can stop: the
// dialog itself remembers its own last folder (Windows does that, not the launcher; the selftest's reg.zero says so).
#pragma once
#include <windows.h>
#include <shobjidl.h>

namespace aero::app {

// `deAcum` = what GetOptions gave
constexpr DWORD OptiuniDosar(DWORD deAcum) {
    return deAcum | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT;
}
constexpr DWORD OptiuniFisier(DWORD deAcum) {
    return deAcum | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT;
}

}  // namespace aero::app
