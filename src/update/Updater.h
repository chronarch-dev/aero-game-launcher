// Aero Game Launcher - what the launcher and the updater (AeroUpdater.exe) say to each other: the updater's command line and the
// result it leaves for the launcher's next start (<data>\update\result.json). One place, so both sides always agree. The updater's work is
// here too, without its process: AeroTests drives it in a folder of its own.
#pragma once
#include <cstdint>
#include <string>

#include "update/Tranzactie.h"

namespace aero::update {

// "problem" in result.json: "" (none), the package's (damaged, not_ours, older, for_32, for_64, min_build, min_windows with that version in "detail"), or
//   "failed"           the files were being swapped when something failed, and the previous version was put back
//   "rollback_failed"  it could not be put back: the program folder may be a mix of two versions
//   "not_installed"    it did not begin (a file in use, no space left, another updater still at work: Lacat.h): nothing was changed
//   "busy"             the launcher did not close in time: nothing was changed
//   "journal"          the journal of an interrupted update cannot be understood: nothing was touched
//   "cleanup"          the update is installed and the person knows; its leftovers still wait. The launcher shows nothing
struct RezultatUpdater {
    bool ok = false;         // the new version is in place
    bool restaurat = false;  // the previous version was put back
    std::string problema;
    std::string eticheta;    // the package's label (may be empty)
    std::string sursa;       // where the package came from: "file", "download" (<data>\update\download); "" = an unfinished update
    std::string detaliu;     // technical, for the log and the selftest
};

std::wstring FisierRezultat(const Loc& l);  // <date>\update\result.json
std::wstring ExeUpdater(const Loc& l);      // <date>\update\AeroUpdater.exe (the copy that runs while the program folder changes)
bool ScrieRezultat(const Loc& l, const RezultatUpdater& r, std::string* eroare);
bool CitesteRezultat(const Loc& l, RezultatUpdater& r);  // false = none, or not readable

// The names above. A package the disk could not read is never "damaged": "not_installed".
const char* NumeRefuz(Problema p, Motiv m);
const char* NumeRezultat(const RezultatInstalare& r);
// "download" when the package is in this launcher's own download folder, else "file"
const char* SursaPachetului(const Loc& l, const std::wstring& pachet);

// The updater's work, once the launcher is closed: an unfinished update first (Reia); then the package, when there is one (`pachet` empty =
// --resume): the full check, whether it fits, the installation. An unfinished update that stays unfinished stops it there. All of it under
// the lock of Lacat.h: a second updater waits for the first, then looks again at what is left.
// false = nothing to say (--resume, and nothing was unfinished, or somebody else still works on it).
bool Lucreaza(const Loc& l, const std::wstring& pachet, const char* arhitectura, const std::uint8_t cheie[32], RezultatUpdater& r);
// Leaves the result for the launcher. An update announced as installed whose journal is still there is marked, so that it is announced once.
// false = it could not be written: the launcher must be started with --after-update.
bool Anunta(const Loc& l, const RezultatUpdater& r, std::string* eroare);
// The launcher's side, at start: must the updater finish something first? Not when it has just been here: its result waits to be shown, or
// it could not write one and said so (`dupaUpdate`, --after-update). Without that the two would start each other for ever.
bool TrebuieReluat(const Loc& l, bool dupaUpdate);

// one argument for CommandLineToArgvW: quoted, backslashes before the closing quote doubled ("D:\" stays D:\)
std::wstring Argument(const std::wstring& s);
// the updater's command line (its own path first): --install <pachet>, or --resume when `pachet` is empty. `deschide` (only with --resume) =
// the file the launcher was asked to open when it found the unfinished update: the updater hands it back to the launcher it starts
std::wstring LinieUpdater(const std::wstring& exe, const std::wstring& pachet, const Loc& l, std::uint32_t pid, bool portabil,
                          const std::wstring& deschide = {});
// Starts one of our own programs (`linie` begins with its path, `dosar` = its current folder, empty = this one's). Its file may have been written a moment
// ago, and an antivirus still looks at it: waited for (fs::CuRabdare). false = Windows' words for why not in *eroare
bool PornesteProgram(const std::wstring& exe, std::wstring linie, const std::wstring& dosar, std::wstring* eroare);

}  // namespace aero::update
