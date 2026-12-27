// Aero Game Launcher - see Http.h.
#include "update/Http.h"

#include <windows.h>
#include <winhttp.h>  // the types and constants only: every function comes from GetProcAddress (Functii())

#include <functional>
#include <stdexcept>

#include "common/Dll.h"
#include "common/Fs.h"
#include "common/Sha256.h"

namespace aero::update {
namespace {

// winhttp.dll, loaded once by its full path in the system folder and kept for the whole run
struct WinHttp {
    decltype(&WinHttpOpen) open = nullptr;
    decltype(&WinHttpCrackUrl) crack = nullptr;
    decltype(&WinHttpConnect) connect = nullptr;
    decltype(&WinHttpOpenRequest) request = nullptr;
    decltype(&WinHttpSetOption) option = nullptr;
    decltype(&WinHttpSetTimeouts) timeouts = nullptr;
    decltype(&WinHttpSendRequest) send = nullptr;
    decltype(&WinHttpReceiveResponse) receive = nullptr;
    decltype(&WinHttpQueryHeaders) headers = nullptr;
    decltype(&WinHttpReadData) read = nullptr;
    decltype(&WinHttpCloseHandle) close = nullptr;
};

const WinHttp* Functii() noexcept {
    static const WinHttp* const f = []() noexcept -> const WinHttp* {
        static WinHttp w;
        const HMODULE dll = IncarcaDllSistem(L"winhttp.dll");
        if (!dll) return nullptr;
        w.open = Functie<decltype(w.open)>(dll, "WinHttpOpen");
        w.crack = Functie<decltype(w.crack)>(dll, "WinHttpCrackUrl");
        w.connect = Functie<decltype(w.connect)>(dll, "WinHttpConnect");
        w.request = Functie<decltype(w.request)>(dll, "WinHttpOpenRequest");
        w.option = Functie<decltype(w.option)>(dll, "WinHttpSetOption");
        w.timeouts = Functie<decltype(w.timeouts)>(dll, "WinHttpSetTimeouts");
        w.send = Functie<decltype(w.send)>(dll, "WinHttpSendRequest");
        w.receive = Functie<decltype(w.receive)>(dll, "WinHttpReceiveResponse");
        w.headers = Functie<decltype(w.headers)>(dll, "WinHttpQueryHeaders");
        w.read = Functie<decltype(w.read)>(dll, "WinHttpReadData");
        w.close = Functie<decltype(w.close)>(dll, "WinHttpCloseHandle");
        const bool toate = w.open && w.crack && w.connect && w.request && w.option && w.timeouts && w.send && w.receive && w.headers &&
                           w.read && w.close;
        return toate ? &w : nullptr;
    }();
    return f;
}

// a session or connection handle, closed when it goes out of scope
class Maner {
public:
    Maner(const WinHttp* w, HINTERNET h) : w_(w), h_(h) {}
    ~Maner() {
        if (h_) w_->close(h_);
    }
    Maner(const Maner&) = delete;
    Maner& operator=(const Maner&) = delete;
    HINTERNET get() const { return h_; }

private:
    const WinHttp* w_;
    HINTERNET h_;
};

constexpr DWORD kTls12 = 0x00000800;  // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
constexpr DWORD kTls13 = 0x00002000;  // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 (Windows 11 / Server 2022; older ones refuse it)
constexpr DWORD kProxyAutomat = 4;    // WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY: Windows 8.1 and newer (Windows 7 refuses it)

bool Cifre(std::wstring_view s) {
    if (s.empty()) return false;
    for (const wchar_t c : s)
        if (c < L'0' || c > L'9') return false;
    return true;
}

bool GazdaBuna(std::wstring_view h) {
    if (h.empty() || h.size() > 253 || h.front() == L'.' || h.front() == L'-' || h.back() == L'.' || h.back() == L'-') return false;
    for (const wchar_t c : h) {
        const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'.' || c == L'-';
        if (!ok) return false;
    }
    return h.find(L"..") == std::wstring_view::npos;
}

std::string Cod(const char* ce, DWORD e) { return std::string(ce) + ": error " + std::to_string(e); }

using Primeste = std::function<bool(const std::uint8_t*, std::size_t)>;

RaspunsHttp Cere(const std::wstring& url, const OptiuniHttp& o, const Primeste& primeste) {
    RaspunsHttp r;
    const auto rau = [&r](EroareHttp e, std::string d, PasHttp pas = PasHttp::Niciunul, DWORD cod = 0) {
        r.eroare = e;
        r.detaliu = std::move(d);
        r.pas = pas;
        r.cod = cod;
        return r;
    };
    if (!AdresaPermisa(url, o.httpLocal)) return rau(EroareHttp::Adresa, "address not allowed", PasHttp::Adresa);
    const WinHttp* w = Functii();
    if (!w) return rau(EroareHttp::FaraWinHttp, "winhttp.dll could not be loaded from the system folder", PasHttp::Incarcare);
    const auto oprita = [&o]() { return o.anulare && o.anulare->Oprita(); };
    if (oprita()) return rau(EroareHttp::Oprita, "stopped");
    // why a call failed: cancelled, the secure channel (Windows 7 without TLS 1.2, a certificate), or the network
    const auto esec = [&](PasHttp pas, const char* ce) {
        const DWORD e = GetLastError();
        if (oprita() || e == ERROR_WINHTTP_OPERATION_CANCELLED) return rau(EroareHttp::Oprita, Cod(ce, e), pas, e);
        if (e == ERROR_WINHTTP_SECURE_FAILURE || e == ERROR_WINHTTP_SECURE_CHANNEL_ERROR) return rau(EroareHttp::Tls, Cod(ce, e), pas, e);
        return rau(EroareHttp::Conexiune, Cod(ce, e), pas, e);
    };

    wchar_t gazda[256] = {}, cale[2100] = {}, extra[2100] = {};
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = gazda;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = cale;
    uc.dwUrlPathLength = 2100;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2100;
    if (!w->crack(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc)) {
        const DWORD e = GetLastError();
        return rau(EroareHttp::Adresa, Cod("WinHttpCrackUrl", e), PasHttp::Adresa, e);
    }
    const bool https = uc.nScheme == INTERNET_SCHEME_HTTPS;
    const std::wstring obiect = std::wstring(cale) + extra;

    Maner sesiune(w, DeschideSesiunea([&](unsigned long acces) { return w->open(o.agent.c_str(), acces, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); }));
    const HINTERNET s = sesiune.get();
    if (!s) return esec(PasHttp::Deschidere, "WinHttpOpen");
    w->timeouts(s, 15000, 15000, 30000, 30000);
    if (https) {
        DWORD p = kTls12 | kTls13;
        if (!w->option(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &p, sizeof p)) {
            p = kTls12;  // no TLS 1.3 in this Windows: TLS 1.2 alone
            if (!w->option(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &p, sizeof p)) {
                const DWORD e = GetLastError();
                return rau(EroareHttp::Tls, Cod("TLS 1.2 is not available (WINHTTP_OPTION_SECURE_PROTOCOLS)", e), PasHttp::SetOption, e);
            }
        }
    }
    // https may be redirected only to https; the local test feed is never redirected
    DWORD redirect = https ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    w->option(s, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof redirect);

    Maner conexiune(w, w->connect(s, gazda, uc.nPort, 0));
    if (!conexiune.get()) return esec(PasHttp::Connect, "WinHttpConnect");
    const HINTERNET q = w->request(conexiune.get(), L"GET", obiect.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                   (https ? WINHTTP_FLAG_SECURE : 0) | WINHTTP_FLAG_REFRESH);
    if (!q) return esec(PasHttp::Request, "WinHttpOpenRequest");
    if (o.anulare && !o.anulare->Incepe(q)) {
        w->close(q);
        return rau(EroareHttp::Oprita, "stopped", PasHttp::Request);
    }
    // from here the request handle may be closed by Anulare::Opreste(): every failure asks oprita() first
    const auto gata = [&]() {
        if (!o.anulare || o.anulare->Termina()) w->close(q);
    };
    DWORD fara = WINHTTP_DISABLE_COOKIES;
    w->option(q, WINHTTP_OPTION_DISABLE_FEATURE, &fara, sizeof fara);
    DWORD logon = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;  // never the Windows account's credentials
    w->option(q, WINHTTP_OPTION_AUTOLOGON_POLICY, &logon, sizeof logon);

    if (!w->send(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        esec(PasHttp::Send, "WinHttpSendRequest");
        gata();
        return r;
    }
    if (!w->receive(q, nullptr)) {
        esec(PasHttp::Receive, "WinHttpReceiveResponse");
        gata();
        return r;
    }
    DWORD status = 0, n = sizeof status;
    if (!w->headers(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &n,
                    WINHTTP_NO_HEADER_INDEX)) {
        esec(PasHttp::Headers, "WinHttpQueryHeaders");
        gata();
        return r;
    }
    r.status = status;
    if (status != 200) {
        gata();
        return rau(EroareHttp::Status, "HTTP " + std::to_string(status), PasHttp::Status);
    }
    DWORD lungime = 0;
    n = sizeof lungime;
    const bool areLungime = w->headers(q, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                       &lungime, &n, WINHTTP_NO_HEADER_INDEX) != FALSE;
    if (areLungime && lungime > o.maxim) {
        gata();
        return rau(EroareHttp::PreaMare, "Content-Length " + std::to_string(lungime), PasHttp::Marime);
    }

    std::vector<std::uint8_t> buf(64u << 10);
    std::size_t total = 0;
    for (;;) {
        DWORD citit = 0;
        if (!w->read(q, buf.data(), static_cast<DWORD>(buf.size()), &citit)) {
            esec(PasHttp::Read, "WinHttpReadData");
            gata();
            return r;
        }
        if (citit == 0) break;
        total += citit;
        if (total > o.maxim) {
            gata();
            return rau(EroareHttp::PreaMare, "more than " + std::to_string(o.maxim) + " bytes", PasHttp::Marime);
        }
        if (!primeste(buf.data(), citit)) {
            gata();
            if (r.eroare == EroareHttp::Niciuna) return rau(EroareHttp::Fisier, "the data could not be kept", PasHttp::Fisier);
            return r;
        }
        if (oprita()) {
            gata();
            return rau(EroareHttp::Oprita, "stopped", PasHttp::Read);
        }
    }
    gata();
    if (areLungime && total != lungime)
        return rau(EroareHttp::Conexiune, "the answer was cut: " + std::to_string(total) + " of " + std::to_string(lungime) + " bytes",
                   PasHttp::Read);
    return r;
}

}  // namespace

const char* NumePas(PasHttp p) noexcept {
    switch (p) {
        case PasHttp::Niciunul: return "";
        case PasHttp::Adresa: return "address";
        case PasHttp::Incarcare: return "load";
        case PasHttp::Deschidere: return "open";
        case PasHttp::SetOption: return "set_option";
        case PasHttp::Connect: return "connect";
        case PasHttp::Request: return "open_request";
        case PasHttp::Send: return "send";
        case PasHttp::Receive: return "receive";
        case PasHttp::Headers: return "headers";
        case PasHttp::Status: return "status";
        case PasHttp::Read: return "read";
        case PasHttp::Marime: return "size";
        case PasHttp::Fisier: return "file";
    }
    return "";
}

void Anulare::Opreste() {
    void* h = nullptr;
    {
        std::lock_guard<std::mutex> g(m_);
        oprit_ = true;
        h = cerere_;
        cerere_ = nullptr;
    }
    if (h)
        if (const WinHttp* w = Functii()) w->close(h);  // the call that waits on it returns ERROR_WINHTTP_OPERATION_CANCELLED
}

bool Anulare::Incepe(void* cerere) {
    std::lock_guard<std::mutex> g(m_);
    if (oprit_) return false;
    cerere_ = cerere;
    return true;
}

bool Anulare::Termina() {
    std::lock_guard<std::mutex> g(m_);
    const bool alMeu = cerere_ != nullptr;
    cerere_ = nullptr;
    return alMeu;
}

void* DeschideSesiunea(const std::function<void*(unsigned long acces)>& deschide) {
    void* const s = deschide(kProxyAutomat);
    return s ? s : deschide(WINHTTP_ACCESS_TYPE_DEFAULT_PROXY);
}

bool AdresaPermisa(std::wstring_view u, bool httpLocal) {
    if (u.empty() || u.size() > 2048) return false;
    for (const wchar_t c : u)
        if (c <= 0x20 || c >= 0x7F || c == L'\\' || c == L'@' || c == L'#' || c == L'"' || c == L'<' || c == L'>') return false;
    std::wstring_view rest;
    bool local = false;
    if (u.rfind(L"https://", 0) == 0) {
        rest = u.substr(8);
    } else if (httpLocal && u.rfind(L"http://127.0.0.1:", 0) == 0) {
        rest = u.substr(7);
        local = true;
    } else {
        return false;
    }
    const std::size_t slash = rest.find(L'/');
    if (slash == std::wstring_view::npos) return false;
    const std::wstring_view autoritate = rest.substr(0, slash);
    std::wstring_view gazda = autoritate, port;
    const std::size_t doua = autoritate.find(L':');
    if (doua != std::wstring_view::npos) {
        gazda = autoritate.substr(0, doua);
        port = autoritate.substr(doua + 1);
        if (!Cifre(port) || port.size() > 5) return false;
        const unsigned long p = std::stoul(std::wstring(port));
        if (p == 0 || p > 65535) return false;
    }
    if (local) return gazda == L"127.0.0.1" && !port.empty();
    return GazdaBuna(gazda);
}

RaspunsHttp Descarca(const std::wstring& url, const OptiuniHttp& o, std::vector<std::uint8_t>& corp) {
    corp.clear();
    return Cere(url, o, [&corp](const std::uint8_t* p, std::size_t n) {
        corp.insert(corp.end(), p, p + n);
        return true;
    });
}

RaspunsHttp DescarcaFisier(const std::wstring& url, const OptiuniHttp& o, const std::wstring& fisier, std::string& sha256) {
    sha256.clear();
    RaspunsHttp r;
    std::string e;
    fs::FisierNou f;
    if (!f.Deschide(fisier, &e)) {
        r.eroare = EroareHttp::Fisier;
        r.pas = PasHttp::Fisier;
        r.detaliu = e;
        return r;
    }
    try {
        aero::sha256::Hash h;
        std::string eScriere;
        r = Cere(url, o, [&](const std::uint8_t* p, std::size_t n) {
            try {
                h.Adauga(p, n);
            } catch (const std::exception& x) {
                eScriere = std::string("SHA-256: ") + x.what();
                return false;
            }
            return f.Scrie(p, n, &eScriere);
        });
        if (!r.Ok()) {
            if (r.eroare == EroareHttp::Fisier && !eScriere.empty()) r.detaliu = eScriere;
            return r;  // the temporary file is deleted by FisierNou
        }
        if (!f.Termina(&e)) {
            r.eroare = EroareHttp::Fisier;
            r.pas = PasHttp::Fisier;
            r.detaliu = e;
            return r;
        }
        sha256 = aero::sha256::Hex(h.Final());
    } catch (const std::exception& x) {
        r.eroare = EroareHttp::Fisier;
        r.pas = PasHttp::Fisier;
        r.detaliu = std::string("SHA-256: ") + x.what();
    }
    return r;
}

}  // namespace aero::update
