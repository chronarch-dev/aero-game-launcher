// Aero Game Launcher - what the update window says (AeroTests holds these texts word for word), from what
// the update layer found. Pure: AeroTests builds every case, in both languages, and lays each one out (no clipped text).
#pragma once
#include <string>

#include "ui/Interfata.h"
#include "update/AgUpdate.h"
#include "update/Changelog.h"
#include "update/LimiteCai.h"
#include "update/Online.h"
#include "update/Updater.h"

namespace aero::ui {

// where the package the window speaks of came from: a file the person gave, or the online check (<data>\update\download)
enum class SursaPachet { Fisier, Descarcat };

// the message for a refused package ("This update is older than your version."). A package the disk could not read is not called damaged
// (`m`): nothing was changed, try again. A damaged one: "copy it again" for a file, "it was deleted" for a downloaded one.
// `minWindows` = the package's min_windows, only for Problema::Windows
std::wstring MesajProblema(update::Problema p, update::Motiv m = update::Motiv::Niciunul, SursaPachet s = SursaPachet::Fisier, std::string_view minWindows = {});

// a package that can be installed: "Verified: <label>", the test version's note, the changelog; Install + Not now.
// `eticheta` = the changelog's label, else the one made from the manifest.
Dialog DialogVerificat(const std::string& eticheta, const update::Changelog& cl);
// a package that cannot: the exact message; OK
Dialog DialogRefuzat(update::Problema p, update::Motiv m = update::Motiv::Niciunul, SursaPachet s = SursaPachet::Fisier, std::string_view minWindows = {});
// after the restart: what the updater left (result.json) and, when it worked, the new version's changelog; OK.
// `etichetaCurenta` = build::Label() of the launcher that is running now (the new one when the update worked). Not for a "cleanup"
// result (update/Updater.h): the person was told about that update already, nothing is shown.
Dialog DialogDupaUpdate(const update::RezultatUpdater& r, const update::Changelog& cl, const std::wstring& etichetaCurenta);
// the updater could not even start (copy, CreateProcess): OK
Dialog DialogNuPorneste(const std::wstring& eroare);
// at start, when the launcher's folder is too long for an update (update::VerificaCaile, not ok): how long it is, how long it may be; OK
Dialog DialogCalePreaLunga(const update::VerdictCale& v);
// at start, when the settings are not the person's (app::StareSetari): held by another program, `eroare` from the file layer, and nothing is saved; or damaged, `copie` = where the old
// file is; OK
Dialog DialogSetariNecitite(const std::string& eroare);
Dialog DialogSetariDeteriorate(const std::wstring& copie);
// at start, a package the automatic check downloaded earlier: "<label> is ready. Install it now?", the note, the changelog;
// Install + Not now
Dialog DialogGata(const std::string& eticheta, const update::Changelog& cl);

// What the status line says after an online check. `buton` = the person pressed Check for updates (every outcome is said);
// an automatic check speaks only when there is something new (no connection at every start would be noise). Empty = nothing
// (and for Gata after the button: the update window says it).
// `winhttp` = the version of the system's winhttp.dll (VersiuneDllSistem; "" = not read): on Windows 7 a failed connection says
// exactly what is wrong (KB3140245 missing / TLS 1.2 there: the date and time, the connection; update::SuportTlsWin7).
std::wstring MesajOnline(const update::RezultatOnline& r, bool buton, std::string_view winhttp = {});

// A check has ended: what the window does. `apasat` = the person asked for it, so the line says "Checking for updates…" until something else is said, or it is taken back.
// `fereastra` = a window waits for an answer; `acelasi` = the package that was offered at start; `areText` = MesajOnline has something to say; `oprite` = updates are off
enum class DupaCautare { Ofera, Spune, Taci, Nimic };
DupaCautare CeUrmeaza(update::StareOnline stare, bool apasat, bool fereastra, bool acelasi, bool areText, bool oprite);

// the label an update package gets when its changelog has none: "V1.0 Build 35.1 (DANUBIUS)"
std::string EtichetaManifest(const update::Manifest& m);

}  // namespace aero::ui
