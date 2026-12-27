// Aero Game Launcher - see UltimaVerificare.h.
#include "update/UltimaVerificare.h"

#include <windows.h>

#include <cstdio>
#include <vector>

#include "common/Fs.h"
#include "common/Json.h"

namespace aero::update {
namespace {

constexpr std::size_t kMaxText = 120;

// printable ASCII, no '\' and no '/' (a path cannot hide in the record), at most 120 characters
bool TextBun(const std::string& s) {
    if (s.size() > kMaxText) return false;
    for (const char c : s)
        if (c < 0x20 || c > 0x7E || c == '\\' || c == '/') return false;
    return true;
}

// what the record is built from comes from the launcher itself, never from the person; cleaned anyway
std::string Curat(std::string s) {
    if (s.size() > kMaxText) s.resize(kMaxText);
    for (char& c : s)
        if (c < 0x20 || c > 0x7E || c == '\\' || c == '/') c = '?';
    return s;
}

}  // namespace

const char* NumeStare(StareOnline s) noexcept {
    switch (s) {
        case StareOnline::LaZi: return "up_to_date";
        case StareOnline::Disponibil: return "available";
        case StareOnline::Gata: return "downloaded";
        case StareOnline::FaraConexiune: return "no_connection";
        case StareOnline::FaraTls: return "no_secure_connection";
        case StareOnline::Deteriorat: return "damaged";
        case StareOnline::Refuzat: return "refused";
        case StareOnline::EroareDisc: return "disk_error";
        case StareOnline::Oprita: return "stopped";
    }
    return "unknown";
}

bool SeInregistreaza(StareOnline s) noexcept { return s != StareOnline::Oprita; }

UltimaVerificare Inregistrare(const RezultatOnline& r, std::string ora, std::string windows, std::string winhttp, std::string launcher,
                              std::string canal) {
    UltimaVerificare u;
    u.ora = Curat(std::move(ora));
    u.rezultat = NumeStare(r.stare);
    u.pas = Curat(r.unde);
    u.cod = r.cod;
    u.http = r.status;
    u.windows = Curat(std::move(windows));
    u.winhttp = Curat(std::move(winhttp));
    u.launcher = Curat(std::move(launcher));
    u.canal = Curat(std::move(canal));
    return u;
}

std::string OraLocala() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    TIME_ZONE_INFORMATION tz{};
    const DWORD z = GetTimeZoneInformation(&tz);
    long bias = z == TIME_ZONE_ID_INVALID ? 0 : tz.Bias;  // minutes: UTC = local + bias
    if (z == TIME_ZONE_ID_DAYLIGHT) bias += tz.DaylightBias;
    if (z == TIME_ZONE_ID_STANDARD) bias += tz.StandardBias;
    const long dif = -bias;
    const long a = dif < 0 ? -dif : dif;
    char b[40];
    std::snprintf(b, sizeof b, "%04u-%02u-%02uT%02u:%02u:%02u%c%02ld:%02ld", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                  dif < 0 ? '-' : '+', a / 60, a % 60);
    return b;
}

std::wstring OraAfisata(std::string_view ora) {
    const std::wstring w = json::Utf16(ora);
    if (w.size() < 19 || w[10] != L'T') return w;
    std::wstring s = w.substr(0, 10) + L" " + w.substr(11, 8);
    if (w.size() > 19) s += L" (UTC" + w.substr(19) + L")";
    return s;
}

std::wstring FisierUltimaVerificare(const std::wstring& date) { return date + L"\\update_check.json"; }

std::string ScrieJson(const UltimaVerificare& u) {
    json::Valoare v = json::Valoare::Obiect();
    v.Pune("time", json::Valoare::Text(u.ora));
    v.Pune("result", json::Valoare::Text(u.rezultat));
    v.Pune("step", json::Valoare::Text(u.pas));
    v.Pune("error", json::Valoare::Intreg(u.cod));
    v.Pune("http_status", json::Valoare::Intreg(u.http));
    v.Pune("windows", json::Valoare::Text(u.windows));
    v.Pune("winhttp", json::Valoare::Text(u.winhttp));
    v.Pune("launcher", json::Valoare::Text(u.launcher));
    v.Pune("channel", json::Valoare::Text(u.canal));
    return json::Scrie(v, true) + "\n";
}

bool CitesteJson(std::string_view text, UltimaVerificare& out) {
    out = {};
    if (text.size() > 4096) return false;
    json::Valoare v;
    if (!json::Parseaza(text, v) || !v.EsteObiect()) return false;
    UltimaVerificare u;
    std::int64_t cod = 0, http = 0;
    if (!v.Text("time", u.ora) || !v.Text("result", u.rezultat) || !v.Text("step", u.pas) || !v.Intreg("error", cod) ||
        !v.Intreg("http_status", http) || !v.Text("windows", u.windows) || !v.Text("winhttp", u.winhttp) ||
        !v.Text("launcher", u.launcher) || !v.Text("channel", u.canal))
        return false;
    if (u.ora.empty() || u.rezultat.empty() || cod < 0 || cod > 0xFFFFFFFFll || http < 0 || http > 999) return false;
    for (const std::string* s : {&u.ora, &u.rezultat, &u.pas, &u.windows, &u.winhttp, &u.launcher, &u.canal})
        if (!TextBun(*s)) return false;
    u.cod = static_cast<std::uint32_t>(cod);
    u.http = static_cast<std::uint32_t>(http);
    out = std::move(u);
    return true;
}

bool Salveaza(const std::wstring& date, const UltimaVerificare& u, std::string* eroare) {
    const std::string j = ScrieJson(u);
    return fs::ScrieFisier(FisierUltimaVerificare(date), j.data(), j.size(), eroare);
}

bool Incarca(const std::wstring& date, UltimaVerificare& u) {
    u = {};
    std::vector<std::uint8_t> b;
    std::string e;
    const std::wstring f = FisierUltimaVerificare(date);
    if (GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    if (!fs::CitesteFisier(f, b, 4096, &e)) return false;
    return CitesteJson(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), u);
}

bool StergeUltimaVerificare(const std::wstring& date, std::string* eroare) {
    return fs::StergeFisier(FisierUltimaVerificare(date), eroare);
}

}  // namespace aero::update
