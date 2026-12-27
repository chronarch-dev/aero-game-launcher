// Aero Game Launcher - the public keys an update package must be signed with (Ed25519, RFC 8032).
// The official key: its private half exists only encrypted (the project's secret store and the GitHub secret AERO_SIGNING_KEY),
// plus an offline copy kept by the author; it is never in the repository.
// The test key exists only in the UpdateTest build (the local live update test, never published): Release builds do not know it,
// so a package signed with it is refused by every launcher anyone can download (tools/pe_check.py refuses test hooks in Release).
#pragma once
#include <cstdint>

namespace aero::update {

// XTj4p/SLJgj51fW07zHP+r5m7gmtG23pbeoejd/Y7zI=
inline constexpr std::uint8_t kCheieOficiala[32] = {0x5d, 0x38, 0xf8, 0xa7, 0xf4, 0x8b, 0x26, 0x08, 0xf9, 0xd5, 0xf5,
                                                    0xb4, 0xef, 0x31, 0xcf, 0xfa, 0xbe, 0x66, 0xee, 0x09, 0xad, 0x1b,
                                                    0x6d, 0xe9, 0x6d, 0xea, 0x1e, 0x8d, 0xdf, 0xd8, 0xef, 0x32};

#if defined(AERO_UPDATE_TEST)
// tests\keys\update_test.pub: svhJYc7E+o8iXMY+DiT4fAmUWEdefVviiIgElDA+0wE=
inline constexpr std::uint8_t kCheieTest[32] = {0xb2, 0xf8, 0x49, 0x61, 0xce, 0xc4, 0xfa, 0x8f, 0x22, 0x5c, 0xc6,
                                                0x3e, 0x0e, 0x24, 0xf8, 0x7c, 0x09, 0x94, 0x58, 0x47, 0x5e, 0x7d,
                                                0x5b, 0xe2, 0x88, 0x88, 0x04, 0x94, 0x30, 0x3e, 0xd3, 0x01};
#endif

// the key this build trusts: the official one, or (UpdateTest only) the test key
inline const std::uint8_t* CheiaDeIncredere() noexcept {
#if defined(AERO_UPDATE_TEST)
    return kCheieTest;
#else
    return kCheieOficiala;
#endif
}

}  // namespace aero::update
