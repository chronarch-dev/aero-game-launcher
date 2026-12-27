// Aero Game Launcher - the icon file (src\common\aero.ico, drawn by tools/make_icon.py): the eight sizes, each a picture of its own with
// clear corners and a bright "A". That the .exe files carry it and the window shows it is the selftest's ui.icon.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Json.h"
#include "common/Fs.h"
#include "common/Iconita.h"

namespace aero::test {
namespace {

template <class T>
T Citeste(const std::vector<std::uint8_t>& b, std::size_t la) {
    T v{};
    if (la + sizeof v <= b.size()) std::memcpy(&v, b.data() + la, sizeof v);
    return v;
}

// 0-255, from a BGRA pixel
int Lumina(const std::uint8_t* p) { return (p[0] * 11 + p[1] * 59 + p[2] * 30) / 100; }

}  // namespace

void TestIconita() {
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    const std::wstring cale = fs::CaleCompleta(exe.substr(0, exe.find_last_of(L'\\')) + L"\\..\\..\\..\\src\\common\\aero.ico");
    std::vector<std::uint8_t> b;
    std::string e;
    AERO_CHECK(fs::CitesteFisier(cale, b, 1u << 20, &e));
    const int marimi[] = {16, 20, 24, 32, 40, 48, 64, 256};
    AERO_CHECK(Citeste<std::uint16_t>(b, 0) == 0 && Citeste<std::uint16_t>(b, 2) == 1 && Citeste<std::uint16_t>(b, 4) == std::size(marimi));
    std::size_t urmator = 6 + 16 * std::size(marimi);
    for (std::size_t i = 0; i < std::size(marimi); ++i) {
        const std::size_t la = 6 + 16 * i, n = static_cast<std::size_t>(marimi[i]);
        const std::uint32_t lung = Citeste<std::uint32_t>(b, la + 8), start = Citeste<std::uint32_t>(b, la + 12);
        AERO_CHECK(Citeste<std::uint8_t>(b, la) == n % 256 && Citeste<std::uint8_t>(b, la + 1) == n % 256 && Citeste<std::uint16_t>(b, la + 6) == 32);
        AERO_CHECK(start == urmator && start + static_cast<std::size_t>(lung) <= b.size());
        urmator = start + static_cast<std::size_t>(lung);
        if (urmator > b.size()) return;
        if (n == 256) {
            AERO_CHECK(std::memcmp(b.data() + start, "\x89PNG\r\n\x1a\n", 8) == 0);
            continue;
        }
        const std::size_t masca = (n + 31) / 32 * 4 * n;
        AERO_CHECK(Citeste<std::uint32_t>(b, start) == 40 && Citeste<std::uint32_t>(b, start + 4) == n && Citeste<std::uint32_t>(b, start + 8) == 2 * n);
        AERO_CHECK(Citeste<std::uint16_t>(b, start + 14) == 32 && lung == 40 + 4 * n * n + masca);
        if (lung != 40 + 4 * n * n + masca) return;
        const auto pixel = [&](std::size_t x, std::size_t y) { return b.data() + start + 40 + 4 * ((n - 1 - y) * n + x); };  // bottom row first
        AERO_CHECK(pixel(0, 0)[3] < 128 && pixel(n - 1, 0)[3] < 128 && pixel(0, n - 1)[3] < 128 && pixel(n - 1, n - 1)[3] < 128);
        AERO_CHECK(pixel(n / 2, n / 2)[3] == 255 && pixel(n / 2, n / 8)[3] == 255);  // the plate, under its edge
        // the top of the "A" against the glass beside it, on the same row
        const std::size_t rand = n * 35 / 100;
        AERO_CHECK(Lumina(pixel(n / 2, rand)) >= 225 && Lumina(pixel(n / 5, rand)) <= 200);
    }
    AERO_CHECK(urmator == b.size());

    // the programs built beside AeroTests.exe carry it, every size
    const std::wstring dosar = exe.substr(0, exe.find_last_of(L'\\'));
    for (const wchar_t* nume : {L"\\AeroSetup.exe", L"\\app\\AeroGame.exe", L"\\app\\AeroUpdater.exe"}) {
        const HMODULE m = LoadLibraryExW((dosar + nume).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
        if (!m) {
            Sarite(1, (json::Utf8(nume + 1) + " is not built here, its icon was not checked").c_str());
            continue;
        }
        AERO_CHECK(iconita::Marimi(m) == std::vector<int>(std::begin(marimi), std::end(marimi)));
        FreeLibrary(m);
    }
}

}  // namespace aero::test
