// Aero Game Launcher - the registry layer. See Reg.h.
#include "Reg.h"

#include <windows.h>

#include <atomic>
#include <vector>

namespace aero::reg {
namespace {

std::atomic<bool> g_portabil{false};
std::atomic<std::uint64_t> g_apeluri{0};
std::atomic<std::uint64_t> g_refuzate{0};

// true if the call may go to the registry; counts it either way
bool Poate(const std::wstring& subcheie, bool doarCitita = false) {  // doarCitita = one of the two fixed values that are only read
    if (g_portabil.load() || (!doarCitita && !EstePermisa(subcheie))) {
        ++g_refuzate;
        return false;
    }
    ++g_apeluri;
    return true;
}

}  // namespace

void SeteazaPortabil(bool portabil) { g_portabil = portabil; }
bool Portabil() { return g_portabil.load(); }

Contoare Stare() {
    Contoare c;
    c.apeluri = g_apeluri.load();
    c.refuzate = g_refuzate.load();
    return c;
}

void Reseteaza() {
    g_portabil = false;
    g_apeluri = 0;
    g_refuzate = 0;
}

bool EstePermisa(const std::wstring& subcheie) {
    if (subcheie.empty() || subcheie.find(L'\0') != std::wstring::npos) return false;
    // no "..", no empty part, no leading or trailing separator: the key is exactly what it says
    if (subcheie.front() == L'\\' || subcheie.back() == L'\\' || subcheie.find(L"\\\\") != std::wstring::npos) return false;
    // "." and ".." are plain key names in the registry (no traversal), but nothing of ours is called that: refused, so a key
    // never even looks like it leaves the allowed ones
    const std::wstring cu = L"\\" + subcheie + L"\\";
    if (cu.find(L"\\.\\") != std::wstring::npos || cu.find(L"\\..\\") != std::wstring::npos) return false;
    for (const wchar_t* p : kCheiPermise) {
        const std::wstring baza = p;
        if (subcheie.size() < baza.size()) continue;
        if (CompareStringOrdinal(subcheie.c_str(), static_cast<int>(baza.size()), baza.c_str(), static_cast<int>(baza.size()), TRUE) != CSTR_EQUAL)
            continue;
        if (subcheie.size() == baza.size() || subcheie[baza.size()] == L'\\') return true;
    }
    return false;
}

bool CitesteText(const std::wstring& subcheie, const std::wstring& nume, std::wstring& out) {
    if (!Poate(subcheie)) return false;
    std::vector<wchar_t> buf(1024);
    for (int incercare = 0; incercare < 2; ++incercare) {
        DWORD octeti = static_cast<DWORD>(buf.size() * sizeof(wchar_t));
        const LSTATUS r = RegGetValueW(HKEY_CURRENT_USER, subcheie.c_str(), nume.empty() ? nullptr : nume.c_str(),
                                       RRF_RT_REG_SZ | RRF_NOEXPAND, nullptr, buf.data(), &octeti);
        if (r == ERROR_SUCCESS) {
            out.assign(buf.data());
            return true;
        }
        if (r != ERROR_MORE_DATA || octeti > 64 * 1024) return false;
        buf.resize(octeti / sizeof(wchar_t) + 1);
    }
    return false;
}

bool CitesteDword(const std::wstring& subcheie, const std::wstring& nume, std::uint32_t& out) {
    if (!Poate(subcheie)) return false;
    DWORD v = 0, octeti = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, subcheie.c_str(), nume.c_str(), RRF_RT_REG_DWORD, nullptr, &v, &octeti) != ERROR_SUCCESS) return false;
    out = v;
    return true;
}

bool ScrieText(const std::wstring& subcheie, const std::wstring& nume, const std::wstring& valoare) {
    if (!Poate(subcheie)) return false;
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, subcheie.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    const LSTATUS r = RegSetValueExW(k, nume.empty() ? nullptr : nume.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(valoare.c_str()),
                                     static_cast<DWORD>((valoare.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool ScrieDword(const std::wstring& subcheie, const std::wstring& nume, std::uint32_t valoare) {
    if (!Poate(subcheie)) return false;
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, subcheie.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    const DWORD v = valoare;
    const LSTATUS r = RegSetValueExW(k, nume.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool StergeArbore(const std::wstring& subcheie) {
    if (!Poate(subcheie)) return false;
    const LSTATUS r = RegDeleteTreeW(HKEY_CURRENT_USER, subcheie.c_str());
    if (r == ERROR_FILE_NOT_FOUND) return true;
    if (r != ERROR_SUCCESS) return false;
    // RegDeleteTreeW empties the key; the key itself goes with RegDeleteKeyW
    const LSTATUS r2 = RegDeleteKeyW(HKEY_CURRENT_USER, subcheie.c_str());
    return r2 == ERROR_SUCCESS || r2 == ERROR_FILE_NOT_FOUND;
}

bool CitesteUbr(std::uint32_t& ubr) {
    if (!Poate(std::wstring(), true)) return false;
    DWORD v = 0, octeti = sizeof(v);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR", RRF_RT_REG_DWORD, nullptr, &v, &octeti) !=
        ERROR_SUCCESS)
        return false;
    ubr = v;
    return true;
}

bool CitesteSteam(std::wstring& cale) {
    if (!Poate(std::wstring(), true)) return false;
    wchar_t v[1024] = {};
    DWORD octeti = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, v, &octeti) != ERROR_SUCCESS || !v[0]) return false;
    cale = v;
    return true;
}

}  // namespace aero::reg
