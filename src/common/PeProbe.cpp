// Aero Game Launcher - the EXE detection. See PeProbe.h. Every step below is the same line of tools/exe_probe.py, in the same
// order and with the same edge cases (an offset past the end of the file is Python's None), so the two never disagree.
#include "PeProbe.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>

namespace aero::pe {
namespace {

constexpr std::uint32_t kIlOnly = 0x1;
constexpr std::uint32_t k32BitRequired = 0x2;
constexpr std::uint32_t k32BitPreferred = 0x20000;

// a byte above 0x7F becomes U+FFFD, like Python's decode("ascii", "replace")
std::string Ascii(const char* p, std::size_t n) {
    std::string s;
    s.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (static_cast<unsigned char>(p[i]) < 0x80)
            s.push_back(p[i]);
        else
            s += "\xEF\xBF\xBD";
    }
    return s;
}

// The bytes, from memory or from a file. Every read is all-or-nothing: a read that does not fit in the file gives nothing.
class Cititor {
public:
    Cititor(const std::uint8_t* date, std::uint64_t n) : mem_(date), marime_(n) {}
    Cititor(HANDLE h, std::uint64_t n) : h_(h), marime_(n) {}

    std::uint64_t Marime() const noexcept { return marime_; }
    bool Eroare() const noexcept { return eroare_; }

    bool Octeti(std::uint64_t off, void* out, std::size_t n) {
        if (off > marime_ || n > marime_ - off) return false;
        if (n == 0) return true;
        if (mem_) {
            std::memcpy(out, mem_ + off, n);
            return true;
        }
        auto* o = static_cast<std::uint8_t*>(out);
        while (n) {
            const std::uint64_t index = off / kBloc;
            const Bloc* b = Incarca(index);
            if (!b) return false;
            const std::size_t in = static_cast<std::size_t>(off - index * kBloc);
            const std::size_t k = std::min<std::size_t>(n, b->n - in);
            std::memcpy(o, b->date.data() + in, k);
            o += k;
            off += k;
            n -= k;
        }
        return true;
    }

    template <class T>
    std::optional<T> Numar(std::uint64_t off) {
        std::uint8_t b[sizeof(T)];
        if (!Octeti(off, b, sizeof(T))) return std::nullopt;
        std::uint32_t v = 0;
        for (std::size_t i = sizeof(T); i-- > 0;) v = (v << 8) | b[i];
        return static_cast<T>(v);
    }

    // exe_probe.py cstr(): up to the first NUL, at most `limita` bytes, cut at the end of the file; nothing if `off` is past it
    std::optional<std::string> Cstr(std::uint64_t off, std::size_t limita = 260) {
        if (off >= marime_) return std::nullopt;
        const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(limita, marime_ - off));
        std::string buf(n, '\0');
        if (!Octeti(off, buf.data(), n)) return std::nullopt;
        const std::size_t z = buf.find('\0');
        if (z != std::string::npos) buf.resize(z);
        return Ascii(buf.data(), buf.size());
    }

private:
    static constexpr std::uint64_t kBloc = 64 * 1024;
    struct Bloc {
        std::uint64_t index = ~0ull;
        std::size_t n = 0;
        std::vector<std::uint8_t> date;
    };

    const Bloc* Incarca(std::uint64_t index) {
        Bloc& b = cache_[static_cast<std::size_t>(index % cache_.size())];
        if (b.index == index) return &b;
        b.index = ~0ull;
        const DWORD vrea = static_cast<DWORD>(std::min<std::uint64_t>(kBloc, marime_ - index * kBloc));
        b.date.resize(static_cast<std::size_t>(kBloc));
        LARGE_INTEGER poz;
        poz.QuadPart = static_cast<LONGLONG>(index * kBloc);
        DWORD citit = 0;
        if (!SetFilePointerEx(h_, poz, nullptr, FILE_BEGIN) || !ReadFile(h_, b.date.data(), vrea, &citit, nullptr) || citit != vrea) {
            eroare_ = true;  // the file is unreadable or changed size while we read it: the result is "error"
            return nullptr;
        }
        b.index = index;
        b.n = vrea;
        return &b;
    }

    const std::uint8_t* mem_ = nullptr;
    HANDLE h_ = INVALID_HANDLE_VALUE;
    std::uint64_t marime_ = 0;
    bool eroare_ = false;
    std::array<Bloc, 8> cache_;
};

std::string Text16(const std::optional<std::uint16_t>& v) { return v ? std::to_string(*v) : std::string("None"); }

struct Sectiune {
    std::uint64_t va, marime, rp;
};

Rezultat Gata(Rezultat r, Tip t) {
    r.tip = t;
    return r;
}

Rezultat Sondeaza(Cititor& r) {
    Rezultat out;
    std::uint8_t mz[2] = {};
    if (!r.Octeti(0, mz, 2) || mz[0] != 'M' || mz[1] != 'Z') return Gata(out, Tip::NuEExe);

    const std::optional<std::uint32_t> lfanew = r.Numar<std::uint32_t>(0x3C);
    std::uint8_t sig[4] = {};
    bool areSig = false;
    if (lfanew && *lfanew >= 0x40 && static_cast<std::uint64_t>(*lfanew) + 4 < r.Marime()) areSig = r.Octeti(*lfanew, sig, 4);
    if (areSig && sig[0] == 'N' && sig[1] == 'E') {
        out.format = "NE";
        const std::optional<std::uint8_t> os = r.Numar<std::uint8_t>(static_cast<std::uint64_t>(*lfanew) + 0x36);
        out.tintaNe = !os ? "?" : *os == 1 ? "OS/2" : *os == 2 ? "Windows" : "?";
        return Gata(out, Tip::Biti16);
    }
    if (areSig && sig[0] == 'L' && (sig[1] == 'E' || sig[1] == 'X')) {
        out.format = sig[1] == 'E' ? "LE" : "LX";
        return Gata(out, Tip::Altul);
    }
    if (!areSig || std::memcmp(sig, "PE\0\0", 4) != 0) {
        out.format = "MZ";
        return Gata(out, Tip::MsDos);
    }

    const std::uint64_t fh = static_cast<std::uint64_t>(*lfanew) + 4;
    const auto masina = r.Numar<std::uint16_t>(fh);
    const auto nsec = r.Numar<std::uint16_t>(fh + 2);
    const auto timestamp = r.Numar<std::uint32_t>(fh + 4);
    const auto optSize = r.Numar<std::uint16_t>(fh + 16);
    const auto caracteristici = r.Numar<std::uint16_t>(fh + 18);
    const std::uint64_t opt = fh + 20;
    const auto magic = r.Numar<std::uint16_t>(opt);
    if (!masina || !nsec || !optSize || !caracteristici || !magic || (*magic != 0x10B && *magic != 0x20B)) {
        out.format = "PE";
        out.eroare = "bad optional header";
        return Gata(out, Tip::Altul);
    }
    const bool pe32p = *magic == 0x20B;
    out.format = pe32p ? "PE32+" : "PE32";
    out.masina = *masina;
    switch (*masina) {
        case 0x014C: out.masinaText = "x86"; break;
        case 0x8664: out.masinaText = "x64"; break;
        case 0xAA64: out.masinaText = "ARM64"; break;
        case 0x01C4: out.masinaText = "ARMNT"; break;
        case 0x0200: out.masinaText = "IA64"; break;
        default: {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "0x%x", static_cast<unsigned>(*masina));
            out.masinaText = buf;
        }
    }
    out.timestamp = timestamp.value_or(0);
    out.largeAddressAware = (*caracteristici & 0x20) != 0;
    out.dll = (*caracteristici & 0x2000) != 0;
    const auto osMaj = r.Numar<std::uint16_t>(opt + 40), osMin = r.Numar<std::uint16_t>(opt + 42);
    const auto ssMaj = r.Numar<std::uint16_t>(opt + 48), ssMin = r.Numar<std::uint16_t>(opt + 50);
    const auto ss = r.Numar<std::uint16_t>(opt + 68);
    out.osMajor = osMaj.value_or(0);
    out.osMinor = osMin.value_or(0);
    out.subsistemMajor = ssMaj.value_or(0);
    out.subsistemMinor = ssMin.value_or(0);
    out.subsistem = ss.value_or(0);
    out.osVersiune = Text16(osMaj) + "." + Text16(osMin);
    out.subsistemVersiune = Text16(ssMaj) + "." + Text16(ssMin);
    out.subsistemText = ss && *ss == 2 ? "gui" : ss && *ss == 3 ? "console" : Text16(ss);

    const std::uint32_t nrva = r.Numar<std::uint32_t>(opt + (pe32p ? 108 : 92)).value_or(0);
    const std::uint64_t dd = opt + (pe32p ? 112 : 96);
    auto ddir = [&](std::uint32_t i) -> std::uint32_t {  // only the RVA is used
        if (i >= std::min<std::uint32_t>(nrva, 16)) return 0;
        return r.Numar<std::uint32_t>(dd + 8ull * i).value_or(0);
    };

    std::vector<Sectiune> secs;
    const std::uint64_t sh = opt + *optSize;
    for (std::uint32_t i = 0; i < std::min<std::uint32_t>(*nsec, 96); ++i) {
        const std::uint64_t b = sh + 40ull * i;
        const auto va = r.Numar<std::uint32_t>(b + 12), vs = r.Numar<std::uint32_t>(b + 8);
        const auto rs = r.Numar<std::uint32_t>(b + 16), rp = r.Numar<std::uint32_t>(b + 20);
        if (!va || !vs || !rs || !rp) break;
        char nume[8] = {};
        r.Octeti(b, nume, 8);  // fits: b + 24 is inside the file
        std::size_t n = 8;
        while (n && nume[n - 1] == '\0') --n;
        secs.push_back({*va, std::max(*vs, *rs), *rp});
        out.sectiuni.push_back(Ascii(nume, n));
    }
    auto off = [&](std::uint64_t rva) -> std::optional<std::uint64_t> {
        for (const Sectiune& s : secs)
            if (s.va <= rva && rva < s.va + s.marime) return s.rp + (rva - s.va);
        return std::nullopt;
    };

    if (const std::uint32_t irva = ddir(1)) {
        if (const auto o = off(irva)) {
            for (std::uint64_t i = 0; i < 4096; ++i) {
                const std::uint64_t d = *o + 20 * i;
                const auto numeRva = r.Numar<std::uint32_t>(d + 12);
                if (!numeRva) break;
                if (*numeRva == 0) {
                    const auto primul = r.Numar<std::uint32_t>(d);
                    if (primul && *primul == 0) break;
                }
                if (const auto n = off(*numeRva))
                    if (auto s = r.Cstr(*n)) out.importuri.push_back(std::move(*s));
            }
        }
    }
    if (const std::uint32_t drva = ddir(13)) {
        if (const auto o = off(drva)) {
            for (std::uint64_t i = 0; i < 4096; ++i) {
                const auto numeRva = r.Numar<std::uint32_t>(*o + 32 * i + 4);
                if (!numeRva || *numeRva == 0) break;
                if (const auto n = off(*numeRva))
                    if (auto s = r.Cstr(*n)) out.importuri.push_back(std::move(*s) + " (delay)");
            }
        }
    }

    const std::uint32_t crva = ddir(14);
    const std::optional<std::uint64_t> co = crva ? off(crva) : std::nullopt;
    if (co) {
        const std::uint32_t f = r.Numar<std::uint32_t>(*co + 16).value_or(0);
        out.clrFlags = f;
        out.dotnet = true;
        if (*masina == 0x014C && (f & kIlOnly) && !(f & k32BitRequired)) return Gata(out, Tip::NetAnyCpu);
        if (*masina == 0x014C && (f & k32BitRequired) && (f & k32BitPreferred)) return Gata(out, Tip::Net32Preferat);
    }
    switch (*masina) {
        case 0x014C: return Gata(out, Tip::Biti32);
        case 0x8664: return Gata(out, Tip::Biti64);
        case 0xAA64: return Gata(out, Tip::Arm64);
        default: return Gata(out, Tip::Altul);
    }
}

}  // namespace

const char* Nume(Tip t) noexcept {
    switch (t) {
        case Tip::NuEExe: return "not-exe";
        case Tip::Biti16: return "16-bit";
        case Tip::Biti32: return "32-bit";
        case Tip::Biti64: return "64-bit";
        case Tip::Arm64: return "ARM64";
        case Tip::NetAnyCpu: return ".NET (AnyCPU)";
        case Tip::Net32Preferat: return ".NET (32-bit preferred)";
        case Tip::MsDos: return "MS-DOS";
        case Tip::Altul: return "other";
        case Tip::Eroare: break;
    }
    return "error";
}

Rezultat Sondeaza(const std::uint8_t* date, std::size_t n) {
    Cititor r(date, date ? n : 0);
    return Sondeaza(r);
}

Rezultat SondeazaFisier(const std::wstring& cale) {
    Rezultat e;
    const HANDLE h = CreateFileW(cale.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        e.eroare = "cannot open the file (error " + std::to_string(GetLastError()) + ")";
        return e;
    }
    LARGE_INTEGER marime{};
    if (!GetFileSizeEx(h, &marime) || marime.QuadPart < 0) {
        e.eroare = "cannot read the file size (error " + std::to_string(GetLastError()) + ")";
        CloseHandle(h);
        return e;
    }
    Cititor r(h, static_cast<std::uint64_t>(marime.QuadPart));
    Rezultat out = Sondeaza(r);
    const bool eroare = r.Eroare();
    CloseHandle(h);
    if (eroare) {
        e.eroare = "read error";
        return e;
    }
    return out;
}

}  // namespace aero::pe
