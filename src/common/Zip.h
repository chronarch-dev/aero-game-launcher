// Aero Game Launcher - a strict ZIP reader for update packages (.agupdate = ZIP with STORED entries only, made by
// tools/agupdate.py). It refuses everything an update package never contains and that could make two readers see different
// files: compression, encryption, data descriptors, ZIP64, multi-disk archives, overlapping entries, entries whose local header
// disagrees with the central directory, names that are not UTF-8. The CRC-32 of every entry is checked when it is read.
#pragma once
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aero::zip {

struct Intrare {
    std::string nume;            // UTF-8, as stored ("files/app/AeroGame.exe")
    std::uint32_t crc = 0;
    std::uint32_t marime = 0;    // stored = compressed size = uncompressed size
    std::uint64_t offsetDate = 0;
};

// Why a ZIP was refused: what is in it (Structura, Trunchiat, Suma: it stays bad however often it is read), or the disk (Citire: in use,
// a read error; the file may be good)
enum class Motiv { Niciunul, Structura, Trunchiat, Suma, Citire };

// One ReadFile of `cerut` bytes, judged: all of them -> Niciunul; fewer, or past the end -> Trunchiat; anything else -> Citire
Motiv MotivCitire(bool reusit, DWORD eroare, DWORD citit, DWORD cerut) noexcept;

struct Limite {
    std::size_t intrariMaxime = 20003;             // tools/agupdate.py: MAX_FILES + manifest, signature, changelog
    std::uint64_t totalMaxim = 2ull * 1024 * 1024 * 1024;  // 2 GiB of file data
};

class Arhiva {
public:
    Arhiva() = default;
    ~Arhiva();
    Arhiva(const Arhiva&) = delete;
    Arhiva& operator=(const Arhiva&) = delete;

    // Opens and checks the whole structure. On failure: false and the reason (technical, for the log and the selftest).
    bool DeschideFisier(const std::wstring& cale, std::string* eroare, Limite limite = {});
    bool DeschideMemorie(const void* date, std::size_t n, std::string* eroare, Limite limite = {});  // `date` must outlive the object

    const std::vector<Intrare>& Intrari() const noexcept { return intrari_; }
    const Intrare* Cauta(std::string_view nume) const noexcept;

    // Reads an entry in pieces (up to 1 MiB each) and checks its CRC-32 at the end. `bucata` may stop the read by returning false.
    bool Citeste(const Intrare& e, const std::function<bool(const std::uint8_t*, std::size_t)>& bucata, std::string* eroare) const;
    // The whole entry in memory, if it is at most `maxim` bytes.
    bool CitesteTot(const Intrare& e, std::vector<std::uint8_t>& out, std::size_t maxim, std::string* eroare) const;
    // The reason of the last failure (Niciunul: `bucata` stopped the read)
    Motiv DeCe() const noexcept { return motiv_; }

private:
    bool Esec(std::string* eroare, const std::string& m, Motiv motiv = Motiv::Structura) const;
    Motiv CitireSauStructura() const noexcept { return motiv_ == Motiv::Citire ? Motiv::Citire : Motiv::Structura; }
    bool Structura(std::string* eroare, const Limite& limite);
    bool CitesteLa(std::uint64_t offset, void* buf, std::size_t n) const;
    void Inchide() noexcept;

    HANDLE fisier_ = INVALID_HANDLE_VALUE;
    const std::uint8_t* mem_ = nullptr;
    std::uint64_t marime_ = 0;
    std::vector<Intrare> intrari_;
    mutable Motiv motiv_ = Motiv::Niciunul;
};

// CRC-32 (ISO-HDLC, the one ZIP uses); `crc` = the value so far (0 at the start)
std::uint32_t Crc32(const void* date, std::size_t n, std::uint32_t crc = 0) noexcept;

// A ZIP in memory with STORED entries only, in the given order, the shape tools/agupdate.py writes (the selftest makes its own
// packages with it). Names must be UTF-8 (the UTF-8 flag is set only when one is not ASCII); empty = too large for a plain ZIP.
struct IntrareNoua {
    std::string nume;
    std::string date;
};
std::vector<std::uint8_t> Creeaza(const std::vector<IntrareNoua>& intrari);

}  // namespace aero::zip
