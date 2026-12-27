// Aero Game Launcher - the online check: latest-<channel>.json from the site, then the
// package from GitHub Releases into <data>\update\download\, checked against the feed's SHA-256 and then verified like a package
// from a file (signature, product, architecture, newer than this launcher). The feed is not signed: it only says what to fetch.
// What is shown before the install (the label, the changelog) comes from the signed package, never from the feed.
// Runs on a thread of its own (the window never waits); everything here is plain C++ and the tests drive it.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "update/AgUpdate.h"
#include "update/Http.h"
#include "update/Tranzactie.h"

namespace aero::update {

// --- latest-<channel>.json (tools/new_release.py write_latest) ---
struct Feed {
    std::string eticheta;   // "V1.0 Build 1 (ALEXANDRIA)"
    std::string tag;        // "v1.0-build1"
    std::int64_t build = 0, rev = 0;
    std::string nume;       // the .agupdate for this launcher's architecture: its file name,
    std::string sha256;     // its SHA-256 (lowercase hex)
    std::string url;        // and where it is
};

// `arch` "x64" / "x86"; `prefix` = where packages may come from (PrefixOficial(), or the local test feed's origin). The package's
// address must be exactly prefix + tag + "/" + name, the name "AeroGameLauncher_…_<arch>.agupdate" of [A-Za-z0-9._-], the tag of
// [A-Za-z0-9._-] too, the SHA-256 64 hex digits. Anything else: false (the feed is ignored).
bool CitesteFeed(std::string_view json, std::string_view arch, std::string_view prefix, Feed& out, std::string* eroare);

std::string PrefixOficial();                       // "https://github.com/<owner>/<repo>/releases/download/" (app/Legaturi.h)
std::wstring AdresaFeed(std::string_view canal);   // "https://aerogamelauncher.pages.dev/latest-<canal>.json"
// "http://127.0.0.1:8777/latest-test.json" -> "http://127.0.0.1:8777/" (the local test feed's packages come from the same place)
std::string OrigineLocala(std::string_view feed);

// the automatic check: at start, then every 6 hours
inline constexpr unsigned kLaFiecareMs = 6u * 60u * 60u * 1000u;

// (build, rev) newer than (fataDeBuild, fataDeRev)
inline bool MaiNou(std::int64_t build, std::int64_t rev, std::int64_t fataDeBuild, std::int64_t fataDeRev) {
    return build > fataDeBuild || (build == fataDeBuild && rev > fataDeRev);
}

// --- the check ---
enum class StareOnline {
    LaZi,           // "You have the newest version."
    Disponibil,     // Notify me only: there is a newer version (not downloaded)
    Gata,           // downloaded and verified: `pachet`
    FaraConexiune,  // "The update server could not be reached. Try again later."
    FaraTls,        // this PC could not make a secure connection (Windows 7 without TLS 1.2, a certificate problem)
    Deteriorat,     // the download did not match the feed or the signature: deleted
    Refuzat,        // a whole, signed package that does not fit this launcher (`problema`; min_build: the full installer)
    EroareDisc,     // the download could not be written, or read back (`detaliu`)
    Oprita,         // the window closed meanwhile
};

struct CerereOnline {
    std::wstring feed;       // AdresaFeed(build::Canal()), or the UpdateTest build's --update-feed
    std::string prefix;      // PrefixOficial(), or OrigineLocala(feed)
    bool httpLocal = false;  // the UpdateTest build's local feed
    bool descarca = true;    // Automatic and the button: download; Notify me only: just say
    std::string arch;        // build::Arch()
    std::int64_t build = 0, rev = 0;  // this launcher
    Loc loc;
    const std::uint8_t* cheie = nullptr;  // CheiaDeIncredere()
    Anulare* anulare = nullptr;
    std::wstring agent = L"AeroGameLauncher";
    std::function<void()> laDescarcare;  // called (on the check's thread) when the package starts downloading
    // the package an earlier check has downloaded whole and refused (RezultatOnline::sha256, problema, minWindows): not downloaded again only to be refused again
    std::string shaRefuzat;
    Problema problemaRefuzat = Problema::Niciuna;
    std::string windowsRefuzat;
};

struct RezultatOnline {
    StareOnline stare = StareOnline::FaraConexiune;
    std::string eticheta;  // the feed's label (what the status line says); the window shows the signed package's own
    std::wstring pachet;   // Gata: the verified file
    Manifest manifest;     // Gata: its manifest
    Problema problema = Problema::Niciuna;  // Refuzat
    std::string sha256;    // Refuzat: which package
    std::string minWindows;  // Refuzat with Problema::Windows: the one it needs
    std::string detaliu;  // technical (may name a folder: never written to the last check's record)
    // where it stopped, for the last check's record (UltimaVerificare.h): "<what>:<step>", what = "feed" (latest-<channel>.json) or
    // "package" (the .agupdate), step = NumePas() or "format" / "sha256" / "signature" / "version" / "fit" / "folder" / "file" (it was
    // downloaded, and the disk could not read it back); "" = nowhere
    std::string unde;
    std::uint32_t cod = 0;  // Windows' error code there (RaspunsHttp::cod); 0 = none
    unsigned status = 0;    // the HTTP status, when an answer came
};

std::wstring DosarDescarcari(const Loc& l);  // <date>\update\download
// A downloaded package: named by the first 16 digits of its SHA-256 (the feed's), so that a long version name cannot make the path too long
std::wstring FisierDescarcat(const Loc& l, std::string_view sha256);

RezultatOnline VerificaOnline(const CerereOnline& c);

// At start: a package downloaded before (Automatic) that is still newer than this launcher, verified again -> Gata; any other
// file in the download folder (an older or a damaged package, a piece left by a power cut) is deleted -> LaZi. One the disk could not
// read now stays, without a word -> LaZi too.
RezultatOnline PachetDescarcat(const Loc& l, std::string_view arch, std::int64_t build, std::int64_t rev, const std::uint8_t cheie[32]);

// --- Windows 7 and TLS 1.2 ---
// The launcher asks WinHTTP for TLS 1.2 itself (Http.cpp). On Windows 7 SP1 WinHTTP knows TLS 1.2 from Microsoft's update KB3140245
// on: winhttp.dll 6.1.7601.23375 (the article's file table), or any newer file, which includes it even when the KB is not listed.
enum class SuportTls {
    NuSeAplica,  // not Windows 7 SP1 (winhttp.dll is not 6.1.7601.x or newer), or its version could not be read: the general message
    Lipseste,    // older than 6.1.7601.23375, or WinHTTP refused TLS 1.2 (the check stopped at "…:set_option"): install KB3140245
    Exista,      // there: the date and time, the connection
};
// `winhttp` = VersiuneDllSistem(L"winhttp.dll") ("6.1.7601.24000"; read only), `unde` = RezultatOnline::unde. Pure.
SuportTls SuportTlsWin7(std::string_view winhttp, std::string_view unde) noexcept;

// Where a check stops when there is no internet, on any Windows: the request was sent, or Windows 7 has no TLS 1.2 to send it with. Stopped before that
// ("feed:open"), WinHTTP itself did not start, and no update would ever be found on that PC (the selftest's net.offline)
constexpr bool OpritaDeRetea(std::string_view unde) { return unde == "feed:send" || unde == "feed:set_option"; }

}  // namespace aero::update
