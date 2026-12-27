// Aero Game Launcher - the full installer (AeroSetup.exe): one file that installs over any version and keeps the library and the
// settings. The order:
//  1. the Windows check, before anything else (blocked, Windows 7 without SP1 included: its message and exit);
//  2. the package inside (the RCDATA resource) verified with the official key: missing or damaged = the message, nothing written;
//  3. one window: Install (for this Windows user, %LOCALAPPDATA%\Programs\AeroGameLauncher, no administrator rights) or Portable
//     (a folder the person picks; nothing in the registry);
//  4. a NEWER version already there: asked first (No first); a launcher open on that folder: closed first (Retry / Cancel);
//  5. the install, with the same transaction and rollback as an update (update/Instalator.h), while a small window says so;
//  6. installed only: the .agupdate association, the uninstall entry (HKEY_CURRENT_USER only) and the Start menu shortcut;
//  7. "Installed: <label>", then the launcher starts.
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <cstdint>
#include <string>

#include "Ferestre.h"
#include "app/DialogFisier.h"
#include "app/Integrare.h"
#include "app/Locuri.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/NumeExe.h"
#include "common/Reg.h"
#include "common/WindowsVersion.h"
#include "resource.h"
#include "update/Instalator.h"
#include "update/Online.h"
#include "update/PublicKey.h"
#include "update/Updater.h"

namespace {

using aero::i18n::F;
using aero::i18n::T;
using aero::i18n::Text;

int Mesaj(HWND h, const std::wstring& text, UINT fel) { return MessageBoxW(h, text.c_str(), T(Text::AppName), fel); }

bool Windows64() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow = FALSE;
    return IsWow64Process(GetCurrentProcess(), &wow) && wow;
#endif
}

// the folder the portable launcher goes into (empty = cancelled)
std::wstring AlegeDosar() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))) || !d) return {};
    DWORD opt = 0;
    d->GetOptions(&opt);
    d->SetOptions(aero::app::OptiuniDosar(opt));
    d->SetTitle(T(Text::SetupChooseFolder));
    std::wstring cale;
    if (SUCCEEDED(d->Show(nullptr))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(d->GetResult(&it)) && it) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) cale = p;
            if (p) CoTaskMemFree(p);
            it->Release();
        }
    }
    d->Release();
    return cale;
}

// the same words as the launcher's, which would say them at every start (ui::DialogCalePreaLunga)
std::wstring CalePreaLunga(const aero::update::VerdictCale& v) {
    return F(Text::UpdatePathTooLong, {{L"n", std::to_wstring(v.lungime)}, {L"max", std::to_wstring(v.maxim)}});
}

std::wstring MesajPachet(aero::update::Problema p, const aero::update::Manifest& m) {
    switch (p) {
        case aero::update::Problema::Windows: return F(Text::UpdateNeedsWindows, {{L"windows", aero::update::NumeWindows(m.minWindows)}});
        case aero::update::Problema::Pentru32: return T(Text::UpdateFor32);
        case aero::update::Problema::Pentru64: return T(Text::UpdateFor64);
        default: return T(Text::SetupDamaged);
    }
}

void PornesteLauncher(const std::wstring& radacina) {
    const std::wstring exe = radacina + L"\\" AERO_EXE;
    std::wstring e;
    if (!aero::update::PornesteProgram(exe, aero::update::Argument(exe), radacina, &e))
        Mesaj(nullptr, F(Text::PlayFailed, {{L"name", T(Text::AppName)}, {L"error", e}}), MB_ICONWARNING | MB_OK);
}

int Ruleaza(HINSTANCE instanta) {
    aero::i18n::Seteaza(aero::i18n::DinSistem());

    // the package inside, verified before anything is written
    const HRSRC rs = FindResourceW(instanta, MAKEINTRESOURCEW(IDR_PAYLOAD), MAKEINTRESOURCEW(10 /* RT_RCDATA */));
    const HGLOBAL rg = rs ? LoadResource(instanta, rs) : nullptr;
    const void* pachet = rg ? LockResource(rg) : nullptr;
    const std::size_t n = rs ? SizeofResource(instanta, rs) : 0;
    if (!pachet || n == 0) {
        Mesaj(nullptr, T(Text::SetupNoPackage), MB_ICONERROR | MB_OK);
        return 2;
    }
    const std::uint8_t* cheie = aero::update::CheiaDeIncredere();
    aero::update::Manifest m;
    std::string eticheta8;
    if (!aero::update::CitestePachet(pachet, n, cheie, m, eticheta8)) {
        Mesaj(nullptr, T(Text::SetupDamaged), MB_ICONERROR | MB_OK);
        return 2;
    }
    const std::wstring eticheta = aero::json::Utf16(eticheta8);
    if (m.arhitectura != (Windows64() ? "x64" : "x86")) {  // the 32-bit installer on a 64-bit Windows
        Mesaj(nullptr, MesajPachet(m.arhitectura == "x86" ? aero::update::Problema::Pentru32 : aero::update::Problema::Pentru64, m),
              MB_ICONERROR | MB_OK);
        return 2;
    }
    if (!aero::update::MergePe(m, aero::update::WindowsulDeAcum())) {
        Mesaj(nullptr, MesajPachet(aero::update::Problema::Windows, m), MB_ICONERROR | MB_OK);
        return 2;
    }

    // where: for this Windows user, or portable
    PWSTR la = nullptr;
    std::wstring local;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &la)) && la) local = la;
    if (la) CoTaskMemFree(la);
    const aero::update::Tinta utilizator = aero::update::TintaUtilizator(local);
    aero::setup::DateFereastra d;
    d.eticheta = eticheta;
    d.cale = utilizator.loc.radacina;
    if (DialogBoxParamW(instanta, MAKEINTRESOURCEW(IDD_SETUP), nullptr, &aero::setup::ProcFereastra, reinterpret_cast<LPARAM>(&d)) != IDOK)
        return 1;
    aero::update::Tinta t = utilizator;
    if (d.portabil) {
        for (;;) {  // never over an installed launcher, nor where updates could not be installed: another folder, or Cancel
            const std::wstring cerut = AlegeDosar(), ales = aero::fs::CaleCompleta(cerut);
            if (cerut.empty()) return 1;
            if (ales.empty()) {  // too long to be used at all: said, not taken for a Cancel
                Mesaj(nullptr, F(Text::SetupFailed, {{L"label", eticheta}, {L"error", T(Text::WhyPathTooLong)}}), MB_ICONINFORMATION | MB_OK);
                continue;
            }
            aero::update::VerdictCale cale;
            const aero::update::Alegere a = aero::update::AlegePortabil(ales, t, cale);
            if (a == aero::update::Alegere::Buna) break;
            Mesaj(nullptr, a == aero::update::Alegere::Instalata ? std::wstring(T(Text::SetupPortableOverInstalled)) : CalePreaLunga(cale), MB_ICONINFORMATION | MB_OK);
        }
    } else if (local.empty()) {
        Mesaj(nullptr, T(Text::StartNoLocalAppData), MB_ICONERROR | MB_OK);
        return 2;
    } else if (const aero::update::VerdictCale cale = aero::update::VerificaCaile(t.loc); !cale.ok) {  // a very long user name: only Portable is left
        Mesaj(nullptr, CalePreaLunga(cale), MB_ICONERROR | MB_OK);
        return 2;
    }
    aero::reg::SeteazaPortabil(t.portabil);
    if (!aero::fs::PermiteDosar(t.loc.radacina) || !aero::fs::PermiteDosar(t.loc.date)) {
        Mesaj(nullptr, F(Text::SetupFailed, {{L"label", eticheta}, {L"error", T(Text::WhyPathTooLong)}}), MB_ICONERROR | MB_OK);
        return 2;
    }

    // a newer version already there: only with a yes (No first)
    aero::update::Instalat i = aero::update::CeEInstalat(t.loc, cheie);
    const auto PesteEa = [&] {
        return Mesaj(nullptr, F(Text::SetupNewerInstalled, {{L"installed", aero::json::Utf16(i.eticheta)}, {L"label", eticheta}}),
                     MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) == IDYES;
    };
    // the launcher that uses this folder must be closed: its files are about to be replaced. false = the person gives up
    const auto LauncherInchis = [&] {
        for (const std::wstring& date : aero::update::DateFolosite(t, utilizator))
            while (aero::app::SeFoloseste(date))
                if (Mesaj(nullptr, T(Text::SetupRunning), MB_ICONINFORMATION | MB_RETRYCANCEL) != IDRETRY) return false;
        return true;
    };
    if ((aero::update::CereConfirmare(i, m) && !PesteEa()) || !LauncherInchis()) return 1;

    aero::update::RezultatSetup r;
    for (;;) {
        aero::setup::CuFereastraDeLucru(
            instanta, F(t.portabil ? Text::SetupWorkingUnpack : Text::SetupWorkingInstall, {{L"label", eticheta}}), SW_SHOW,
            [&] { r = aero::update::InstaleazaComplet(pachet, n, t, Windows64(), cheie, &i); });
        if (r.maiNoua.exista) {  // an update has ended in the meantime: another version is there than the one that was looked at above
            i = r.maiNoua;
            if (!PesteEa() || !LauncherInchis()) return 1;  // that update has started the launcher when it was over
            continue;
        }
        if (r.ok || r.fisierFolosit.empty()) break;
        std::wstring fisier = aero::json::Utf16(r.fisierFolosit);
        for (wchar_t& c : fisier)
            if (c == L'/') c = L'\\';
        if (Mesaj(nullptr, F(Text::SetupFileInUse, {{L"file", fisier}}), MB_ICONWARNING | MB_RETRYCANCEL) != IDRETRY) return 1;
    }
    if (!r.ok) {
        std::wstring text;
        if (r.problema != aero::update::Problema::Niciuna) text = MesajPachet(r.problema, m);
        else if (r.restaurat) text = T(Text::UpdateRolledBack);
        else if (r.amestec) text = T(Text::UpdateRollbackFailed);  // what helps now, not which file it was
        else text = F(Text::SetupFailed, {{L"label", eticheta}, {L"error", aero::i18n::DeCe(r.detaliu)}});
        Mesaj(nullptr, text, MB_ICONERROR | MB_OK);
        return 2;
    }

    if (!t.portabil) {
        std::wstring e;
        const bool inregistrat = aero::app::Inregistreaza(aero::app::DatePentru(m, eticheta, t.loc), &e);
        aero::app::CreeazaScurtatura(t.loc.radacina, nullptr);  // only a convenience: the launcher works without it
        if (!inregistrat) Mesaj(nullptr, F(Text::SetupNotRegistered, {{L"label", eticheta}, {L"error", e}}), MB_ICONWARNING | MB_OK);
    }
    Mesaj(nullptr, F(t.portabil ? Text::SetupUnpacked : Text::SetupDone, {{L"label", eticheta}}), MB_ICONINFORMATION | MB_OK);
    PornesteLauncher(t.loc.radacina);
    return 0;
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int) {
    // The Windows check is the very first thing, before any question or file written (blocked, Windows 7 without SP1 included ->
    // the message and ExitProcess(1))
    aero::os::VerificaLaPornire();
    aero::fs::Rabdare(2000);  // as the updater: what is written here is looked at by an antivirus too
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const int cod = Ruleaza(instance);
    if (SUCCEEDED(com)) CoUninitialize();
    return cod;
}
