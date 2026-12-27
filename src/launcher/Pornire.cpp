// Aero Game Launcher - see Pornire.h.
#include "launcher/Pornire.h"

#include <windows.h>

#include <cstdint>
#include <vector>

#include "common/Fs.h"
#include "common/I18n.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace aero::launcher {

std::wstring TextEroare(unsigned long e) { return i18n::TextWindows(e); }

Asteptare AsteaptaUpdate(const std::wstring& date, const std::function<bool()>& lucreaza, const std::function<void()>& spune) {
    if (!lucreaza()) return Asteptare::Porneste;
    {
        const app::Semn mesaj(app::NumeMesaj(date));
        spune();
    }
    return lucreaza() ? Asteptare::Iesi : Asteptare::DinNou;
}

AlDoilea AsteaptaPrimul(const std::function<bool()>& trimite, const std::function<bool()>& aPlecat, unsigned long ms) {
    const ULONGLONG t0 = GetTickCount64();
    for (;;) {
        if (trimite()) return AlDoilea::Trimis;
        if (aPlecat()) return AlDoilea::Porneste;
        if (GetTickCount64() - t0 >= ms) return AlDoilea::NuRaspunde;
        Sleep(50);
    }
}

bool PornesteDinNou(const std::wstring& exe, const std::vector<std::wstring>& argumente, std::wstring* eroare) {
    std::wstring linie = update::Argument(exe);
    for (const std::wstring& a : argumente) linie += L" " + update::Argument(a);
    return update::PornesteProgram(exe, std::move(linie), {}, eroare);
}

// The updater runs from a copy in <data>\update\ (the one in the program folder is among the files it replaces). With --resume the copy already
// there is the one that was installing.
// `feedTest`: the UpdateTest build's local feed, handed to the updater so the launcher it restarts stays on it (the live
// update test: the broken package after the restart); empty everywhere else, and the official builds never pass it.
// `deschide` (with --resume): the file this launcher was asked to open; it comes back with the launcher the updater starts.
bool PornesteUpdater(const app::Locuri& loc, const std::wstring& pachet, std::wstring* eroare, const std::wstring& feedTest, const std::wstring& deschide) {
    const update::Loc u{loc.dosarExe, loc.date};
    const std::wstring copie = update::ExeUpdater(u);
    std::string e;
    if (!pachet.empty() || GetFileAttributesW(copie.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::vector<std::uint8_t> b;
        if (!fs::CitesteFisier(loc.dosarExe + L"\\AeroUpdater.exe", b, 64u << 20, &e) || !fs::CreeazaDosare(update::DosarUpdate(u), &e) ||
            !fs::ScrieFisier(copie, b.data(), b.size(), &e)) {
            if (eroare) *eroare = i18n::DeCe(e);
            return false;
        }
    }
    std::wstring linie = update::LinieUpdater(copie, pachet, u, GetCurrentProcessId(), loc.portabil, deschide);
#if defined(AERO_UPDATE_TEST)
    if (!feedTest.empty()) linie += L" --update-feed " + update::Argument(feedTest);
#else
    (void)feedTest;
#endif
    return update::PornesteProgram(copie, std::move(linie), update::DosarUpdate(u), eroare);
}

Reluare ReiaUpdateNeterminat(const app::Locuri& l, bool dupaUpdate, const std::wstring& fisier) {
    const update::Loc u{l.dosarExe, l.date};
    if (!update::TrebuieReluat(u, dupaUpdate)) return Reluare::Nimic;
    std::wstring e;
    if (PornesteUpdater(l, L"", &e, L"", fs::CaleCompleta(fisier))) return Reluare::Pornita;
    return update::RamasDoarCuratenia(u) ? Reluare::Nimic : Reluare::NuPorneste;  // the new version is in place: nothing failed for the person
}

}  // namespace aero::launcher
