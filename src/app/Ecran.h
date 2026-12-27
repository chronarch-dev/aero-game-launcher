// Aero Game Launcher - which program has the whole screen, when Windows says that one has it: its file name, for the person who has to close it.
#pragma once
#include <windows.h>
#include <shellapi.h>

#include <functional>
#include <optional>
#include <string>

namespace aero::app {

bool AcoperaTot(const RECT& fereastra, const RECT& ecran);  // every pixel of it: a maximized window leaves the taskbar out
std::wstring FaraCale(const std::wstring& cale);            // the file name alone
// The program of the window in front, when that covers its whole monitor. "" = nobody can say: the one in front does not, or it is the desktop itself
std::wstring CineTineEcranul();
// SHQueryUserNotificationState, 1 to 7: 1 = locked, 2 and 3 = something has the whole screen. 0 = Windows did not say. `Din` = whom to ask: a free PC says "free" whatever
// becomes of the answer, so the tests ask somebody else as well
int StareaEcranuluiDin(HRESULT(WINAPI* intreaba)(QUERY_USER_NOTIFICATION_STATE*));
int StareaEcranului();
// Is something of another program over a part of a window? 25 points of it, five by five, a tenth of its size away from its edges (the taskbar is not asked about), and whose window is seen at
// each. `Din` = whom to ask: 0 = nobody's window is there, which is not ours either
bool AcoperitaDin(const RECT& zona, DWORD alNostru, const std::function<DWORD(POINT)>& alCui);
bool Acoperita(HWND fereastra);  // its client area, WindowFromPoint and the number of this process, or of another start of this same exe: the game beside it
// SystemParametersInfo: after how many seconds the screen saver begins; 0 = it is off, nullopt = Windows did not say. Only read. Windows 7 says that it is on also when none was chosen
std::optional<unsigned> ProtectiaEcranului();

}  // namespace aero::app
