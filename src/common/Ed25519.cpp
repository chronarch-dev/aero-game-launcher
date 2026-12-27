// Aero Game Launcher - Ed25519 signature checks. See Ed25519.h.
#include "Ed25519.h"

#include "monocypher-ed25519.h"

namespace aero::ed25519 {

bool Verifica(const std::uint8_t semnatura[64], const std::uint8_t cheiePublica[32], const void* mesaj, std::size_t n) noexcept {
    if (semnatura == nullptr || cheiePublica == nullptr || (mesaj == nullptr && n != 0)) return false;
    return crypto_ed25519_check(semnatura, cheiePublica, static_cast<const std::uint8_t*>(mesaj), n) == 0;
}

void Pereche(const std::uint8_t samanta[32], std::uint8_t secreta[64], std::uint8_t publica[32]) noexcept {
    std::uint8_t s[32];
    for (int i = 0; i < 32; ++i) s[i] = samanta[i];  // Monocypher wipes the seed it is given
    crypto_ed25519_key_pair(secreta, publica, s);
}

void Semneaza(std::uint8_t semnatura[64], const std::uint8_t secreta[64], const void* mesaj, std::size_t n) noexcept {
    crypto_ed25519_sign(semnatura, secreta, static_cast<const std::uint8_t*>(mesaj), n);
}

}  // namespace aero::ed25519
