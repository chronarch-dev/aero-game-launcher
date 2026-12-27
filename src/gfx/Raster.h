// Aero Game Launcher - the software engine's rasterizer. It draws a ListaDesen into a BGRA buffer the way Direct3D 10+ does:
// pixel centres at +0.5, vertices snapped to 1/256 px, the top-left fill rule (a shared edge belongs to exactly one triangle),
// point sampling of the atlas, premultiplied blending (ONE, INV_SRC_ALPHA). It is the last fallback engine, the reference for
// the selftest's `gfx` check (Direct3D 11 and 9 must give the same picture) and needs nothing but the CPU.
#pragma once
#include <cstdint>
#include <vector>

#include "gfx/Desen.h"

namespace aero::gfx {

struct Imagine {
    int latime = 0, inaltime = 0;
    std::vector<std::uint32_t> pixeli;  // premultiplied BGRA (0xAARRGGBB), top row first
    void Redimensioneaza(int w, int h) {
        latime = w > 0 ? w : 0;
        inaltime = h > 0 ? h : 0;
        pixeli.assign(static_cast<std::size_t>(latime) * inaltime, 0u);
    }
};

// clears `tinta` to the list's background (resized to the list's size), then draws every batch
void Rasterizeaza(const ListaDesen& lista, const Atlas& atlas, Imagine& tinta);

// How far apart two pictures of the same size are: the largest difference of one channel (0..255) and how many pixels
// differ by more than `prag` in some channel. The `gfx` check: Direct3D 11 / 9 vs software.
struct Diferenta {
    int maxima = 0;
    std::size_t pixeliPestePrag = 0;
    bool aceeasiMarime = false;
};
Diferenta Compara(const Imagine& a, const Imagine& b, int prag);

}  // namespace aero::gfx
