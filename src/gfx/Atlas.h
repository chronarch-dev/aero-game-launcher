// Aero Game Launcher - the atlas: one 1024 x 1024 BGRA texture (premultiplied) holding every glyph and small image of the
// frame. It is filled on the CPU and each engine uploads it whole when its version changed (that happens in bursts, when new
// text appears; a frame that only moves things uploads nothing). The top-left 4 x 4 pixels are white: plain shapes sample them,
// so every triangle of the frame uses the same texture and the same blend.
#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace aero::gfx {

struct RegiuneAtlas {
    int x = 0, y = 0, w = 0, h = 0;  // pixels in the atlas; w == 0 or h == 0: nothing to draw (a space)
    int dx = 0, dy = 0;              // where the region goes relative to the drawing point (a glyph's offset from its baseline)
};

class Atlas {
public:
    static constexpr int kLatura = 1024;

    Atlas();
    // a free w x h region (1 pixel of space around it); false if the atlas is full: then Goleste() and lay the frame out again
    bool Aloca(int w, int h, RegiuneAtlas& out);
    // writes premultiplied BGRA pixels into a region from Aloca(); `pas` = pixels per source row
    void Scrie(const RegiuneAtlas& r, const std::uint32_t* bgra, int pas);
    void Goleste();  // everything but the white block (and the glyph cache); the version changes

    const std::uint32_t* Pixeli() const { return pixeli_.data(); }
    std::uint64_t Versiune() const { return versiune_; }
    float UAlb() const { return 2.0f / kLatura; }  // the centre of the white block
    float VAlb() const { return 2.0f / kLatura; }
    int Goliri() const { return goliri_; }

    // glyphs already in the atlas, by a key from the text layer (font, size, glyph); emptied with the atlas
    std::unordered_map<std::uint64_t, RegiuneAtlas>& Glife() { return glife_; }

private:
    std::vector<std::uint32_t> pixeli_;
    int raftX_ = 0, raftY_ = 0, raftH_ = 0;  // the shelf being filled
    std::uint64_t versiune_ = 1;
    int goliri_ = 0;
    std::unordered_map<std::uint64_t, RegiuneAtlas> glife_;
};

}  // namespace aero::gfx
