// Aero Game Launcher - what a store writes on the disk about the games it installs. Only texts are read here, no disk is asked: Biblioteca.cpp has the files.
// Whoever can write in a game's folder can write these files too, so nothing in them is believed: a file that is larger than kMaxFisier or cannot be read is as if it
// were not there; a path stays inside the folder it is about; a name is one short line. Such a file gives a game its name and its folder. What it may
// take together into one row is said where that is done (Biblioteca.cpp, Aplica).
#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aero::app::magazine {

constexpr std::size_t kMaxFisier = 1024 * 1024;

// whose game it is, by what lies in its folder
enum class Magazin { Niciunul, Steam, Gog, Epic, Ea, Amazon, Itch, BattleNet, Xbox };
const char* Cod(Magazin m);            // as library.json has it; "" = none
Magazin DinCod(std::string_view cod);  // Niciunul = not one of them
const wchar_t* Nume(Magazin m);        // as the list shows it: a brand, the same in every language
// The address that asks a store to start one of its games, for one that does not start by itself: "steam://rungameid/620", or Epic's
// (https://forums.unrealengine.com, "Epic Games Protocol Activation"). `id` = what the store's own file calls the game: Steam's number; Epic's three names, with ':' between them.
// "" = another store, or an id that is not exactly such a one: nothing else may get into an address that Windows opens
std::wstring AdresaPornire(Magazin m, std::string_view id);
// Does this ".url" file lead to a game of a store's: Epic's "com.epicgames.launcher://apps/..." or "steam://rungameid/..."? A web page does not. The address itself is never opened
bool UrlDeMagazin(std::string_view text);

// a name for the list: one line of at most 200 characters, without control characters and without those that turn the direction of the text around. "" = not usable
std::wstring NumeCuminte(std::wstring nume);
// a path inside a folder, with '\' between its parts: no "..", no drive, no server, nothing Windows would read in another way than it is written. "" = not one
std::wstring CaleInauntru(std::wstring cale);
// a whole path on a drive of this PC ("c:/program files (x86)/steam" -> "c:\program files (x86)\steam"). "" = not one (a server, "C:games", "..")
std::wstring CaleLocala(std::wstring cale);

// Steam's text format (https://developer.valvesoftware.com/wiki/KeyValues): "key" "value", or "key" { ... }
struct Nod {
    std::string cheie, valoare;
    std::vector<Nod> copii;
    const Nod* Cauta(std::string_view c) const;  // the first child of that name, in any letters; nullptr = none
};
bool CitesteVdf(std::string_view text, Nod& radacina);  // false = damaged: nothing of it is used

// libraryfolders.vdf: the folders Steam installs games in, in the form of today ("0" { "path" "D:\\SteamLibrary" }) and in the old one ("1" "D:\\SteamLibrary")
std::vector<std::wstring> BiblioteciSteam(std::string_view text);
// appmanifest_<number>.acf: the game's name, its folder below "steamapps\common", and its number
struct JocSteam {
    std::wstring nume, dosar;
    std::string id;  // AdresaPornire; "" = the file does not say
};
bool JocDinManifest(std::string_view text, JocSteam& out);

// what a store's file says about one game
struct JocMagazin {
    std::wstring nume;                     // "" = it does not say
    std::wstring exe, argumente, pornire;  // below the game's folder; `exe` empty = the file does not say, or not in a way that can be used. `pornire` empty = the exe's folder, "." =
                                           // the game's
    bool extensie = false;                 // it belongs to another game
};
// goggame-<number>.info, beside each game that GOG installs (https://docs.gog.com/bc-file-tasks/): the name, and what starts the game. An old game is started by a DOSBox
// that needs its arguments and its folder: alone it opens empty. Addresses to open (URLTask) are not looked at
bool JocDinGog(std::string_view text, JocMagazin& out);

// <number>.item, one for each thing that Epic's launcher installed, in a folder of its own ("Epic\EpicGamesLauncher\Data\Manifests"): the name, the folder and the exe. true = a whole
// game or an extension of one; not what is half downloaded, nor the Unreal Engine and its plugins
struct JocEpic : JocMagazin {
    std::wstring dosar;
    std::string id;  // AdresaPornire; "" = the file does not say
};
bool JocDinItem(std::string_view text, JocEpic& out);
// Epic's launcher of 2026 ("com.epicgames.eglv2") keeps one list instead of those files, and deletes them: installations.jsonl, one JSON on each line, and one line more at each change,
// so the last line of an installation is what it is now. The names are not in it but in catalog-cache.json, by the number of the thing. Both may be another way tomorrow: a list
// whose first line does not say version 1 is as if it were not there, and so is each line that is not whole. What it says is still to come, or is to be updated, may be played: the
// exe is looked for. Not the games' extensions, nor what is not for Windows, nor the Unreal Engine and what is made for it
constexpr std::size_t kMaxListaEpic = 32u * 1024 * 1024, kMaxCatalogEpic = 64u * 1024 * 1024;
struct ArticolEpic {
    std::wstring nume;  // "" = not usable
    bool joc = true;    // it is no game when the catalog has it in other categories only
};
using CatalogEpic = std::map<std::string, ArticolEpic>;
void DinCatalogEpic(std::string_view text, CatalogEpic& out);
std::vector<JocEpic> JocuriEpicNou(std::string_view lista, const CatalogEpic& catalog);  // `nume` empty = the catalog does not know it
// fuel.json, in the folder of each game of Amazon's: only what starts it, no name
bool JocDinFuel(std::string_view text, JocMagazin& out);

// A plain XML text: elements, attributes and text, with the five entities of XML itself and the numbered ones. One with a DOCTYPE is refused: it could define more of them
struct Xml {
    std::string nume, text;  // `text` = what lies right in the element, without the spaces around it
    std::vector<std::pair<std::string, std::string>> atribute;
    std::vector<Xml> copii;
    const Xml* Copil(std::string_view n) const;  // the first child of that name, nullptr = none
    std::string Atribut(std::string_view n) const;
};
bool CitesteXml(std::string_view text, Xml& radacina);  // false = damaged: nothing of it is used
// __Installer\installerdata.xml, of EA's stores: the name, and the programs that start the game, the first one that this Windows can run. A program is written as
// "[HKEY_LOCAL_MACHINE\...\Install Dir]game.exe": what is in the brackets is the game's folder as the registry has it, and the registry is not asked: the file lies in that folder
bool JocDinEa(std::string_view text, bool windows64, JocMagazin& out);
// MicrosoftGame.config, of the Xbox app's games (https://learn.microsoft.com/gaming/gdk/docs/reference/system/microsoftgameconfig/microsoftgameconfig-schema): the name, and the
// game's exe
bool JocDinXbox(std::string_view text, JocMagazin& out);

}  // namespace aero::app::magazine
