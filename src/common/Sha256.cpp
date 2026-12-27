// Aero Game Launcher - SHA-256 through Windows CNG. See Sha256.h.
// bcrypt.dll is not a KnownDLL on Windows 7: it is loaded from the system folder by full path, never imported (Dll.h).
#include "Sha256.h"

#include <windows.h>
#include <bcrypt.h>

#include <stdexcept>

#include "Dll.h"

namespace aero::sha256 {
namespace {

struct Cng {
    decltype(&BCryptOpenAlgorithmProvider) deschide = nullptr;
    decltype(&BCryptCloseAlgorithmProvider) inchide = nullptr;
    decltype(&BCryptCreateHash) creeaza = nullptr;
    decltype(&BCryptHashData) adauga = nullptr;
    decltype(&BCryptFinishHash) termina = nullptr;
    decltype(&BCryptDestroyHash) distruge = nullptr;
};

const Cng& Functii() {
    static const Cng* const f = []() noexcept -> const Cng* {
        static Cng c;
        const HMODULE dll = IncarcaDllSistem(L"bcrypt.dll");
        c.deschide = Functie<decltype(c.deschide)>(dll, "BCryptOpenAlgorithmProvider");
        c.inchide = Functie<decltype(c.inchide)>(dll, "BCryptCloseAlgorithmProvider");
        c.creeaza = Functie<decltype(c.creeaza)>(dll, "BCryptCreateHash");
        c.adauga = Functie<decltype(c.adauga)>(dll, "BCryptHashData");
        c.termina = Functie<decltype(c.termina)>(dll, "BCryptFinishHash");
        c.distruge = Functie<decltype(c.distruge)>(dll, "BCryptDestroyHash");
        return c.deschide && c.inchide && c.creeaza && c.adauga && c.termina && c.distruge ? &c : nullptr;
    }();
    if (!f) throw std::runtime_error("SHA-256: bcrypt.dll is missing");
    return *f;
}

}  // namespace

Hash::Hash() {
    const Cng& c = Functii();
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (c.deschide(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) throw std::runtime_error("SHA-256: no provider");
    BCRYPT_HASH_HANDLE h = nullptr;
    // no hash object buffer: CNG allocates it (allowed since Windows 7)
    if (c.creeaza(alg, &h, nullptr, 0, nullptr, 0, 0) < 0) {
        c.inchide(alg, 0);
        throw std::runtime_error("SHA-256: cannot create the hash");
    }
    alg_ = alg;
    hash_ = h;
}

Hash::~Hash() {
    if (!hash_ && !alg_) return;
    const Cng& c = Functii();  // loaded already: a Hash exists
    if (hash_) c.distruge(static_cast<BCRYPT_HASH_HANDLE>(hash_));
    if (alg_) c.inchide(static_cast<BCRYPT_ALG_HANDLE>(alg_), 0);
}

void Hash::Adauga(const void* date, std::size_t n) {
    if (gata_) throw std::logic_error("SHA-256: already finished");
    const Cng& c = Functii();
    const auto* p = static_cast<const std::uint8_t*>(date);
    while (n > 0) {
        // BCryptHashData takes a ULONG length: feed large buffers in pieces
        const ULONG bucata = n > 0x40000000u ? 0x40000000u : static_cast<ULONG>(n);
        if (c.adauga(static_cast<BCRYPT_HASH_HANDLE>(hash_), const_cast<PUCHAR>(p), bucata, 0) < 0)
            throw std::runtime_error("SHA-256: hashing failed");
        p += bucata;
        n -= bucata;
    }
}

Suma Hash::Final() {
    if (gata_) throw std::logic_error("SHA-256: already finished");
    Suma s{};
    if (Functii().termina(static_cast<BCRYPT_HASH_HANDLE>(hash_), s.data(), static_cast<ULONG>(s.size()), 0) < 0)
        throw std::runtime_error("SHA-256: finishing failed");
    gata_ = true;
    return s;
}

Suma Calculeaza(const void* date, std::size_t n) {
    Hash h;
    h.Adauga(date, n);
    return h.Final();
}

std::string Hex(const Suma& s) {
    static const char kCifre[] = "0123456789abcdef";
    std::string r;
    r.reserve(64);
    for (const std::uint8_t b : s) {
        r += kCifre[b >> 4];
        r += kCifre[b & 15];
    }
    return r;
}

}  // namespace aero::sha256
