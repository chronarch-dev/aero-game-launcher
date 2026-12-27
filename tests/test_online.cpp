// Tests: the online check (src/update/Http, src/update/Online) against a small HTTP server on 127.0.0.1 started here (loopback
// only: nothing leaves the PC and the firewall is not asked). The packages are the ones tools/agupdate.py made (tests\update),
// signed with the test key. The feed has the shape tools/new_release.py gives it. Files are written only next to
// AeroTests.exe (teste_online_tmp\) and removed at the end.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Test.h"
#include "app/Legaturi.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "update/Http.h"
#include "update/Online.h"
#include "update/UltimaVerificare.h"

#pragma comment(lib, "ws2_32.lib")

namespace aero::test {
namespace {

using aero::update::StareOnline;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

std::wstring DosarPachete() { return aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\update"); }

std::string Citeste(const std::wstring& c) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!aero::fs::CitesteFisier(c, b, 64u << 20, &e)) return {};
    return std::string(b.begin(), b.end());
}

std::string Sha(const std::string& s) { return aero::sha256::Hex(aero::sha256::Calculeaza(s.data(), s.size())); }

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

// The public key of the test packages (tests\update\expected.json)
bool CheieTest(std::vector<std::uint8_t>& pub) {
    aero::json::Valoare exp;
    std::string hex;
    if (!aero::json::Parseaza(Citeste(DosarPachete() + L"\\expected.json"), exp) || !exp.Text("public_key", hex) || hex.size() != 64)
        return false;
    pub.clear();
    for (std::size_t i = 0; i < 64; i += 2) pub.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return true;
}

// A one-thread HTTP/1.1 server on 127.0.0.1 (a port Windows picks): GET <path> -> the page put there, else 404. Counts requests.
class Server {
public:
    bool Porneste() {
        WSADATA w{};
        if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return false;
        wsa_ = true;
        s_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s_ == INVALID_SOCKET) return false;
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = 0;
        inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        int n = sizeof a;
        if (bind(s_, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 || listen(s_, 8) != 0 ||
            getsockname(s_, reinterpret_cast<sockaddr*>(&a), &n) != 0)
            return false;
        port_ = ntohs(a.sin_port);
        t_ = std::thread([this]() { Bucla(); });
        return true;
    }
    void Opreste() {
        if (s_ != INVALID_SOCKET) {
            closesocket(s_);  // accept() returns: the loop ends
            s_ = INVALID_SOCKET;
        }
        if (t_.joinable()) t_.join();
        if (wsa_) WSACleanup();
        wsa_ = false;
    }
    ~Server() { Opreste(); }
    void Pune(const std::string& cale, const std::string& corp, int status = 200) {
        std::lock_guard<std::mutex> g(m_);
        pagini_[cale] = {status, corp};
    }
    void Scoate(const std::string& cale) {
        std::lock_guard<std::mutex> g(m_);
        pagini_.erase(cale);
    }
    int Cereri(const std::string& cale) {
        std::lock_guard<std::mutex> g(m_);
        return cereri_[cale];
    }
    std::string Origine() const { return "http://127.0.0.1:" + std::to_string(port_) + "/"; }

private:
    void Bucla() {
        for (;;) {
            const SOCKET c = accept(s_, nullptr, nullptr);
            if (c == INVALID_SOCKET) return;
            DWORD t = 10000;
            setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&t), sizeof t);
            std::string cerere;
            char buf[2048];
            while (cerere.find("\r\n\r\n") == std::string::npos && cerere.size() < 16384) {
                const int n = recv(c, buf, sizeof buf, 0);
                if (n <= 0) break;
                cerere.append(buf, static_cast<std::size_t>(n));
            }
            std::string cale;
            if (cerere.rfind("GET ", 0) == 0) cale = cerere.substr(4, cerere.find(' ', 4) - 4);
            int status = 404;
            std::string corp = "not found";
            {
                std::lock_guard<std::mutex> g(m_);
                ++cereri_[cale];
                const auto it = pagini_.find(cale);
                if (it != pagini_.end()) {
                    status = it->second.first;
                    corp = it->second.second;
                }
            }
            const std::string cap = "HTTP/1.1 " + std::to_string(status) + (status == 200 ? " OK" : " Error") +
                                    "\r\nContent-Type: application/octet-stream\r\nContent-Length: " + std::to_string(corp.size()) +
                                    "\r\nConnection: close\r\n\r\n";
            const std::string tot = cap + corp;
            std::size_t trimis = 0;
            while (trimis < tot.size()) {
                const int n = send(c, tot.data() + trimis, static_cast<int>(std::min<std::size_t>(tot.size() - trimis, 65536)), 0);
                if (n <= 0) break;
                trimis += static_cast<std::size_t>(n);
            }
            shutdown(c, SD_SEND);
            closesocket(c);
        }
    }

    bool wsa_ = false;
    SOCKET s_ = INVALID_SOCKET;
    unsigned short port_ = 0;
    std::thread t_;
    std::mutex m_;
    std::map<std::string, std::pair<int, std::string>> pagini_;
    std::map<std::string, int> cereri_;
};

// latest-<channel>.json, with whatever a test needs in it
std::string FeedJson(const std::string& prefix, const std::string& tag, std::int64_t build, std::int64_t rev, const std::string& nume64,
                     const std::string& sha64, const std::string& label = "V1.0 Build 5 (ALEXANDRIA)") {
    const std::string nume86 = "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x86.agupdate";
    const std::string sha0(64, '0');
    auto fisier = [&](const std::string& n, const std::string& s) {
        return R"({"name": ")" + n + R"(", "sha256": ")" + s + R"(", "url": ")" + prefix + tag + "/" + n + R"("})";
    };
    return R"({"channel": "beta", "label": ")" + label + R"(", "version": "V1.0", "build": )" + std::to_string(build) +
           R"(, "rev": )" + std::to_string(rev) + R"(, "name": "ALEXANDRIA", "type": "stable", "tag": ")" + tag +
           R"(", "date": "2026-12-20", "files": {"x64": {"exe": )" + fisier("AeroGame_V1.0_Build5_ALEXANDRIA_x64.exe", sha0) +
           R"(, "agupdate": )" + fisier(nume64, sha64) + R"(}, "x86": {"exe": )" +
           fisier("AeroGame_V1.0_Build5_ALEXANDRIA_x86.exe", sha0) + R"(, "agupdate": )" + fisier(nume86, sha0) +
           R"(}}, "aeropack": 0, "aeropack_preview": 0, "note": "", "changelog": [{"title": "New", "lines": ["x"]}],)" +
           R"( "changelog_url": "https://aerogamelauncher.pages.dev/#/changelog"})";
}

// Which addresses the HTTP layer opens at all
void TestAdrese() {
    using aero::update::AdresaPermisa;
    AERO_CHECK(AdresaPermisa(L"https://aerogamelauncher.pages.dev/latest-beta.json", false));
    AERO_CHECK(AdresaPermisa(L"https://github.com/o/r/releases/download/v1.0-build1/A_x64.agupdate", false));
    AERO_CHECK(AdresaPermisa(L"https://github.com:443/x", false));
    AERO_CHECK(AdresaPermisa(L"http://127.0.0.1:8777/latest-test.json", true));
    for (const wchar_t* u : {L"http://aerogamelauncher.pages.dev/latest-beta.json",  // plain http: never
                             L"http://127.0.0.1:8777/latest-test.json",               // the local feed only when allowed
                             L"https://aerogamelauncher.pages.dev",                   // no path
                             L"https://user@evil.example/x", L"https://a.b/c#frag", L"https://a b/c", L"https://a.b\\c/d",
                             L"https://a.b:99999/c", L"https://a.b:/c", L"https://.a.b/c", L"https://a..b/c", L"ftp://a.b/c",
                             L"https://ăb.ro/c", L"", L"https://a.b/c\"d"})
        AERO_CHECK(!AdresaPermisa(u, false));
    for (const wchar_t* u : {L"http://127.0.0.1/x", L"http://localhost:8777/x", L"http://127.0.0.2:8777/x", L"http://127.0.0.1:0/x",
                             L"http://127.0.0.1:8777@evil/x"})
        AERO_CHECK(!AdresaPermisa(u, true));
    std::vector<std::uint8_t> corp;
    aero::update::OptiuniHttp o;
    AERO_CHECK(aero::update::Descarca(L"http://example.com/", o, corp).eroare == aero::update::EroareHttp::Adresa);
}

// The hosts in the texts of a source file ("" = an address without one: it is put together from pieces). Not in its comments
std::vector<std::string> Gazde(const std::string& cod) {
    std::vector<std::string> r;
    for (std::size_t i = 0; i < cod.size(); ++i) {
        if (cod.compare(i, 2, "//") == 0) {
            i = (std::min)(cod.find('\n', i), cod.size());
        } else if (cod.compare(i, 2, "/*") == 0) {
            i = (std::min)(cod.find("*/", i + 2), cod.size() - 1) + 1;
        } else if (cod[i] == '\'' && i + 2 < cod.size()) {  // '"' begins no text; 5'000 is no letter
            if (cod[i + 1] == '\\' && i + 3 < cod.size() && cod[i + 3] == '\'') i += 3;
            else if (cod[i + 2] == '\'') i += 2;
        } else if (cod[i] == '"') {
            std::string t;
            for (++i; i < cod.size() && cod[i] != '"'; ++i) {
                if (cod[i] == '\\') ++i;
                else t += cod[i];
            }
            for (const std::string_view schema : {std::string_view("https://"), std::string_view("http://")})
                for (std::size_t p = t.find(schema); p != std::string::npos; p = t.find(schema, p + 1)) r.push_back(t.substr(p + schema.size(), t.find_first_of("/:?#) ", p + schema.size()) - p - schema.size()));
        }
    }
    return r;
}

// The launcher goes on the Internet, and sends the person there, only to addresses of ours and to the two pages of Microsoft's. They are written in one place (app/Legaturi.h), and one file
// only (update/Http.cpp) can open a connection
void AdreseIn(const std::wstring& dosar, std::vector<std::string>& straine, int& fisiere) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosar + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = f.cFileName, cale = dosar + L"\\" + n;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (n != L"." && n != L"..") AdreseIn(cale, straine, fisiere);
            continue;
        }
        const std::size_t p = n.find_last_of(L'.');
        const std::wstring ext = p == std::wstring::npos ? L"" : n.substr(p);
        if (ext != L".cpp" && ext != L".h" && ext != L".inc") continue;
        ++fisiere;
        const std::string cod = Citeste(cale), nume = aero::json::Utf8(n);
        for (const std::string& g : Gazde(cod)) {
            const bool aNoastra = g == "github.com" || g == "aerogamelauncher.pages.dev", aLuiMicrosoft = g == "support.microsoft.com" || g == "www.catalog.update.microsoft.com";
            const bool bun = g == "127.0.0.1" || (n == L"Legaturi.h" && (aNoastra || aLuiMicrosoft)) || (n == L"I18nTexte.inc" && aLuiMicrosoft) || (n == L"Online.cpp" && g == "github.com") ||
                             (g.empty() && (n == L"Http.cpp" || n == L"Aplicatie.cpp"));
            if (!bun) straine.push_back(nume + ": " + (g.empty() ? "an address without a host" : g));
        }
        for (const char* x : {"WinHttpConnect", "WinHttpOpenRequest", "InternetOpen", "InternetConnect", "URLDownloadTo", "WSAStartup", "IWebBrowser"})
            if (n != L"Http.cpp" && n != L"Http.h" && cod.find(x) != std::string::npos) straine.push_back(nume + ": " + x);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
void TestGazdele() {
    using V = std::vector<std::string>;
    AERO_CHECK((Gazde("// \"https://a.b/\"\nx = L\"https://evil.example/x\" + '\"'; /* \"http://c.d/\" */ y = \"see http://e.f:80 and \\\"https://\"; z = 5'000;") == V{"evil.example", "", "e.f"}));
    V straine;
    int fisiere = 0;
    for (const wchar_t* d : {L"src", L"setup"}) AdreseIn(aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\" + d), straine, fisiere);
    AERO_CHECK(fisiere > 100 && straine.empty());
    for (const std::string& s : straine) std::printf("  an address or a connection that is not ours: %s\n", s.c_str());
}

// latest-<channel>.json: what is taken, what makes it ignored
void TestFeed() {
    using aero::update::CitesteFeed;
    using aero::update::Feed;
    const std::string prefix = aero::update::PrefixOficial();
    AERO_CHECK(prefix == "https://github.com/" + aero::json::Utf8(aero::app::kDepozit) + "/releases/download/");
    AERO_CHECK(aero::update::AdresaFeed("beta") == std::wstring(aero::app::kSite) + L"/latest-beta.json");
    AERO_CHECK(aero::update::OrigineLocala("http://127.0.0.1:8777/latest-test.json") == "http://127.0.0.1:8777/");
    AERO_CHECK(aero::update::OrigineLocala("https://127.0.0.1:8777/x").empty() && aero::update::OrigineLocala("http://127.0.0.1:/x").empty() &&
               aero::update::OrigineLocala("http://127.0.0.1:87a/x").empty());

    const std::string nume = "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x64.agupdate";
    const std::string sha(64, 'a');
    Feed f;
    std::string e;
    AERO_CHECK(CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(f.eticheta == "V1.0 Build 5 (ALEXANDRIA)" && f.tag == "v1.0-build5" && f.build == 5 && f.rev == 0 && f.nume == nume &&
               f.sha256 == sha && f.url == prefix + "v1.0-build5/" + nume);
    // the file as tools/new_release.py itself writes it (tests\update\make_feed.py): what is made by hand here may come apart from it
    const std::string scris = Citeste(DosarPachete() + L"\\latest-beta.json");
    AERO_CHECK(CitesteFeed(scris, "x64", prefix, f, &e) && f.eticheta == "V1.0 Build 5 (SAMPLE) Beta update" && f.tag == "v1.0-build5" && f.build == 5 && f.rev == 0 && f.sha256 == std::string(64, 'c') &&
               f.url == prefix + "v1.0-build5/AeroGameLauncher_V1.0_Build5_SAMPLE_Beta_x64.agupdate");
    AERO_CHECK(CitesteFeed(scris, "x86", prefix, f, &e) && f.sha256 == std::string(64, 'd') && f.nume == "AeroGameLauncher_V1.0_Build5_SAMPLE_Beta_x86.agupdate");
    // the x86 launcher takes the x86 package
    AERO_CHECK(CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha), "x86", prefix, f, &e) &&
               f.nume == "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x86.agupdate");
    // an upper-case SHA-256 is the same SHA-256
    AERO_CHECK(CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, std::string(64, 'A')), "x64", prefix, f, &e) && f.sha256 == sha);
    // refused: a package from somewhere else, of another architecture, a broken SHA-256, odd tags and names, a strange label
    const std::string altRepo = "https://github.com/someone/else/releases/download/";
    AERO_CHECK(!CitesteFeed(FeedJson(altRepo, "v1.0-build5", 5, 0, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x86.agupdate", sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, "Other_V1.0_x64.agupdate", sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x64.zip", sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, std::string(63, 'a')), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, std::string(64, 'g')), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "../x", 5, 0, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1/x", 5, 0, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", -1, 0, nume, sha), "x64", prefix, f, &e));
    // the largest build and revision a version can have (update/AgUpdate.h), and one more of each
    AERO_CHECK(CitesteFeed(FeedJson(prefix, "v1.0-build5", 65535, 999, nume, sha), "x64", prefix, f, &e) && f.build == 65535 && f.rev == 999);
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 65536, 0, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 1000, nume, sha), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha, "Click here\\u0007"), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha, "Your PC is infected"), "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha), "arm64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed("not json", "x64", prefix, f, &e) && !CitesteFeed("[]", "x64", prefix, f, &e));
    AERO_CHECK(!CitesteFeed(FeedJson(prefix, "v1.0-build5", 5, 0, nume, sha), "x64", "", f, &e));
    // newer: the build first, then the revision
    using aero::update::MaiNou;
    AERO_CHECK(MaiNou(5, 0, 4, 9) && MaiNou(5, 1, 5, 0) && !MaiNou(5, 0, 5, 0) && !MaiNou(4, 9, 5, 0) && !MaiNou(5, 0, 5, 1));
}

// The whole check against the local server: download, reuse, every refusal, the start's look at an earlier download, cancel
void TestVerificare() {
    std::vector<std::uint8_t> pub;
    AERO_CHECK(CheieTest(pub));
    if (pub.size() != 32) return;
    const std::string ok64 = Citeste(DosarPachete() + L"\\ok_x64.agupdate"), stricat = Citeste(DosarPachete() + L"\\semnatura_stricata.agupdate"),
                      minBuild = Citeste(DosarPachete() + L"\\min_build_3.agupdate");
    AERO_CHECK(!ok64.empty() && !stricat.empty() && !minBuild.empty());
    Server srv;
    const bool pornit = srv.Porneste();
    AERO_CHECK(pornit);
    if (!pornit) return;

    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_online_tmp";
    aero::fs::PermiteDosar(baza);
    std::string e;
    aero::fs::StergeArbore(baza, &e);  // what an interrupted earlier run left
    const aero::update::Loc loc{baza + L"\\rad", baza + L"\\date"};
    const std::string origine = srv.Origine();
    const std::string nume = "AeroGameLauncher_V1.0_Build5_ALEXANDRIA_x64.agupdate", caleP = "/v1.0-build5/" + nume;
    // named by the first 16 digits of the feed's SHA-256, whatever the version is called
    const std::wstring descarcat = aero::update::FisierDescarcat(loc, Sha(ok64));
    AERO_CHECK(descarcat == aero::update::DosarDescarcari(loc) + L"\\" + aero::json::Utf16(Sha(ok64).substr(0, 16)) + L".agupdate");

    aero::update::Anulare anulare;
    aero::update::CerereOnline c;
    c.feed = aero::json::Utf16(origine + "latest-test.json");
    c.prefix = aero::update::OrigineLocala(aero::json::Utf8(c.feed));
    c.httpLocal = true;
    c.arch = "x64";
    c.build = 4;
    c.loc = loc;
    c.cheie = pub.data();
    c.anulare = &anulare;
    int descarcari = 0;
    c.laDescarcare = [&descarcari]() { ++descarcari; };
    AERO_CHECK(c.prefix == origine);

    // 1. a newer version: downloaded, its SHA-256 the feed's, its signature good -> ready, in <data>\update\download
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 5, 0, nume, Sha(ok64)));
    srv.Pune(caleP, ok64);
    aero::update::RezultatOnline r = aero::update::VerificaOnline(c);
    if (r.stare != StareOnline::Gata) std::printf("  online check: %d %s\n", static_cast<int>(r.stare), r.detaliu.c_str());
    AERO_CHECK(r.stare == StareOnline::Gata && r.pachet == descarcat && r.manifest.build == 5 && r.eticheta == "V1.0 Build 5 (ALEXANDRIA)");
    AERO_CHECK(Citeste(descarcat) == ok64 && descarcari == 1 && srv.Cereri(caleP) == 1);
    // 2. the same check again (the launcher was closed before the install): the file already there is used, not downloaded again
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Gata && srv.Cereri(caleP) == 1 && descarcari == 1);
    // 3. at the next start: offered; once installed (this launcher is build 5 now) it is deleted
    r = aero::update::PachetDescarcat(loc, "x64", 4, 0, pub.data());
    AERO_CHECK(r.stare == StareOnline::Gata && r.pachet == descarcat && r.manifest.build == 5);
    r = aero::update::PachetDescarcat(loc, "x64", 5, 0, pub.data());
    AERO_CHECK(r.stare == StareOnline::LaZi && !Exista(descarcat));
    // 4. already the newest; Notify me only: said, not downloaded
    c.build = 5;
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::LaZi);
    c.build = 4;
    c.descarca = false;
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Disponibil && r.eticheta == "V1.0 Build 5 (ALEXANDRIA)" && !Exista(descarcat));
    c.descarca = true;
    // 5. the download is not what the feed says (another SHA-256): deleted, damaged
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 5, 0, nume, std::string(64, 'b')));
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Deteriorat && !Exista(aero::update::FisierDescarcat(loc, std::string(64, 'b'))) && !Exista(descarcat) &&
               r.unde == "package:sha256");
    // 6. the SHA-256 matches, the signature does not: deleted, damaged
    srv.Pune(caleP, stricat);
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 5, 0, nume, Sha(stricat)));
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Deteriorat && !Exista(aero::update::FisierDescarcat(loc, Sha(stricat))) && r.unde == "package:signature");
    // 7. a good package that is not the version the feed names (the feed says 6): damaged
    srv.Pune(caleP, ok64);
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 6, 0, nume, Sha(ok64)));
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Deteriorat && !Exista(descarcat) && r.unde == "package:version");
    // 8. a good package that needs a newer installed build first (min_build 3, this launcher is build 2): refused, deleted
    const std::string numeMb = "AeroGameLauncher_V1.0_Build7_ALEXANDRIA_x64.agupdate";
    srv.Pune("/v1.0-build7.1/" + numeMb, minBuild);
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build7.1", 7, 1, numeMb, Sha(minBuild), "V1.0 Build 7.1 (ALEXANDRIA)"));
    c.build = 2;
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::Refuzat && r.problema == aero::update::Problema::BuildMinim && r.unde == "package:fit");
    AERO_CHECK(!Exista(aero::update::FisierDescarcat(loc, Sha(minBuild))) && r.sha256 == Sha(minBuild));
    // the next automatic check says the same without downloading it again; another package is looked at as always
    const std::string caleMb = "/v1.0-build7.1/" + numeMb;
    c.shaRefuzat = r.sha256;
    c.problemaRefuzat = r.problema;
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(srv.Cereri(caleMb) == 1 && r.stare == StareOnline::Refuzat && r.problema == aero::update::Problema::BuildMinim && r.unde == "package:fit" && r.sha256 == Sha(minBuild));
    c.shaRefuzat = Sha(ok64);
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(srv.Cereri(caleMb) == 2 && r.stare == StareOnline::Refuzat);
    c.shaRefuzat.clear();
    // the same build with a higher revision is newer (a small repair), a lower one is not
    c.build = 7;
    c.rev = 0;
    c.descarca = false;
    AERO_CHECK(aero::update::VerificaOnline(c).stare == StareOnline::Disponibil);
    c.rev = 1;
    AERO_CHECK(aero::update::VerificaOnline(c).stare == StareOnline::LaZi);
    c.rev = 0;
    c.descarca = true;
    c.build = 4;
    // 8b. a long data folder: 187 characters still take a download; one more is the disk's error, said as it is
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 5, 0, nume, Sha(ok64)));
    for (const std::size_t n : {std::size_t(187), std::size_t(188)}) {
        const std::wstring date = baza + L"\\" + std::wstring(n - baza.size() - 1, L'd');
        c.loc = {baza + L"\\rad", date};
        const std::uint64_t refuzate = aero::fs::Stare().refuzate;
        r = aero::update::VerificaOnline(c);
        if (n == 187) AERO_CHECK(r.stare == StareOnline::Gata && Citeste(aero::update::FisierDescarcat(c.loc, Sha(ok64))) == ok64);
        else AERO_CHECK(r.stare == StareOnline::EroareDisc && r.detaliu.find("path too long") != std::string::npos);
        AERO_CHECK(aero::fs::Stare().refuzate == refuzate && aero::fs::StergeArbore(date, &e));
    }
    c.loc = loc;
    // 9. no feed (404), a feed we do not understand, a package missing on the server, the feed pointing elsewhere
    srv.Scoate("/latest-test.json");
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::FaraConexiune && r.detaliu == "HTTP 404" && r.unde == "feed:status" && r.status == 404 && r.cod == 0);
    srv.Pune("/latest-test.json", "<html>maintenance</html>");
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::FaraConexiune && r.unde == "feed:format");
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build9", 9, 0, "AeroGameLauncher_V1.0_Build9_ALEXANDRIA_x64.agupdate", Sha(ok64)));
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::FaraConexiune && r.unde == "package:status" && r.status == 404);
    srv.Pune("/latest-test.json", FeedJson("https://github.com/o/r/releases/download/", "v1.0-build5", 5, 0, nume, Sha(ok64)));
    AERO_CHECK(aero::update::VerificaOnline(c).stare == StareOnline::FaraConexiune);
    // 10. a feed bigger than 1 MB: refused before it fills the memory
    srv.Pune("/latest-test.json", std::string((1u << 20) + 10, ' '));
    r = aero::update::VerificaOnline(c);
    AERO_CHECK(r.stare == StareOnline::FaraConexiune && r.detaliu.rfind("Content-Length", 0) == 0 && r.unde == "feed:size");
    // 11. what a power cut left in the download folder (a piece, a second package) is cleaned at start
    srv.Pune("/latest-test.json", FeedJson(origine, "v1.0-build5", 5, 0, nume, Sha(ok64)));
    AERO_CHECK(aero::update::VerificaOnline(c).stare == StareOnline::Gata);
    const std::wstring bucata = descarcat + L".aero-tmp1-1", altul = aero::update::DosarDescarcari(loc) + L"\\AeroGameLauncher_V1.0_Build4_ALEXANDRIA_x64.agupdate";
    AERO_CHECK(aero::fs::ScrieFisier(bucata, "half", 4, &e) && aero::fs::ScrieFisier(altul, ok64.data(), ok64.size(), &e));
    r = aero::update::PachetDescarcat(loc, "x64", 4, 0, pub.data());
    AERO_CHECK(r.stare == StareOnline::Gata && !Exista(bucata) && Exista(descarcat) != Exista(altul));
    // two whole ones: the newer stays, whatever they are called
    for (const wchar_t* unu : {L"a", L"z"}) {
        const std::wstring vechi = aero::update::DosarDescarcari(loc) + L"\\" + unu + L".agupdate", nou = aero::update::DosarDescarcari(loc) + L"\\m.agupdate";
        AERO_CHECK(aero::fs::ScrieFisier(vechi, ok64.data(), ok64.size(), &e) && aero::fs::ScrieFisier(nou, minBuild.data(), minBuild.size(), &e));
        r = aero::update::PachetDescarcat(loc, "x64", 4, 0, pub.data());
        AERO_CHECK(r.stare == StareOnline::Gata && r.pachet == nou && r.manifest.build == 7 && Exista(nou) && !Exista(vechi) && !Exista(descarcat) && !Exista(altul));
    }
    AERO_CHECK(aero::fs::StergeFisier(aero::update::DosarDescarcari(loc) + L"\\m.agupdate", &e) && aero::fs::ScrieFisier(descarcat, ok64.data(), ok64.size(), &e));
    // 11b. one the disk cannot read now (another program holds it): not called damaged and not deleted. At start nobody hears of it; after
    // the button the check says so
    {
        const std::wstring p = Exista(descarcat) ? descarcat : altul;
        const HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        AERO_CHECK(h != INVALID_HANDLE_VALUE);  // it cannot be read, but it could be deleted
        r = aero::update::PachetDescarcat(loc, "x64", 4, 0, pub.data());
        AERO_CHECK(r.stare == StareOnline::LaZi && Exista(p));
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        AERO_CHECK(aero::update::PachetDescarcat(loc, "x64", 4, 0, pub.data()).stare == StareOnline::Gata);
    }
    // 12. the window closed: nothing is asked any more
    anulare.Opreste();
    AERO_CHECK(aero::update::VerificaOnline(c).stare == StareOnline::Oprita);
    // 13. no server at all: no connection (the port is closed now). WinHTTP connects when it sends: the step is "send", with
    // Windows' code (12029, cannot connect)
    srv.Opreste();
    aero::update::Anulare a2;
    c.anulare = &a2;
    r = aero::update::VerificaOnline(c);
    if (r.unde != "feed:send") std::printf("  closed port: %s, error %u\n", r.unde.c_str(), static_cast<unsigned>(r.cod));
    AERO_CHECK(r.stare == StareOnline::FaraConexiune && r.unde == "feed:send" && r.cod != 0);

    // 14. the last check's record (update_check.json): written whole, read back the same, replaced (it never grows), deleted
    namespace u = aero::update;
    const u::UltimaVerificare rec = u::Inregistrare(r, "2026-12-07T16:32:05+02:00", "Windows 7 SP1, build 7601", "6.1.7601.24000",
                                                    "V0.9 Build 0 (ALEXANDRIA) Pre-release", "beta");
    AERO_CHECK(rec.rezultat == "no_connection" && rec.pas == "feed:send" && rec.cod == r.cod);
    AERO_CHECK(u::Salveaza(loc.date, rec, &e));
    const std::string scris1 = Citeste(u::FisierUltimaVerificare(loc.date));
    u::UltimaVerificare citit;
    AERO_CHECK(u::Incarca(loc.date, citit) && citit.ora == rec.ora && citit.rezultat == rec.rezultat && citit.pas == rec.pas &&
               citit.cod == rec.cod && citit.http == 0 && citit.windows == rec.windows && citit.winhttp == rec.winhttp &&
               citit.launcher == rec.launcher && citit.canal == "beta");
    AERO_CHECK(scris1.size() < 1024 && scris1.find('\\') == std::string::npos && scris1.find('/') == std::string::npos);
    u::RezultatOnline bun;
    bun.stare = StareOnline::LaZi;
    AERO_CHECK(u::Salveaza(loc.date, u::Inregistrare(bun, "2026-12-07T16:40:00+02:00", "w", "", "l", "beta"), &e));
    AERO_CHECK(u::Incarca(loc.date, citit) && citit.rezultat == "up_to_date" && citit.pas.empty() && citit.cod == 0 &&
               Citeste(u::FisierUltimaVerificare(loc.date)).size() < scris1.size());  // replaced, not appended
    AERO_CHECK(u::StergeUltimaVerificare(loc.date, &e) && !Exista(u::FisierUltimaVerificare(loc.date)) && !u::Incarca(loc.date, citit));
    AERO_CHECK(u::StergeUltimaVerificare(loc.date, &e));  // nothing there: still fine
    // what the launcher puts in is cleaned (a path can never get in), and a file with one is refused
    const u::UltimaVerificare cur = u::Inregistrare(bun, "t", "C:\\Users\\x", "6.1", "V/1", "beta");
    AERO_CHECK(cur.windows == "C:?Users?x" && cur.launcher == "V?1");
    AERO_CHECK(!u::CitesteJson(R"({"time": "t", "result": "up_to_date", "step": "", "error": 0, "http_status": 0, "windows": "C:\\Users\\x",
                                    "winhttp": "", "launcher": "l", "channel": "beta"})", citit));
    AERO_CHECK(!u::CitesteJson(R"({"time": "t", "result": "up_to_date"})", citit) && !u::CitesteJson("not json", citit));
    AERO_CHECK(u::CitesteJson(u::ScrieJson(rec), citit) && citit.pas == "feed:send");
    AERO_CHECK(!u::SeInregistreaza(StareOnline::Oprita) && u::SeInregistreaza(StareOnline::FaraTls));
    AERO_CHECK(std::string(u::NumeStare(StareOnline::FaraTls)) == "no_secure_connection");
    AERO_CHECK(u::OraAfisata("2026-12-07T16:32:05+02:00") == L"2026-12-07 16:32:05 (UTC+02:00)");
    const std::string acum = u::OraLocala();
    AERO_CHECK(acum.size() == 25 && acum[10] == 'T' && (acum[19] == '+' || acum[19] == '-') && acum[22] == ':');
    AERO_CHECK(std::string(aero::update::NumePas(aero::update::PasHttp::SetOption)) == "set_option" &&
               std::string(aero::update::NumePas(aero::update::PasHttp::Niciunul)).empty());

    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

// Windows 7 and KB3140245: what the version of winhttp.dll (and the step where WinHTTP stopped) says about TLS 1.2.
// 6.1.7601.23375 is the file KB3140245 brings (Microsoft's file table); 6.1.7601.24000 is the one on the Windows 7 test PC.
void TestSuportTlsWin7() {
    using aero::update::SuportTls;
    using aero::update::SuportTlsWin7;
    AERO_CHECK(SuportTlsWin7("6.1.7601.24000", "feed:send") == SuportTls::Exista);
    AERO_CHECK(SuportTlsWin7("6.1.7601.23375", "feed:send") == SuportTls::Exista);
    AERO_CHECK(SuportTlsWin7("6.1.7601.23375", "") == SuportTls::Exista);
    AERO_CHECK(SuportTlsWin7("6.1.7601.23374", "feed:send") == SuportTls::Lipseste);
    AERO_CHECK(SuportTlsWin7("6.1.7601.17514", "feed:send") == SuportTls::Lipseste);  // SP1 as it came out, no updates
    AERO_CHECK(SuportTlsWin7("6.1.7601.17514", "") == SuportTls::Lipseste);
    // WinHTTP refused TLS 1.2 itself: missing, whatever the file says
    AERO_CHECK(SuportTlsWin7("6.1.7601.24000", "feed:set_option") == SuportTls::Lipseste);
    AERO_CHECK(SuportTlsWin7("6.1.7601.24000", "package:set_option") == SuportTls::Lipseste);
    AERO_CHECK(SuportTlsWin7("6.1.7601.24000", "set_option_x") == SuportTls::Exista);  // only the step's exact name counts
    // Windows 7 without SP1 (and its pre-releases): the launcher does not start there; if asked anyway, the general message
    AERO_CHECK(SuportTlsWin7("6.1.7600.16385", "feed:send") == SuportTls::NuSeAplica);
    AERO_CHECK(SuportTlsWin7("6.1.7600.16385", "feed:set_option") == SuportTls::NuSeAplica);
    AERO_CHECK(SuportTlsWin7("6.1.7100.0", "") == SuportTls::NuSeAplica);
    // not Windows 7 (Windows 10/11, Vista, 8, 8.1), not read, or not a version: the general message
    for (const char* v : {"10.0.26100.10068", "10.0.10240.16384", "6.0.6002.18005", "6.2.9200.16384", "6.3.9600.17031", "", "6.1",
                          "6.1.7601", "6.1.7601.", ".6.1.7601.1", "6.1.7601.24000.1", "6..1.7601", "6.1.7601.2400a", "6.1.7601.-1",
                          "6.1.7601.1234567", " 6.1.7601.24000", "6,1,7601,24000", "06.01.7601.24000x"})
        AERO_CHECK(SuportTlsWin7(v, "feed:send") == SuportTls::NuSeAplica);
    AERO_CHECK(SuportTlsWin7("06.01.07601.024000", "feed:send") == SuportTls::Exista);  // leading zeros are still the numbers
}

}  // namespace

// Windows 7 refuses the newer way to find the proxy: the session is opened the older way then, and only then
void TestSesiunea() {
    int sesiune = 0;
    std::vector<unsigned long> cerute;
    const auto Deschide = [&](bool nou, bool vechi) {
        cerute.clear();
        return aero::update::DeschideSesiunea([&](unsigned long acces) -> void* {
            cerute.push_back(acces);
            return (acces == 4 ? nou : acces == 0 && vechi) ? &sesiune : nullptr;
        });
    };
    using V = std::vector<unsigned long>;
    AERO_CHECK(Deschide(true, true) == &sesiune && cerute == V{4});
    AERO_CHECK(Deschide(false, true) == &sesiune && cerute == V({4, 0}));
    AERO_CHECK(Deschide(false, false) == nullptr);
    // a check that stopped there says nothing about the internet: the selftest does not take it for "no connection"
    AERO_CHECK(aero::update::OpritaDeRetea("feed:send") && aero::update::OpritaDeRetea("feed:set_option"));
    for (const char* unde : {"feed:open", "feed:connect", "feed:json", "package:send", "send", ""}) AERO_CHECK(!aero::update::OpritaDeRetea(unde));
    AERO_CHECK(aero::update::kLaFiecareMs == 21600000);  // the automatic check: 6 hours, in ms
}

void TestOnline() {
    TestSesiunea();
    TestAdrese();
    TestGazdele();
    TestFeed();
    TestVerificare();
    TestSuportTlsWin7();
}

}  // namespace aero::test
