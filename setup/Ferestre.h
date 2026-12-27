// Aero Game Launcher - the installer's two windows: the question (Install or Portable) and the one shown while the files are written.
// Apart from main.cpp so that AeroTests can open them, hidden: the texts, the buttons, Esc and Alt+F4.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

namespace aero::setup {

// the question; its address is the lParam of DialogBoxParamW(IDD_SETUP, ProcFereastra)
struct DateFereastra {
    std::wstring eticheta, cale;
    bool portabil = false;  // the answer
    HFONT gros = nullptr;
};
INT_PTR CALLBACK ProcFereastra(HWND h, UINT m, WPARAM w, LPARAM l);

// Runs `lucru` on its own thread and returns when it is done. Until then a window with `text` stays alive on this thread ("not
// responding" never shows) and cannot be closed: what is being written must end, one way or the other. `arata` = SW_SHOW, or SW_HIDE in
// the tests.
void CuFereastraDeLucru(HINSTANCE instanta, const std::wstring& text, int arata, const std::function<void()>& lucru);

}  // namespace aero::setup
