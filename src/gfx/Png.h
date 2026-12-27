// Aero Game Launcher - screenshots as PNG (Windows Imaging Component, present since Windows 7). The bytes are returned, not
// written: the caller writes them through the file layer (fs.inside). COM must be initialised on the calling thread.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/Raster.h"

namespace aero::gfx {

// the picture as an opaque PNG (a window's screenshot: alpha is set to 255)
bool CodificaPng(const Imagine& img, std::vector<std::uint8_t>& out, std::string* eroare);
// a PNG back into a picture (tests, comparing a screenshot with one from an earlier run)
bool DecodificaPng(const std::uint8_t* date, std::size_t n, Imagine& out, std::string* eroare);

}  // namespace aero::gfx
