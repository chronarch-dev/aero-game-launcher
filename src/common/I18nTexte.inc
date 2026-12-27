// Aero Game Launcher - every text of the interface, in every language the launcher has.
// One line per text: X(Id, "stable.key", L"English", L"Română").
// - The key never changes once published (the external text table of a later update and the translators use it).
// - A new text is added here in BOTH languages, in the same update (AeroTests checks: none empty, the same {placeholders}).
// - AeroTests holds the update messages word for word (tests/test_i18n.cpp, tests/test_ui.cpp): what changes here changes there too.
// - Never "stick" / "USB" for updates: only "from file". No donations, anywhere.
// The Windows check's blocking message is NOT here: it is in WindowsVersion.cpp, in 25 languages, so it works before anything else.
// (no include guard: this file is included on purpose, once per use, with a different X)

// general
X(AppName,             "app.name",             L"Aero Game Launcher", L"Aero Game Launcher")
X(Ok,                  "common.ok",            L"OK", L"OK")
X(Cancel,              "common.cancel",        L"Cancel", L"Anulare")
X(NotNow,              "common.not_now",       L"Not now", L"Nu acum")
X(Copy,                "common.copy",          L"Copy", L"Copiază")
X(CopyAll,             "common.copy_all",      L"Copy all", L"Copiază tot")
X(Settings,            "settings.title",       L"Settings", L"Setări")
X(Language,            "settings.language",    L"Language", L"Limba")
X(SettingsNotSaved,    "settings.not_saved",   L"The settings could not be saved: {error}", L"Setările nu au putut fi salvate: {error}")
// at start (Setari.h): the file was held by another program, or it was not a settings file any more
X(SettingsNotRead,     "settings.not_read",    L"Your settings could not be read: {error}. Aero Game Launcher starts without them this time and saves nothing, so they stay as they are. If another program uses them, close it, then start Aero Game Launcher again.",
                                               L"Setările nu au putut fi citite: {error}. De data aceasta, Aero Game Launcher pornește fără ele și nu salvează nimic, deci rămân așa cum sunt. Dacă le folosește alt program, închideți-l, apoi reporniți Aero Game Launcher.")
X(SettingsDamaged,     "settings.damaged",     L"The settings file was damaged, so Aero Game Launcher starts with the default settings. The old file was kept: {path}",
                                               L"Fișierul cu setări era deteriorat, așa că Aero Game Launcher pornește cu setările implicite. Fișierul vechi a fost păstrat: {path}")
// what stands for {error} when a file could not be read, written, moved or deleted (i18n::DeCe): words, not a number. In the middle of a sentence
X(WhyDiskFull,         "why.disk_full",        L"the disk is full", L"discul este plin")
X(WhyInUse,            "why.in_use",           L"another program is using the file", L"fișierul este folosit de alt program")
X(WhyNotAllowed,       "why.not_allowed",      L"Windows does not allow it", L"Windows nu permite")
X(WhyPathTooLong,      "why.path_too_long",    L"the folder's path is too long", L"calea dosarului este prea lungă")
X(WhyNotThisWindows,   "why.not_this_windows", L"it does not run on this Windows, or its file is damaged", L"nu merge pe acest Windows sau fișierul este deteriorat")

// updates: the messages (AeroTests holds them word for word)
X(UpdateDamaged,       "update.damaged",       L"The update package is damaged. Copy it again and retry.",
                                               L"Pachetul de actualizare este deteriorat. Copiați-l din nou și reîncercați.")
X(UpdateOlder,         "update.older",         L"This update is older than your version.",
                                               L"Această actualizare este mai veche decât versiunea instalată.")
X(UpdateFor32,         "update.for_32",        L"This package is for 32-bit Windows.", L"Acest pachet este pentru Windows pe 32 de biți.")
X(UpdateFor64,         "update.for_64",        L"This package is for 64-bit Windows.", L"Acest pachet este pentru Windows pe 64 de biți.")
X(UpdateNeedsWindows,  "update.min_windows",   L"This version needs {windows} or newer.", L"Această versiune are nevoie de {windows} sau mai nou.")
X(UpdateNotOurs,       "update.not_ours",     L"This file is not an Aero Game Launcher update.",
                                               L"Acest fișier nu este o actualizare pentru Aero Game Launcher.")
X(UpdateVerified,      "update.verified",      L"Verified: {label}", L"Verificat: {label}")
X(UpdateInstall,       "update.install",       L"Install", L"Instalare")
X(UpdateRolledBack,    "update.rolled_back",   L"The update could not be installed. Your previous version was restored.",
                                               L"Actualizarea nu a putut fi instalată. Versiunea anterioară a fost restaurată.")
// it stopped before it changed a file (in use, no space left), whatever the package is like
X(UpdateNotInstalled,  "update.not_installed", L"The update could not be installed. Nothing was changed. Try again; if it still fails, use the full installer.",
                                               L"Actualizarea nu a putut fi instalată. Nu s-a schimbat nimic. Încercați din nou; dacă tot nu merge, folosiți programul de instalare complet.")
X(UpdateRollbackFailed, "update.rollback_failed", L"The update could not be undone, and Aero Game Launcher may not start. Restart Windows, then run the full installer. Your library and settings are kept.",
                                               L"Actualizarea nu a putut fi anulată, iar Aero Game Launcher s-ar putea să nu pornească. Reporniți Windows, apoi rulați programul de instalare complet. Biblioteca și setările se păstrează.")
// the manifest's min_build: the full installer always works, whatever is installed
X(UpdateNeedsInstaller, "update.min_build",    L"This update cannot be installed over your version. Use the full installer instead.",
                                               L"Această actualizare nu se poate instala peste versiunea instalată. Folosiți programul de instalare complet.")
X(UpdateReady,         "update.ready",         L"{label} is ready. Install it now?", L"Actualizarea {label} este gata. Doriți să o instalați acum?")
X(UpdateNone,          "update.none",          L"You have the newest version.", L"Aveți cea mai nouă versiune.")
X(UpdateChecking,      "update.checking",      L"Checking for updates…", L"Se caută actualizări…")
X(UpdateNoConnection,  "update.no_connection", L"The update server could not be reached. Try again later.",
                                               L"Serverul de actualizări nu a putut fi contactat. Încercați mai târziu.")
X(UpdateInstalling,    "update.installing",    L"Installing {label}… The launcher restarts by itself.",
                                               L"Se instalează {label}… Aero Game Launcher repornește automat.")
// a launcher started while the updater or the installer still changes its folder (a message box, then it exits; update/Lacat.h)
X(UpdateInProgress,    "update.in_progress",   L"Aero Game Launcher is being updated or uninstalled right now. Try again in a minute.",
                                               L"Aero Game Launcher se actualizează sau se dezinstalează chiar acum. Încercați din nou peste un minut.")
X(UpdateDone,          "update.done",         L"Updated to {label}", L"Actualizat la {label}")
X(UpdateBusy,          "update.busy",          L"The update was not installed: the launcher did not close in time. Try again.",
                                               L"Actualizarea nu a fost instalată: Aero Game Launcher nu s-a închis la timp. Încercați din nou.")
X(UpdateCannotStart,   "update.cannot_start",  L"The update could not be started: {error}", L"Actualizarea nu a putut porni: {error}")
X(UpdateJournal,       "update.journal",       L"An interrupted update could not be finished, and its data cannot be read. If Aero Game Launcher does not work correctly, run the full installer.",
                                               L"O actualizare întreruptă nu a putut fi terminată, iar datele ei nu pot fi citite. Dacă Aero Game Launcher nu funcționează corect, rulați programul de instalare complet.")
// the online check. A text that names a button uses the button's own
// text, in each language (AeroTests compares them)
X(UpdateDownloading,   "update.downloading",   L"Downloading the update…", L"Se descarcă actualizarea…")
X(UpdateAvailable,     "update.available",     L"{label} is available. Press Check for updates to download it.",
                                               L"Actualizarea {label} este disponibilă. Apăsați Căutare actualizări.")
X(UpdateDownloaded,    "update.downloaded",    L"{label} was downloaded. It will be offered at the next start.",
                                               L"Actualizarea {label} a fost descărcată. Va fi oferită la următoarea pornire.")
X(UpdateNoSecure,      "update.no_secure",     L"This PC could not make a secure connection to the update server. Use Install update from file.",
                                               L"Acest PC nu a putut stabili o conexiune securizată cu serverul de actualizări. Folosiți Instalare actualizare din fișier.")
// the same failure on Windows 7, after reading the version of winhttp.dll (read only; update::SuportTlsWin7)
X(Win7TlsMissing,      "update.win7_tls_missing", L"Windows 7: the TLS 1.2 support that updates need is missing (winhttp.dll {version}; it comes with 6.1.7601.23375). Install Microsoft's update KB3140245, or use Install update from file.",
                                               L"Windows 7: lipsește suportul TLS 1.2 de care au nevoie actualizările (winhttp.dll {version}; vine cu 6.1.7601.23375). Instalați actualizarea Microsoft KB3140245 sau folosiți Instalare actualizare din fișier.")
X(Win7TlsPresent,      "update.win7_tls_present", L"Windows 7: the TLS 1.2 support is there (winhttp.dll {version}). Check the PC's date and time and the internet connection, or use Install update from file.",
                                               L"Windows 7: suportul TLS 1.2 există (winhttp.dll {version}). Verificați data și ora PC-ului și conexiunea la internet sau folosiți Instalare actualizare din fișier.")
X(UpdateDownloadDamaged, "update.download_damaged", L"The downloaded update was damaged and was deleted. Try again later.",
                                               L"Actualizarea descărcată era deteriorată și a fost ștearsă. Încercați mai târziu.")
X(UpdateDownloadFailed, "update.download_failed", L"The update could not be downloaded: {error}", L"Actualizarea nu a putut fi descărcată: {error}")
// at start: the launcher's folder is longer than an update fits in (update/LimiteCai.h). {n, plural, ...}: see I18n.h
X(UpdatePathTooLong,   "update.path_too_long", L"This folder's path is too long ({n, plural, one {# character} other {# characters}}): updates cannot be installed here, and saving may fail. Move Aero Game Launcher to a folder with a shorter path (at most {max, plural, one {# character} other {# characters}}).",
                                               L"Calea acestui dosar este prea lungă ({n, plural, one {# caracter} few {# caractere} other {# de caractere}}): actualizările nu se pot instala aici, iar salvarea poate eșua. Mutați Aero Game Launcher într-un dosar cu o cale mai scurtă (cel mult {max, plural, one {# caracter} few {# caractere} other {# de caractere}}).")

// updates: the settings
X(Updates,             "update.setting",       L"Updates", L"Actualizări")
X(UpdatesAutomatic,    "update.mode_auto",     L"Automatic", L"Automat")
X(UpdatesNotifyOnly,   "update.mode_notify",   L"Notify me only", L"Doar notificare")
X(UpdatesOff,          "update.mode_off",      L"Off", L"Oprit")
X(CheckForUpdates,     "update.check",         L"Check for updates", L"Căutare actualizări")
X(InstallFromFile,     "update.from_file",     L"Install update from file", L"Instalare actualizare din fișier")
X(UpdateFileFilter,    "update.file_filter",   L"Aero Game Launcher updates (*.agupdate)", L"Actualizări Aero Game Launcher (*.agupdate)")
X(Channel,             "update.channel",       L"Channel", L"Canal")
X(ChannelStable,       "channel.stable",       L"Stable", L"Stabil")
X(ChannelBeta,         "channel.beta",         L"Beta", L"Beta")
X(ChannelAlpha,        "channel.alpha",        L"Alpha", L"Alpha")

// graphics mode
X(GraphicsMode,        "gfx.mode",             L"Graphics mode", L"Mod grafic")
X(GfxClassic,          "gfx.classic",          L"Aero Classic", L"Aero Classic")
X(GfxClassicHint,      "gfx.classic_hint",     L"light", L"ușor")
X(GfxModern,           "gfx.modern",           L"Aero Modern", L"Aero Modern")
X(GfxModernHint,       "gfx.modern_hint",      L"full effects", L"efecte complete")
X(GfxAuto,             "gfx.auto",             L"Auto", L"Auto")
X(GfxAutoHint,         "gfx.auto_hint",        L"chosen for your video card", L"ales după placa ta video")
X(GfxAutoNow,          "gfx.auto_now",         L"Auto: {mode}", L"Auto: {mode}")
X(GfxModernNeeds,      "gfx.modern_needs",     L"needs Direct3D 11 (feature level 11_0)", L"cere Direct3D 11 (nivelul 11_0)")
X(GfxEngine,           "gfx.engine",           L"The launcher draws with", L"Launcherul desenează cu")
X(GfxDirectX,          "gfx.directx",          L"DirectX", L"DirectX")
X(GfxDirectXUnknown,   "gfx.directx_unknown",  L"could not be read", L"nu s-a putut citi")
X(GfxCard,             "gfx.card",             L"Video card", L"Placa video")

// the architecture badge (the English text is exe_probe.py's kind)
X(Badge16,             "badge.16bit",          L"16-bit", L"16 biți")
X(Badge32,             "badge.32bit",          L"32-bit", L"32 de biți")
X(Badge64,             "badge.64bit",          L"64-bit", L"64 de biți")
X(BadgeArm64,          "badge.arm64",          L"ARM64", L"ARM64")
X(BadgeNetAnyCpu,      "badge.net_anycpu",     L".NET (AnyCPU)", L".NET (orice procesor)")
X(BadgeNet32Preferred, "badge.net_32pref",     L".NET (32-bit preferred)", L".NET (preferă 32 de biți)")
X(BadgeMsDos,          "badge.msdos",          L"MS-DOS", L"MS-DOS")
X(BadgeOther,          "badge.other",          L"Other", L"Altul")

// the library
X(Library,             "library.title",        L"Library", L"Bibliotecă")
X(Play,                "library.play",         L"Play", L"Joacă")
// a box to tick on the chosen game's row: for one that does not start by itself. {store} = "Steam" or "Epic Games"
X(PlayThrough,         "library.play_through", L"Play through {store}", L"Pornește prin {store}")
X(AddFolder,           "library.add_folder",  L"Add a folder…", L"Adaugă un dosar…")
X(AddFolderTitle,      "library.add_folder_title", L"Choose a folder with games", L"Alege un dosar cu jocuri")
X(LibraryEmpty,        "library.empty",        L"No games yet. Add a folder with games.", L"Încă niciun joc. Adaugă un dosar cu jocuri.")
X(LibraryCount,        "library.count",        L"Games: {n}", L"Jocuri: {n}")
X(LibraryScanning,     "library.scanning",     L"Looking for games… {where} · {n, plural, one {# folder} other {# folders}}",
                                               L"Se caută jocuri… {where} · {n, plural, one {# dosar} few {# dosare} other {# de dosare}}")
X(LibraryStop,         "library.stop",         L"Stop", L"Oprire")
X(LibraryStopped,      "library.stopped",      L"Search stopped: {n, plural, one {# game} other {# games}} found so far.",
                                               L"Căutare oprită: {n, plural, one {# joc găsit} few {# jocuri găsite} other {# de jocuri găsite}} până acum.")
// the safety limit of a drive (app/Biblioteca.h, maxDosare): the rest of it was not searched
X(LibraryScanLimit,    "library.scan_limit",   L"The search reached its folder limit on {drives}. If a game is missing, add its folder in Settings.",
                                               L"Căutarea a ajuns la limita de dosare pe {drives}. Dacă lipsește un joc, adăugați dosarul lui din Setări.")
// the same limit in a folder the person added: that one is in Settings already, the game's own folder is what helps
X(LibraryScanLimitFolder, "library.scan_limit_folder", L"The folder limit was reached in {folder}. If a game is missing, add its own folder too.",
                                               L"Limita de dosare a fost atinsă în {folder}. Dacă lipsește un joc, adăugați și dosarul lui.")
X(LibraryFolders,      "library.folders",     L"Library folders", L"Dosarele bibliotecii")
X(Remove,              "common.remove",        L"Remove", L"Elimină")
X(PlayFailed,          "library.play_failed",  L"Windows could not start {name}: {error}", L"Windows nu a putut porni {name}: {error}")

// the version card
X(VersionCard,         "card.title",           L"Version card", L"Fișa versiunii")
X(MatchesOfficial,     "card.matches",         L"Matches the official release", L"Se potrivește cu versiunea oficială")
X(NotMatchesOfficial,  "card.not_matches",     L"Does not match the official release", L"Nu se potrivește cu versiunea oficială")
X(Owner,               "card.owner",           L"Author", L"Autor")
X(Supported,           "card.supported",       L"supported", L"acceptat")
// the 32-bit build started on a 64-bit Windows: the installer refuses it, so the card must not say "supported"
X(X86OnX64,            "about.x86_on_x64",     L"32-bit build on 64-bit Windows: not supported. Use the 64-bit version.",
                                               L"Versiune pe 32 de biți pe Windows pe 64 de biți: nu este acceptată. Folosiți versiunea pe 64 de biți.")
X(Unofficial,          "card.unofficial",      L"unofficial", L"neoficial")
X(UnofficialBuild,     "card.unofficial_build", L"unofficial build", L"build neoficial")
X(FullVersion,         "card.full_version",    L"Full version", L"Versiunea completă")
X(Computing,           "card.computing",       L"computing…", L"se calculează…")
X(CompatModeOn,        "card.compat_mode",     L"compatibility mode is on (not needed)", L"modul de compatibilitate e pornit (nu e nevoie de el)")
X(OwnerName,           "card.owner_name",      L"Chronarch", L"Chronarch")
X(LinkSite,            "card.link_site",       L"Website", L"Site")
X(LinkCode,            "card.link_code",       L"Source code", L"Codul sursă")
X(LinkLicense,         "card.link_license",    L"License (GPL-3.0)", L"Licența (GPL-3.0)")
X(Copied,              "common.copied",        L"Copied.", L"Copiat.")
// the last online update check, on the version card (update/UltimaVerificare.h)
X(LastCheck,           "card.last_check",      L"Last online update check", L"Ultima verificare online a update-urilor")
X(LastCheckNone,       "card.last_check_none", L"No online check yet.", L"Nicio verificare online până acum.")
X(LastCheckTime,       "card.last_check_time", L"Time", L"Ora")
X(LastCheckResult,     "card.last_check_result", L"Result", L"Rezultat")
X(LastCheckStep,       "card.last_check_step", L"Stopped at", L"S-a oprit la")
X(LastCheckNote,       "card.last_check_note", L"Kept only on this PC, in update_check.json in the launcher's data folder, and replaced at every check. Nothing in it is sent anywhere.",
                                               L"Stă doar pe acest PC, în update_check.json din dosarul de date al launcherului, și se înlocuiește la fiecare verificare. Nimic din el nu se trimite nicăieri.")
X(Delete,              "common.delete",        L"Delete", L"Șterge")
X(CheckUpToDate,       "card.check_up_to_date", L"Up to date", L"La zi")
X(CheckAvailable,      "card.check_available", L"A newer version is available", L"Există o versiune mai nouă")
X(CheckDownloaded,     "card.check_downloaded", L"Downloaded and verified", L"Descărcat și verificat")
X(CheckNoConnection,   "card.check_no_connection", L"The update server could not be reached", L"Serverul de update-uri nu a putut fi contactat")
X(CheckNoSecure,       "card.check_no_secure", L"No secure connection (TLS 1.2)", L"Fără conexiune sigură (TLS 1.2)")
X(CheckDamaged,        "card.check_damaged",   L"The download was damaged and was deleted", L"Descărcarea era deteriorată și a fost ștearsă")
X(CheckRefused,        "card.check_refused",   L"The package does not fit this launcher", L"Pachetul nu se potrivește cu acest launcher")
X(CheckDiskError,      "card.check_disk_error", L"The download could not be saved", L"Descărcarea nu a putut fi salvată")
// Windows 7 only: the version card's help for updates over the internet. Only links to
// Microsoft's own pages (app/Legaturi.h); nothing of Microsoft's is hosted by us.
X(Win7HelpTitle,       "card.win7_title",      L"Windows 7: updates over the internet", L"Windows 7: actualizările prin internet")
X(Win7Help,            "card.win7_help",
  L"Updates over the internet need the TLS 1.2 support in WinHTTP, which comes with Microsoft's update KB3140245. On a Windows 7 updated after 2016 it is usually already there, even if the KB is not in the list (winhttp.dll 6.1.7601.23375 or newer). The PC's date and time must be right. If it can't be done, Install update from file always works. From Microsoft: [the KB3140245 article](https://support.microsoft.com/kb/3140245) and the [Microsoft Update Catalog](https://www.catalog.update.microsoft.com/Search.aspx?q=KB3140245). The launcher needs no other updates and no Visual C++, .NET or DirectX package.",
  L"Actualizările prin internet au nevoie de suportul TLS 1.2 din WinHTTP, adus de actualizarea Microsoft KB3140245. Pe un Windows 7 actualizat după 2016 este de obicei deja inclus, chiar dacă KB-ul nu apare în listă (winhttp.dll 6.1.7601.23375 sau mai nou). Data și ora PC-ului trebuie să fie corecte. Dacă nu se poate, Instalare actualizare din fișier merge întotdeauna. De la Microsoft: [articolul KB3140245](https://support.microsoft.com/kb/3140245) și [Microsoft Update Catalog](https://www.catalog.update.microsoft.com/Search.aspx?q=KB3140245). Aero Game Launcher nu cere alte actualizări și nici Visual C++, .NET sau DirectX.")

// "About the project". Nothing personal of the author's is in the launcher, in any language (AeroTests looks through all its texts): that is on the site, on the
// author's own page, and the launcher links there. **bold** and [link](#/page) are drawn; the link opens the site's page in the browser, in the launcher's language.
X(AboutWhoTitle,       "about.who_title",      L"About the project", L"Despre proiect")
X(AboutWho1,           "about.who_1",
  L"One launcher for games on new PCs and old ones. Windows 7 gets the same care as Windows 11.",
  L"Un singur launcher pentru jocurile de pe PC-uri noi și vechi. Windows 7 primește aceeași atenție ca Windows 11.")
X(AboutWho2,           "about.who_2",
  L"The project is vibe-coded: the decisions and the testing belong to the author; the code is written by AI assistants. More on the site: [About the author](#/about) and [The story](#/story).",
  L"Proiectul e „vibe-coded”: deciziile și testele sunt ale autorului, iar codul îl scriu asistenți AI. Mai multe, pe site: [Despre autor](#/about) și [Povestea](#/story).")
X(AboutWho3,           "about.who_3",
  L"The launcher is free and stays free. No ads, no account, no telemetry.",
  L"Launcherul e gratuit și rămâne gratuit. Fără reclame, fără cont, fără telemetrie.")

// the installer
X(SetupInstall,        "setup.install",        L"Install", L"Instalare")
X(SetupInstallHint,    "setup.install_hint",   L"For this Windows user, in {path}. No administrator rights needed.",
                                               L"Pentru acest utilizator Windows, în {path}. Fără drepturi de administrator.")
X(SetupPortable,       "setup.portable",       L"Portable", L"Portabil")
X(SetupPortableHint,   "setup.portable_hint",  L"This copy keeps its settings in its own folder.",
                                               L"Această copie își păstrează setările în propriul dosar.")
X(SetupUnpack,         "setup.unpack",         L"Unpack", L"Despachetare")
X(SetupWorkingInstall, "setup.working_install", L"Installing {label}…", L"Se instalează {label}…")
X(SetupWorkingUnpack,  "setup.working_unpack", L"Unpacking {label}…", L"Se despachetează {label}…")
X(SetupNewerInstalled, "setup.newer_installed", L"A newer version is installed ({installed}). Install the older {label} over it?",
                                               L"Este instalată o versiune mai nouă ({installed}). Doriți să instalați peste ea versiunea mai veche {label}?")
X(SetupDone,           "setup.done",           L"Installed: {label}", L"Instalat: {label}")
X(SetupUnpacked,       "setup.unpacked",       L"Unpacked: {label}", L"Despachetat: {label}")
X(SetupTitle,          "setup.title",          L"Install {label}", L"Instalare {label}")
X(SetupChooseFolder,   "setup.choose_folder",  L"Choose where to put the portable launcher", L"Alegeți dosarul pentru copia portabilă")
X(SetupPortableOverInstalled, "setup.portable_over_installed", L"This folder holds an installed Aero Game Launcher. Choose another folder for the portable copy.",
                                               L"În acest dosar este instalat Aero Game Launcher. Alegeți alt dosar pentru copia portabilă.")
X(SetupRunning,        "setup.running",        L"Aero Game Launcher is open. Close it, then try again.",
                                               L"Aero Game Launcher este deschis. Închideți-l, apoi încercați din nou.")
// Retry / Cancel: a repair stopped by a file that another program holds
X(SetupFileInUse,      "setup.file_in_use",    L"{file} is in use. Close the programs that use it or restart Windows, then try again.",
                                               L"Fișierul {file} este folosit de alt program. Închideți programele care îl folosesc sau reporniți Windows, apoi încercați din nou.")
X(SetupNoPackage,      "setup.no_package",     L"This installer is incomplete: it has no package inside. Download it again.",
                                               L"Acest program de instalare este incomplet: nu conține pachetul. Descărcați-l din nou.")
X(SetupDamaged,        "setup.damaged",        L"This installer is damaged. Download it again.", L"Acest program de instalare este deteriorat. Descărcați-l din nou.")
X(SetupFailed,         "setup.failed",         L"{label} could not be installed: {error}", L"{label} nu a putut fi instalat: {error}")
X(SetupNotRegistered,  "setup.not_registered", L"{label} is installed, but Windows could not be told about it ({error}): .agupdate files will not open with a double click.",
                                               L"{label} este instalat, dar Windows nu a putut fi anunțat ({error}): fișierele .agupdate nu se vor deschide cu dublu clic.")

// the uninstaller (AeroUpdater --uninstall, from "Apps & features"): the library and the settings stay
X(UninstallAsk,        "uninstall.ask",        L"Uninstall Aero Game Launcher? Your library and settings stay in {path}.",
                                               L"Dezinstalați Aero Game Launcher? Biblioteca și setările rămân în {path}.")
X(UninstallPortable,   "uninstall.portable",   L"This is a portable copy and cannot be uninstalled. To remove it, delete its folder: {path}",
                                               L"Aceasta este o copie portabilă și nu se poate dezinstala. Pentru a o elimina, ștergeți dosarul: {path}")
X(UninstallDone,       "uninstall.done",       L"Aero Game Launcher was uninstalled. Your library and settings are still in {path}.",
                                               L"Aero Game Launcher a fost dezinstalat. Biblioteca și setările sunt în continuare în {path}.")
X(UninstallFailed,     "uninstall.failed",     L"Aero Game Launcher could not be fully uninstalled: {error}",
                                               L"Aero Game Launcher nu a putut fi dezinstalat complet: {error}")

// the .agupdate file type, as Explorer names it (written by the installer, in the language it runs in)
X(FileTypeUpdate,      "file.type_update",     L"Aero Game Launcher update", L"Actualizare Aero Game Launcher")

// what stops the launcher before its window works (a message box; the language: --lang, else the Windows display language).
// The details in {error} / {log} are Windows' own words and the engine's technical log (for a bug report), as they come.
X(ArgsNeedsValue,      "args.needs_value",     L"{option} needs a value.", L"{option} are nevoie de o valoare.")
X(ArgsTwice,           "args.twice",           L"{option} is given twice.", L"{option} e dat de două ori.")
X(ArgsDpi,             "args.dpi",             L"--dpi takes 100, 125, 150 or 200.", L"--dpi primește 100, 125, 150 sau 200.")
X(ArgsDummyGame,       "args.dummy_game",      L"--dummy-game takes a number of seconds (1-3600).", L"--dummy-game primește un număr de secunde (1-3600).")
X(ArgsUnknown,         "args.unknown",         L"Unknown option: {option}", L"Opțiune necunoscută: {option}")
X(ArgsOneFile,         "args.one_file",        L"Only one file can be opened at a time.", L"Se poate deschide un singur fișier odată.")
X(ArgsSelftestOnly,    "args.selftest_only",   L"This option works only with --selftest.", L"Opțiunea asta merge doar cu --selftest.")
X(ArgsSelftestNoFile,  "args.selftest_no_file", L"--selftest does not open files.", L"--selftest nu deschide fișiere.")
X(ArgsLang,            "args.lang",            L"--lang takes a language the launcher has: {list}", L"--lang primește o limbă pe care launcherul o are: {list}")
X(ArgsOnly,            "args.only",            L"--only takes one of the selftest's groups: {list}", L"--only primește unul din grupurile testului automat: {list}")
X(ArgsOnlyWith,        "args.only_with",       L"{option} works only together with {other}.", L"{option} merge doar împreună cu {other}.")
X(ArgsNotWith,         "args.not_with",        L"{option} cannot be used together with {other}.", L"{option} nu se poate folosi împreună cu {other}.")
X(ArgsOneOf,           "args.one_of",          L"{option} takes one of these: {list}", L"{option} primește una dintre acestea: {list}")
X(StartNoOwnFile,      "start.no_own_file",    L"Aero Game Launcher cannot start: it cannot find its own file.",
                                               L"Aero Game Launcher nu poate porni: nu-și găsește propriul fișier.")
X(StartNoLocalAppData, "start.no_local_appdata", L"Aero Game Launcher cannot start: Windows did not say where the Local AppData folder is.",
                                               L"Aero Game Launcher nu poate porni: Windows nu a spus unde e dosarul Local AppData.")
X(StartNoDataFolder,   "start.no_data_folder", L"Aero Game Launcher cannot start: its data folder {path} could not be created ({error}).",
                                               L"Aero Game Launcher nu poate porni: dosarul lui de date, {path}, nu a putut fi creat ({error}).")
X(StartNoText,         "start.no_text",        L"The text engine (DirectWrite) could not start: {error}", L"Motorul de text (DirectWrite) nu a putut porni: {error}")
X(StartNoWindow,       "start.no_window",      L"The window could not be created: {error}", L"Fereastra nu a putut fi creată: {error}")
X(StartNoEngine,       "start.no_engine",      L"No graphics engine could start (Direct3D 11, Direct3D 9 and software drawing were all tried).\n{log}",
                                               L"Niciun motor grafic nu a putut porni (au fost încercate toate: Direct3D 11, Direct3D 9 și desenul software).\n{log}")
