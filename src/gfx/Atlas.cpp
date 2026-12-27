// Aero Game Launcher - the atlas. See Atlas.h. Regions are packed on shelves (rows), left to right.
#include "gfx/Atlas.h"

#include <algorithm>
#include <cstring>

namespace aero::gfx {
namespace {
constexpr int kAlb = 4;  // the white block, top-left
}

Atlas::Atlas() : pixeli_(static_cast<std::size_t>(kLatura) * kLatura, 0) {
    Goleste();
    goliri_ = 0;  // the first fill is not "full"
}

void Atlas::Goleste() {
    std::fill(pixeli_.begin(), pixeli_.end(), 0u);
    for (int y = 0; y < kAlb; ++y)
        for (int x = 0; x < kAlb; ++x) pixeli_[static_cast<std::size_t>(y) * kLatura + x] = 0xFFFFFFFFu;
    raftX_ = kAlb + 1;
    raftY_ = 0;
    raftH_ = kAlb;
    glife_.clear();
    ++versiune_;
    ++goliri_;
}

bool Atlas::Aloca(int w, int h, RegiuneAtlas& out) {
    out = RegiuneAtlas{};
    if (w <= 0 || h <= 0) return true;  // nothing to store (a space): an empty region
    if (w > kLatura - 2 || h > kLatura - 2) return false;
    int x = raftX_, y = raftY_, inalt = raftH_;
    if (x + w + 1 > kLatura) {  // the next shelf
        y += inalt + 1;
        x = 0;
        inalt = 0;
    }
    if (y + h + 1 > kLatura) return false;  // refused: the shelves stay as they were (a smaller region may still fit)
    out.x = x;
    out.y = y;
    out.w = w;
    out.h = h;
    raftX_ = x + w + 1;
    raftY_ = y;
    raftH_ = h > inalt ? h : inalt;
    return true;
}

void Atlas::Scrie(const RegiuneAtlas& r, const std::uint32_t* bgra, int pas) {
    if (r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0 || r.x + r.w > kLatura || r.y + r.h > kLatura) return;
    for (int y = 0; y < r.h; ++y)
        std::memcpy(&pixeli_[static_cast<std::size_t>(r.y + y) * kLatura + r.x], bgra + static_cast<std::size_t>(y) * pas,
                    static_cast<std::size_t>(r.w) * 4);
    ++versiune_;
}

}  // namespace aero::gfx
