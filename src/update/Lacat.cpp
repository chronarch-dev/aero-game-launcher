// Aero Game Launcher - see Lacat.h.
#include "update/Lacat.h"

#include <windows.h>

#include "app/Locuri.h"

namespace aero::update {
namespace {

// one mutex, until GetTickCount64() reaches `capat`. false = somebody else has it; true with h = nullptr = there can be none
bool Ia(const std::wstring& nume, ULONGLONG capat, void*& h) {
    HANDLE m = nullptr;
    for (;;) {
        m = CreateMutexW(nullptr, FALSE, nume.c_str());
        // it exists and its owner has more rights than us (the installer started as administrator) or is another person: it cannot be created
        // again, but usually it can be waited for
        if (!m && GetLastError() == ERROR_ACCESS_DENIED) m = OpenMutexW(SYNCHRONIZE, FALSE, nume.c_str());
        if (m) break;
        const DWORD e = GetLastError();
        // "not found": it ended between the two calls, or this program may not make names at all (a sandbox). "Denied": not even waiting is allowed.
        // Both are asked again until the time is up. Anything else (out of handles): an update without the lock is better than no update ever
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_ACCESS_DENIED) return true;
        if (GetTickCount64() >= capat) return false;
        Sleep(e == ERROR_FILE_NOT_FOUND ? 1 : 50);
    }
    const ULONGLONG acum = GetTickCount64();
    const DWORD w = WaitForSingleObject(m, acum < capat ? static_cast<DWORD>(capat - acum) : 0);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) {  // abandoned: the one before was killed; its journal says where it was
        CloseHandle(m);
        return false;
    }
    h = m;
    return true;
}

}  // namespace

std::wstring NumeLacat(const std::wstring& dosar) {
    std::wstring text;
    app::CheieDate(dosar, text);
    return L"Global\\AeroGameLauncher." + text + L".update";
}

Lacat::Lacat(const Loc& l, unsigned long milisecunde) {
    const ULONGLONG capat = GetTickCount64() + milisecunde;
    luat_ = Ia(NumeLacat(l.radacina), capat, h_[0]) && Ia(NumeLacat(l.date), capat, h_[1]);
    if (!luat_) Lasa();
}

void Lacat::Lasa() {
    for (void*& h : h_) {
        if (!h) continue;
        ReleaseMutex(static_cast<HANDLE>(h));
        CloseHandle(static_cast<HANDLE>(h));
        h = nullptr;
    }
}

bool SeLucreaza(const Loc& l) { return app::ExistaSemn(NumeLacat(l.radacina)) || app::ExistaSemn(NumeLacat(l.date)); }

}  // namespace aero::update
