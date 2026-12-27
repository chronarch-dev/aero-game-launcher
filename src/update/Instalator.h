// Aero Game Launcher - the full installer's work (AeroSetup.exe), without its windows: where it
// installs, what is there already, and the installation itself, with the same transaction and rollback as an .agupdate. Over any
// version (no min_build: the installer carries the whole program); the library, the settings and everything else in the data folder
// stay. AeroTests and the selftest's upd.over drive it in a folder of their own.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "update/AgUpdate.h"
#include "update/LimiteCai.h"
#include "update/Tranzactie.h"

namespace aero::update {

struct Tinta {
    Loc loc;
    bool portabil = false;  // <radacina>\portable.flag, data in <radacina>\data, nothing in the registry
};

// Installed for this Windows user: %LOCALAPPDATA%\Programs\AeroGameLauncher, data in %LOCALAPPDATA%\AeroGameLauncher (app/Locuri).
Tinta TintaUtilizator(const std::wstring& localAppData);
// The folder already belongs to a launcher, even if a power cut in the middle of an update took its exe away: it has
// AeroGame.exe, AeroUpdater.exe, the journal of an unfinished update, or portable.flag together with data\update\installed.json.
// portable.flag alone is not enough: other portable programs use that name too.
bool DosarulLauncherului(const std::wstring& dosar);
// Portable, in the folder the person chose: that folder itself when it is already the launcher's (an update), else a new
// AeroGameLauncher folder inside it (a launcher never spills its files into Desktop or D:\).
Tinta TintaPortabila(const std::wstring& ales);
// The folder holds an INSTALLED launcher (its data are elsewhere): the portable copy must not go over it. The program without
// portable.flag, unless our own portable install stopped before writing the flag, its last step (data\update has its traces).
bool EInstalare(const std::wstring& radacina);
// The folder the person has just chosen for a portable copy, before anything is written: `t` = where it would go. Not over an installed launcher, and not where
// no update could be installed afterwards (LimiteCai.h; `cale` = how long the path is, and how long it may be)
enum class Alegere { Buna, Instalata, PreaLunga };
Alegere AlegePortabil(const std::wstring& ales, Tinta& t, VerdictCale& cale);
// The data folders whose launcher must be closed before `t` is written: the target's own and, when a portable copy goes into the
// installed launcher's program folder, the installed one's too; the other way round, the portable copy's.
std::vector<std::wstring> DateFolosite(const Tinta& t, const Tinta& utilizator);

struct Instalat {
    bool exista = false;
    std::int64_t build = 0, rev = 0;
    std::string eticheta;  // from the signed manifest of the installed version, else "Build <n>"
};
// What is in the program folder now: the signed manifest the last install left (data\update\installed.json), else the version of
// AeroGame.exe, else nothing.
Instalat CeEInstalat(const Loc& l, const std::uint8_t cheie[32]);
// The installer asks before it installs (No first): a NEWER version is already there (installing would go back).
bool CereConfirmare(const Instalat& i, const Manifest& pachet);

// "V1.0 Build 35.1 (DANUBIUS)": the label an update package gets when its changelog has none
std::string EtichetaManifest(const Manifest& m);

struct RezultatSetup {
    bool ok = false;
    bool restaurat = false;              // it failed half-way and the previous version was put back
    bool amestec = false;                // it failed half-way and could not be put back: the program folder may be a mix of two versions
    Problema problema = Problema::Niciuna;  // the package itself is refused (damaged, another product, the other Windows or a newer one)
    std::string eticheta;                // the package's label (its signed changelog's, else from the manifest)
    Instalat maiNoua;                    // nothing was changed: a version newer than the package turned out to be there, one that the person was not asked about
    std::string fisierFolosit;           // a repair, or an uninstall, stopped by a file another program holds ("app/x.dll"): the person can close it and retry
    std::string detaliu;                 // technical
};

// The package (the installer's resource, `n` bytes) is written to <date>\update\setup.agupdate, verified with `cheie`, checked
// against this Windows (an x86 package on 64-bit Windows: Pentru32), and installed into `t` over whatever is there (an unfinished
// update is finished or rolled back first; one that can be neither is repaired). Portable: portable.flag is written. The temporary
// package is deleted at the end. Both folders must be allowed in the file layer (fs::PermiteDosar). `stiuta` = what the person knows to be there: a version newer
// than the package is replaced only when it is that one (else `maiNoua`)
RezultatSetup InstaleazaComplet(const void* pachet, std::size_t n, const Tinta& t, bool windows64, const std::uint8_t cheie[32], const Instalat* stiuta = nullptr);

// Only the package's label and manifest, for the first window (before anything is written): false = damaged / not ours
bool CitestePachet(const void* pachet, std::size_t n, const std::uint8_t cheie[32], Manifest& m, std::string& eticheta);

// The label the updater's window shows while it works: the package's (its changelog's, else its manifest's), or with `pachet` empty the one of the update that
// was left unfinished. Only what is signed with `cheie`; "" = there is nothing to name (the package's files themselves are checked by the work, not here)
std::string EtichetaDeInstalat(const Loc& l, const std::wstring& pachet, const std::uint8_t cheie[32]);

// The uninstaller's files (AeroUpdater --uninstall; the registry and the shortcut are its own): the program's files (those the
// signed installed manifest lists, plus AeroGame.exe and AeroUpdater.exe), the transaction's leftovers, then every folder
// left empty, the program folder included. In the data folder only what belongs to the program goes (backup\, update\download\,
// the installed manifest and changelog): the library, the settings and everything else stay. ok = nothing was left behind. A file that is held
// stays (`fisierFolosit`), and so do the lists it is on and AeroUpdater.exe: called again, it knows what is left.
RezultatSetup Dezinstaleaza(const Loc& l, const std::uint8_t cheie[32]);
// The same, again for as long as a file is held and the person, who is told which one, wants another try
RezultatSetup Dezinstaleaza(const Loc& l, const std::uint8_t cheie[32], const std::function<bool(const std::string& fisier)>& incaOData);
// Is what Windows starts to uninstall gone? Only then may its entry go (app::Dezinregistreaza): while a held file keeps the program here, there is somewhere to start again from
bool ProgramulAPlecat(const Loc& l);

// What the uninstaller asks and does around its files; the order is DezinstaleazaTot's, so that it is tested. The first three show a message with Retry and
// Cancel: false = the person gives up
struct PasiDezinstalare {
    std::function<bool()> ocupat;                          // an update is still being installed
    std::function<bool()> deschis;                         // the launcher is open
    std::function<bool(const std::string& fisier)> tinut;  // another program holds this file
    std::function<void()> legaturi;                        // removes what leads to the program: the .agupdate association, the shortcut
    std::function<bool()> intrare;                         // removes its entry in Windows; false = it could not
};
struct RezultatDezinstalare {
    RezultatSetup fisiere;
    bool intrare = true;
};
// Nothing is touched before the update that is being installed has ended and the launcher is closed: given up until then, everything is as it was (nullopt).
// Then what leads to the program goes, the program after it, and its entry in Windows last: given up, or stopped by a power cut, the uninstall can be started
// again from where it was
std::optional<RezultatDezinstalare> DezinstaleazaTot(const Loc& l, const std::uint8_t cheie[32], const PasiDezinstalare& p);

}  // namespace aero::update
