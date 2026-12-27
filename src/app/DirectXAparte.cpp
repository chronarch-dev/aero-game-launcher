// Aero Game Launcher - see DirectXAparte.h.
#include "app/DirectXAparte.h"

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <thread>

namespace aero::app {

std::wstring PlacaInText(std::uint64_t placa) {
    wchar_t b[17] = {};
    swprintf_s(b, L"%016llx", static_cast<unsigned long long>(placa));
    return b;
}

bool PlacaDinText(const std::wstring& s, std::uint64_t& placa) {
    if (s.size() != 16 || s.find_first_not_of(L"0123456789abcdef") != std::wstring::npos) return false;
    placa = std::wcstoull(s.c_str(), nullptr, 16);
    return true;
}

int InCod(const gfx::DirectX& d) { return d.versiune << 16 | d.nivel; }

gfx::DirectX DinCod(unsigned long cod) {
    const gfx::DirectX d{static_cast<int>(cod >> 16), static_cast<int>(cod & 0xffff)};
    const int niveluri[] = {0xc200, 0xc100, 0xc000, 0xb100, 0xb000, 0xa100, 0xa000, 0x9300, 0x9200, 0x9100};
    const bool bun = std::find(std::begin(niveluri), std::end(niveluri), d.nivel) != std::end(niveluri) && (d.versiune == 12 ? d.nivel >= 0xb000 : d.versiune == 11 && d.nivel <= 0xb100);
    return bun ? d : gfx::DirectX{};
}

int RaspundeDirectX(std::uint64_t placa, bool cu12) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);  // a driver that breaks here says nothing on the person's screen
    // the launcher closes it when it waits too long; when there is no launcher any more, and the driver does not answer, it closes itself
    std::thread([] {
        Sleep(15000);
        TerminateProcess(GetCurrentProcess(), 1);
    }).detach();
    return InCod(gfx::IntreabaDirectX(LUID{static_cast<DWORD>(placa), static_cast<LONG>(static_cast<std::uint32_t>(placa >> 32))}, cu12));
}

gfx::DirectX IntreabaAparte(const std::wstring& exe, std::uint64_t placa, const std::function<bool()>& renunta, DWORD rabdare) {
    std::wstring linie = L"\"" + exe + L"\" " + kDirectX + L" " + PlacaInText(placa);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;  // it has no window: the mouse must not wait for one
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, exe.substr(0, exe.find_last_of(L'\\')).c_str(), &si, &pi)) return {};
    CloseHandle(pi.hThread);
    const ULONGLONG t0 = GetTickCount64();
    DWORD stare = WAIT_TIMEOUT;
    while ((stare = WaitForSingleObject(pi.hProcess, 50)) == WAIT_TIMEOUT && GetTickCount64() - t0 < rabdare && !renunta()) {}
    DWORD cod = 0;
    if (stare == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &cod);
    else if (TerminateProcess(pi.hProcess, 0)) WaitForSingleObject(pi.hProcess, 2000);
    CloseHandle(pi.hProcess);
    return DinCod(cod);
}

}  // namespace aero::app
