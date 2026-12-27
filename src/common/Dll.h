// Aero Game Launcher - loading a Windows DLL at run time (DirectWrite, Direct3D 11, Direct3D 9): always by its full path in the
// system folder, never by name alone, so a DLL with the same name next to the exe or in the current folder is never loaded
// (DLL planting). Works on Windows 7 without KB2533623 too: the LOAD_LIBRARY_SEARCH_* flags are used only where Windows knows them.
// A 32-bit launcher on 64-bit Windows gets SysWOW64 through the usual redirection.
#pragma once
#include <windows.h>

#include <string>

namespace aero {

// nullptr if the name is not a plain file name ("x.dll", no folder, no "..") or the DLL is missing
HMODULE IncarcaDllSistem(const wchar_t* nume);

// What Windows loads for itself in our name, for a window or a folder dialog (uxtheme.dll, propsys.dll ...), it asks for by name alone, and a name that is no
// KnownDLL is looked for next to the exe BEFORE the system folder: a file put there, in Downloads say, would run with our installer. From this call on, a name is
// looked for in the system folder only. For this process alone: what we start is not changed. The first thing each of our programs does (os::VerificaLaPornire)
// Two guards, always both. `dosare` = SetDefaultDllDirectories, nullptr where Windows does not have it (Windows 7 without KB2533623). Then, for every DLL that is
// next to the exe now, Windows' own of the same name is loaded first, by full path: a name that is loaded is not looked for again. That one cannot help with a name
// that Windows asks for and does not have. Neither can help with what is loaded before our first line: on Windows 7 that is the compatibility layer, which a program
// gets for its file name alone (NumeExe.h)
using PSetDosareDll = BOOL(WINAPI*)(DWORD);
PSetDosareDll SetDefaultDllDirectoriesDinWindows() noexcept;
void DoarDllurileSistemului(PSetDosareDll dosare = SetDefaultDllDirectoriesDinWindows()) noexcept;
// What each of the two has really done in this process, not what this Windows has: the selftest writes it, so that a run on a Windows 7 PC says what was tried there
struct PazaDlluri {
    bool functia = false;   // SetDefaultDllDirectories was there, and did it
    bool dinainte = false;  // Windows' own were loaded for all that is next to the exe (the folder was looked through to its end)
    bool strat = false;     // a DLL of the compatibility layer was there already, before our first line. Newer Windows may have apphelp.dll in any program
};
PazaDlluri PazaDlluriAcum() noexcept;

// a function from a loaded DLL, as the right type (nullptr if missing)
template <class F>
F Functie(HMODULE dll, const char* nume) {
    return dll ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(dll, nume))) : nullptr;
}

// Our programs import only DLLs that Windows 7 SP1 lists in KnownDLLs (kernel32, user32, gdi32, advapi32, shell32, ole32 ...):
// those always come from the system folder. Any other DLL (version, bcrypt, dwmapi, d3d11 ...) is searched FIRST in the exe's
// folder on Windows 7, so it is loaded here, by full path, and never imported (tools/pe_check.py refuses such an import).

// version.dll: the version resource of a file (ntdll.dll for the Windows check, a game's name)
struct FunctiiVersiuneDll {
    DWORD(WINAPI* marime)(LPCWSTR, LPDWORD) = nullptr;                // GetFileVersionInfoSizeW
    BOOL(WINAPI* citeste)(LPCWSTR, DWORD, DWORD, LPVOID) = nullptr;   // GetFileVersionInfoW
    BOOL(WINAPI* cauta)(LPCVOID, LPCWSTR, LPVOID*, PUINT) = nullptr;  // VerQueryValueW
};
// nullptr if version.dll cannot be loaded from the system folder (loaded once, kept for the whole run)
const FunctiiVersiuneDll* FunctiiVersiune() noexcept;

// The file version of a DLL in the system folder, "6.1.7601.24000" (read only; the same redirection as IncarcaDllSistem, so a
// 32-bit launcher on 64-bit Windows reads the SysWOW64 copy it loads). "" if the name is not a plain file name or it cannot be read.
// Windows 7: winhttp.dll 6.1.7601.23375 or newer has KB3140245's TLS 1.2 (the last online check's record, the selftest).
std::wstring VersiuneDllSistem(const wchar_t* nume) noexcept;

}  // namespace aero
