// Aero Game Launcher - see Locuri.h.
#include "app/Locuri.h"

#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>

#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/Reg.h"
#include "common/Sha256.h"

namespace aero::app {

Locuri Calculeaza(const Argumente& a, const std::wstring& exe, bool areFlag, const std::wstring& localAppData) {
    Locuri l;
    l.exe = exe;
    const std::size_t p = exe.find_last_of(L'\\');
    l.dosarExe = p == std::wstring::npos ? std::wstring() : exe.substr(0, p);
    l.portabil = a.portabil || a.selftest || areFlag;
    l.date = l.portabil ? l.dosarExe + L"\\data" : localAppData + L"\\AeroGameLauncher";
    // the launcher that is measured: a folder of its own, or the one that measures it would hold it (one launcher per data folder), and the person's own
    // settings and library would be in the figures
    if (!a.scenariu.empty()) l.date += std::wstring(L"\\") + kDosarCerinte + L"\\" + a.scenariu;
    l.setari = l.date + L"\\settings.json";
    l.biblioteca = l.date + L"\\library.json";
    return l;
}

namespace {
bool FaraDate(const std::wstring& dosar, const std::string& e, std::wstring* eroare) {
    if (eroare) *eroare = i18n::F(i18n::Text::StartNoDataFolder, {{L"path", dosar}, {L"error", i18n::DeCe(e)}});
    return false;
}
}  // namespace

bool CaleProprie(const std::wstring& dela, std::wstring& exe, std::wstring* eroare) {
    exe = fs::CaleCompleta(dela);
    if (!exe.empty()) return true;
    return FaraDate(dela.substr(0, dela.find_last_of(L'\\')) + L"\\data", dela.size() > fs::kMaxCale ? "path too long" : "not a usable path", eroare);
}

bool Pregateste(const Argumente& a, Locuri& out, std::wstring* eroare) {
    std::wstring exe(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (n == 0 || n >= exe.size()) {
        if (eroare) *eroare = i18n::T(i18n::Text::StartNoOwnFile);  // the message box shows it as it is (main)
        return false;
    }
    exe.resize(n);
    const std::wstring dela = exe;
    if (!CaleProprie(dela, exe, eroare)) return false;
    const std::size_t p = exe.find_last_of(L'\\');
    const std::wstring dosar = p == std::wstring::npos ? std::wstring() : exe.substr(0, p);
    const bool flag = GetFileAttributesW((dosar + L"\\portable.flag").c_str()) != INVALID_FILE_ATTRIBUTES;
    std::wstring local;
    if (!(a.portabil || a.selftest || flag)) {
        PWSTR la = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &la)) && la) local = la;
        if (la) CoTaskMemFree(la);
        if (local.empty()) {
            if (eroare) *eroare = i18n::T(i18n::Text::StartNoLocalAppData);
            return false;
        }
    }
    out = Calculeaza(a, exe, flag, local);
    reg::SeteazaPortabil(out.portabil);
    std::string e = "path too long";
    if (!fs::PermiteDosar(out.date) || !fs::CreeazaDosare(out.date, &e)) return FaraDate(out.date, e, eroare);
    return true;
}

std::uint32_t CheieDate(const std::wstring& dosar, std::wstring& text) {
    std::wstring mic = fs::CaleReala(dosar);
    CharLowerBuffW(mic.data(), static_cast<DWORD>(mic.size()));
    const std::string u = json::Utf8(mic);
    std::uint32_t k = 0;
    try {
        const sha256::Suma s = sha256::Calculeaza(u.data(), u.size());
        text = json::Utf16(sha256::Hex(s).substr(0, 16));
        k = (static_cast<std::uint32_t>(s[0]) << 24) | (static_cast<std::uint32_t>(s[1]) << 16) | (static_cast<std::uint32_t>(s[2]) << 8) | s[3];
    } catch (...) {
        // no CNG: a plain FNV-1a of the path (only a name for the mutex)
        k = 2166136261u;
        for (const char c : u) k = (k ^ static_cast<std::uint8_t>(c)) * 16777619u;
        text = std::to_wstring(k);
    }
    return k | 1u;  // never 0: a window property of 0 means "none"
}

std::wstring NumeMutex(const std::wstring& date) {
    std::wstring text;
    CheieDate(date, text);
    return L"Local\\AeroGameLauncher." + text;
}

std::wstring NumeMesaj(const std::wstring& date) { return NumeMutex(date) + L".message"; }
std::wstring NumeDezinstalare(const std::wstring& date) { return NumeMutex(date) + L".uninstall"; }

Semn::Semn(const std::wstring& nume) : h_(CreateMutexW(nullptr, FALSE, nume.c_str())) {}
Semn::~Semn() {
    if (h_) CloseHandle(static_cast<HANDLE>(h_));
}

bool ExistaSemn(const std::wstring& nume) {
    const HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, nume.c_str());
    if (!m) return GetLastError() == ERROR_ACCESS_DENIED;
    CloseHandle(m);
    return true;
}

bool SeFoloseste(const std::wstring& date) { return ExistaSemn(NumeMutex(date)) || ExistaSemn(NumeMesaj(date)); }

}  // namespace aero::app
