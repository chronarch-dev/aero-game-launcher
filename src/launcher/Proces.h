// Aero Game Launcher - what the selftest and the requirements tool both say about this process and about the Windows it is on.
#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "common/Fs.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "common/WindowsVersion.h"

namespace aero::launcher {

inline FILETIME PornireProces() {
    FILETIME c{}, e{}, k{}, u{};
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return c;
}

inline std::int64_t MsDeLaPornire() {
    const FILETIME c = PornireProces();
    FILETIME a{};
    GetSystemTimeAsFileTime(&a);
    const ULARGE_INTEGER x{{a.dwLowDateTime, a.dwHighDateTime}}, y{{c.dwLowDateTime, c.dwHighDateTime}};
    return x.QuadPart > y.QuadPart ? static_cast<std::int64_t>((x.QuadPart - y.QuadPart) / 10000) : 0;
}

inline std::string ShaFisier(const std::wstring& cale) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(cale, b, 512u << 20, &e)) return "";
    try {
        return sha256::Hex(sha256::Calculeaza(b.data(), b.size()));
    } catch (...) {
        return "";
    }
}

// "Windows 7 SP1 (6.1.7601)"
inline std::string NumeOs(const os::Decizie& w) {
    const os::Profil p = os::Citeste();
    return json::Utf8(w.nume) + " (" + std::to_string(p.major) + "." + std::to_string(p.minor) + "." + std::to_string(w.build) + ")";
}

}  // namespace aero::launcher
