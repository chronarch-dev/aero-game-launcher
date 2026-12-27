// Aero Game Launcher - the icon (aero.ico, drawn by tools/make_icon.py). It is resource 1 of every .exe (version.rc2): the file itself,
// its shortcut, "Apps & features" and the .agupdate files show it as "<exe>,0", and the windows put it in the title bar and the taskbar.
#pragma once
#include <windows.h>

#include <vector>

namespace aero::iconita {

inline constexpr WORD kResursa = 1;

// A window's two icons, each taken from the resource at the size asked (never one stretched for all). They belong to this object: it
// must live as long as the window.
class Fereastra {
public:
    Fereastra() = default;
    ~Fereastra();
    Fereastra(const Fereastra&) = delete;
    Fereastra& operator=(const Fereastra&) = delete;

    // again after the window moved to a monitor with another scale; without the resource (the tests' exe) the window keeps what it has
    void Pune(HWND h, int mare, int mica);

private:
    HICON mare_ = nullptr, mica_ = nullptr;
};

// The sizes in a module's icon, smallest first, only those whose picture is really there; empty = no icon. The module may be an .exe
// opened only for its resources (LOAD_LIBRARY_AS_DATAFILE).
std::vector<int> Marimi(HMODULE m);

}  // namespace aero::iconita
