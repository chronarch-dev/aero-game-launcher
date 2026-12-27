// Aero Game Launcher - how much video memory the engines have asked for: the requirements report's figure, the same way on Windows 7, 10 and 11. An engine
// says what it holds, one place for each kind of thing, so nothing is counted twice and what goes away is always taken off, with the engine at the latest.
// Only what we ask for: what the driver takes for itself nobody can count (Windows 10 and 11 say it: Motor::MemorieWindows).
// For the thread the engines live on (the window's).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace aero::gfx {

enum class Resursa { Imagini, Tinta, Atlas, Varfuri, Indici, Constante };  // Imagini: the swap chain's, or Direct3D 9's back buffers

class ContorVideo {
public:
    ContorVideo() = default;
    ~ContorVideo() {
        for (std::size_t i = 0; i < loc_.size(); ++i) Elibereaza(static_cast<Resursa>(i));
    }
    ContorVideo(const ContorVideo&) = delete;
    ContorVideo& operator=(const ContorVideo&) = delete;

    // It was made, and this is its size. 0 = its size is not known: from then on the peak is not a figure
    void Are(Resursa r, std::uint64_t octeti) {
        Elibereaza(r);
        loc_[static_cast<std::size_t>(r)] = octeti;
        acum_ += octeti;
        if (octeti == 0) stiut_ = false;
        if (acum_ > varf_) varf_ = acum_;
    }
    // It goes away. Before another one is asked for in its place: if that one cannot be made, nothing is there
    void Elibereaza(Resursa r) {
        std::uint64_t& x = loc_[static_cast<std::size_t>(r)];
        acum_ -= x;
        x = 0;
    }

    // of all the engines of this process, bytes
    static std::uint64_t Acum() { return acum_; }
    static std::optional<std::uint64_t> Varf() { return stiut_ ? std::optional(varf_) : std::nullopt; }
    static void ReiaVarful() {  // the peak from now on
        varf_ = acum_;
        stiut_ = true;
    }

private:
    std::array<std::uint64_t, 6> loc_{};
    static inline std::uint64_t acum_ = 0, varf_ = 0;
    static inline bool stiut_ = true;
};

}  // namespace aero::gfx
