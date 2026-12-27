// Aero Game Launcher - the library: finding games.
// Three sources, all read-only (nothing is started, nothing in a game's folder is changed):
//  - the disks (an installed copy, or --scan-real; which ones: Discuri.h): walked to a limited depth, skipping Windows' own folders;
//    a folder becomes a game only with signs of a game (game DLLs, game data files), so programs are not taken for games. When it is one game and when
//    a place with games: the four points above Scaner::Uita (Biblioteca.cpp); a game's main exe is chosen by a score;
//  - the user's folders (and --library): by the same rule, and also what has no such signs: an exe directly in the folder is a game, and each subfolder
//    with an exe is one;
//  - Desktop\Games (only --scan-real, the automatic test on the Windows 7 test PC): every .exe and every shortcut (.lnk, its target
//    read with IShellLink; a .bat, .cmd or .com too) is a game, named as the user named it: it is the user's own list. What the walks found in the folder
//    a shortcut leads into is the same game, and the shortcut is its only row (Scaner::ScurtaturaCastiga).
// A game that Steam installed has its name from Steam's own file about it (Magazine.h), and its whole folder is that one game, with signs of a game or without. Steam's
// libraries that the walk did not come to, on the drives that are walked, are read from Steam's list of them. A game from GOG has a file beside it that says its name and
// what starts it: it is one row, also when that is a DOSBox with arguments of its own.
// Installers, uninstallers, redistributables, crash reporters, configurators and store clients are never games.
#pragma once
#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "app/CaiReale.h"
#include "app/Magazine.h"
#include "common/PeProbe.h"

namespace aero::app {

enum class Sursa { Dosar, Desktop, Scurtatura, Disc };
const char* Cod(Sursa s);  // "folder", "desktop", "shortcut", "disk"

struct Joc {
    std::wstring nume;   // shown in the list
    std::wstring exe;    // full path
    std::wstring dosar;  // the game's folder
    pe::Tip tip = pe::Tip::Eroare;  // the architecture badge
    Sursa sursa = Sursa::Dosar;
    std::wstring gasitPrin;  // the folder or shortcut it was found through
    std::wstring cheie;      // which file it is, whatever the way to it (fs::CaleReala of the exe, lower case): one game, one key. For a shortcut, what it gives the program too
    std::wstring argumente, pornire;  // what a store's own file says the exe is started with, and in which folder. "" = with nothing, and CePorneste decides
    int incredere = 0;       // 0..100: how sure the classifier is that this is a game (shortcuts, exes chosen by hand, and what a store says is one: 100)
    bool spusDeMagazin = false;  // a store's own file names this exe. Known only right after a search (Unelte): it is not kept in library.json
    bool numeDeMagazin = false;  // a store's own file gave its name. Known only right after a search too
    magazine::Magazin magazin = magazine::Magazin::Niciunul;  // the store it is from, as far as its folder says
    std::string idMagazin;       // what that store calls it (magazine::AdresaPornire); "" = not known
    bool cuMagazin = false;      // the list says it, under the name: another row is called the same (ArataMagazinele)
    bool prinMagazin = false;    // the person chose that the store starts it (AlegePornirea)
    bool clientAici = false;     // that store's own program is on this PC: a search has seen it (StatScanare::clientSteam, clientEpic). Without it nothing could start the game so
};
// The same game from two stores is two copies, and two rows. Only those have the store's name under theirs
void ArataMagazinele(std::vector<Joc>& jocuri);
// How settings.json remembers a game that the person starts through its store: "steam:620". "" = its store cannot be asked to start it: it is another store, it did not say what it
// calls the game, or its program is not on this PC
std::string CheieMagazin(const Joc& j);
// after each search: which of them are started so (Setari::prinMagazin)
void AlegePornirea(std::vector<Joc>& jocuri, const std::vector<std::string>& alese);

// where a running scan is, read by the window while the scan's thread writes it. Only numbers: no text passes between the threads
struct ProgresScanare {
    std::atomic<std::size_t> dosare{0};  // folders visited so far
    std::atomic<int> unde{0};            // the place being searched: its index in LocuriScanare()
};

struct OptiuniScanare {
    std::vector<std::wstring> dosare;  // user folders / --library
    bool desktopGames = false;         // Desktop\Games (FOLDERID_Desktop)
    std::wstring desktopGamesCale;     // instead of the real Desktop\Games (tests)
    std::vector<std::wstring> discuri; // drive roots to walk ("C:\\"); empty = none. An empty name is skipped but keeps its index
    std::wstring steam;                // Steam's own folder, as Windows knows it (an installed copy: reg::CitesteSteam); "" = only what the walk comes to
    std::wstring clientSteam, clientEpic;  // the stores' programs, as the search before this one found them: asked again, because this one may not walk the drive they are on
    std::wstring epic;                 // the folder of Epic's list of its games (magazine::JocDinItem); "" = its games have the names of their folders
    std::wstring epicNou, programEpicNou;  // the same of Epic's launcher of 2026 (magazine::JocuriEpicNou): the folder that it keeps its list in, and the program itself, which is
                                           // installed for one user, in a folder that no walk goes into
    std::vector<std::wstring> scurtaturiDesktop, scurtaturiStart;  // the person's shortcuts, the Desktop's first: only how they write a game's name is read (Scaner::CumSeScrie)
    std::vector<std::wstring> excluse; // folders the user removed from the library: skipped when a drive is walked (EsteExclus)
    int adancimeJoc = 3;               // how deep a game's own folder is searched for its exe
    int adancimeDisc = 6;              // how deep a drive is walked; a game of Steam is searched to `adancimeJoc` below its own folder, wherever that is
    std::size_t maxDosare = 200000;    // folders visited in each place (a drive, a user's folder), a safety limit; the next place is still searched
    // set from another thread: the scan stops at the next folder
    const std::atomic<bool>* opreste = nullptr;     // the launcher closes
    const std::atomic<bool>* opresteOmul = nullptr; // the Stop button
    std::size_t opresteDupa = 0;                    // Stop after this many folders (tests); 0 = never
    std::size_t opresteDupaIntrebari = std::string::npos;  // Stop once so many places were asked which folder they are (tests); npos = never
    bool cheiVechi = false;  // the search before this one ended at its questions (StatScanare::neintrebate): Improspateaza was not done yet
    CaiReale stiute;         // what that search knew of the folders: used only for those this one is stopped before it asks
    ProgresScanare* progres = nullptr;
};
// the launcher closes, or the Stop button was pressed
bool CerutaOprirea(const OptiuniScanare& o);

struct StatScanare {
    std::size_t dosare = 0, exe = 0, excluse = 0, scurtaturiStricate = 0;
    std::vector<std::wstring> limite;  // the places whose folder limit was reached: searched only in part
    bool oprita = false;              // stopped before its end: the list is incomplete and must not replace the cache
    bool opritaDeUtilizator = false;  // ... by the Stop button: what was found is kept (DupaScanare)
    bool neintrebate = false;         // ... before it knew which folder each place is: nothing was searched, and `cai` is in part the last search's
    std::set<std::wstring> tacute;       // the drives and the servers' shares that did not answer: not asked again in this search
    std::set<std::wstring> nevazute;     // ... those of them that were to be searched: not the ones that were asked only for a folder removed from the library, or for a shortcut
    std::vector<std::wstring> aleJocurilor;  // the folders in which there is one game and it was found, as they are (fs::CaleReala)
    std::vector<std::wstring> stricate;  // shortcuts whose target is gone, or cannot be known ("listed, not a launcher bug")
    struct Disc {
        std::wstring radacina;
        std::size_t dosare = 0;
        std::uint64_t ms = 0;
    };
    std::wstring clientSteam, clientEpic;  // the stores' own programs, when they are on this PC; "" = not seen
    bool steamPlecat = false, epicPlecat = false;  // ... where the search before this one saw it, it is not any more, though its drive answers (DupaScanare)
    std::vector<Disc> discuri;  // the drives walked, and what each one cost (games.scan_disks)
    CaiReale cai;               // the folders and the removed ones, as this search found them: the window asks nothing again
};

// The scan. COM must be initialized on the calling thread (shortcuts). Duplicates (the same exe through two sources) are merged:
// the first source wins, in this order: Desktop\Games, user folders, disks.
// First it asks which folder each place is (CaiReale). One may be on a disk that sleeps or on a server that is gone, and the answer takes seconds: each
// drive and each server is waited for once in the whole search (StatScanare::tacute), and Stop and the launcher that closes are looked at after each.
std::vector<Joc> Scaneaza(const OptiuniScanare& o, StatScanare* stat = nullptr);
// The drives to walk, by their index, in the order of the walk. A drive comes before a letter for a folder of it (SUBST D: E:\Old Game), whatever their
// letters: the drive sees where a game begins, the letter may start inside it. Such a letter is walked too: it goes deeper, and into places the drive's
// own walk skips; a game both reach is one game (Joc::cheie). A second letter of the same volume or folder is left out: its walk would be the same.
std::vector<std::size_t> OrdineDiscuri(const std::vector<std::wstring>& discuri, const CaiReale& cai);
// the places Scaneaza goes through, in its order (ProgresScanare::unde)
std::vector<std::wstring> LocuriScanare(const OptiuniScanare& o);

// The list after a scan. A whole one replaces what was shown. Stopped by the user: what it found, then what was shown and it had not
// reached. The folder limit reached: the same, but only the games whose exe is still there (it may be reached at every start, and a game
// that was deleted would stay for ever). `cuDiscuri` = false (a folder was added or removed: only the folders were searched again): the
// games the disks gave stay. A place that was to be searched and did not answer (a server that is off, a disk that is not plugged in; StatScanare::nevazute): its games stay
// too, nobody has seen that they are gone.
// The same exe is one game, the freshly found one, and so is another program in a folder that is all of one game (StatScanare::aleJocurilor). `o` = the folders and the removed ones as they are now: a
// game does not stay in a folder that was removed meanwhile, and one that came from a folder stays only while such a folder is in the library.
// Nothing is asked of any disk: the window calls it. What it needs from them, Improspateaza has asked. A folder nobody knows more about (it is not there
// today, or the search was stopped before it asked) is compared as it is written, with the exe as it was found through it.
std::vector<Joc> DupaScanare(std::vector<Joc> gasite, const std::vector<Joc>& aratate, bool cuDiscuri, const StatScanare& stat,
                             const OptiuniScanare& o);
// Before it, on the search's own thread, after a search that did not reach its end: the games shown may be those of the last time the launcher ran.
// Which file each of them is now (another disk may have taken its letter, or its folder was moved behind a junction), and after a folder limit only
// those whose exe is still there. A place that does not answer is asked once. A game that is not there now keeps the key of the last time: the same one,
// found today by another way, would be there twice. After a whole search nothing is asked: the games that stay are from one of this run, and a folder
// that is added must not wake up every disk. After one that was stopped at its questions nothing was found, so nothing is asked either: the next search
// does it (OptiuniScanare::cheiVechi). `o` = that search's own, for the launcher that closes.
void Improspateaza(std::vector<Joc>& aratate, const StatScanare& stat, const OptiuniScanare& o);
// After a search: where the stores' programs were is still known when it could not ask about them (Stop, a drive that did not answer), not when it saw that they are gone
void TineMinteClientii(StatScanare& acum, const StatScanare& inainte);
// "Remove" means removed: is this path (a folder or a file) in a folder the user took out of the library? The closest one decides, in the
// search too: a folder added inside a removed one is in the library, and so is all of it; one removed inside an added one is not. Folders are
// compared as what they are, as far as a search has found out (`cai`), not as they are written.
bool EsteExclus(const std::wstring& cale, const OptiuniScanare& o, const CaiReale& cai = {});
// What the status line says about StatScanare::limite ("" = nothing to say): the first two places by their names, shortened letter by letter until
// `incape` says that the whole line fits, because the advice is at its end.
std::wstring MesajLimita(const std::vector<std::wstring>& limite, const std::function<bool(const std::wstring&)>& incape);

// The person's own list against the drives alone (games.disk_match). The shortcuts of Desktop\Games are games somebody chose; the library reads them too, so a
// game its search of the drives misses seems found. Here one that leads into no found game's folder was missed. The folder counts, not the exe: a shortcut
// may lead to another exe of the same game. But a found row is one game: when more shortcuts lead to it (fifty games in one DOSBox, each with its own
// arguments or its own folder to start in), the first one is found and a person looks at the others.
enum class FelLista { Scurtatura, Adresa, Program };  // a shortcut; a store's address (.url); a program that lies in the list itself
struct DinLista {
    std::wstring nume, tinta, argumente;  // as it is called in the list, and what it leads to ("" = it cannot be read)
    FelLista fel = FelLista::Scurtatura;
    std::wstring pornire;  // "Start in"
};
// everything in the folder, also in its subfolders. COM must be initialized on this thread
void Scurtaturi(const std::wstring& dosar, std::vector<DinLista>& out, int adancime = 0);
// why something of the list is not compared: the target is gone; it lies on no drive that was walked; it is a program by its name, a folder, or a document;
// Windows Installer made the shortcut, and it does not say where the game is; an address; a program in the list; the same target, arguments and "Start in" once more
enum class Nesocotit { FaraTinta, AltDisc, Program, Dosar, Document, Instalator, Adresa, InLista, Dublura };
struct Potrivire {
    std::size_t gasite = 0;             // the first shortcut into the folder of each found game, and the menus of collections
    std::vector<std::wstring> colectii; // those menus: into no found game's folder, but above two found games or more, each in its own
    std::vector<std::wstring> ratate;   // into no found game's folder ("name -> target")
    std::vector<std::wstring> deVazut;  // one more shortcut into it, or to a program in another part of it than the row's exe: maybe another game
    std::vector<std::wstring> inPlus;   // rows no shortcut leads to: a game without one, or a program taken for a game
    std::vector<std::pair<Nesocotit, std::wstring>> nesocotite;
    std::size_t Comparate() const { return gasite + deVazut.size() + ratate.size(); }
    // what was left out and may be a game the drives did not give: everything but the same shortcut once more
    std::size_t Necomparate() const {
        std::size_t n = 0;
        for (const auto& x : nesocotite) n += x.first != Nesocotit::Dublura;
        return n;
    }
    bool Trece() const { return ratate.size() * 100 <= Comparate(); }  // at most one in a hundred is missed
    // more than one in a hundred is not sure, or was not compared: the numbers alone say too little
    bool DeCitit() const { return deVazut.size() * 100 > Comparate() || Necomparate() * 100 > Comparate() + Necomparate(); }
    // how many rows a person has to answer: all of them, when the list has to be read or any row has no shortcut
    std::size_t DeRaspuns() const { return DeCitit() || !inPlus.empty() ? deVazut.size() + inPlus.size() + Necomparate() : 0; }
};
// `gasite` = what the drives `discuri` gave, and nothing else
Potrivire Potriveste(const std::vector<DinLista>& lista, const std::vector<Joc>& gasite, const std::vector<std::wstring>& discuri);

// What must never be in the list, asked of the list itself and not of how it was made (games.duplicate, games.tools). Each one as "name -> exe".
// Two rows for one game's folder, one of them from a search: two shortcuts to one folder are the person's own
std::vector<std::wstring> Dubluri(const std::vector<Joc>& jocuri);
// Does a store's file name another program now for the game that this exe lies in the folder of? Then a list from before, which has this exe, has lost nothing (games.lost)
bool InlocuitDeMagazin(const std::vector<Joc>& jocuri, const std::wstring& exe);
// A row whose exe is an uninstaller, an installer, or no program at all, and, when a search chose it, also a tool. The search has asked their names already, so the exes that it
// chose are asked something else too: an installer's marks, and what they say about themselves in their version resource
std::vector<std::wstring> Unelte(const std::vector<Joc>& jocuri);
// The rows of a search of the drives alone whose exe is not the one that the person's shortcuts in the same folder lead to: "name -> exe | the shortcuts' programs". Not wrong by
// itself (the game, and its launcher), but it is what a person without shortcuts gets, and the whole list hides it
std::vector<std::wstring> AltProgram(const std::vector<DinLista>& lista, const std::vector<Joc>& gasite);

// --- the classifier, exposed for the tests ---
enum class TipExe { Joc, Instalator, Dezinstalator, Redistribuibil, Utilitar, ClientMagazin };
// by the file name alone ("unins000.exe" -> Dezinstalator). `dosar` = the name of the folder it lies in, when that may be a game's: "RepairBot.exe" is a tool, but in "RepairBot" it
// is the game
TipExe ClasificaNume(std::wstring_view numeFisier, std::wstring_view dosar = {});
// The same for a program where it lies: false = a tool, an installer, a store's client. A search makes no row of such a one
bool EDeJoc(const std::wstring& program);
// What the person put in Desktop\Games is a row: a game in Java is started by "javaw.exe", one of Steam's by "steam.exe -applaunch 220". false = an installer, an uninstaller
// or a redistributable, which start no game
bool PusDeOm(const std::wstring& program);
// Where a shortcut leads, as the library reads it; "" = it cannot be read. One that Windows Installer made has only its icon's path in it ("C:\Windows\Installer\{...}\game.exe",
// TintaDeInstalator): the program is then the one of that name in the folder the shortcut starts in. When there is none, the icon is what is left, and that is no program
std::wstring TintaScurtaturii(const std::wstring& lnk);
bool TintaDeInstalator(std::wstring_view tinta);
bool DosarExclus(std::wstring_view numeDosar);        // redist / _CommonRedist / DirectX / __Installer ... inside a game
bool DosarSistem(std::wstring_view numeDosar);        // Windows, ProgramData, $Recycle.Bin ... when walking a drive
bool SemnDeJoc(std::wstring_view numeFisier);         // d3dx9_43.dll, fmod.dll, main.pak, data.win ... (not Chromium's own .pak files)
// installer markers inside the file (Inno Setup, NSIS, InstallShield, Wise): reads at most the first 1 MB and the last 64 KB
bool AreMarcajInstalator(const std::wstring& exe);
// What "Play" starts, and in which folder: a shortcut as it is (it has its own arguments and folder: `dosar` is empty), an exe in the folder it lies in, as a double
// click does. Never in Joc::dosar: the game has its name from that one, and it may be above the exe. One exception, by a file and not by a name: a game whose
// fsgame.ltx is not beside its exe but one folder above it looks for it in the folder it is started in, and says "Cannot open fsgame.ltx" in any other.
// `exista` = is there such a file (the disk is asked when "Play" is pressed, never while searching). A store's file that says a folder, or arguments, is followed. When the person
// chose the store itself (Joc::prinMagazin), its address is opened, and the exe is not
struct Pornire {
    std::wstring fisier, dosar, argumente;
};
Pornire CePorneste(const Joc& j, const std::function<bool(const std::wstring&)>& exista);
// the same, as ShellExecuteExW takes it. Its texts are those of `p`: keep that one until the call is over
SHELLEXECUTEINFOW DePornit(const Joc& j, HWND fereastra, const std::function<bool(const std::wstring&)>& exista, Pornire& p);
// what the exe's version resource says about it: true = "Uninstall", "Setup", "Trainer" and the like, and the folder it lies in has no such word in its name
bool SpuneCaNuEJoc(const std::wstring& exe);
// a name from the exe's version resource (FileDescription, else ProductName), "" if none is usable
std::wstring NumeDinVersiune(const std::wstring& exe);
// a game's name from its folder; "" = it says nothing, the exe gives the name: "bin", and a place itself ("E:", a volume, "\\server\share")
std::wstring NumeDinDosar(const std::wstring& dosar);
// the score of an exe as the game's main exe (higher = better); `relativ` = its path below the game's folder; `windows64` = for a Windows of 64 bits, nullopt = for
// this one
int ScorPrincipal(std::wstring_view numeDosarJoc, std::wstring_view relativ, std::uint64_t marime, const pe::Rezultat& pe, std::optional<bool> windows64 = std::nullopt);

// the library cache (data\library.json): the list without scanning again (perf.library: <= 1 s for 1000 games)
std::string InJson(const std::vector<Joc>& jocuri);
// false = not our file. A game that cannot be read is left out, the others stay: one bad row must not leave the list empty at every start
bool DinJson(std::string_view text, std::vector<Joc>& out);

}  // namespace aero::app
