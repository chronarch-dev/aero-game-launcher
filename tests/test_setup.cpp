// Tests: the installer's two windows (setup\Ferestre), opened hidden: the button follows the choice, every text fits its place in every
// language, and the window shown while the files are written stays alive and cannot be closed. Nothing is installed here
// (test_instalator.cpp does the work itself, in a folder).
#include <windows.h>
#include <objbase.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../setup/Ferestre.h"
#include "../setup/resource.h"
#include "Test.h"
#include "common/BuildInfo.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "gfx/Png.h"

namespace aero::test {
namespace {

using aero::i18n::F;
using aero::i18n::Limba;
using aero::i18n::T;
using aero::i18n::Text;

std::wstring TextDin(HWND h, int id) {
    wchar_t b[512] = {};
    GetDlgItemTextW(h, id, b, 512);
    return b;
}

// a control whose text does not fit it, in its own font: its text goes into *l
BOOL CALLBACK VerificaIncape(HWND c, LPARAM l) {
    wchar_t text[512] = {}, clasa[32] = {};
    GetWindowTextW(c, text, 512);
    GetClassNameW(c, clasa, 32);
    if (!text[0]) return TRUE;
    RECT r{};
    GetClientRect(c, &r);
    const bool buton = lstrcmpiW(clasa, L"Button") == 0;
    const bool radio = buton && (GetWindowLongW(c, GWL_STYLE) & BS_TYPEMASK) == BS_AUTORADIOBUTTON;
    const HDC dc = GetDC(c);
    const HGDIOBJ vechi = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(c, WM_GETFONT, 0, 0)));
    RECT m{0, 0, buton ? 0 : r.right, 0};
    DrawTextW(dc, text, -1, &m, DT_CALCRECT | (buton ? DT_SINGLELINE : DT_WORDBREAK));
    SelectObject(dc, vechi);
    ReleaseDC(c, dc);
    const LONG margine = radio ? GetSystemMetrics(SM_CXMENUCHECK) + 8 : buton ? 12 : 0;  // the circle; the button's edges
    if (m.right + margine > r.right || m.bottom > r.bottom) *reinterpret_cast<std::wstring*>(l) += std::wstring(L" [") + text + L"]";
    return TRUE;
}

void Incape(HWND h) {
    std::wstring rele;
    EnumChildWindows(h, &VerificaIncape, reinterpret_cast<LPARAM>(&rele));
    if (!rele.empty()) std::printf("  does not fit:%s\n", json::Utf8(rele).c_str());
    AERO_CHECK(rele.empty());
}

// samples for the eyes (not compared): mostre_setup\<lang>_<name>.png, drawn without showing the window
void Mostra(HWND h, const std::wstring& nume) {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\')) + L"\\mostre_setup";
    fs::PermiteDosar(dosar);
    std::string e;
    RECT r{};
    GetWindowRect(h, &r);
    const int w = r.right - r.left, i = r.bottom - r.top;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -i, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* biti = nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &biti, nullptr, 0);
    bool scrisa = false;
    if (dc && bmp && biti && fs::CreeazaDosare(dosar, &e)) {
        const HGDIOBJ vechi = SelectObject(dc, bmp);
        SendMessageW(h, WM_PRINT, reinterpret_cast<WPARAM>(dc), PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
        GdiFlush();
        gfx::Imagine img;
        img.Redimensioneaza(w, i);
        const auto* p = static_cast<const std::uint32_t*>(biti);
        for (std::size_t k = 0; k < img.pixeli.size(); ++k) img.pixeli[k] = p[k] | 0xFF000000u;
        std::vector<std::uint8_t> png;
        const std::wstring cale = dosar + L"\\" + json::Utf16(i18n::Cod(i18n::Curenta())) + L"_" + nume + L".png";
        scrisa = gfx::CodificaPng(img, png, &e) && fs::ScrieFisier(cale, png.data(), png.size(), &e);
        SelectObject(dc, vechi);
    }
    if (!scrisa) std::printf("  the sample %ls was not written: %s\n", nume.c_str(), e.c_str());
    AERO_CHECK(scrisa);  // else an old picture would be looked at instead
    if (bmp) DeleteObject(bmp);
    if (dc) DeleteDC(dc);
}

// the question: the button says what will happen
void TestIntrebare() {
    setup::DateFereastra d;
    d.eticheta = L"V1.0 Build 149 (ALEXANDRIA) Pre-release";
    d.cale = L"C:\\Users\\Firstname-MiddleName\\AppData\\Local\\Programs\\AeroGameLauncher";
    const HWND h = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETUP), nullptr, &setup::ProcFereastra,
                                      reinterpret_cast<LPARAM>(&d));
    AERO_CHECK(h != nullptr);
    if (!h) return;
    AERO_CHECK(TextDin(h, IDC_TITLU) == F(Text::SetupTitle, {{L"label", d.eticheta}}));
    AERO_CHECK(TextDin(h, IDCANCEL) == T(Text::Cancel));
    AERO_CHECK(TextDin(h, IDOK) == T(Text::SetupInstall));
    Incape(h);
    Mostra(h, L"install");
    // a real click: Windows itself clears the other choice, and only one of the same group
    const auto Alege = [h](int id) {
        SendMessageW(GetDlgItem(h, id), BM_CLICK, 0, 0);
        const int cealalta = id == IDC_PORTABIL ? IDC_INSTALEAZA : IDC_PORTABIL;
        AERO_CHECK(IsDlgButtonChecked(h, id) == BST_CHECKED && IsDlgButtonChecked(h, cealalta) == BST_UNCHECKED);
    };
    Alege(IDC_PORTABIL);
    AERO_CHECK(TextDin(h, IDOK) == T(Text::SetupUnpack));
    Incape(h);
    Mostra(h, L"portable");
    Alege(IDC_INSTALEAZA);
    AERO_CHECK(TextDin(h, IDOK) == T(Text::SetupInstall));
    // the arrow keys go round the same group, both ways
    for (const BOOL inapoi : {FALSE, TRUE}) {
        const HWND aici = GetDlgItem(h, IDC_INSTALEAZA);
        bool gasit = false;
        HWND c = aici;
        for (int i = 0; i < 8; ++i) {
            c = GetNextDlgGroupItem(h, c, inapoi);
            if (c == aici) break;
            gasit = gasit || c == GetDlgItem(h, IDC_PORTABIL);
        }
        AERO_CHECK(gasit && c == aici);
    }
    // what the installer is told: the choice at the end, not one made on the way
    d.portabil = true;
    SendMessageW(h, WM_COMMAND, IDOK, 0);
    AERO_CHECK(!d.portabil);
    Alege(IDC_PORTABIL);
    SendMessageW(h, WM_COMMAND, IDOK, 0);
    AERO_CHECK(d.portabil);
    DestroyWindow(h);
}

struct Gasita {
    HWND h = nullptr;
};

// the work: on its own thread, while the window answers and refuses to close
void TestLucru(Text text) {
    const DWORD firFereastra = GetCurrentThreadId();
    const std::wstring scris = F(text, {{L"label", L"V1.0 Build 149 (ALEXANDRIA) Pre-release"}});
    DWORD firLucru = 0;
    bool raspunde = true, ramane = false, faraX = false;
    std::wstring arata;
    Gasita g;
    int ori = 0;
    setup::CuFereastraDeLucru(GetModuleHandleW(nullptr), scris, SW_HIDE, [&] {
        ++ori;
        firLucru = GetCurrentThreadId();
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);  // the PNG encoder of the samples
        EnumThreadWindows(firFereastra, [](HWND w, LPARAM l) -> BOOL {
            if (!GetDlgItem(w, IDC_LUCREAZA)) return TRUE;
            reinterpret_cast<Gasita*>(l)->h = w;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&g));
        if (!g.h) {
            if (SUCCEEDED(com)) CoUninitialize();
            return;
        }
        const auto Trimite = [&](UINT m, WPARAM w) {
            DWORD_PTR rez = 0;
            raspunde = SendMessageTimeoutW(g.h, m, w, 0, SMTO_ABORTIFHUNG, 5000, &rez) != 0 && raspunde;
        };
        faraX = (GetWindowLongW(g.h, GWL_STYLE) & WS_SYSMENU) == 0 && !GetDlgItem(g.h, IDOK) && !GetDlgItem(g.h, IDCANCEL);
        arata = TextDin(g.h, IDC_LUCREAZA);
        Incape(g.h);
        Mostra(g.h, text == Text::SetupWorkingInstall ? L"working_install" : text == Text::UpdateInstalling ? L"working_update" : L"working_unpack");
        Trimite(WM_COMMAND, IDCANCEL);      // Esc
        Trimite(WM_SYSCOMMAND, SC_CLOSE);   // Alt+F4
        Trimite(WM_CLOSE, 0);
        ramane = IsWindow(g.h) != FALSE;
        if (SUCCEEDED(com)) CoUninitialize();
    });
    AERO_CHECK(ori == 1 && firLucru != 0 && firLucru != firFereastra);
    AERO_CHECK(g.h != nullptr && raspunde);
    AERO_CHECK(ramane);
    AERO_CHECK(faraX && arata == scris);
    AERO_CHECK(!IsWindow(g.h));  // gone when the work is done
}

// The window comes from the program's own resources, and a program without it works on without a word: both of those that show it have it
void TestFereastraInProgram() {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH)), dosar = exe.substr(0, exe.find_last_of(L'\\'));
    for (const wchar_t* nume : {L"\\AeroSetup.exe", L"\\app\\AeroUpdater.exe"}) {
        const HMODULE m = LoadLibraryExW((dosar + nume).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
        AERO_CHECK(m != nullptr && FindResourceW(m, MAKEINTRESOURCEW(IDD_LUCREAZA), MAKEINTRESOURCEW(5 /* RT_DIALOG */)) != nullptr);
        if (m) FreeLibrary(m);
    }
}

// What each of the three programs says about itself to Windows, and the first thing it does: it knows Windows 7, it never asks for administrator rights,
// and before anything else it looks at the Windows it runs on
void TestCeleTreiPrograme() {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH)), dosar = exe.substr(0, exe.find_last_of(L'\\'));
    for (const wchar_t* nume : {L"\\AeroSetup.exe", L"\\app\\AeroUpdater.exe", L"\\app\\AeroGame.exe"}) {
        const HMODULE m = LoadLibraryExW((dosar + nume).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
        const HRSRC r = m ? FindResourceW(m, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(24 /* RT_MANIFEST */)) : nullptr;
        const HGLOBAL g = r ? LoadResource(m, r) : nullptr;
        const std::string x = g ? std::string(static_cast<const char*>(LockResource(g)), SizeofResource(m, r)) : std::string();
        const auto Are = [&x](const char* ce) { return x.find(ce) != std::string::npos; };
        AERO_CHECK(Are("asInvoker") && !Are("requireAdministrator") && !Are("highestAvailable") && Are("{35138b9a-5d96-4fbd-8e2d-a2440225f93a}") && Are("{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"));
        if (m) FreeLibrary(m);
    }
    const std::wstring rad = fs::CaleCompleta(dosar + L"\\..\\..\\..");
    for (const wchar_t* sursa : {L"\\setup\\main.cpp", L"\\src\\updater\\main.cpp", L"\\src\\launcher\\main.cpp"}) {
        std::vector<std::uint8_t> b;
        std::string e;
        AERO_CHECK(fs::CitesteFisier(rad + sursa, b, 1u << 20, &e));
        std::string s(b.begin(), b.end());
        for (std::size_t p = s.find("//"); p != std::string::npos; p = s.find("//", p)) s.erase(p, s.find('\n', p) - p);
        const std::size_t p = s.find("wWinMain("), inceput = p == std::string::npos ? p : s.find('{', p), sfarsit = s.find(';', inceput);
        AERO_CHECK(sfarsit != std::string::npos && s.substr(inceput, sfarsit - inceput).find("os::VerificaLaPornire()") != std::string::npos);
        // the installer: while the person thinks about the newer version that has just come, the launcher may be opened. Is it closed? Asked after every such question, not once
        if (const std::size_t noua = s.find("if (r.maiNoua.exista)"); std::wstring_view(sursa) == L"\\setup\\main.cpp")
            AERO_CHECK(noua != std::string::npos && s.substr(noua, s.find("continue;", noua) - noua).find("LauncherInchis()") != std::string::npos);
    }
}

}  // namespace

void TestSetup() {
    TestFereastraInProgram();
    TestCeleTreiPrograme();
    const Limba inainte = i18n::Curenta();
    for (const Limba l : i18n::kLimbi) {
        i18n::Seteaza(l);
        TestIntrebare();
        TestLucru(Text::SetupWorkingInstall);
        TestLucru(Text::SetupWorkingUnpack);
        TestLucru(Text::UpdateInstalling);  // the updater's
    }
    i18n::Seteaza(inainte);
}

}  // namespace aero::test
