// Aero Game Launcher - every registry call goes through here.
// - Portable mode (--portable, --selftest, portable.flag): NO registry call at all; each attempt is refused and counted.
// - Installed: only HKEY_CURRENT_USER, and only the launcher's own keys (the .agupdate association and the uninstall entry);
//   plus two values that are only read: the Windows revision number shown in About (HKEY_LOCAL_MACHINE, UBR), and where Steam is (HKEY_CURRENT_USER, SteamPath).
// Nothing else in the registry can be read or written through this layer.
#pragma once
#include <cstdint>
#include <string>

namespace aero::reg {

void SeteazaPortabil(bool portabil);
bool Portabil();

struct Contoare {
    std::uint64_t apeluri = 0;   // calls that reached the registry
    std::uint64_t refuzate = 0;  // refused (portable mode, or a key that is not the launcher's)
};
Contoare Stare();
void Reseteaza();  // tests: counters to zero, installed mode

// the launcher's own keys under HKEY_CURRENT_USER (a key below one of them is allowed too)
constexpr const wchar_t* kCheiPermise[] = {
    L"Software\\Classes\\.agupdate",
    L"Software\\Classes\\AeroGameLauncher.agupdate",
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AeroGameLauncher",
};
bool EstePermisa(const std::wstring& subcheie);

bool CitesteText(const std::wstring& subcheie, const std::wstring& nume, std::wstring& out);
bool CitesteDword(const std::wstring& subcheie, const std::wstring& nume, std::uint32_t& out);
bool ScrieText(const std::wstring& subcheie, const std::wstring& nume, const std::wstring& valoare);
bool ScrieDword(const std::wstring& subcheie, const std::wstring& nume, std::uint32_t valoare);
bool StergeArbore(const std::wstring& subcheie);  // the key and everything below it; a missing key counts as deleted

// HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion, value UBR: only for About ("build 26300.7171"). Read-only.
bool CitesteUbr(std::uint32_t& ubr);
// HKCU\Software\Valve\Steam, value SteamPath ("c:/program files (x86)/steam"), as Steam wrote it: for the libraries of its games. Read-only. false = no Steam
bool CitesteSteam(std::wstring& cale);

}  // namespace aero::reg
