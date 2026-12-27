// Aero Game Launcher - which drives the library walks for games: the PC's own fixed partitions, C: included. Never a USB disk (it
// calls itself "fixed" too), a network drive, a CD or DVD (real or virtual), a memory card, or a partition that does not answer.
// What Windows is asked stays apart from the decision, so the tests decide without any real drive and count what was asked:
//  - Litere: the letters and their type; no drive is touched, so the window may ask it;
//  - Intreaba: is the volume ready, and on which bus; only for fixed drives, on the scan's own thread (a disk may have to wake up).
#pragma once
#include <string>
#include <vector>

#include "app/Biblioteca.h"

namespace aero::app {

struct InfoDisc {
    std::wstring radacina;  // "C:\\"
    unsigned tip = 0;       // GetDriveTypeW: DRIVE_FIXED, DRIVE_REMOTE, DRIVE_CDROM ...
    bool gata = false;      // its volume answers (formatted, unlocked)
    int magistrala = -1;    // STORAGE_BUS_TYPE (BusTypeUsb ...); -1 = not asked, or the driver did not say
};

class CititorDiscuri {
public:
    virtual ~CititorDiscuri() = default;
    virtual std::vector<std::wstring> Radacini() = 0;
    virtual unsigned Tip(const std::wstring& radacina) = 0;
    virtual bool Gata(const std::wstring& radacina) = 0;
    virtual int Magistrala(const std::wstring& radacina) = 0;
};

// Windows itself. No "There is no disk in the drive" window ever comes up from it, and no administrator rights are needed.
class CititorWindows : public CititorDiscuri {
public:
    std::vector<std::wstring> Radacini() override;
    unsigned Tip(const std::wstring& radacina) override;
    bool Gata(const std::wstring& radacina) override;
    int Magistrala(const std::wstring& radacina) override;
};

std::vector<InfoDisc> Litere(CititorDiscuri& c);
// `o` = the search it is asked for: once that is stopped, no other drive is asked
void Intreaba(CititorDiscuri& c, std::vector<InfoDisc>& discuri, const OptiuniScanare& o);
// The decision. A bus the driver did not name is not USB: an inside disk behind an unusual controller is still walked. In which order they are walked,
// and which letters are the same place: OrdineDiscuri (app/Biblioteca.h)
std::vector<std::wstring> DiscuriDeScanat(const std::vector<InfoDisc>& discuri);
// The whole search as the window starts it, on the scan's own thread: the letters (`litere`; none = `o.discuri` are walked as they are) are asked, the ones
// that are not walked are emptied in `o.discuri`, their place kept, and then Scaneaza. A fixed one that does not answer (locked) is told in StatScanare::nevazute: its games stay.
// One set of options for all of it: Stop is heard everywhere
std::vector<Joc> Cauta(CititorDiscuri& c, std::vector<InfoDisc> litere, OptiuniScanare o, StatScanare* stat);

// Does this copy walk the drives at all? An installed one, yes; a portable one only looks in the folders it was given
// (--scan-real: the automatic test on the Windows 7 test PC).
constexpr bool CautaPeDiscuri(bool portabil, bool scanReal) { return !portabil || scanReal; }

}  // namespace aero::app
