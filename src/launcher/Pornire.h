// Aero Game Launcher - what a start does before it has a window: it steps aside while somebody changes the program folder, and it has an update
// that was left unfinished ended first. Apart from main.cpp and the window, so that AeroTests can run it.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "app/Locuri.h"

namespace aero::launcher {

std::wstring TextEroare(unsigned long e);  // Windows' own text for an error code, in one line

// The program folder is being changed right now (an update, the installer, the uninstaller): a launcher started from it would run half of each
// version (update/Lacat.h). `lucreaza` asks whether somebody works there; `spune` shows the message and comes back when the person closes it.
// Then it looks again. Called before the launcher takes its own mutex: the launcher the updater starts at the end must find the place free, however
// long this message stays open. The uninstaller sees the message all the same (app::SeFoloseste): its exe is in use.
enum class Asteptare {
    Porneste,  // nobody works there: go on with the start
    DinNou,    // somebody did, and has ended. This process is still the OLD launcher, its exe moved aside: the one that is there now must start
    Iesi,      // they still work: nothing to do now
};
Asteptare AsteaptaUpdate(const std::wstring& date, const std::function<bool()>& lucreaza, const std::function<void()>& spune);

// A second start, while another launcher holds the data folder. That one may have no window yet, or none any more (closed, and one of its threads still
// waits for a disk): both pass in a moment, so this start asks again for `ms`. `trimite` = its window has answered (and has the file, if there is one);
// `aPlecat` = it has let the folder go
enum class AlDoilea {
    Trimis,      // the first launcher has it from here
    Porneste,    // it has gone: this one starts, from the beginning (somebody may be changing the program folder by now)
    NuRaspunde,  // it is there and does not answer: the person is told
};
AlDoilea AsteaptaPrimul(const std::function<bool()>& trimite, const std::function<bool()>& aPlecat, unsigned long ms);

// The exe that is at that path now, started with these arguments and in this process' current folder. false: why, in `eroare`.
bool PornesteDinNou(const std::wstring& exe, const std::vector<std::wstring>& argumente, std::wstring* eroare);

// Starts the updater, which waits for this launcher to exit. `pachet` empty = --resume (an unfinished update). false: why, in `eroare`.
bool PornesteUpdater(const app::Locuri& loc, const std::wstring& pachet, std::wstring* eroare, const std::wstring& feedTest = L"",
                     const std::wstring& deschide = L"");

// An update a power cut left unfinished (its journal is still in <data>\update) is finished (or rolled back) by the updater before
// anything else. Not after the updater has just been here (update::TrebuieReluat; `dupaUpdate` = --after-update): that start shows the
// result instead, so it never loops. `fisier` = the file this start was asked to open: the updater hands it to the launcher it starts.
enum class Reluare {
    Nimic,       // nothing to finish, or only the cleanup of an update that is installed
    Pornita,     // the updater was started: this launcher must exit now
    NuPorneste,  // there is something to finish, and the updater could not be started: the window says so (SpuneReluareaPicata)
};
Reluare ReiaUpdateNeterminat(const app::Locuri& l, bool dupaUpdate, const std::wstring& fisier);

}  // namespace aero::launcher
