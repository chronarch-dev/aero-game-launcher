// Aero Game Launcher - Ed25519 signature checks (RFC 8032), through Monocypher's optional module (monocypher-ed25519.c).
// NOT Monocypher's crypto_eddsa_* (BLAKE2b, incompatible with the Ed25519 that tools/agupdate.py signs with).
#pragma once
#include <cstddef>
#include <cstdint>

namespace aero::ed25519 {

// true only if `semnatura` (64 bytes) is a valid Ed25519 signature of `mesaj` under `cheiePublica` (32 bytes)
bool Verifica(const std::uint8_t semnatura[64], const std::uint8_t cheiePublica[32], const void* mesaj, std::size_t n) noexcept;

// Signing, only for a throw-away key: the selftest's `upd` group signs its own packages with a key made from random bytes when it
// starts and forgotten when it ends (the launcher never trusts it: every real check uses the key compiled in, update/PublicKey.h).
// The release signing key never leaves GitHub's secrets and the offline copy.
void Pereche(const std::uint8_t samanta[32], std::uint8_t secreta[64], std::uint8_t publica[32]) noexcept;
void Semneaza(std::uint8_t semnatura[64], const std::uint8_t secreta[64], const void* mesaj, std::size_t n) noexcept;

}  // namespace aero::ed25519
