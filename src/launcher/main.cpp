// Aero Game Launcher - the launcher's entry point: the Windows check, the command line, the data folder, one launcher per data
// folder, then the window (Aplicatie), the selftest (Selftest, which drives the same window and exits), the requirements tool
// (RulareCerinte) or the launcher that tool measures (Scenariu).
#include <windows.h>

#include <cstdint>
#include <string>

#include "app/Argumente.h"
#include "app/DirectXAparte.h"
#include "app/Locuri.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "common/WindowsVersion.h"
#include "launcher/Aplicatie.h"
#include "launcher/Pornire.h"
#include "launcher/RulareCerinte.h"
#include "launcher/Scenariu.h"
#include "launcher/Selftest.h"
#include "update/Lacat.h"

namespace {

using aero::launcher::kClasa;
using aero::launcher::kCopiereFisier;
using aero::launcher::kMesajArata;
using aero::launcher::kProprietate;

struct Cautare {
    std::uint32_t cheie;
    HWND gasit;
};

BOOL CALLBACK CautaFereastra(HWND h, LPARAM l) {
    auto* c = reinterpret_cast<Cautare*>(l);
    wchar_t clasa[64] = {};
    if (GetClassNameW(h, clasa, 64) && lstrcmpW(clasa, kClasa) == 0 &&
        reinterpret_cast<ULONG_PTR>(GetPropW(h, kProprietate)) == static_cast<ULONG_PTR>(c->cheie)) {
        c->gasit = h;
        return FALSE;
    }
    return TRUE;
}

constexpr DWORD kRaspuns = 2000, kAsteptarePrimul = 15000;

// a second start: the first launcher comes to the front and gets the file this one was given. false = it has no window, or did not answer
bool TrimiteLaPrimul(std::uint32_t cheie, const std::wstring& fisier) {
    Cautare c{cheie, nullptr};
    EnumWindows(&CautaFereastra, reinterpret_cast<LPARAM>(&c));
    if (!c.gasit) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(c.gasit, &pid);
    if (pid) AllowSetForegroundWindow(pid);
    DWORD_PTR r = 0;
    if (!fisier.empty()) {  // only taken over here; it is opened after the answer, however long that lasts
        COPYDATASTRUCT cd{};
        cd.dwData = kCopiereFisier;
        cd.cbData = static_cast<DWORD>((fisier.size() + 1) * sizeof(wchar_t));
        cd.lpData = const_cast<wchar_t*>(fisier.c_str());
        if (!SendMessageTimeoutW(c.gasit, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cd), SMTO_ABORTIFHUNG, kRaspuns, &r) || r != TRUE) return false;
    }
    return SendMessageTimeoutW(c.gasit, kMesajArata, 0, 0, SMTO_ABORTIFHUNG, kRaspuns, &r) != 0 || !fisier.empty();  // it has the file: never sent twice
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int) {
    // The Windows check is the very first thing, before any window, Direct3D, file, network or library.
    // Blocked (Windows 7 without SP1 included) -> the message and ExitProcess(1) inside.
    const aero::os::Decizie windows = aero::os::VerificaLaPornire();

    // the language of the messages below (before the settings can be read): the Windows display language, then --lang;
    // Aplicatie::Porneste sets the final one (--lang, else the one chosen in Settings, else Windows')
    aero::i18n::Seteaza(aero::i18n::DinSistem());
    aero::app::Argumente a;
    std::wstring eroare;
    const std::vector<std::wstring> argumente = aero::app::ArgumenteProces();
    if (!aero::app::Citeste(argumente, a, &eroare)) {
        // the selftest never waits for a click: 2 = "the test could not start", and no report: a run
        // without one never counts as OK
        for (const std::wstring& x : argumente)
            if (x == L"--selftest" || x == L"--scenario") return 2;
        MessageBoxW(nullptr, eroare.c_str(), aero::i18n::T(aero::i18n::Text::AppName), MB_ICONERROR | MB_OK);
        return 2;
    }
    // the version card's question about DirectX, asked in a process apart: no window, no data folder, no file; the answer is the exit code
    if (a.directx) return aero::app::RaspundeDirectX(*a.directx, windows.build >= 10240);
    // the selftest's "game" (perf.locked): an empty window for N seconds; no data folder, no file, no network
    if (a.jocFalsSec > 0) return aero::launcher::RuleazaJocFals(a.jocFalsSec);
    // the same choice as Aplicatie::Porneste, without the settings: --lang, else English for the selftest, else Windows'
    aero::i18n::Limba ceruta = a.FaraOm() ? aero::i18n::Limba::En : aero::i18n::DinSistem();
    if (!a.limba.empty()) aero::i18n::DinCod(aero::json::Utf8(a.limba), ceruta);  // Citeste refused a language we do not have
    aero::i18n::Seteaza(ceruta);

    aero::app::Locuri loc;
    if (!aero::app::Pregateste(a, loc, &eroare)) {
        if (a.FaraOm()) return 2;  // no window that waits for a click (above)
        MessageBoxW(nullptr, eroare.c_str(), aero::i18n::T(aero::i18n::Text::AppName), MB_ICONERROR | MB_OK);
        return 2;
    }

    // somebody changes the program folder now: this start waits for the person's OK, looks again, and leaves the place to the launcher that is on
    // the disk by then (Pornire.h)
    const auto lucreaza = [&] { return aero::update::SeLucreaza({loc.dosarExe, loc.date}); };
    const bool ocupat = (a.FaraOm() || a.cerinte) && lucreaza();
    if (a.FaraOm() && ocupat) return 2;
    if (!a.FaraOm() && !a.cerinte) {
        const wchar_t* const nume = aero::i18n::T(aero::i18n::Text::AppName);
        const aero::launcher::Asteptare s = aero::launcher::AsteaptaUpdate(loc.date, lucreaza, [nume] {
            MessageBoxW(nullptr, aero::i18n::T(aero::i18n::Text::UpdateInProgress), nume, MB_ICONINFORMATION | MB_OK);
        });
        // no exe there any more: it was uninstalled, and the uninstaller has said so
        if (s == aero::launcher::Asteptare::DinNou && !aero::launcher::PornesteDinNou(loc.exe, argumente, &eroare) &&
            GetFileAttributesW(loc.exe.c_str()) != INVALID_FILE_ATTRIBUTES)
            MessageBoxW(nullptr, aero::i18n::F(aero::i18n::Text::PlayFailed, {{L"name", nume}, {L"error", eroare}}).c_str(), nume, MB_ICONERROR | MB_OK);
        if (s != aero::launcher::Asteptare::Porneste) return 0;
    }

    // one launcher per data folder (an installed one and a portable copy are different launchers)
    std::wstring cheieText;
    const std::uint32_t cheie = aero::app::CheieDate(loc.date, cheieText);
    const std::wstring numeMutex = aero::app::NumeMutex(loc.date);
    HANDLE mutex = CreateMutexW(nullptr, FALSE, numeMutex.c_str());
    const DWORD raspuns = GetLastError();
    const bool folosit = mutex ? raspuns == ERROR_ALREADY_EXISTS : raspuns == ERROR_ACCESS_DENIED;  // denied: one with more rights holds it, as in app::ExistaSemn
    // perf.start: the selftest starts itself 3 times to time the start and waits for each; it holds this folder meanwhile and
    // writes nothing, and the measured start writes only its own report (the Windows 7 test PC's run)
    const bool pornireMasurata = a.selftest && a.doar == L"perf.start";
    if (a.cerinte) {  // holds this folder until it ends, so no launcher starts in it meanwhile; the ones it starts have folders of their own
        const int cod = aero::launcher::RuleazaCerinte(a, loc, windows, folosit || ocupat);
        if (mutex) CloseHandle(mutex);
        return cod;
    }
    if (folosit && !pornireMasurata) {
        if (mutex) CloseHandle(mutex);
        if (a.FaraOm()) return 2;  // the same data folder is in use: the test cannot run (and must not say "OK")
        const wchar_t* const nume = aero::i18n::T(aero::i18n::Text::AppName);
        const std::wstring fisier = a.fisier.empty() ? a.fisier : aero::fs::CaleCompleta(a.fisier);  // the first one has another current folder
        const auto aPlecat = [&] {
            mutex = CreateMutexW(nullptr, FALSE, numeMutex.c_str());
            const bool liber = mutex && GetLastError() != ERROR_ALREADY_EXISTS;
            if (mutex) CloseHandle(mutex);
            return liber;
        };
        switch (aero::launcher::AsteaptaPrimul([&] { return TrimiteLaPrimul(cheie, fisier); }, aPlecat, kAsteptarePrimul)) {
            case aero::launcher::AlDoilea::Trimis: break;
            case aero::launcher::AlDoilea::Porneste:
                if (!aero::launcher::PornesteDinNou(loc.exe, argumente, &eroare) && GetFileAttributesW(loc.exe.c_str()) != INVALID_FILE_ATTRIBUTES)
                    MessageBoxW(nullptr, aero::i18n::F(aero::i18n::Text::PlayFailed, {{L"name", nume}, {L"error", eroare}}).c_str(), nume, MB_ICONERROR | MB_OK);
                break;
            case aero::launcher::AlDoilea::NuRaspunde:
                MessageBoxW(nullptr, aero::i18n::T(aero::i18n::Text::SetupRunning), nume, MB_ICONINFORMATION | MB_OK);
                break;
        }
        return 0;
    }

    // an update a power cut left unfinished: the updater finishes it (or puts the old version back) and starts us again
    const aero::launcher::Reluare reluare = a.FaraOm() ? aero::launcher::Reluare::Nimic : aero::launcher::ReiaUpdateNeterminat(loc, a.dupaUpdate, a.fisier);
    if (reluare == aero::launcher::Reluare::Pornita) {
        if (mutex) CloseHandle(mutex);
        return 0;
    }

    int cod = 0;
    if (a.selftest) {
        cod = aero::launcher::RuleazaSelftest(a, loc, windows, cheie);
    } else if (!a.scenariu.empty()) {
        cod = aero::launcher::RuleazaScenariu(a, loc, windows, cheie);
    } else {
        aero::launcher::Aplicatie app(a, loc, windows, cheie);
        if (reluare == aero::launcher::Reluare::NuPorneste) app.SpuneReluareaPicata();
        cod = app.Ruleaza();
    }
    if (mutex) CloseHandle(mutex);
    return cod;
}
