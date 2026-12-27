// Aero Game Launcher - which search of the library comes next. Walking the drives can take minutes: a folder added meanwhile interrupts it,
// is searched at once, and then the drives are walked again. The Stop button ends everything. Only the decisions; the window
// (launcher/Aplicatie) runs the searches.
#pragma once
#include "app/Biblioteca.h"

namespace aero::app {

class OrdineCautari {
public:
    enum class Urmeaza { Nimic, Dosare, Discuri };  // nothing; only the folders; the folders and then the drives

    // a folder was added or removed while a search runs (`areDiscuri` = it walks drives): true = interrupt it now
    bool CerutInTimp(bool areDiscuri) {
        dosare_ = true;
        if (!areDiscuri || oprit_) return false;
        discuri_ = true;
        return true;
    }
    // the folders just searched bring back something only the drives know (a removed folder was added again): the drives come after them. Asked when
    // the search that had that folder ends, before Gata: a walk of the drives that was already running had skipped it, and would take the request along
    void SiDiscuri() {
        if (!oprit_) discuri_ = true;
    }
    // the Stop button. It is still drawn for a moment after the search has ended: pressed then, it stops nothing that comes later
    void Oprit(bool seCauta) {
        if (!seCauta) return;
        oprit_ = true;
        discuri_ = false;
    }
    // the search that ends now was interrupted by us: the person is not told that it "stopped"
    bool Intrerupta() const { return discuri_ && !oprit_; }
    // it ended (asked after Intrerupta)
    Urmeaza Gata(bool areDiscuri, const StatScanare& s) {
        if (areDiscuri && !s.oprita) discuri_ = false;  // it reached its end all the same
        oprit_ = false;
        if (dosare_) {
            dosare_ = false;
            return Urmeaza::Dosare;
        }
        if (discuri_) {
            discuri_ = false;
            return Urmeaza::Discuri;
        }
        return Urmeaza::Nimic;
    }

private:
    bool dosare_ = false, discuri_ = false, oprit_ = false;
};

}  // namespace aero::app
