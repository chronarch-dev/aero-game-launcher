// Aero Game Launcher - where the launcher keeps its data, and the portable decision.
// Portable (--portable, --selftest, or a portable.flag file next to the exe): everything in <exe folder>\data\, no registry at
// all. Installed: %LOCALAPPDATA%\AeroGameLauncher\. Only these folders are allowed for writing (Fs.h, "fs.inside").
#pragma once
#include <cstdint>
#include <string>

#include "app/Argumente.h"

namespace aero::app {

// data\cerinte\: what the requirements tool and the launchers it measures write; it is taken away at the end
inline constexpr wchar_t kDosarCerinte[] = L"cerinte";

struct Locuri {
    bool portabil = false;
    std::wstring exe;        // the running exe, full path
    std::wstring dosarExe;   // its folder
    std::wstring date;       // the data folder
    std::wstring setari;     // date\settings.json
    std::wstring biblioteca; // date\library.json
};

// Decides and prepares (creates the data folder, allows it in Fs, sets the registry layer's portable mode).
bool Pregateste(const Argumente& a, Locuri& out, std::wstring* eroare);
// The exe's path as Windows gives it (`dela`) -> the full path the launcher uses. False, with the message for the person, when the path
// is too long or of a form the launcher does not use: without a folder of its own the data would go to "\data", on the root of whatever
// disk is current.
bool CaleProprie(const std::wstring& dela, std::wstring& exe, std::wstring* eroare);
// the same decision without touching anything (tests): `exe` given, `localAppData` given
Locuri Calculeaza(const Argumente& a, const std::wstring& exe, bool areFlag, const std::wstring& localAppData);

// One launcher per data folder: which folder this is, as a number (never 0; the window property) and as text (the mutex name).
// The same folder gives the same key in any letter case and by any way to it (a junction, a SUBST letter: fs::CaleReala).
std::uint32_t CheieDate(const std::wstring& dosar, std::wstring& text);
// "Local\AeroGameLauncher.<key>": held by the launcher that uses this data folder (the installer and the uninstaller wait for it)
std::wstring NumeMutex(const std::wstring& date);
// ... + ".message": held by a start that only shows "being updated right now" (launcher/Pornire.h); it is not a launcher yet, but its exe is in use
std::wstring NumeMesaj(const std::wstring& date);
// ... + ".uninstall": held by the uninstaller, from its first question to its last message
std::wstring NumeDezinstalare(const std::wstring& date);

// A sign other processes can see, for as long as it lives: a named mutex nobody waits for. Windows takes it away with the process
class Semn {
public:
    explicit Semn(const std::wstring& nume);
    ~Semn();
    Semn(const Semn&) = delete;
    Semn& operator=(const Semn&) = delete;

private:
    void* h_ = nullptr;  // HANDLE
};
// somebody holds it, a program started as administrator included (its mutex may answer only "access denied")
bool ExistaSemn(const std::wstring& nume);
// a launcher that uses this data folder is open, or a start of it shows its message
bool SeFoloseste(const std::wstring& date);

}  // namespace aero::app
