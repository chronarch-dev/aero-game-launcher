// Aero Game Launcher - the updater (AeroUpdater.exe): installs a verified .agupdate package while the launcher is closed and puts
// the previous version back if anything fails (the transaction: update/Tranzactie).
//
// The launcher copies this file into <data>\update\ (the copy in the program folder is one of the files being replaced), starts
// it and closes:
//   AeroUpdater.exe --install <package.agupdate> --root <program folder> --data <data folder> --wait <launcher pid> [--portable]
//   AeroUpdater.exe --resume --root <...> --data <...> --wait <pid> [--portable] [--open <file>]   (an update a power cut left unfinished;
//   the file goes back to the launcher, which was asked to open it)
// The UpdateTest build alone also takes --update-feed http://127.0.0.1:<port>/... and passes it to the launcher it restarts.
// It waits for the launcher to exit, verifies the package again (signature, product, architecture, newer than what is installed),
// installs it, writes <data>\update\result.json for the launcher, and starts the launcher again (with --after-update when that file
// could not be written, so that the launcher does not send an unfinished update straight back here). Meanwhile the installer's small
// window says what is being installed (setup/Ferestre.h). No question, no registry (not even when installed: the paths do not change, and
// the version Windows shows is written by the launcher, app::ImprospateazaIntrarea), and it writes only in the two folders it was given.
//
// It is also the uninstaller of an installed launcher ("Apps & features" runs the command the installer wrote, app/Integrare.h):
//   AeroUpdater.exe --uninstall --root <program folder> --data <data folder>
// From the program folder it copies itself into <data>\update\ and starts the copy (the program folder is about to be emptied).
// The copy asks first, waits until the launcher is closed, removes the association and the Start menu shortcut, the program's files
// (update/Instalator.h) and, once they are gone, the uninstall entry (HKEY_CURRENT_USER only). The library and the settings stay.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "../../setup/Ferestre.h"
#include "app/Integrare.h"
#include "app/Locuri.h"
#include "app/Setari.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Reg.h"
#include "common/WindowsVersion.h"
#include "update/AgUpdate.h"
#include "update/Instalator.h"
#include "update/Lacat.h"
#include "update/PublicKey.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace {

struct Argumente {
    bool instaleaza = false, reia = false, dezinstaleaza = false, portabil = false;
    std::wstring pachet, radacina, date;
    std::wstring deschide;  // --open: the file the launcher was asked to open, handed back to the one that is started
    std::wstring feedTest;  // UpdateTest only: --update-feed, handed back to the launcher it restarts
    DWORD pid = 0;
};

bool Citeste(Argumente& a) {
    int n = 0;
    LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!v) return false;
    bool ok = true;
    for (int i = 1; ok && i < n; ++i) {
        const std::wstring x = v[i];
        auto urmator = [&](std::wstring& out) {
            if (i + 1 >= n) return false;
            out = v[++i];
            return !out.empty();
        };
        std::wstring pid;
        if (x == L"--install") {
            ok = !a.instaleaza && urmator(a.pachet);
            a.instaleaza = true;
        } else if (x == L"--resume") {
            ok = !a.reia;
            a.reia = true;
        } else if (x == L"--uninstall") {
            ok = !a.dezinstaleaza;
            a.dezinstaleaza = true;
        } else if (x == L"--root") {
            ok = a.radacina.empty() && urmator(a.radacina);
        } else if (x == L"--data") {
            ok = a.date.empty() && urmator(a.date);
        } else if (x == L"--wait") {
            ok = a.pid == 0 && urmator(pid);
            wchar_t* sf = nullptr;
            const unsigned long p = ok ? wcstoul(pid.c_str(), &sf, 10) : 0;
            ok = ok && sf && *sf == 0 && p != 0;
            a.pid = static_cast<DWORD>(p);
        } else if (x == L"--portable") {
            ok = !a.portabil;
            a.portabil = true;
        } else if (x == L"--open") {
            ok = a.deschide.empty() && urmator(a.deschide);
#if defined(AERO_UPDATE_TEST)
        } else if (x == L"--update-feed") {
            // only the local test feed; the restarted launcher checks it again (Aplicatie::FeedLocal). Official builds: unknown.
            ok = a.feedTest.empty() && urmator(a.feedTest) && a.feedTest.rfind(L"http://127.0.0.1:", 0) == 0;
#endif
        } else {
            ok = false;  // unknown: do nothing rather than guess
        }
    }
    LocalFree(v);
    a.radacina = aero::fs::CaleCompleta(a.radacina);
    a.date = aero::fs::CaleCompleta(a.date);
    const int moduri = (a.instaleaza ? 1 : 0) + (a.reia ? 1 : 0) + (a.dezinstaleaza ? 1 : 0);
    if (a.dezinstaleaza && (a.pid || a.portabil || !a.feedTest.empty())) ok = false;  // the uninstaller waits for nobody, is never portable
    if (!a.deschide.empty() && !a.reia) ok = false;  // only a launcher that found an unfinished update hands its file over
    return ok && moduri == 1 && !a.radacina.empty() && !a.date.empty();
}

bool AcelasiFisier(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()), b.c_str(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

int Mesaj(const std::wstring& text, UINT fel) { return MessageBoxW(nullptr, text.c_str(), aero::i18n::T(aero::i18n::Text::AppName), fel); }

// the language the person chose in the launcher (its settings are only read here), else the one Windows shows
void PuneLimba(const std::wstring& date) {
    aero::i18n::Limba l = aero::i18n::DinSistem(), aleasa = l;
    std::vector<std::uint8_t> b;
    std::string e;
    if (aero::fs::CitesteFisier(date + L"\\settings.json", b, 16u << 20, &e)) {
        const std::string cod = aero::app::DinJson(std::string_view(reinterpret_cast<const char*>(b.data()), b.size())).limba;
        if (!cod.empty() && aero::i18n::DinCod(cod, aleasa)) l = aleasa;
    }
    aero::i18n::Seteaza(l);
}

// --uninstall (see the top of this file)
int Dezinstaleaza(const Argumente& a) {
    using aero::i18n::F;
    using aero::i18n::T;
    using aero::i18n::Text;
    const aero::update::Loc l{a.radacina, a.date};
    aero::i18n::Seteaza(aero::i18n::DinSistem());
    // a portable launcher has no uninstall entry: deleting its folder is enough (and its folder may hold the person's files)
    if (GetFileAttributesW((l.radacina + L"\\portable.flag").c_str()) != INVALID_FILE_ATTRIBUTES) {
        Mesaj(F(Text::UninstallPortable, {{L"path", l.radacina}}), MB_ICONINFORMATION | MB_OK);
        return 3;
    }
    if (!aero::fs::PermiteDosar(l.radacina) || !aero::fs::PermiteDosar(l.date)) {
        Mesaj(F(Text::UninstallFailed, {{L"error", T(Text::WhyPathTooLong)}}), MB_ICONWARNING | MB_OK);
        return 2;
    }
    PuneLimba(l.date);

    std::wstring eu(32768, L'\0');
    eu.resize(GetModuleFileNameW(nullptr, eu.data(), static_cast<DWORD>(eu.size())));
    const std::wstring copie = aero::update::ExeUpdater(l), semn = aero::app::NumeDezinstalare(l.date);
    if (!AcelasiFisier(aero::fs::CaleCompleta(eu), copie)) {
        // the copy may be running already: an update is being installed, or another uninstall waits for an answer. It could not be written over
        while (aero::update::SeLucreaza(l) || aero::app::ExistaSemn(semn))
            if (Mesaj(T(Text::UpdateInProgress), MB_ICONINFORMATION | MB_RETRYCANCEL) != IDRETRY) return 1;
        std::vector<std::uint8_t> b;
        std::string e;
        std::wstring linie = aero::update::Argument(copie) + L" --uninstall --root " + aero::update::Argument(l.radacina) + L" --data " +
                             aero::update::Argument(l.date);
        std::wstring deCe;
        const std::wstring dosar = aero::update::DosarUpdate(l);
        if (!aero::fs::CitesteFisier(eu, b, 64u << 20, &e) || !aero::fs::CreeazaDosare(dosar, &e) || !aero::fs::ScrieFisier(copie, b.data(), b.size(), &e)) deCe = aero::i18n::DeCe(e);
        else if (aero::update::PornesteProgram(copie, linie, dosar, &deCe)) return 0;
        Mesaj(F(Text::UninstallFailed, {{L"error", deCe}}), MB_ICONWARNING | MB_OK);
        return 2;
    }

    const aero::app::Semn eu2(semn);
    if (Mesaj(F(Text::UninstallAsk, {{L"path", l.date}}), MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) != IDYES) return 1;
    const auto DinNou = [](const std::wstring& text) { return Mesaj(text, MB_ICONINFORMATION | MB_RETRYCANCEL) == IDRETRY; };
    std::wstring eroare;
    aero::update::PasiDezinstalare p;  // in what order: update/Instalator.h
    p.ocupat = [&] { return DinNou(T(Text::UpdateInProgress)); };
    p.deschis = [&] { return DinNou(T(Text::SetupRunning)); };
    // a launcher started meanwhile shows its message: the exe it holds goes when it is closed. Any other program that holds a file: which file it is
    p.tinut = [&](const std::string& tinut) {
        std::wstring fisier = aero::json::Utf16(tinut);
        for (wchar_t& c : fisier)
            if (c == L'/') c = L'\\';
        return DinNou(aero::app::SeFoloseste(l.date) ? std::wstring(T(Text::SetupRunning)) : F(Text::SetupFileInUse, {{L"file", fisier}}));
    };
    p.legaturi = [] {
        aero::reg::SeteazaPortabil(false);
        aero::app::StergeAsocierea();
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        aero::app::StergeScurtatura();
        if (SUCCEEDED(com)) CoUninitialize();
    };
    p.intrare = [&] { return aero::app::Dezinregistreaza(&eroare); };
    const auto r = aero::update::DezinstaleazaTot(l, aero::update::CheiaDeIncredere(), p);
    if (!r) return 1;
    if (r->fisiere.ok && r->intrare) {
        Mesaj(F(Text::UninstallDone, {{L"path", l.date}}), MB_ICONINFORMATION | MB_OK);
        return 0;
    }
    Mesaj(F(Text::UninstallFailed, {{L"error", r->intrare ? aero::i18n::DeCe(r->fisiere.detaliu) : eroare}}), MB_ICONWARNING | MB_OK);
    return 2;
}

// `rezultat` = result.json is there for it (or there was nothing to say); false: it must not start the updater again right away. Returns why it did
// not start; empty = it did
std::wstring PornesteLauncher(const Argumente& a, bool rezultat) {
    const std::wstring exe = a.radacina + L"\\" AERO_EXE;
    std::wstring linie = aero::update::Argument(exe);
    if (a.portabil) linie += L" --portable";
    if (!rezultat) linie += L" --after-update";
    if (!a.deschide.empty()) linie += L" " + aero::update::Argument(a.deschide);
#if defined(AERO_UPDATE_TEST)
    if (!a.feedTest.empty()) linie += L" --update-feed " + aero::update::Argument(a.feedTest);
#endif
    std::wstring deCe;
    aero::update::PornesteProgram(exe, std::move(linie), a.radacina, &deCe);
    return deCe;
}

// --install, --resume: the work, then the launcher (`nuPorneste` = why it did not start). 4 = the launcher did not close: nothing was changed, and nothing
// is started
int Instaleaza(const Argumente& a, const aero::update::Loc& l, std::wstring& nuPorneste) {
    bool rezultat = true;
    {
        // taken before the wait, so that a launcher started meanwhile already sees that somebody works here (update/Lacat.h), and let go
        // before the launcher is started again. Held by another one: Lucreaza waits for it
        const aero::update::Lacat lacat(l, 0);

        // the launcher must be gone: its files are about to be replaced
        if (a.pid) {
            if (const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, a.pid)) {
                const DWORD w = WaitForSingleObject(h, aero::update::kAsteptareLauncher);
                CloseHandle(h);
                if (w != WAIT_OBJECT_0) {
                    aero::update::RezultatUpdater ocupat;
                    ocupat.problema = "busy";
                    ocupat.sursa = a.reia ? "" : aero::update::SursaPachetului(l, a.pachet);
                    ocupat.detaliu = "the launcher did not close in " + std::to_string(aero::update::kAsteptareLauncher / 1000) + " s: nothing was changed";
                    std::string e;
                    aero::update::Anunta(l, ocupat, &e);
                    return 4;
                }
            }
        }

        // what is tested in AeroTests: an unfinished update first, then the package (none with --resume); update/Updater.h
        aero::update::RezultatUpdater r;
        std::string e;
        const bool deSpus = aero::update::Lucreaza(l, a.reia ? std::wstring() : a.pachet, aero::json::Utf8(aero::build::Arch()).c_str(),
                                                   aero::update::CheiaDeIncredere(), r);
        rezultat = !deSpus || aero::update::Anunta(l, r, &e);
    }
    nuPorneste = PornesteLauncher(a, rezultat);
    return 0;
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE instanta, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int) {
    // The Windows check is the very first thing (blocked -> the message and ExitProcess(1) inside)
    (void)aero::os::VerificaLaPornire();
    aero::reg::SeteazaPortabil(true);  // installing and resuming never need the registry (the uninstaller turns it on for itself)
    aero::fs::Rabdare(2000);           // an antivirus that looks at a file it has just written must not undo the whole update

    Argumente a;
    if (!Citeste(a)) return 3;  // started by hand, or a launcher of another version: nothing is touched
    if (a.dezinstaleaza) return Dezinstaleaza(a);
    const aero::update::Loc l{a.radacina, a.date};
    // the data folder first: the result goes there (Citeste has refused a path that is not usable, so this only keeps the answer if it changes)
    const bool date = aero::fs::PermiteDosar(l.date);
    if (!aero::fs::PermiteDosar(l.radacina) || !date) {
        aero::update::RezultatUpdater lung;
        lung.problema = "not_installed";
        lung.sursa = a.reia ? "" : aero::update::SursaPachetului(l, a.pachet);
        lung.detaliu = "path too long";
        std::string e;
        aero::update::Anunta(l, lung, &e);
        return 3;
    }

    // the window stays until the launcher has been started: from the button to the new version something is always on the screen
    PuneLimba(l.date);
    const std::wstring eticheta = aero::json::Utf16(aero::update::EtichetaDeInstalat(l, a.reia ? std::wstring() : a.pachet, aero::update::CheiaDeIncredere()));
    int cod = 0;
    std::wstring nuPorneste;
    const std::wstring nume = aero::i18n::T(aero::i18n::Text::AppName);
    aero::setup::CuFereastraDeLucru(instanta, aero::i18n::F(aero::i18n::Text::UpdateInstalling, {{L"label", eticheta.empty() ? nume : eticheta}}), SW_SHOW,
                                    [&] { cod = Instaleaza(a, l, nuPorneste); });
    // the launcher that would have said how it went is not there: the window that said "Installing" does not just disappear
    if (!nuPorneste.empty()) Mesaj(aero::i18n::F(aero::i18n::Text::PlayFailed, {{L"name", nume}, {L"error", nuPorneste}}), MB_ICONWARNING | MB_OK);
    return cod;
}
