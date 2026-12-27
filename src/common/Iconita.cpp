// Aero Game Launcher - see Iconita.h.
#include "common/Iconita.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace aero::iconita {
namespace {

HICON Incarca(int n) {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kResursa), IMAGE_ICON, n, n, LR_DEFAULTCOLOR));
}

}  // namespace

Fereastra::~Fereastra() {
    if (mare_) DestroyIcon(mare_);
    if (mica_) DestroyIcon(mica_);
}

void Fereastra::Pune(HWND h, int mare, int mica) {
    const auto una = [h](HICON& veche, WPARAM care, int n) {
        const HICON noua = Incarca(n);
        if (!noua) return;
        SendMessageW(h, WM_SETICON, care, reinterpret_cast<LPARAM>(noua));
        if (veche) DestroyIcon(veche);  // only now: until here the window was showing it
        veche = noua;
    };
    una(mare_, ICON_BIG, mare);
    una(mica_, ICON_SMALL, mica);
}

std::vector<int> Marimi(HMODULE m) {
    std::vector<int> r;
    const HRSRC grup = FindResourceW(m, MAKEINTRESOURCEW(kResursa), RT_GROUP_ICON);
    const HGLOBAL g = grup ? LoadResource(m, grup) : nullptr;
    const auto* p = g ? static_cast<const std::uint8_t*>(LockResource(g)) : nullptr;
    const std::size_t marime = grup ? SizeofResource(m, grup) : 0;
    if (!p || marime < 6) return r;
    // GRPICONDIR: reserved, type, count; then 14 bytes for each picture, its width first (0 = 256) and its RT_ICON number last
    std::uint16_t n = 0;
    std::memcpy(&n, p + 4, 2);
    for (std::size_t i = 0; i < n && 6 + (i + 1) * 14 <= marime; ++i) {
        const std::uint8_t* e = p + 6 + i * 14;
        std::uint16_t id = 0;
        std::memcpy(&id, e + 12, 2);
        if (FindResourceW(m, MAKEINTRESOURCEW(id), RT_ICON)) r.push_back(e[0] ? e[0] : 256);
    }
    std::sort(r.begin(), r.end());
    return r;
}

}  // namespace aero::iconita
