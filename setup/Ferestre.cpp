// Aero Game Launcher - see Ferestre.h.
#include "Ferestre.h"

#include <thread>

#include "common/I18n.h"
#include "common/Iconita.h"
#include "resource.h"

namespace aero::setup {

using aero::i18n::F;
using aero::i18n::T;
using aero::i18n::Text;

namespace {

// one window at a time: the second one takes the place of the first
void PuneIconita(HWND h) {
    static iconita::Fereastra f;
    f.Pune(h, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CXSMICON));
}

}  // namespace

INT_PTR CALLBACK ProcFereastra(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* d = reinterpret_cast<DateFereastra*>(GetWindowLongPtrW(h, DWLP_USER));
    switch (m) {
        case WM_INITDIALOG: {
            d = reinterpret_cast<DateFereastra*>(l);
            SetWindowLongPtrW(h, DWLP_USER, l);
            PuneIconita(h);
            SetWindowTextW(h, T(Text::AppName));
            SetDlgItemTextW(h, IDC_TITLU, F(Text::SetupTitle, {{L"label", d->eticheta}}).c_str());
            // the title a little bigger and bold, from the window's own font (the same face on every Windows)
            LOGFONTW lf{};
            if (const auto f = reinterpret_cast<HFONT>(SendMessageW(h, WM_GETFONT, 0, 0)); f && GetObjectW(f, sizeof lf, &lf)) {
                lf.lfWeight = FW_BOLD;
                lf.lfHeight = lf.lfHeight * 5 / 4;
                d->gros = CreateFontIndirectW(&lf);
                if (d->gros) SendDlgItemMessageW(h, IDC_TITLU, WM_SETFONT, reinterpret_cast<WPARAM>(d->gros), TRUE);
            }
            SetDlgItemTextW(h, IDC_INSTALEAZA, T(Text::SetupInstall));
            SetDlgItemTextW(h, IDC_INSTALEAZA_INDICIU, F(Text::SetupInstallHint, {{L"path", d->cale}}).c_str());
            SetDlgItemTextW(h, IDC_PORTABIL, T(Text::SetupPortable));
            SetDlgItemTextW(h, IDC_PORTABIL_INDICIU, T(Text::SetupPortableHint));
            SetDlgItemTextW(h, IDOK, T(Text::SetupInstall));
            SetDlgItemTextW(h, IDCANCEL, T(Text::Cancel));
            CheckDlgButton(h, IDC_INSTALEAZA, BST_CHECKED);
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(w) == IDOK && d) {
                d->portabil = IsDlgButtonChecked(h, IDC_PORTABIL) == BST_CHECKED;
                EndDialog(h, IDOK);
                return TRUE;
            }
            if (LOWORD(w) == IDCANCEL) {
                EndDialog(h, IDCANCEL);
                return TRUE;
            }
            // the button says what will happen: Install, or Unpack into the folder the person picks next
            if ((LOWORD(w) == IDC_INSTALEAZA || LOWORD(w) == IDC_PORTABIL) && HIWORD(w) == BN_CLICKED) {
                SetDlgItemTextW(h, IDOK, T(IsDlgButtonChecked(h, IDC_PORTABIL) == BST_CHECKED ? Text::SetupUnpack : Text::SetupInstall));
                return TRUE;
            }
            break;
        case WM_DESTROY:
            if (d && d->gros) {
                DeleteObject(d->gros);
                d->gros = nullptr;
            }
            break;
        default: break;
    }
    return FALSE;
}

namespace {

INT_PTR CALLBACK ProcLucru(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_INITDIALOG:
            PuneIconita(h);
            SetWindowTextW(h, T(Text::AppName));
            SetDlgItemTextW(h, IDC_LUCREAZA, reinterpret_cast<const std::wstring*>(l)->c_str());
            return TRUE;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            SetWindowLongPtrW(h, DWLP_MSGRESULT, TRUE);
            return TRUE;
        case WM_CLOSE: return TRUE;                         // Alt+F4: nothing
        case WM_COMMAND: return LOWORD(w) == IDCANCEL;      // Esc: nothing
        default: return FALSE;
    }
}

}  // namespace

void CuFereastraDeLucru(HINSTANCE instanta, const std::wstring& text, int arata, const std::function<void()>& lucru) {
    const HWND h = CreateDialogParamW(instanta, MAKEINTRESOURCEW(IDD_LUCREAZA), nullptr, &ProcLucru, reinterpret_cast<LPARAM>(&text));
    if (h) {
        ShowWindow(h, arata);
        UpdateWindow(h);
    }
    std::thread fir(lucru);
    const HANDLE f = fir.native_handle();
    // WAIT_OBJECT_0 = the work is done; + 1 = the window has messages; anything else = the wait failed: join() still waits for the work
    while (MsgWaitForMultipleObjects(1, &f, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (h && IsDialogMessageW(h, &m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    fir.join();
    if (h) DestroyWindow(h);
}

}  // namespace aero::setup
