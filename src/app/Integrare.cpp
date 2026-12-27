// Aero Game Launcher - see Integrare.h.
#include "app/Integrare.h"

#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>

#include "app/Legaturi.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Reg.h"
#include "update/Updater.h"

namespace aero::app {
namespace {

constexpr const wchar_t* kExt = L"Software\\Classes\\.agupdate";
constexpr const wchar_t* kProgId = L"Software\\Classes\\AeroGameLauncher.agupdate";
constexpr const wchar_t* kDezinstalare = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AeroGameLauncher";

std::wstring Exe(const std::wstring& radacina) { return radacina + L"\\" AERO_EXE; }

}  // namespace

std::wstring ComandaDeschide(const std::wstring& radacina) { return update::Argument(Exe(radacina)) + L" \"%1\""; }

std::wstring ComandaDezinstalare(const std::wstring& radacina, const std::wstring& date) {
    return update::Argument(radacina + L"\\AeroUpdater.exe") + L" --uninstall --root " + update::Argument(radacina) + L" --data " +
           update::Argument(date);
}

DateIntegrare DatePentru(const update::Manifest& m, const std::wstring& eticheta, const update::Loc& l) {
    DateIntegrare d;
    d.radacina = l.radacina;
    d.date = l.date;
    d.eticheta = eticheta;
    std::string v = m.versiune;
    if (!v.empty() && (v[0] == 'V' || v[0] == 'v')) v.erase(0, 1);
    d.versiune = json::Utf16(v + "." + std::to_string(m.build) + "." + std::to_string(m.rev));
    std::uint64_t total = 0;
    for (const update::FisierManifest& f : m.fisiere) total += f.marime;
    d.marimeKb = static_cast<std::uint32_t>(total / 1024);
    return d;
}

bool IntrareVeche(const std::wstring& scris, const std::wstring& unde, const DateIntegrare& d) {
    return scris != d.versiune &&
           CompareStringOrdinal(unde.c_str(), static_cast<int>(unde.size()), d.radacina.c_str(), static_cast<int>(d.radacina.size()), TRUE) == CSTR_EQUAL;
}

bool ImprospateazaIntrarea(const DateIntegrare& d) {
    std::wstring scris, unde;
    if (!reg::CitesteText(kDezinstalare, L"InstallLocation", unde) || !reg::CitesteText(kDezinstalare, L"DisplayVersion", scris)) return false;
    if (!IntrareVeche(scris, unde, d)) return scris == d.versiune;
    // the version last: stopped before it, the next start does it all again
    return reg::ScrieText(kDezinstalare, L"Comments", d.eticheta) && reg::ScrieDword(kDezinstalare, L"EstimatedSize", d.marimeKb) &&
           reg::ScrieText(kDezinstalare, L"DisplayVersion", d.versiune);
}

std::vector<ValoareWindows> ValoriIntegrare(const DateIntegrare& d) {
    const std::wstring exe = Exe(d.radacina);
    return {
        {kExt, L"", L"AeroGameLauncher.agupdate"},
        {kProgId, L"", i18n::T(i18n::Text::FileTypeUpdate)},  // Explorer's "Type" column, in the installer's language
        {std::wstring(kProgId) + L"\\DefaultIcon", L"", update::Argument(exe) + L",0"},
        {std::wstring(kProgId) + L"\\shell\\open\\command", L"", ComandaDeschide(d.radacina)},
        {kDezinstalare, L"DisplayName", L"Aero Game Launcher"},
        {kDezinstalare, L"DisplayVersion", d.versiune},
        {kDezinstalare, L"Comments", d.eticheta},
        {kDezinstalare, L"Publisher", L"Aero Game Launcher"},
        {kDezinstalare, L"DisplayIcon", update::Argument(exe) + L",0"},
        {kDezinstalare, L"InstallLocation", d.radacina},
        {kDezinstalare, L"URLInfoAbout", kSite},
        {kDezinstalare, L"UninstallString", ComandaDezinstalare(d.radacina, d.date)},
    };
}

bool Inregistreaza(const DateIntegrare& d, std::wstring* eroare) {
    for (const ValoareWindows& v : ValoriIntegrare(d))
        if (!reg::ScrieText(v.cheie, v.nume, v.text)) {
            if (eroare) *eroare = L"HKCU\\" + v.cheie + (v.nume.empty() ? L"" : L" " + v.nume);
            return false;
        }
    if (!reg::ScrieDword(kDezinstalare, L"NoModify", 1) || !reg::ScrieDword(kDezinstalare, L"NoRepair", 1) ||
        !reg::ScrieDword(kDezinstalare, L"EstimatedSize", d.marimeKb)) {
        if (eroare) *eroare = std::wstring(L"HKCU\\") + kDezinstalare;
        return false;
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);  // Explorer shows the new icon and the double click at once
    return true;
}

bool StergeAsocierea() {
    const bool ext = reg::StergeArbore(kExt), prog = reg::StergeArbore(kProgId);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return ext && prog;
}

bool Dezinregistreaza(std::wstring* eroare) {
    bool ok = true;
    for (const wchar_t* k : {kExt, kProgId, kDezinstalare})
        if (!reg::StergeArbore(k)) {
            ok = false;
            if (eroare) *eroare = std::wstring(L"HKCU\\") + k;
        }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return ok;
}

std::wstring ScurtaturaStart() {
    PWSTR p = nullptr;
    std::wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &p)) && p) s = std::wstring(p) + L"\\Aero Game Launcher.lnk";
    if (p) CoTaskMemFree(p);
    return s;
}

bool CreeazaScurtatura(const std::wstring& radacina, std::wstring* eroare) {
    const std::wstring lnk = ScurtaturaStart();
    if (lnk.empty()) {
        if (eroare) *eroare = L"the Start menu folder";
        return false;
    }
    fs::PermiteFisier(lnk);  // exactly this file, nothing else in the Start menu
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl))) || !sl) {
        if (eroare) *eroare = L"IShellLink";
        return false;
    }
    const std::wstring exe = Exe(radacina);
    sl->SetPath(exe.c_str());
    sl->SetWorkingDirectory(radacina.c_str());
    sl->SetIconLocation(exe.c_str(), 0);
    sl->SetDescription(L"Aero Game Launcher");
    IPersistFile* pf = nullptr;
    bool ok = SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf))) && pf && fs::EsteInauntru(lnk) && SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
    if (pf) pf->Release();
    sl->Release();
    if (!ok && eroare) *eroare = lnk;
    return ok;
}

bool StergeScurtatura() {
    const std::wstring lnk = ScurtaturaStart();
    if (lnk.empty()) return true;
    fs::PermiteFisier(lnk);
    std::string e;
    return fs::StergeFisier(lnk, &e);
}

}  // namespace aero::app
