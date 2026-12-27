// Aero Game Launcher - the processor time of the whole PC, and whose it was: this process', that of the programs it measures, that of dwm.exe (which puts
// every window on the screen, ours too), and the others'. Only reads, without administrator rights; what Windows does not say is std::nullopt, never a guess.
#pragma once
#include <windows.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace aero::app {

// A process of this session, as Windows lists it to anybody
struct ProcesPc {
    DWORD pid = 0;
    std::wstring nume;
    std::uint64_t timp = 0;  // the processor time it has used, kernel and user, 100 ns
};
std::optional<std::vector<ProcesPc>> ProcesePc();
std::wstring CaleProces(DWORD pid);  // "" = Windows does not say (another account's)

struct TimpiPc {
    std::uint64_t kernelCuLiber = 0, utilizator = 0, liber = 0;  // GetSystemTimes: the kernel's time has the idle one in it
    std::uint64_t ai = 0;                                        // this process'
    struct Dwm {
        DWORD pid = 0;
        std::uint64_t timp = 0;
    };
    std::optional<Dwm> dwm;
};
// The dwm.exe of Windows among all the processes of this session, and not another program with its name. Windows 7 says where it lies: in the system folder.
// Newer ones say its time but not its place, so it is found by what is left: `compus` (Windows puts the windows together) means that it runs in this
// session; the programs of that name that are known to lie elsewhere are not it; exactly one left is it. More than one left, or none: nobody can say
std::optional<TimpiPc::Dwm> GasesteDwm(const std::vector<ProcesPc>& procese, const std::function<std::wstring(DWORD)>& cale, bool compus);
TimpiPc TimpiAcum();

// Of the whole processor, between two moments. dwm.exe: nullopt = Windows does not say, or it is not the same one any more
std::optional<double> DwmProcent(const TimpiPc& a, const TimpiPc& b);
// The other programs: all but the idle time, this process, `masurate` (what the measured programs used meanwhile, 100 ns) and dwm.exe. When nobody can say
// what dwm.exe used, it stays among them
std::optional<double> AltiiProcent(const TimpiPc& a, const TimpiPc& b, std::uint64_t masurate);

}  // namespace aero::app
