// Aero Game Launcher - an installed launcher's place in Windows: the .agupdate association (a double
// click opens the package in the launcher) and the "Apps & features" entry, only under HKEY_CURRENT_USER and only through common/Reg
// (portable: nothing at all), plus the Start menu shortcut. Written by the installer (AeroSetup), removed by the uninstaller
// (AeroUpdater --uninstall). No administrator rights anywhere.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "update/AgUpdate.h"
#include "update/Tranzactie.h"

namespace aero::app {

struct DateIntegrare {
    std::wstring radacina;  // the program folder (AeroGame.exe, AeroUpdater.exe)
    std::wstring date;      // the data folder (what the uninstaller keeps)
    std::wstring eticheta;  // "V0.9 Build 0 (ALEXANDRIA) Pre-release"
    std::wstring versiune;  // "0.9.0.0"
    std::uint32_t marimeKb = 0;
};

// the command a double click on an .agupdate runs: "<radacina>\AeroGame.exe" "%1"
std::wstring ComandaDeschide(const std::wstring& radacina);
// the uninstall entry's command: "<radacina>\AeroUpdater.exe" --uninstall --root "<radacina>" --data "<date>"
std::wstring ComandaDezinstalare(const std::wstring& radacina, const std::wstring& date);

// what Windows is told about an installed version: from its signed manifest, and the label its changelog has
DateIntegrare DatePentru(const update::Manifest& m, const std::wstring& eticheta, const update::Loc& l);

// every text that Inregistreaza writes, in its order: the key (under HKEY_CURRENT_USER), the value's name ("" = the key's own) and the text
struct ValoareWindows {
    std::wstring cheie, nume, text;
};
std::vector<ValoareWindows> ValoriIntegrare(const DateIntegrare& d);
// the association and the uninstall entry; false + the reason if a value could not be written
bool Inregistreaza(const DateIntegrare& d, std::wstring* eroare);
// The version "Apps & features" shows after an update: the updater never touches the registry, so the launcher it starts does this. Only when the entry
// is there and is this folder's; nothing else in it changes. true = it says `d` now
bool ImprospateazaIntrarea(const DateIntegrare& d);
// Must it be written? `scris` = the version the entry has now, `unde` = the folder it is about
bool IntrareVeche(const std::wstring& scris, const std::wstring& unde, const DateIntegrare& d);
// both removed (missing keys count as removed)
bool Dezinregistreaza(std::wstring* eroare);
// only the association: the entry stays, so that an uninstall that stops half way can be started again
bool StergeAsocierea();

// %APPDATA%\Microsoft\Windows\Start Menu\Programs\Aero Game Launcher.lnk (empty if Windows does not say where that is)
std::wstring ScurtaturaStart();
bool CreeazaScurtatura(const std::wstring& radacina, std::wstring* eroare);  // COM must be initialised on this thread
bool StergeScurtatura();

}  // namespace aero::app
