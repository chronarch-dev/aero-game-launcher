// Aero Game Launcher - text. DirectWrite (part of every supported Windows, Windows 7 included) does the hard part: fonts, font
// fallback, shaping, line breaking, bidirectional text. Its layouts are GDI-compatible (whole-pixel advances, hinted: crisp
// like the rest of Windows) and are drawn through our own renderer: each glyph is rasterized once, kept in the atlas as
// grayscale coverage (premultiplied white) and drawn as a tinted quad at a whole pixel. So the three engines draw text exactly
// alike, and the selftest's `gfx` check covers text too.
// Interface texts (labels, paragraphs) must fit their box: one that does not is drawn clipped and recorded in Taiate(), which the
// selftest's `ui.no_clipped_text` check reads. Data texts (a game's name, a path) are cut with "..." and never recorded.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/Desen.h"

namespace aero::gfx {

enum class ModText {
    Eticheta,  // interface, one line, must fit
    Paragraf,  // interface, wrapped to the width, must fit the height
    Date,      // data, one line, cut with an ellipsis when too long
    Cale,      // data, a file path, one line: cut in the middle ("D:\Games\…\Game.exe"), the file's name stays
};
inline bool EsteDate(ModText m) { return m == ModText::Date || m == ModText::Cale; }  // may be cut: never a "clipped" interface text
// A paragraph never breaks at the hyphen of a word's short ending ("PC-" / "uri", "AI-" / "ul" alone on the next line):
// such a hyphen (a letter or digit before it, at most 5 letters after it up to the word's end: "PC-uri", "într-un", "64-bit")
// becomes U+2011, the hyphen that looks the same and is never a line break. Same length, so the styles' offsets stay right.
std::wstring CratimeFaraRupere(std::wstring_view s);
enum class Aliniere { Stanga, Centru, Dreapta };

struct Font {
    float marime = 12.0f;  // em size in physical pixels (9 pt at 100% = 12 px; at 150% = 18 px)
    bool aldin = false;
};

// a part of a paragraph: bold (**word**) or a link ([Transparency](#/transparency), underlined, in the link colour)
struct Stil {
    std::uint32_t inceput = 0, lungime = 0;  // UTF-16 units
    bool aldin = false;
    bool legatura = false;
};

struct ZonaLegatura {
    int stil = -1;  // index in the `stiluri` given to Scrie
    Drept r;        // one rectangle per line the link spans
};

struct OptiuniText {
    ModText mod = ModText::Eticheta;
    Aliniere aliniere = Aliniere::Stanga;
    bool centruVertical = false;
    const std::vector<Stil>* stiluri = nullptr;
    Culoare culoareLegatura = 0;                     // 0: the text colour
    std::vector<ZonaLegatura>* zoneLegaturi = nullptr;  // out: where the links are (for clicks), in picture pixels
};

struct Masura {
    float latime = 0, inaltime = 0;  // pixels
    int randuri = 0;
    bool incape = true;  // fits the box it was measured for (data texts: only the height counts)
};

class Text {
public:
    Text();
    ~Text();
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;

    // loads dwrite.dll from the system folder and picks the font (Segoe UI; Tahoma or Arial if it is missing)
    bool Porneste(std::string* eroare);
    bool Pornit() const;
    const std::wstring& Familie() const;
    // the locale for DirectWrite ("en-US", "ro-RO"): it picks the right glyph forms and line-breaking rules
    void SeteazaLimba(const std::wstring& locale);

    // the size of a text laid out in a box `latime` x `inaltime` (for a label's natural width pass a large latime)
    Masura Masoara(std::wstring_view s, const Font& f, const OptiuniText& o, float latime, float inaltime = 1.0e6f);
    // draws `s` into `r` (clipped to it); false = an interface text that did not fit (recorded in Taiate())
    bool Scrie(ListaDesen& lista, std::wstring_view s, const Font& f, const Drept& r, Culoare c, const OptiuniText& o = {});

    // true if the font (with Windows' font fallback left aside) has a glyph for every character: a language's alphabet check
    bool AcoperaTot(std::wstring_view s) const;

    // interface texts that did not fit since the last GolesteTaiate(): "text" (box w x h, needed w x h)
    const std::vector<std::wstring>& Taiate() const;
    void GolesteTaiate();
    // a glyph did not fit into the atlas during this frame: empty the atlas (Goleste) and draw the frame again
    bool AtlasPlin() const;
    void ResetAtlasPlin();
    // layouts kept for reuse (a frame that only moves things lays nothing out again); emptied when it grows past a limit
    std::size_t LayouturiInCache() const;

    struct Impl;

private:
    std::unique_ptr<Impl> p_;
};

}  // namespace aero::gfx
