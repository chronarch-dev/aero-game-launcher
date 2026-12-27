// Aero Game Launcher - the arithmetic of the requirements report, apart from what reads the numbers from Windows, so that AeroTests can feed it
// numbers written by hand. Nothing measured is never 0: it is no figure at all (std::nullopt), and the report says why.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aero::app::cifre {

inline constexpr double kOctetiMb = 1048576.0;  // a megabyte, as Windows counts it
inline double Mb(std::uint64_t octeti) { return static_cast<double>(octeti) / kOctetiMb; }

struct Rezumat {
    double mediana = 0, minim = 0, maxim = 0;
};
// of an even number of values, the median is the middle of the two in the middle
inline std::optional<Rezumat> Rezuma(std::vector<double> v) {
    if (v.empty()) return std::nullopt;
    std::sort(v.begin(), v.end());
    const std::size_t n = v.size();
    return Rezumat{(v[(n - 1) / 2] + v[n / 2]) / 2, v.front(), v.back()};
}

// How long 95 of 100 took at most
inline std::optional<double> P95(std::vector<double> v) {
    if (v.empty()) return std::nullopt;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, v.size() * 95 / 100)];
}
// Frames, in ms: that, and how many of them (%) are lost: longer than two refreshes of a 60 Hz screen
struct Cadre {
    double p95 = 0, pierdute = 0;
};
inline std::optional<Cadre> SocotesteCadre(const std::vector<double>& ms) {
    if (ms.empty()) return std::nullopt;
    const auto pierdute = std::count_if(ms.begin(), ms.end(), [](double x) { return x > 33.4; });
    return Cadre{*P95(ms), 100.0 * static_cast<double>(pierdute) / static_cast<double>(ms.size())};
}

// The runs of a scenario agree while the biggest is at most 10% over the smallest. Over the smallest: the strictest way to read "they differ by 10%"
inline bool Stabil(const std::vector<double>& v) {
    if (v.empty()) return false;
    const auto [mic, mare] = std::minmax_element(v.begin(), v.end());
    return (*mare - *mic) * 10 <= *mic;
}

// What was read from a program at one moment, of all the processes that count
struct Citire {
    std::uint64_t ceas = 0;                    // the moment, in units of 100 ns
    std::uint64_t kernel = 0, utilizator = 0;  // the processor time it has used since it started, the same units
    std::optional<std::uint64_t> privata;      // its private memory, bytes; nullopt = one of its processes could not be read, so nobody knows the sum
    std::uint64_t scrieri = 0, scrisi = 0;     // how many times it has written, and how many bytes
};

// The processor between two readings, in percent of ONE core (a program with two busy threads: 200). Over the time that really passed between them,
// not the time that was asked for: a sleep is never exact
inline std::optional<double> ProcentNucleu(const Citire& dela, const Citire& panala) {
    const std::uint64_t a = dela.kernel + dela.utilizator, b = panala.kernel + panala.utilizator;
    if (panala.ceas <= dela.ceas || b < a) return std::nullopt;
    return 100.0 * static_cast<double>(b - a) / static_cast<double>(panala.ceas - dela.ceas);
}
// ... and of the whole processor. `nuclee` = the logical ones
inline std::optional<double> ProcentProcesor(double dinNucleu, unsigned nuclee) {
    if (nuclee == 0) return std::nullopt;
    return dinNucleu / nuclee;
}

// The video memory: ours, counted as it is asked for (gfx/ContorVideo.h), and the one Windows tells. The driver takes some for itself, so they are never the
// same. They do not fit when they are apart by more than a fifth of ours AND by more than this many MB: a fifth of a few MB is nothing
inline constexpr double kPragVideo = 0.20, kPragVideoMb = 32;
inline bool SePotrivescVideo(double contorMb, double windowsMb) {
    const double d = std::fabs(windowsMb - contorMb);
    return d <= contorMb * kPragVideo || d <= kPragVideoMb;
}

// The memory over a stretch of readings (MB). One of them without the memory: no figure, or the program would seem smaller than it is
inline std::optional<Rezumat> MemorieMb(const std::vector<Citire>& citiri) {
    std::vector<double> v;
    for (const Citire& c : citiri) {
        if (!c.privata) return std::nullopt;
        v.push_back(Mb(*c.privata));
    }
    return Rezuma(std::move(v));
}
// The memory of one process of a group, from what Windows said about it. 0 = it has ended since the list of them was made, or its number is a stranger's now;
// nullopt = it is there, and it cannot be read
struct UnProces {
    bool deschis = false, negasit = false;  // it could be opened; if not: because there is none with that number any more
    std::optional<bool> alNostru;           // it is one of the group; nullopt = Windows does not say
    bool terminat = false;
    std::optional<std::uint64_t> memorie;
};
inline std::optional<std::uint64_t> MemorieInGrup(const UnProces& p) {
    if (!p.deschis) return p.negasit ? std::optional<std::uint64_t>(0) : std::nullopt;
    if (!p.alNostru) return std::nullopt;
    if (!*p.alNostru || p.terminat) return std::uint64_t{0};
    return p.memorie;
}
// Has a program started another one? From how many were ever counted in the job of whoever started it, before it and now: itself and nobody else = no.
// nullopt = it cannot be said: a count is missing, or not even the program was counted there (it runs outside of that job, and so does what it starts)
inline std::optional<bool> APornitAltul(std::optional<std::uint32_t> inainte, std::optional<std::uint32_t> acum) {
    if (!inainte || !acum || *acum <= *inainte) return std::nullopt;
    return *acum > *inainte + 1;
}
// The peak and the memory of the same run come from two places in Windows: a peak under the memory means that one of them was not read well. 1 MB: they are not
// rounded in the same way
inline bool VarfulSePotriveste(double varfMb, double memorieMb) { return memorieMb > 0 && varfMb + 1 >= memorieMb; }

}  // namespace aero::app::cifre
