// Aero Game Launcher - the strict ZIP reader. See Zip.h.
#include "Zip.h"

#include <algorithm>
#include <array>
#include <cstring>

#include "Fs.h"

namespace aero::zip {
namespace {

constexpr std::uint32_t kSemnLocal = 0x04034b50;
constexpr std::uint32_t kSemnCentral = 0x02014b50;
constexpr std::uint32_t kSemnSfarsit = 0x06054b50;
constexpr std::uint16_t kFlagUtf8 = 0x0800;
constexpr std::size_t kBucata = 1024 * 1024;

constexpr std::array<std::uint32_t, 256> TabelCrc() {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        t[i] = c;
    }
    return t;
}
constexpr std::array<std::uint32_t, 256> kCrc = TabelCrc();

std::uint16_t U16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t U32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) | (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

// valid UTF-8 (no overlong forms, no surrogates, no NUL); with `doarAscii`, only bytes 0x01-0x7F
bool NumeBun(const std::uint8_t* p, std::size_t n, bool doarAscii) {
    std::size_t i = 0;
    while (i < n) {
        const std::uint8_t b = p[i];
        if (b == 0) return false;
        if (b < 0x80) {
            ++i;
            continue;
        }
        if (doarAscii) return false;
        int k = 0;
        std::uint32_t cp = 0, minim = 0;
        if (b >= 0xC2 && b <= 0xDF) { k = 1; cp = b & 0x1Fu; minim = 0x80; }
        else if (b >= 0xE0 && b <= 0xEF) { k = 2; cp = b & 0x0Fu; minim = 0x800; }
        else if (b >= 0xF0 && b <= 0xF4) { k = 3; cp = b & 0x07u; minim = 0x10000; }
        else return false;
        if (n - i < static_cast<std::size_t>(k) + 1) return false;
        for (int j = 1; j <= k; ++j) {
            const std::uint8_t c = p[i + static_cast<std::size_t>(j)];
            if ((c & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (c & 0x3Fu);
        }
        if (cp < minim || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
        i += static_cast<std::size_t>(k) + 1;
    }
    return true;
}

}  // namespace

std::uint32_t Crc32(const void* date, std::size_t n, std::uint32_t crc) noexcept {
    const auto* p = static_cast<const std::uint8_t*>(date);
    crc = ~crc;
    for (std::size_t i = 0; i < n; ++i) crc = kCrc[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}

std::vector<std::uint8_t> Creeaza(const std::vector<IntrareNoua>& intrari) {
    std::vector<std::uint8_t> z, cd;
    auto p16 = [](std::vector<std::uint8_t>& v, std::uint32_t x) {
        v.push_back(static_cast<std::uint8_t>(x));
        v.push_back(static_cast<std::uint8_t>(x >> 8));
    };
    auto p32 = [&](std::vector<std::uint8_t>& v, std::uint32_t x) {
        p16(v, x & 0xFFFFu);
        p16(v, x >> 16);
    };
    constexpr std::uint32_t kOra = 0, kData = (1 << 5) | 1 | ((2026 - 1980) << 9);  // 2026-01-01 00:00, always the same
    if (intrari.empty() || intrari.size() >= 0xFFFF) return {};
    for (const IntrareNoua& i : intrari) {
        if (i.nume.empty() || i.nume.size() > 0xFFFF || static_cast<std::uint64_t>(i.date.size()) >= 0xFFFFFFFFull ||
            static_cast<std::uint64_t>(z.size()) >= 0xFFFFFFFFull - 30)
            return {};
        const std::uint16_t flag = std::any_of(i.nume.begin(), i.nume.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; })
                                       ? kFlagUtf8 : 0;
        const std::uint32_t crc = Crc32(i.date.data(), i.date.size()), n = static_cast<std::uint32_t>(i.date.size()),
                            antet = static_cast<std::uint32_t>(z.size());
        p32(z, kSemnLocal);
        p16(z, 20);
        p16(z, flag);
        p16(z, 0);
        p16(z, kOra);
        p16(z, kData);
        p32(z, crc);
        p32(z, n);
        p32(z, n);
        p16(z, static_cast<std::uint32_t>(i.nume.size()));
        p16(z, 0);
        z.insert(z.end(), i.nume.begin(), i.nume.end());
        z.insert(z.end(), i.date.begin(), i.date.end());
        p32(cd, kSemnCentral);
        p16(cd, 20);
        p16(cd, 20);
        p16(cd, flag);
        p16(cd, 0);
        p16(cd, kOra);
        p16(cd, kData);
        p32(cd, crc);
        p32(cd, n);
        p32(cd, n);
        p16(cd, static_cast<std::uint32_t>(i.nume.size()));
        p16(cd, 0);
        p16(cd, 0);
        p16(cd, 0);
        p16(cd, 0);
        p32(cd, 0);
        p32(cd, antet);
        cd.insert(cd.end(), i.nume.begin(), i.nume.end());
    }
    if (static_cast<std::uint64_t>(z.size()) + static_cast<std::uint64_t>(cd.size()) >= 0xFFFFFFFFull) return {};
    const std::uint32_t offsetCd = static_cast<std::uint32_t>(z.size()), marimeCd = static_cast<std::uint32_t>(cd.size());
    z.insert(z.end(), cd.begin(), cd.end());
    p32(z, kSemnSfarsit);
    p16(z, 0);
    p16(z, 0);
    p16(z, static_cast<std::uint32_t>(intrari.size()));
    p16(z, static_cast<std::uint32_t>(intrari.size()));
    p32(z, marimeCd);
    p32(z, offsetCd);
    p16(z, 0);
    return z;
}

Motiv MotivCitire(bool reusit, DWORD eroare, DWORD citit, DWORD cerut) noexcept {
    if (reusit) return citit == cerut ? Motiv::Niciunul : Motiv::Trunchiat;
    return eroare == ERROR_HANDLE_EOF ? Motiv::Trunchiat : Motiv::Citire;  // a read past the end, with an offset, fails with this
}

Arhiva::~Arhiva() { Inchide(); }

bool Arhiva::Esec(std::string* eroare, const std::string& m, Motiv motiv) const {
    motiv_ = motiv;
    if (eroare) *eroare = m;
    return false;
}

void Arhiva::Inchide() noexcept {
    if (fisier_ != INVALID_HANDLE_VALUE) CloseHandle(fisier_);
    fisier_ = INVALID_HANDLE_VALUE;
    mem_ = nullptr;
    marime_ = 0;
    intrari_.clear();
}

bool Arhiva::DeschideFisier(const std::wstring& cale, std::string* eroare, Limite limite) {
    Inchide();
    motiv_ = Motiv::Niciunul;
    if (!fs::CuRabdare(cale, [&] {
            fisier_ = CreateFileW(cale.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
            return fisier_ != INVALID_HANDLE_VALUE;
        }))
        return Esec(eroare, "cannot open the file (error " + std::to_string(GetLastError()) + ")", Motiv::Citire);
    LARGE_INTEGER m{};
    if (!GetFileSizeEx(fisier_, &m) || m.QuadPart < 0) {
        Inchide();
        return Esec(eroare, "cannot read the file size", Motiv::Citire);
    }
    marime_ = static_cast<std::uint64_t>(m.QuadPart);
    if (!Structura(eroare, limite)) {
        Inchide();
        return false;
    }
    return true;
}

bool Arhiva::DeschideMemorie(const void* date, std::size_t n, std::string* eroare, Limite limite) {
    Inchide();
    motiv_ = Motiv::Niciunul;
    if (date == nullptr) return Esec(eroare, "no data");
    mem_ = static_cast<const std::uint8_t*>(date);
    marime_ = n;
    if (!Structura(eroare, limite)) {
        Inchide();
        return false;
    }
    return true;
}

bool Arhiva::CitesteLa(std::uint64_t offset, void* buf, std::size_t n) const {
    if (offset > marime_ || n > marime_ - offset) {
        motiv_ = Motiv::Trunchiat;
        return false;
    }
    if (n == 0) return true;
    if (mem_) {
        std::memcpy(buf, mem_ + offset, n);
        return true;
    }
    auto* p = static_cast<std::uint8_t*>(buf);
    while (n > 0) {
        const DWORD bucata = n > kBucata ? static_cast<DWORD>(kBucata) : static_cast<DWORD>(n);
        OVERLAPPED ov{};
        ov.Offset = static_cast<DWORD>(offset & 0xFFFFFFFFu);
        ov.OffsetHigh = static_cast<DWORD>(offset >> 32);
        DWORD citit = 0;
        const bool reusit = ReadFile(fisier_, p, bucata, &citit, &ov) != 0;
        const Motiv m = MotivCitire(reusit, reusit ? ERROR_SUCCESS : GetLastError(), citit, bucata);
        if (m != Motiv::Niciunul) {
            motiv_ = m;
            return false;
        }
        p += bucata;
        offset += bucata;
        n -= bucata;
    }
    return true;
}

bool Arhiva::Structura(std::string* eroare, const Limite& limite) {
    if (marime_ < 22) return Esec(eroare, "too small to be a ZIP", Motiv::Trunchiat);
    if (marime_ > 0x100000000ull + 65557) return Esec(eroare, "too large (ZIP64 is not used by update packages)");

    // the end record: the last 22 bytes, or earlier if there is a comment (at most 65535 bytes)
    const std::uint64_t coada = std::min<std::uint64_t>(marime_, 22 + 65535);
    std::vector<std::uint8_t> t(static_cast<std::size_t>(coada));
    if (!CitesteLa(marime_ - coada, t.data(), t.size())) return Esec(eroare, "cannot read the end of the file", motiv_);
    std::int64_t gasit = -1;
    for (std::int64_t i = static_cast<std::int64_t>(t.size()) - 22; i >= 0; --i) {
        const std::uint8_t* p = t.data() + i;
        if (U32(p) == kSemnSfarsit && static_cast<std::uint64_t>(i) + 22 + U16(p + 20) == t.size()) {
            gasit = i;
            break;
        }
    }
    if (gasit < 0) return Esec(eroare, "no ZIP end record", Motiv::Trunchiat);
    const std::uint8_t* e = t.data() + gasit;
    const std::uint64_t pozSfarsit = marime_ - coada + static_cast<std::uint64_t>(gasit);
    const std::uint16_t disc = U16(e + 4), discCd = U16(e + 6), peDisc = U16(e + 8), total = U16(e + 10);
    const std::uint32_t marimeCd = U32(e + 12), offsetCd = U32(e + 16);
    if (disc != 0 || discCd != 0 || peDisc != total) return Esec(eroare, "multi-disk ZIP");
    if (total == 0xFFFF || marimeCd == 0xFFFFFFFFu || offsetCd == 0xFFFFFFFFu) return Esec(eroare, "ZIP64 is not allowed");
    if (total == 0) return Esec(eroare, "empty ZIP");
    if (total > limite.intrariMaxime) return Esec(eroare, "too many entries");
    if (static_cast<std::uint64_t>(offsetCd) + marimeCd != pozSfarsit)
        return Esec(eroare, "the central directory is not where it should be", Motiv::Trunchiat);
    // 20003 entries with long names fit in a few MB: a larger directory is not an update package (and would cost memory)
    if (marimeCd > 64u * 1024 * 1024) return Esec(eroare, "central directory too large");

    std::vector<std::uint8_t> cd(marimeCd);
    if (!CitesteLa(offsetCd, cd.data(), cd.size())) return Esec(eroare, "cannot read the central directory", motiv_);
    std::vector<Intrare> intrari;
    std::vector<std::uint32_t> offsetAntet;
    std::vector<std::uint16_t> flaguri;
    intrari.reserve(total);
    std::size_t poz = 0;
    std::uint64_t suma = 0;
    for (std::uint16_t k = 0; k < total; ++k) {
        if (cd.size() - poz < 46) return Esec(eroare, "central directory cut short");
        const std::uint8_t* c = cd.data() + poz;
        if (U32(c) != kSemnCentral) return Esec(eroare, "bad central directory entry");
        const std::uint16_t flag = U16(c + 8), metoda = U16(c + 10);
        const std::uint32_t crc = U32(c + 16), comprimat = U32(c + 20), marime = U32(c + 24);
        const std::uint16_t lungNume = U16(c + 28), lungExtra = U16(c + 30), lungComentariu = U16(c + 32), discStart = U16(c + 34);
        const std::uint32_t antet = U32(c + 42);
        if (flag & ~kFlagUtf8) return Esec(eroare, "encrypted entry or data descriptor (flags " + std::to_string(flag) + ")");
        if (metoda != 0) return Esec(eroare, "compressed entry (update packages are stored only)");
        if (comprimat != marime) return Esec(eroare, "stored entry with two different sizes");
        if (marime == 0xFFFFFFFFu || antet == 0xFFFFFFFFu) return Esec(eroare, "ZIP64 is not allowed");
        if (discStart != 0) return Esec(eroare, "multi-disk ZIP");
        if (lungNume == 0) return Esec(eroare, "entry without a name");
        const std::size_t lungTot = 46u + lungNume + lungExtra + lungComentariu;
        if (cd.size() - poz < lungTot) return Esec(eroare, "central directory cut short");
        if (!NumeBun(c + 46, lungNume, (flag & kFlagUtf8) == 0)) return Esec(eroare, "entry name is not valid UTF-8");
        Intrare in;
        in.nume.assign(reinterpret_cast<const char*>(c + 46), lungNume);
        in.crc = crc;
        in.marime = marime;
        intrari.push_back(std::move(in));
        offsetAntet.push_back(antet);
        flaguri.push_back(flag);
        suma += marime;
        poz += lungTot;
    }
    if (poz != cd.size()) return Esec(eroare, "extra data in the central directory");
    if (suma > limite.totalMaxim) return Esec(eroare, "too large once extracted");

    // every local header must say exactly what the central directory says
    for (std::size_t k = 0; k < intrari.size(); ++k) {
        Intrare& in = intrari[k];
        std::uint8_t h[30];
        if (!CitesteLa(offsetAntet[k], h, sizeof h)) return Esec(eroare, "local header outside the file", CitireSauStructura());
        if (U32(h) != kSemnLocal) return Esec(eroare, "bad local header");
        if (U16(h + 6) != flaguri[k] || U16(h + 8) != 0 || U32(h + 14) != in.crc || U32(h + 18) != in.marime || U32(h + 22) != in.marime)
            return Esec(eroare, "local header disagrees with the central directory: " + in.nume);
        const std::uint16_t lungNume = U16(h + 26), lungExtra = U16(h + 28);
        if (lungNume != in.nume.size()) return Esec(eroare, "local name disagrees: " + in.nume);
        std::string nume(lungNume, '\0');
        if (!CitesteLa(offsetAntet[k] + 30, nume.data(), lungNume) || nume != in.nume)
            return Esec(eroare, "local name disagrees: " + in.nume, CitireSauStructura());
        in.offsetDate = static_cast<std::uint64_t>(offsetAntet[k]) + 30 + lungNume + lungExtra;
        if (in.offsetDate + in.marime > offsetCd) return Esec(eroare, "entry data runs into the central directory: " + in.nume);
    }

    // no two entries may share bytes (each one: from its local header to the end of its data)
    std::vector<std::size_t> ordine(intrari.size());
    for (std::size_t k = 0; k < ordine.size(); ++k) ordine[k] = k;
    std::sort(ordine.begin(), ordine.end(), [&](std::size_t a, std::size_t b) { return offsetAntet[a] < offsetAntet[b]; });
    for (std::size_t k = 1; k < ordine.size(); ++k) {
        const Intrare& prev = intrari[ordine[k - 1]];
        if (prev.offsetDate + prev.marime > offsetAntet[ordine[k]]) return Esec(eroare, "overlapping entries");
    }

    // no duplicate names
    std::vector<std::string> nume;
    nume.reserve(intrari.size());
    for (const Intrare& in : intrari) nume.push_back(in.nume);
    std::sort(nume.begin(), nume.end());
    if (std::adjacent_find(nume.begin(), nume.end()) != nume.end()) return Esec(eroare, "duplicate entries");

    intrari_ = std::move(intrari);
    return true;
}

const Intrare* Arhiva::Cauta(std::string_view nume) const noexcept {
    for (const Intrare& in : intrari_)
        if (in.nume == nume) return &in;
    return nullptr;
}

bool Arhiva::Citeste(const Intrare& e, const std::function<bool(const std::uint8_t*, std::size_t)>& bucata, std::string* eroare) const {
    std::vector<std::uint8_t> buf(std::min<std::size_t>(kBucata, e.marime ? e.marime : 1));
    std::uint64_t ramas = e.marime, poz = e.offsetDate;
    std::uint32_t crc = 0;
    while (ramas > 0) {
        const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(ramas, buf.size()));
        if (!CitesteLa(poz, buf.data(), n)) return Esec(eroare, "cannot read " + e.nume, motiv_);
        crc = Crc32(buf.data(), n, crc);
        if (!bucata(buf.data(), n)) return Esec(eroare, "stopped while reading " + e.nume, Motiv::Niciunul);
        poz += n;
        ramas -= n;
    }
    if (crc != e.crc) return Esec(eroare, "CRC mismatch: " + e.nume, Motiv::Suma);
    return true;
}

bool Arhiva::CitesteTot(const Intrare& e, std::vector<std::uint8_t>& out, std::size_t maxim, std::string* eroare) const {
    if (e.marime > maxim) return Esec(eroare, "entry too large: " + e.nume);
    out.clear();
    out.reserve(e.marime);
    return Citeste(e, [&out](const std::uint8_t* p, std::size_t n) {
        out.insert(out.end(), p, p + n);
        return true;
    }, eroare);
}

}  // namespace aero::zip
