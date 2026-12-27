// Aero Game Launcher - one at a time. The updater, the installer and the uninstaller change the same program folder; a second one in the
// middle of the first would undo half of its work and delete the journal that says so. Each takes this lock before it reads the
// journal and keeps it to the end; a launcher started meanwhile sees it held and steps aside instead of sending in another updater.
#pragma once
#include "update/Tranzactie.h"

namespace aero::update {

// how long the updater waits for the launcher to close, with the lock already in its hand
inline constexpr unsigned long kAsteptareLauncher = 60000;
// how long the second one waits for the first
inline constexpr unsigned long kAsteptareLacat = 180000;
static_assert(kAsteptareLacat >= 3 * kAsteptareLauncher);  // that wait, and then the work itself

// Two named mutexes, the program folder's and the data folder's: an installed launcher started with --portable has another data folder and the
// same program. The names come from the folders themselves, not from the way to them (a junction is another way to the same folder), and hold in
// every session of the PC (two people signed in at the same time). Taken by this thread (which may take them again); freed by the destructor, or
// by Windows when the process ends in any way, so that nothing has to be cleaned after a crash.
class Lacat {
public:
    Lacat(const Loc& l, unsigned long milisecunde);
    ~Lacat() { Lasa(); }
    Lacat(const Lacat&) = delete;
    Lacat& operator=(const Lacat&) = delete;
    bool Luat() const { return luat_; }  // false = somebody else still works in there: nothing may be touched

private:
    void Lasa();
    void* h_[2] = {};  // HANDLE, only the taken ones
    bool luat_ = false;
};

std::wstring NumeLacat(const std::wstring& dosar);  // "Global\AeroGameLauncher.<key>.update"

// somebody works in there now, or waits for its turn. Only asks: nothing is taken, so two launchers that start together do not take each other
// for an update
bool SeLucreaza(const Loc& l);

}  // namespace aero::update
