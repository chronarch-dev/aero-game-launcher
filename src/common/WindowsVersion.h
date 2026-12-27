// Aero Game Launcher - which Windows this is, and whether the launcher may run on it.
// One rule, the same in the launcher, the updater and the installer: Windows 7 SP1, Windows 10 1507-22H2, Windows 11 21H2 and newer
// (and any future NT > 10) run; everything else (2000, XP, Vista, Windows 7 without SP1, 8, 8.1, any Server, domain controllers,
// Windows 10 previews, Wine) is blocked.
// The version is read only from sources that cannot be lied to (KUSER_SHARED_DATA, the file version of ntdll.dll on Windows 7).
// RtlGetVersion is read only to notice the compatibility mode; the registry, GetVersionEx, the environment and the command line are
// never used for the decision. Release builds have NO way to skip the check (no switch, variable, file or registry key):
// the tests simulate other Windows versions only through the pure function Decide().
#pragma once
#include <string>

namespace aero::os {

enum class Stare { Oficial, Blocat };  // runs / blocked

// What the PC is. Citeste() fills it from the system; the tests build it by hand.
struct Profil {
    unsigned major = 0;  // KUSER_SHARED_DATA NtMajorVersion (+0x26C)
    unsigned minor = 0;  // NtMinorVersion (+0x270)
    unsigned build = 0;  // NT >= 10: NtBuildNumber (+0x260, bits 0-15); NT 6.x: file version of ntdll.dll; 0 = unknown
    unsigned tip = 0;    // NtProductType (+0x264) if ProductTypeIsValid (+0x268): 1 workstation, 2 domain controller, 3 server; 0 = not valid
    bool wine = false;   // ntdll.dll exports wine_get_version
    // RtlGetVersion, only to notice the compatibility mode (its "VersionLie" fixes change it); 0 = not read
    unsigned rtlMajor = 0;
    unsigned rtlMinor = 0;
    unsigned rtlBuild = 0;
};

struct Decizie {
    Stare stare = Stare::Blocat;
    std::wstring nume;    // "Windows 11 26H2", "Windows 7 SP1", "Windows 8.1", "Windows Server 2022", "Wine"
    unsigned build = 0;   // 0 = unknown
    bool compat = false;  // RtlGetVersion says something else: the compatibility mode is on (not needed). Informative only.
};

// The rule. Pure: no system call, the same answer for the same profile.
Decizie Decide(const Profil& p);

// Reads the profile of this PC (read-only; nothing is written anywhere).
Profil Citeste() noexcept;

// Decide(Citeste()).
Decizie Verifica();

// The same sources one by one, for the selftest (os.sources): do they agree with each other?
struct Surse {
    unsigned kMajor = 0, kMinor = 0, kBuild = 0;     // KUSER_SHARED_DATA; the build only on NT >= 10 (0 before)
    unsigned ntMajor = 0, ntMinor = 0, ntBuild = 0;  // the file version of ntdll.dll; read only on NT 6.x, where it decides
    unsigned rtlMajor = 0, rtlMinor = 0, rtlBuild = 0;
};
Surse CitesteSurse() noexcept;
// Pure. false = a source could not be read, or on NT 6.x ntdll.dll is of another Windows than KUSER_SHARED_DATA says. RtlGetVersion
// saying something else is only the compatibility mode: `compat`, never false.
bool SePotrivesc(const Surse& s, bool& compat) noexcept;

// The message shown when blocked: in the Windows display language if it is one of the 25, otherwise English.
// Compiled into the exe, so it works before any file is read.
std::wstring MesajBlocat(const Decizie& d, unsigned short langId);
// The message box's style for that language: Arabic reads right to left and is aligned to the right (MB_RTLREADING | MB_RIGHT).
unsigned int StilMesajBlocat(unsigned short langId);

// The first thing every program does. From here on Windows takes a DLL asked for by name from its own folder only (DoarDllurileSistemului, Dll.h).
// Blocked -> the message, then ExitProcess(1) (nothing continues, nothing is written).
// Otherwise it returns the decision (always Oficial).
Decizie VerificaLaPornire();

}  // namespace aero::os
