// Aero Game Launcher - the selftest's upd.live. It runs only with --only upd.live,
// in the folder the live update test updated, after a person pressed "Check for updates" and Install there: it reads what the
// update left behind, before anything in this run can change it. The preparation writes a marker
// into settings.json ("upd_live", a key the launcher does not know and must keep): the label before and after, the old exe's
// SHA-256, the test games and a random token.
//   upd.live.label       the running launcher has the new label, the signed installed manifest says the same, the exe is exactly
//                        the one the manifest lists (the version card's "official release")
//   upd.live.files       every file of the signed installed manifest is in the program folder with its SHA-256; no transaction
//                        leftovers; result.json was read by the restarted launcher
//   upd.live.kept        the settings (language, graphics mode, updates, the folders, the unknown "upd_live" key) and the library
//                        (every test game) survived the update
//   upd.live.backup      backup\<old build>.<old rev>\AeroGame.exe is exactly the old exe (the rollback copy)
//   upd.live.bad_refused the local feed now offers a package with a broken signature: refused as damaged, nothing kept from it
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "launcher/SelftestUpdate.h"
#include "update/Tranzactie.h"

namespace aero::launcher {

struct CerereLive {
    update::Loc loc;                     // the updated launcher: its folder and its data folder
    std::wstring setari, biblioteca;     // its settings.json and library.json
    std::string eticheta;                // the running launcher's label
    std::int64_t build = 0, rev = 0;     // the running launcher's version
    std::string arch;                    // "x64" / "x86"
    std::string shaExe;                  // SHA-256 of the running AeroGame.exe
    const std::uint8_t* cheie = nullptr; // the key this build trusts
    std::wstring feed;                   // --update-feed (the local feed with the broken package); empty: bad_refused fails
    bool online = true;                  // false: bad_refused is not run (AeroTests, which has no feed)
};

std::vector<VerificareUpdate> TesteLive(const CerereLive& c);

}  // namespace aero::launcher
