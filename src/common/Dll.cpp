// Aero Game Launcher - see Dll.h.
#include "Dll.h"

#include <cstdint>
#include <cwchar>
#include <string>
#include <vector>

namespace aero {

namespace {

// Windows' own, by full path. `vecini` = where the DLLs that this one needs are looked for
HMODULE DinSistem(const wchar_t* nume, DWORD vecini) {
    if (!nume || !*nume) return nullptr;
    const std::size_t n = std::wcslen(nume);
    if (n > 64 || std::wcspbrk(nume, L"\\/:") || std::wcsstr(nume, L"..")) return nullptr;
    wchar_t dir[MAX_PATH];
    const UINT m = GetSystemDirectoryW(dir, MAX_PATH);
    if (m == 0 || m >= MAX_PATH) return nullptr;
    std::wstring cale(dir, m);
    if (cale.back() != L'\\') cale += L'\\';
    cale += nume;
    return LoadLibraryExW(cale.c_str(), nullptr, vecini);
}

}  // namespace

HMODULE IncarcaDllSistem(const wchar_t* nume) {
    // The flag: the DLLs that this one needs are looked for in ITS folder first. Without it that is the exe's folder, so a file put there under the right name
    // would be loaded in their place. It asks for a full path, and it needs no update on Windows 7, as LOAD_LIBRARY_SEARCH_SYSTEM32 does (KB2533623)
    // (https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw)
    return DinSistem(nume, LOAD_WITH_ALTERED_SEARCH_PATH);
}

namespace {

PazaDlluri g_paza;  // written once, before any other thread

// true = the exe's folder was looked through to its end. `doarSistem` = this Windows knows LOAD_LIBRARY_SEARCH_SYSTEM32. Here the names are chosen by whoever put
// the files there, and one of Windows' own may need a DLL that this Windows does not have: the other flag would go on to the current folder for it
bool IaInainteaCelorDeAlaturi(bool doarSistem) noexcept {
    // A name that is loaded already is not looked for again (https://learn.microsoft.com/windows/win32/dlls/dynamic-link-library-search-order), so for every such
    // file next to the exe Windows' own is taken first. Not a list of the names that Windows is known to ask for: there was always one more
    wchar_t cale[1024];
    const DWORD n = GetModuleFileNameW(nullptr, cale, 1024);
    wchar_t* const bara = n && n < 1024 ? std::wcsrchr(cale, L'\\') : nullptr;
    if (!bara || bara - cale > 1020) return false;
    bara[1] = L'*';
    bara[2] = L'\0';
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW(cale, &f);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        const wchar_t* const punct = std::wcsrchr(f.cFileName, L'.');
        if (punct && (_wcsicmp(punct, L".dll") == 0 || _wcsicmp(punct, L".drv") == 0))  // nullptr = Windows has none of that name
            (void)DinSistem(f.cFileName, doarSistem ? LOAD_LIBRARY_SEARCH_SYSTEM32 : LOAD_WITH_ALTERED_SEARCH_PATH);
    } while (FindNextFileW(h, &f));
    const bool toate = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(h);
    return toate;
}

}  // namespace

PazaDlluri PazaDlluriAcum() noexcept { return g_paza; }

PSetDosareDll SetDefaultDllDirectoriesDinWindows() noexcept {
    // Windows 8 and newer; on Windows 7 it comes with KB2533623, so it is asked for, not imported
    // (https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-setdefaultdlldirectories)
    return Functie<PSetDosareDll>(GetModuleHandleW(L"kernel32.dll"), "SetDefaultDllDirectories");
}

void DoarDllurileSistemului(PSetDosareDll dosare) noexcept {
    for (const wchar_t* nume : {L"apphelp.dll", L"AcLayers.dll", L"AcGenral.dll", L"AcSpecfc.dll", L"AcXtrnal.dll"})
        g_paza.strat = g_paza.strat || GetModuleHandleW(nume) != nullptr;
    g_paza.functia = dosare && dosare(LOAD_LIBRARY_SEARCH_SYSTEM32);
    g_paza.dinainte = IaInainteaCelorDeAlaturi(g_paza.functia);
}

const FunctiiVersiuneDll* FunctiiVersiune() noexcept {
    static const FunctiiVersiuneDll* const f = []() noexcept -> const FunctiiVersiuneDll* {
        static FunctiiVersiuneDll v;
        const HMODULE dll = IncarcaDllSistem(L"version.dll");
        v.marime = Functie<decltype(v.marime)>(dll, "GetFileVersionInfoSizeW");
        v.citeste = Functie<decltype(v.citeste)>(dll, "GetFileVersionInfoW");
        v.cauta = Functie<decltype(v.cauta)>(dll, "VerQueryValueW");
        return v.marime && v.citeste && v.cauta ? &v : nullptr;
    }();
    return f;
}

std::wstring VersiuneDllSistem(const wchar_t* nume) noexcept {
    try {
        if (!nume || !*nume) return {};
        const std::size_t n = std::wcslen(nume);
        if (n > 64 || std::wcspbrk(nume, L"\\/:") || std::wcsstr(nume, L"..")) return {};
        wchar_t dir[MAX_PATH];
        const UINT m = GetSystemDirectoryW(dir, MAX_PATH);
        if (m == 0 || m >= MAX_PATH) return {};
        std::wstring cale(dir, m);
        if (cale.back() != L'\\') cale += L'\\';
        cale += nume;
        const FunctiiVersiuneDll* v = FunctiiVersiune();
        if (!v) return {};
        DWORD ignorat = 0;
        const DWORD marime = v->marime(cale.c_str(), &ignorat);
        if (marime == 0) return {};
        std::vector<std::uint8_t> buf(marime);
        if (!v->citeste(cale.c_str(), 0, marime, buf.data())) return {};
        VS_FIXEDFILEINFO* fi = nullptr;
        UINT lung = 0;
        if (!v->cauta(buf.data(), L"\\", reinterpret_cast<void**>(&fi), &lung) || !fi || lung < sizeof *fi || fi->dwSignature != 0xFEEF04BDu)
            return {};
        return std::to_wstring(HIWORD(fi->dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(fi->dwFileVersionMS)) + L"." +
               std::to_wstring(HIWORD(fi->dwFileVersionLS)) + L"." + std::to_wstring(LOWORD(fi->dwFileVersionLS));
    } catch (...) {
        return {};
    }
}

}  // namespace aero
