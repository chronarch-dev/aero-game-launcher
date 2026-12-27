// Aero Game Launcher - installing an update package, as a transaction: all of it, or the version that was there.
// Shared by the updater (an .agupdate), the installer (over an existing installation) and the selftest (in a folder of its own).
//
// The launcher lives in a folder (`radacina`: AeroGame.exe, AeroUpdater.exe, ...) and keeps its data in another
// (`date`; in portable mode it is <radacina>\data). A package replaces files of the first and never touches the second.
// In the data folder the transaction keeps update\journal.json and update\next\ (while it runs), update\installed.json + installed.sig
// (the signed manifest of the installed version: the version card's "official release" check), update\changelog.json and
// backup\<build>.<rev>\ (the previous versions' files, the last 3).
//
// When an update can be neither finished nor rolled back, the full installer repairs it (Repara). It parks the three working folders and
// the journal under "-prev" names, installs everything, and only then deletes them; if that fails, they come back as they were. So
// journal_prev.json on the disk = a repair that has begun, and Reia() puts it back.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "update/AgUpdate.h"

namespace aero::update {

struct Loc {
    std::wstring radacina;  // the folder with AeroGame.exe (absolute)
    std::wstring date;      // the data folder (absolute)
};

std::wstring DosarUpdate(const Loc& l);    // <date>\update
std::wstring DosarBackup(const Loc& l);    // <date>\backup
std::wstring DosarCopie(const Loc& l, std::int64_t build, std::int64_t rev);  // <date>\backup\<build>.<rev>
std::wstring DosarNext(const Loc& l);      // <date>\update\next: manifest.json, manifest.sig, changelog.json of the version being installed
std::wstring FisierJurnal(const Loc& l);   // <date>\update\journal.json
std::wstring FisierJurnalPrev(const Loc& l);  // <date>\update\journal_prev.json (the journal a repair parked)
std::wstring FisierChangelog(const Loc& l);  // <date>\update\changelog.json (the installed version's)

// an update that was not finished: one of the two journals is there
bool ExistaNeterminat(const Loc& l);
// everything a transaction may leave behind, in one place: the uninstaller deletes it, the selftest looks for it
struct Resturi {
    std::vector<std::wstring> dosare, fisiere;
};
Resturi ResturiTranzactie(const Loc& l);
// half-written files a killed updater or a power cut left in the two folders it writes in directly (the package, the journal, portable.flag).
// Only with the lock taken (Lacat.h): nobody else writes there then
void StergeTemporare(const Loc& l);
// the unfinished update IS installed, only its cleanup waits: nobody has to be told that something went wrong
bool RamasDoarCuratenia(const Loc& l);

// paths a package may never write: the data folder, portable.flag (the user's) and the transaction's own folders
bool CaleRezervata(const std::string& cale);

struct RezultatInstalare {
    bool ok = false;         // the new version is in place
    bool restaurat = false;  // files had been swapped when something failed: the previous version was put back
    bool schimbat = false;   // the swap had begun: when neither ok nor restaurat, the program folder may be a mix of two versions
    bool jurnal = false;     // the journal of an unfinished update cannot be understood: nothing was touched
    bool anuntat = false;    // ok, but the person was told already (the cleanup of an installed update, tried again)
    Motiv motiv = Motiv::Niciunul;  // why the installation did not begin (before the swap)
    std::string fisier;      // a file another program holds, when that is what stopped it (relative, '/' separators)
    std::string detaliu;     // technical (the log, the selftest). The person gets words: DialogUpdate's, or the installer's own (setup/main.cpp)
};

// Installs a package Verifica() accepted (`m` = its manifest). Both folders must be allowed in the file layer (fs::PermiteDosar).
//  1. the package is extracted into <radacina>\.aero-new (each SHA-256 checked while it is written);
//  2. the plan goes into the journal; each old file is moved aside into <radacina>\.aero-old, each new one moved in;
//  3. every new file is read back and its SHA-256 checked;
//  4. committed: the signed manifest becomes the installed one, the old files become backup\<build>.<rev>.
// An error in 2-3 puts everything back (restaurat = true). A crash or a power cut in 2-3: Reia() at the next start does it.
// `cheie` = the key this build trusts (the installed version's manifest is read with it: which files the old version had).
RezultatInstalare Instaleaza(const std::wstring& pachet, const Manifest& m, const Loc& l, const std::uint8_t cheie[32]);

// Only the full installer, after a Reia() that left something (ExistaNeterminat): the same installation over a program folder that may be a
// mix. A file in use stops it before anything is moved (`fisier`). It never says restaurat: what comes back is the unfinished update.
RezultatInstalare Repara(const std::wstring& pachet, const Manifest& m, const Loc& l, const std::uint8_t cheie[32]);

// A transaction left unfinished (a journal is still there): not committed -> the previous version is put back (restaurat = true);
// committed -> its last steps are finished (ok = true, also when the cleanup must be tried again). A repair that was interrupted is undone
// first, then the update it was repairing is judged. `cheie` = the key this build trusts: with it, the installed version's signed manifest can
// prove that the old files are all back even when a new one vanished; nullptr = no such proof. false = there was nothing to do.
bool Reia(const Loc& l, RezultatInstalare* r, const std::uint8_t* cheie = nullptr);

// The person was told that the update is installed, and its journal is still there (the cleanup failed): the next Reia() says anuntat.
void MarcheazaAnuntat(const Loc& l);

// The installed version: the file version of <radacina>\AeroGame.exe (0.9.0.0 -> build 0, rev 0; 1.0.35.1 -> 35, 1)
bool VersiuneInstalata(const Loc& l, std::int64_t& build, std::int64_t& rev);

// Is the running launcher exactly an official release? 1 = the installed signed manifest lists AeroGame.exe with this
// SHA-256; 0 = a signed manifest is there but the file differs; 2 = no valid signed manifest (a build made by someone else).
int PotrivireOficiala(const Loc& l, const std::string& shaExe, const std::uint8_t cheie[32]);

}  // namespace aero::update
