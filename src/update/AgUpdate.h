// Aero Game Launcher - update packages (.agupdate). The reference is tools/agupdate.py:
// the launcher accepts exactly what `agupdate.py pack` makes and refuses at least everything `agupdate.py verify` refuses.
// On top of that it refuses names Windows would treat differently than the package says (case-insensitive duplicates, reserved
// device names, trailing dots or spaces, characters Windows does not allow).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aero::update {

// The limits of a version and of a package, the same in tools/agupdate.py (which refuses to make another one) and msbuild/Aero.targets.
// A build and a revision are parts of the exe's version (16 bits each) and of a folder's name (backup\<build>.<rev>); with the length of a
// path inside a package they decide how long the launcher's own folder may be (update/LimiteCai.h).
constexpr std::int64_t kBuildMaxim = 65535, kRevMaxim = 999;
constexpr std::size_t kMaxCaleInPachet = 64;  // UTF-8 bytes, so never more than 64 characters on the disk

struct FisierManifest {
    std::string cale;    // relative, '/' separators, UTF-8 ("app/AeroGame.exe")
    std::uint64_t marime = 0;
    std::string sha256;  // lowercase hex
};

struct Manifest {
    std::string versiune;  // "V1.0"
    std::int64_t build = 0;
    std::int64_t rev = 0;
    std::string nume;      // "ALEXANDRIA"
    std::string canal;     // stable / beta / alpha
    std::string arhitectura;  // x86 / x64
    std::string minWindows;   // "6.1"
    std::int64_t minBuild = 0;
    std::vector<FisierManifest> fisiere;
    // the changelog is signed through the manifest ("changelog": {"size", "sha256"}): shown before the install, it must be ours
    bool areChangelog = false;
    std::uint64_t changelogMarime = 0;
    std::string changelogSha256;
};

// What the person is told; the texts are in I18n.
enum class Problema {
    Niciuna,
    Deteriorat,      // bad signature, bad hash, broken archive: "The update package is damaged. Copy it again and retry."
    AltProdus,       // "This file is not an Aero Game Launcher update."
    MaiVechi,        // "This update is older than your version."
    Pentru32,        // "This package is for 32-bit Windows."
    Pentru64,        // "This package is for 64-bit Windows."
    BuildMinim,      // the package needs a newer installed build first (min_build)
    Windows,         // the package needs a newer Windows (min_windows): "This version needs Windows 10 (build 17763) or newer."
};

// A version of Windows, as min_windows gives it: "6.1", "10.0" or "10.0.17763"
struct VersiuneWindows {
    unsigned major = 0, minor = 0, build = 0;
};
bool CitesteWindows(std::string_view text, VersiuneWindows& w);  // false = none of the three forms
std::wstring NumeWindows(std::string_view minWindows);           // for people: "Windows 7 SP1", "Windows 10 (build 17763)", "Windows 11 (build 22000)"
VersiuneWindows WindowsulDeAcum() noexcept;                      // from the sources of common/WindowsVersion.h, whatever the compatibility mode says

// Why a package is refused as Deteriorat, or why its files could not be put on the disk. Citire and Scriere are the disk's fault (a file
// in use, no space left): the package may be good, so it is not deleted and nobody is told that it is damaged.
enum class Motiv { Niciunul, Structura, Trunchiat, Semnatura, Manifest, SumaFisier, Citire, Scriere };
constexpr bool EDinDisc(Motiv m) noexcept { return m == Motiv::Citire || m == Motiv::Scriere; }
const char* NumeMotiv(Motiv m) noexcept;  // "signature", "read", ... (the selftest, the log)

struct Rezultat {
    Problema problema = Problema::Deteriorat;
    Motiv motiv = Motiv::Niciunul;  // with Deteriorat
    std::string detaliu;  // technical reason, for the log and the selftest (never shown alone)
    Manifest manifest;    // filled when the signature and the manifest are valid
    bool Ok() const noexcept { return problema == Problema::Niciuna; }
};

// The full check of a package file: structure, signature (Ed25519 over the exact bytes of manifest.json, with `cheiePublica`),
// manifest, every listed file present with its size and SHA-256, nothing extra, the limits.
Rezultat Verifica(const std::wstring& cale, const std::uint8_t cheiePublica[32]);
Rezultat VerificaMemorie(const void* date, std::size_t n, const std::uint8_t cheiePublica[32]);
// A manifest on its own (the installed version keeps its signed manifest): the signature and every field, like Verifica()
// without the files themselves.
Rezultat VerificaManifest(const std::vector<std::uint8_t>& manifest, const std::vector<std::uint8_t>& semnatura,
                          const std::uint8_t cheiePublica[32]);
// The exact bytes of a package's manifest.json, manifest.sig and changelog.json (empty when it has none), checked again against
// `cheiePublica` and against `asteptat` (the manifest Verifica() accepted: the file may have changed since). Only after Verifica().
bool CitesteSemnat(const std::wstring& cale, const Manifest& asteptat, const std::uint8_t cheiePublica[32],
                   std::vector<std::uint8_t>& manifest, std::vector<std::uint8_t>& semnatura, std::vector<std::uint8_t>& changelog,
                   std::string* eroare, Motiv* motiv = nullptr);

// Does this package run on Windows `w`? (min_windows)
bool MergePe(const Manifest& m, const VersiuneWindows& w);
// Whether a verified package fits this launcher: the architecture, then (build, rev) newer than the installed one, then this Windows, then min_build.
// The full installer passes `cuBuildMinim = false` (it carries the whole program and installs over any version).
Problema Potrivire(const Manifest& m, const char* arhitecturaLauncher, std::int64_t buildInstalat, std::int64_t revInstalat,
                   bool cuBuildMinim = true, const VersiuneWindows& w = WindowsulDeAcum());

// A relative path from a manifest, checked like agupdate.py's safe_rel() plus the Windows rules above.
bool CaleSigura(const std::string& cale);

// Writes the package's files into `destinatie` (an existing folder the file layer allows), checking each SHA-256 again while
// writing (the file may have changed since Verifica). Only after Verifica() said Ok.
bool Extrage(const std::wstring& cale, const Manifest& m, const std::wstring& destinatie, std::string* eroare, Motiv* motiv = nullptr);

}  // namespace aero::update
