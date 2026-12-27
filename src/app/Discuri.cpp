// Aero Game Launcher - see Discuri.h.
#include "app/Discuri.h"

#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <cstddef>
#include <cwchar>
#include <set>

#include "common/Fs.h"

namespace aero::app {

std::vector<std::wstring> CititorWindows::Radacini() {
    std::vector<std::wstring> r;
    wchar_t buf[256] = {};
    const DWORD n = GetLogicalDriveStringsW(255, buf);
    for (const wchar_t* p = buf; n && n < 255 && *p; p += std::wcslen(p) + 1) r.emplace_back(p);
    return r;
}

unsigned CititorWindows::Tip(const std::wstring& radacina) { return GetDriveTypeW(radacina.c_str()); }

bool CititorWindows::Gata(const std::wstring& radacina) {
    const fs::FaraFerestre f;
    return GetVolumeInformationW(radacina.c_str(), nullptr, 0, nullptr, nullptr, nullptr, nullptr, 0) != FALSE;
}

int CititorWindows::Magistrala(const std::wstring& radacina) {
    if (radacina.size() < 2 || radacina[1] != L':') return -1;
    const fs::FaraFerestre f;
    // the volume, opened with no access at all: enough to ask about its device, and it needs no administrator rights
    const std::wstring volum = L"\\\\.\\" + radacina.substr(0, 2);
    const HANDLE h = CreateFileW(volum.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return -1;
    STORAGE_PROPERTY_QUERY q{};
    q.PropertyId = StorageDeviceProperty;
    q.QueryType = PropertyStandardQuery;
    alignas(STORAGE_DEVICE_DESCRIPTOR) unsigned char buf[1024] = {};
    DWORD n = 0;
    const BOOL ok = DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, buf, sizeof buf, &n, nullptr);
    CloseHandle(h);
    if (!ok || n < offsetof(STORAGE_DEVICE_DESCRIPTOR, BusType) + sizeof(STORAGE_BUS_TYPE)) return -1;
    return static_cast<int>(reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buf)->BusType);
}

std::vector<InfoDisc> Litere(CititorDiscuri& c) {
    std::vector<InfoDisc> r;
    for (const std::wstring& rad : c.Radacini()) {
        InfoDisc d;
        d.radacina = rad;
        d.tip = c.Tip(rad);
        r.push_back(d);
    }
    return r;
}

void Intreaba(CititorDiscuri& c, std::vector<InfoDisc>& discuri, const OptiuniScanare& o) {
    for (InfoDisc& d : discuri) {
        if (CerutaOprirea(o)) return;
        if (d.tip != DRIVE_FIXED) continue;
        d.gata = c.Gata(d.radacina);
        if (d.gata) d.magistrala = c.Magistrala(d.radacina);
    }
}

std::vector<std::wstring> DiscuriDeScanat(const std::vector<InfoDisc>& discuri) {
    std::vector<std::wstring> r;
    for (const InfoDisc& d : discuri)
        if (d.tip == DRIVE_FIXED && d.gata && d.magistrala != static_cast<int>(BusTypeUsb)) r.push_back(d.radacina);
    return r;
}

std::vector<Joc> Cauta(CititorDiscuri& c, std::vector<InfoDisc> litere, OptiuniScanare o, StatScanare* stat) {
    std::set<std::wstring> tacute;  // the PC's own drives that do not answer today (locked, damaged): nobody sees that their games are gone
    if (!litere.empty()) {
        Intreaba(c, litere, o);
        const std::vector<std::wstring> bune = DiscuriDeScanat(litere);
        for (std::wstring& d : o.discuri)
            if (std::find(bune.begin(), bune.end(), d) == bune.end()) d.clear();
        for (const InfoDisc& d : litere)
            if (d.tip == DRIVE_FIXED && !d.gata) {
                std::wstring loc = d.radacina;
                CharLowerBuffW(loc.data(), static_cast<DWORD>(loc.size()));
                tacute.insert(std::move(loc));
            }
    }
    StatScanare local;
    StatScanare& s = stat ? *stat : local;
    std::vector<Joc> r = Scaneaza(o, &s);
    if (!s.neintrebate) {  // else some of them were not asked
        s.tacute.insert(tacute.begin(), tacute.end());
        s.nevazute.insert(tacute.begin(), tacute.end());
    }
    return r;
}

}  // namespace aero::app
