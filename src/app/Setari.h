// Aero Game Launcher - the settings (data\settings.json in portable mode, %LOCALAPPDATA%\AeroGameLauncher\settings.json installed).
// Reading forgives: a missing file, a damaged one or a bad value gives the default for that value (a damaged file is kept as
// settings.json.damaged, so nothing the user had is lost silently). Unknown keys are kept and written back (a newer version's
// settings survive a trip through an older one). Writing is atomic (Fs.h).
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "app/CaiReale.h"
#include "common/Json.h"

namespace aero::app {

enum class ModGrafic { Auto, Classic, Modern };
// Every graphics choice, in the menu's order, with its name in settings.json. A new level is one row here and one in the menu; the settings, --level
// and the requirements report read this list, so none of them can leave it out
struct NumeMod {
    ModGrafic mod;
    const char* cod;
    bool cerePlaca;  // made for a real video card: drawn by the processor, its figures would say nothing (the requirements report leaves it out there)
};
inline constexpr NumeMod kModuriGrafice[] = {{ModGrafic::Auto, "auto", false}, {ModGrafic::Classic, "classic", false}, {ModGrafic::Modern, "modern", true}};
enum class ModUpdate { Automat, Notifica, Oprit };
enum class Canal { Stabil, Beta, Alpha };

struct Setari {
    std::string limba;  // "" = the Windows display language; "en", "ro"
    ModGrafic modGrafic = ModGrafic::Auto;
    ModUpdate updateuri = ModUpdate::Automat;
    Canal canal = Canal::Stabil;  // Beta / Alpha open only with an Explorator code
    std::vector<std::wstring> dosare;   // library folders added by the user (absolute)
    std::vector<std::wstring> excluse;  // folders the user removed: the search of the drives skips them (app/Biblioteca.h, EsteExclus)
    std::vector<std::string> prinMagazin;  // the games that the person starts through their store ("steam:620": app/Biblioteca.h, CheieMagazin)
    struct {
        int x = 0, y = 0, w = 0, h = 0;  // 0 x 0: not saved yet (centred on the first start)
        bool maximizata = false;
        int dpi = 0;  // the scale w and h were saved at (96 = 100%); 0 = a file from before it was kept
    } fereastra;
    json::Valoare necunoscute = json::Valoare::Obiect();  // keys this version does not know, written back as they were
    bool necitite = false;  // StareSetari::Necitite: these are not what the person chose, and Salveaza leaves the file as it is
};

const char* Cod(ModGrafic m);  // "auto", "classic", "modern"
const char* Cod(ModUpdate m);  // "auto", "notify", "off"
const char* Cod(Canal c);      // "stable", "beta", "alpha"
bool DinCod(std::string_view cod, ModGrafic& m);  // false = not one of the list; `m` stays as it was
// The levels themselves, those that can be measured: the list without Auto, which only chooses one of them
std::vector<NumeMod> NiveluriGrafice();

// The library's folders. Added: also off the list of removed ones; false = it was there already. Removed (by its index): onto that list. Only what is
// written is compared: a click never waits for a disk.
bool AdaugaDosar(Setari& s, const std::wstring& cale);
bool EliminaDosar(Setari& s, std::size_t index);
// After a search, which has asked the disks (`cai`): a removed folder that is in the library again, by any way to it (a junction, a SUBST letter), is not
// a removed one any more. false = there was none. Nothing else is taken off by itself: the same folder put twice, by two ways, stays twice, because one
// of them may be a letter that comes and goes, and then the games are there through the other. Each game is shown once all the same (Joc::cheie).
bool ScoateReadaugate(Setari& s, const CaiReale& cai);
// "Play through Steam" pressed for this game: on, or off again. Nothing for an empty key
void SchimbaPrinMagazin(Setari& s, const std::string& cheie);

// from JSON text; `avertismente` gets one line per value that was replaced by its default
Setari DinJson(std::string_view text, std::vector<std::string>* avertismente = nullptr);
std::string InJson(const Setari& s);

// The file. Citite: also when there is none yet. Deteriorate: not a settings file any more; it was kept as "<file>.damaged". Necitite: it is there and could not be read (another program holds
// it, longer than fs::Rabdare): what is returned is not what the person chose, so nothing may be written over it. In the last two the defaults are returned, and the person is told
enum class StareSetari { Citite, Deteriorate, Necitite };
StareSetari Incarca(const std::wstring& fisier, Setari& out, std::vector<std::string>* avertismente = nullptr, std::string* eroare = nullptr);
bool Salveaza(const std::wstring& fisier, const Setari& s, std::string* eroare);  // true and nothing written when `s.necitite`: the person was told at start

}  // namespace aero::app
