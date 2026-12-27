// Aero Game Launcher - the launcher's only connection to the internet: an HTTP GET with WinHTTP, loaded at run
// time from the system folder (winhttp.dll is not a KnownDLL on Windows 7, so it is never imported: tools/pe_check.py refuses it).
// TLS 1.2 / 1.3 only (TLS 1.3 where Windows has it); plain http only to 127.0.0.1 and only when the caller allows it (the
// UpdateTest build's local feed). No cookies, no credentials, no compression; a redirect may only go
// https -> https (GitHub's release downloads move to its file servers: the SHA-256 and the signature are checked anyway).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace aero::update {

enum class EroareHttp {
    Niciuna,
    Adresa,       // not an address this module opens
    FaraWinHttp,  // winhttp.dll or one of its functions is missing
    Tls,          // Windows could not make a TLS 1.2 connection (Windows 7 without its TLS 1.2 update)
    Conexiune,    // no network, no answer, the name was not found, the connection broke
    Status,       // an answer other than 200
    PreaMare,     // more than the caller's limit
    Oprita,       // cancelled (the window closed)
    Fisier,       // the file could not be written
};

// Cancels a request from another thread (the window closing): the request handle is closed, so a call that waits returns at once.
class Anulare {
public:
    void Opreste();
    bool Oprita() const noexcept { return oprit_; }

    // for Descarca: the request being made. Incepe() = false: already stopped (the caller closes `cerere` itself).
    // Termina() = true: the caller still owns the handle and closes it (false: Opreste() closed it).
    bool Incepe(void* cerere);
    bool Termina();

private:
    std::mutex m_;
    std::atomic<bool> oprit_{false};
    void* cerere_ = nullptr;
};

struct OptiuniHttp {
    std::size_t maxim = 1u << 20;   // the largest answer accepted, in bytes
    bool httpLocal = false;         // http://127.0.0.1:<port>/ allowed (UpdateTest only)
    Anulare* anulare = nullptr;
    std::wstring agent = L"AeroGameLauncher";  // the User-Agent: the program and its version, nothing about the person
};

// The step a request stopped at (the last online check's record, update/UltimaVerificare.h; the selftest's net.offline):
// Windows 7 without its TLS 1.2 update stops at SetOption, a closed port at Send, a wrong clock or certificate at Send / Receive.
enum class PasHttp {
    Niciunul,   // nothing failed
    Adresa,     // the address (refused, or WinHttpCrackUrl)
    Incarcare,  // winhttp.dll or one of its functions
    Deschidere, // WinHttpOpen
    SetOption,  // WinHttpSetOption(WINHTTP_OPTION_SECURE_PROTOCOLS): TLS 1.2 refused
    Connect,    // WinHttpConnect
    Request,    // WinHttpOpenRequest
    Send,       // WinHttpSendRequest (the name, the connection, the TLS handshake)
    Receive,    // WinHttpReceiveResponse
    Headers,    // WinHttpQueryHeaders
    Status,     // an answer other than 200
    Read,       // WinHttpReadData, or the answer was cut
    Marime,     // more than the caller's limit
    Fisier,     // the data could not be kept
};

// "set_option", "connect", "send", "receive", ... ("" for Niciunul): the names in the last check's record and in the selftest
const char* NumePas(PasHttp p) noexcept;

struct RaspunsHttp {
    EroareHttp eroare = EroareHttp::Niciuna;
    unsigned status = 0;  // the HTTP status, when an answer came
    PasHttp pas = PasHttp::Niciunul;  // where it stopped
    std::uint32_t cod = 0;            // Windows' error code there (GetLastError: 12175 the secure channel, 87 a refused option); 0 = none
    std::string detaliu;  // technical (the log, the tests); never shown alone
    bool Ok() const noexcept { return eroare == EroareHttp::Niciuna; }
};

// Whether this module opens `url`: https://<host>[:<port>]/<path>, or http://127.0.0.1:<port>/<path> when `httpLocal`.
// The host: letters, digits, '.', '-'; nothing that could hide another host (user info '@', '\', spaces, controls, '#').
bool AdresaPermisa(std::wstring_view url, bool httpLocal);

// The session, with the proxy: found as the browser does on Windows 8.1 and newer; Windows 7 refuses that, and gets the WinHTTP setting (direct when there is none).
// `deschide` = WinHttpOpen with this access type, or the tests' own; nullptr = neither
void* DeschideSesiunea(const std::function<void*(unsigned long acces)>& deschide);

// GET into memory.
RaspunsHttp Descarca(const std::wstring& url, const OptiuniHttp& o, std::vector<std::uint8_t>& corp);
// GET into a file, written through fs::FisierNou (a temporary file renamed into place only when everything arrived), with the
// SHA-256 of what was written (lowercase hex).
RaspunsHttp DescarcaFisier(const std::wstring& url, const OptiuniHttp& o, const std::wstring& fisier, std::string& sha256);

}  // namespace aero::update
