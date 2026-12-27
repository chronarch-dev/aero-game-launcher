// Aero Game Launcher - SHA-256 through Windows CNG (BCrypt, available since Windows Vista, so on 7, 10 and 11 alike).
// Used for the files of an update package, the downloads and the selftest's exe_sha256.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace aero::sha256 {

using Suma = std::array<std::uint8_t, 32>;

// Incremental: Adauga() as many times as needed, then Final(). One object = one hash. Throws std::runtime_error if CNG fails.
class Hash {
public:
    Hash();
    ~Hash();
    Hash(const Hash&) = delete;
    Hash& operator=(const Hash&) = delete;
    void Adauga(const void* date, std::size_t n);
    Suma Final();

private:
    void* alg_ = nullptr;   // BCRYPT_ALG_HANDLE
    void* hash_ = nullptr;  // BCRYPT_HASH_HANDLE
    bool gata_ = false;
};

Suma Calculeaza(const void* date, std::size_t n);

// lowercase hex, 64 characters (the form used in manifest.json and SHA256SUMS.txt)
std::string Hex(const Suma& s);

}  // namespace aero::sha256
