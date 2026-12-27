// Aero Game Launcher - how long the path of the launcher's own folder may be. Windows takes 259 characters for a file and 247
// for a new folder (common/Fs.h); an update adds its working folders, the longest path a package may have (kMaxCaleInPachet) and a
// temporary suffix to the folder it works in. The limits are not written here: they are counted from the functions that make those paths,
// so a new or a longer one moves them by itself (AeroTests holds the numbers and tries them on the disk).
#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "update/Tranzactie.h"

namespace aero::update {

// something the launcher, the installer or the updater writes
struct CaleDeLucru {
    std::wstring cale;    // under the folder, from its '\' on ("\.aero-new\xxx..."), with the longest names there can be
    bool inDate = false;  // under the data folder; false = under the program folder
    bool scris = false;   // written through a temporary name (fs::kMaxSufix more); false = only moved there
    bool dosar = false;   // a folder (fs::kMaxDosar)

    std::size_t Maxim() const;  // the longest folder it still fits in
};
// `caleInPachet` = the longest path inside the package, in characters
std::vector<CaleDeLucru> CaiDeLucru(std::size_t caleInPachet = kMaxCaleInPachet);

struct LimiteCai {
    std::size_t radacina = 0, date = 0;  // the longest program folder and data folder that every update fits in
};
LimiteCai Limite();

struct VerdictCale {
    bool ok = true;
    bool inDate = false;                  // not ok: it is the data folder; false = the program folder
    std::size_t lungime = 0, maxim = 0;   // not ok: how long that folder's path is, and how long it may be
};
// Only the lengths, nothing on the disk. The program folder first: in a portable copy the data folder is inside it.
VerdictCale VerificaCaile(const Loc& l);

}  // namespace aero::update
