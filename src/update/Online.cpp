// Aero Game Launcher - see Online.h.
#include "update/Online.h"

#include <windows.h>

#include <vector>

#include "app/Legaturi.h"
#include "common/Fs.h"
#include "common/Json.h"

namespace aero::update {
namespace {

bool Simplu(const std::string& s, std::size_t maxim) {
    if (s.empty() || s.size() > maxim || s.find("..") != std::string::npos || s.front() == '.') return false;
    for (const char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool SeTermina(const std::string& s, std::string_view final) {
    return s.size() >= final.size() && s.compare(s.size() - final.size(), final.size(), final) == 0;
}

// "AeroGameLauncher_V1.0_Build1_ALEXANDRIA_x64.agupdate" (the release files' naming): the product, this architecture, nothing else
bool NumeBun(const std::string& n, std::string_view arch) {
    return Simplu(n, 160) && n.rfind("AeroGameLauncher_", 0) == 0 && SeTermina(n, "_" + std::string(arch) + ".agupdate");
}

bool Hex64(std::string& s) {
    if (s.size() != 64) return false;
    for (char& c : s) {
        if (c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

// the label goes into the status line ("… is available"): printable ASCII only, as every label is
bool EtichetaBuna(const std::string& s) {
    if (s.empty() || s.size() > 120 || s.front() != 'V') return false;
    for (const char c : s)
        if (c < 0x20 || c > 0x7E) return false;
    return true;
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

// "feed:send", "package:read"; "feed" alone when the request did not say a step
std::string Unde(const char* ce, const char* pas) { return *pas ? std::string(ce) + ":" + pas : std::string(ce); }

RezultatOnline DinHttp(const RaspunsHttp& h, const char* ce) {
    RezultatOnline r;
    r.detaliu = h.detaliu;
    r.unde = Unde(ce, NumePas(h.pas));
    r.cod = h.cod;
    r.status = h.status;
    switch (h.eroare) {
        case EroareHttp::Oprita: r.stare = StareOnline::Oprita; break;
        case EroareHttp::Tls:
        case EroareHttp::FaraWinHttp: r.stare = StareOnline::FaraTls; break;  // either way: "use Install update from file"
        case EroareHttp::Fisier: r.stare = StareOnline::EroareDisc; break;
        default: r.stare = StareOnline::FaraConexiune; break;
    }
    return r;
}

// the files in the download folder (not the folders: nothing else is put there)
std::vector<std::wstring> Fisiere(const std::wstring& dosar) {
    std::vector<std::wstring> v;
    WIN32_FIND_DATAW d{};
    const HANDLE h = FindFirstFileW((dosar + L"\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return v;
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(dosar + L"\\" + d.cFileName);
    } while (FindNextFileW(h, &d) && v.size() < 64);
    FindClose(h);
    return v;
}

void StergeAltele(const std::wstring& dosar, const std::wstring& pastreaza) {
    std::string e;
    for (const std::wstring& f : Fisiere(dosar))
        if (CompareStringOrdinal(f.c_str(), -1, pastreaza.c_str(), -1, TRUE) != CSTR_EQUAL) fs::StergeFisier(f, &e);
}

// a downloaded package checked like one from a file; Gata, or the reason. A bad one, or one that does not fit, is deleted; one the disk
// could not read stays (it may be whole: the next check, or the next start, tries again)
RezultatOnline VerificaDescarcat(const std::wstring& cale, std::string_view arch, std::int64_t build, std::int64_t rev,
                                 const std::uint8_t cheie[32], const Feed* f) {
    RezultatOnline r;
    std::string e;
    const Rezultat v = Verifica(cale, cheie);
    if (!v.Ok() && EDinDisc(v.motiv)) {
        r.stare = StareOnline::EroareDisc;
        r.detaliu = v.detaliu;
        r.unde = "package:file";
        return r;
    }
    if (!v.Ok()) {
        fs::StergeFisier(cale, &e);
        r.stare = StareOnline::Deteriorat;
        r.detaliu = "signature: " + v.detaliu;
        r.unde = "package:signature";
        return r;
    }
    if (f && (v.manifest.build != f->build || v.manifest.rev != f->rev)) {
        fs::StergeFisier(cale, &e);
        r.stare = StareOnline::Deteriorat;
        r.detaliu = "the package is not the version the feed names";
        r.unde = "package:version";
        return r;
    }
    const Problema p = Potrivire(v.manifest, std::string(arch).c_str(), build, rev);
    if (p != Problema::Niciuna) {
        fs::StergeFisier(cale, &e);
        r.stare = p == Problema::MaiVechi ? StareOnline::LaZi : StareOnline::Refuzat;
        r.problema = p;
        r.minWindows = v.manifest.minWindows;
        r.detaliu = "the package does not fit this launcher";
        r.unde = "package:fit";
        return r;
    }
    r.stare = StareOnline::Gata;
    r.pachet = cale;
    r.manifest = v.manifest;
    return r;
}

}  // namespace

bool CitesteFeed(std::string_view text, std::string_view arch, std::string_view prefix, Feed& out, std::string* eroare) {
    out = {};
    const auto rau = [eroare](const char* m) {
        if (eroare) *eroare = m;
        return false;
    };
    if (prefix.empty()) return rau("no package prefix");
    json::Valoare v;
    if (!json::Parseaza(text, v) || !v.EsteObiect()) return rau("not a JSON object");
    if (!v.Text("label", out.eticheta) || !EtichetaBuna(out.eticheta)) return rau("label");
    if (!v.Text("tag", out.tag) || !Simplu(out.tag, 64)) return rau("tag");
    if (!v.Intreg("build", out.build) || out.build < 0 || out.build > kBuildMaxim) return rau("build");
    if (v.Cauta("rev") && (!v.Intreg("rev", out.rev) || out.rev < 0 || out.rev > kRevMaxim)) return rau("rev");
    const json::Valoare* fisiere = v.Cauta("files");
    if (!fisiere || !fisiere->EsteObiect()) return rau("files");
    const json::Valoare* a = fisiere->Cauta(arch);
    if (!a || !a->EsteObiect()) return rau("no files for this architecture");
    const json::Valoare* p = a->Cauta("agupdate");
    if (!p || !p->EsteObiect()) return rau("no .agupdate for this architecture");
    if (!p->Text("name", out.nume) || !NumeBun(out.nume, arch)) return rau("package name");
    if (!p->Text("sha256", out.sha256) || !Hex64(out.sha256)) return rau("package sha256");
    if (!p->Text("url", out.url) || out.url != std::string(prefix) + out.tag + "/" + out.nume) return rau("package url");
    return true;
}

std::string PrefixOficial() { return "https://github.com/" + json::Utf8(app::kDepozit) + "/releases/download/"; }

std::wstring AdresaFeed(std::string_view canal) {
    return std::wstring(app::kSite) + L"/latest-" + json::Utf16(canal) + L".json";
}

std::string OrigineLocala(std::string_view feed) {
    constexpr std::string_view kInceput = "http://127.0.0.1:";
    if (feed.rfind(kInceput, 0) != 0) return {};
    const std::size_t slash = feed.find('/', kInceput.size());
    if (slash == std::string_view::npos || slash == kInceput.size()) return {};
    for (std::size_t i = kInceput.size(); i < slash; ++i)
        if (feed[i] < '0' || feed[i] > '9') return {};
    return std::string(feed.substr(0, slash + 1));
}

std::wstring DosarDescarcari(const Loc& l) { return DosarUpdate(l) + L"\\download"; }
std::wstring FisierDescarcat(const Loc& l, std::string_view sha256) {
    return DosarDescarcari(l) + L"\\" + json::Utf16(sha256.substr(0, 16)) + L".agupdate";
}

RezultatOnline VerificaOnline(const CerereOnline& c) {
    RezultatOnline r;
    OptiuniHttp o;
    o.maxim = 1u << 20;  // the feed: a few KB
    o.httpLocal = c.httpLocal;
    o.anulare = c.anulare;
    o.agent = c.agent;
    std::vector<std::uint8_t> corp;
    const RaspunsHttp h = Descarca(c.feed, o, corp);
    if (!h.Ok()) return DinHttp(h, "feed");
    Feed f;
    std::string e;
    if (!CitesteFeed(std::string_view(reinterpret_cast<const char*>(corp.data()), corp.size()), c.arch, c.prefix, f, &e)) {
        r.stare = StareOnline::FaraConexiune;  // a feed we do not understand: as if the server had not answered
        r.detaliu = "feed: " + e;
        r.unde = "feed:format";
        r.status = h.status;
        return r;
    }
    r.eticheta = f.eticheta;
    if (!MaiNou(f.build, f.rev, c.build, c.rev)) {
        r.stare = StareOnline::LaZi;
        return r;
    }
    if (!c.descarca) {
        r.stare = StareOnline::Disponibil;
        return r;
    }
    if (!c.shaRefuzat.empty() && c.shaRefuzat == f.sha256) {
        r.stare = StareOnline::Refuzat;
        r.problema = c.problemaRefuzat;
        r.minWindows = c.windowsRefuzat;
        r.sha256 = f.sha256;
        r.unde = "package:fit";
        return r;
    }
    const std::wstring dosar = DosarDescarcari(c.loc);
    if (!fs::CreeazaDosare(dosar, &e)) {
        r.stare = StareOnline::EroareDisc;
        r.detaliu = e;
        r.unde = "package:folder";
        return r;
    }
    const std::wstring tinta = FisierDescarcat(c.loc, f.sha256);
    // downloaded before (the launcher was closed before the install): the signature says whether it is still whole
    if (Exista(tinta)) {
        RezultatOnline v = VerificaDescarcat(tinta, c.arch, c.build, c.rev, c.cheie, &f);
        if (v.stare == StareOnline::Gata) {
            StergeAltele(dosar, tinta);
            v.eticheta = f.eticheta;
            return v;
        }
    }
    if (c.laDescarcare) c.laDescarcare();
    o.maxim = 512u << 20;  // a package: about 10 MB today; the limit only stops a server that never ends
    std::string sha;
    const RaspunsHttp d = DescarcaFisier(json::Utf16(f.url), o, tinta, sha);
    if (!d.Ok()) {
        RezultatOnline x = DinHttp(d, "package");
        x.eticheta = f.eticheta;
        return x;
    }
    if (sha != f.sha256) {
        fs::StergeFisier(tinta, &e);
        r.stare = StareOnline::Deteriorat;
        r.detaliu = "the SHA-256 differs from the feed";
        r.unde = "package:sha256";
        return r;
    }
    RezultatOnline v = VerificaDescarcat(tinta, c.arch, c.build, c.rev, c.cheie, &f);
    if (v.stare == StareOnline::Gata) StergeAltele(dosar, tinta);
    if (v.stare == StareOnline::Refuzat) v.sha256 = f.sha256;
    v.eticheta = f.eticheta;
    return v;
}

RezultatOnline PachetDescarcat(const Loc& l, std::string_view arch, std::int64_t build, std::int64_t rev, const std::uint8_t cheie[32]) {
    RezultatOnline r;
    r.stare = StareOnline::LaZi;
    const std::wstring dosar = DosarDescarcari(l);
    std::string e;
    RezultatOnline gasit;
    for (const std::wstring& f : Fisiere(dosar)) {
        const bool pachet = f.size() > 9 && CompareStringOrdinal(f.c_str() + f.size() - 9, 9, L".agupdate", 9, TRUE) == CSTR_EQUAL;
        if (!pachet) {
            fs::StergeFisier(f, &e);  // a piece left by a power cut
            continue;
        }
        RezultatOnline v = VerificaDescarcat(f, arch, build, rev, cheie, nullptr);  // deleted inside when it does not fit
        if (v.stare != StareOnline::Gata) continue;
        // of two, the newer one stays
        const bool primul = gasit.stare != StareOnline::Gata, maiNou = primul || MaiNou(v.manifest.build, v.manifest.rev, gasit.manifest.build, gasit.manifest.rev);
        if (!primul) fs::StergeFisier(maiNou ? gasit.pachet : f, &e);
        if (maiNou) gasit = std::move(v);
    }
    return gasit.stare == StareOnline::Gata ? gasit : r;
}

SuportTls SuportTlsWin7(std::string_view winhttp, std::string_view unde) noexcept {
    // "a.b.c.d", digits only, each part at most 6 digits (a file version's parts are 16-bit)
    unsigned v[4] = {};
    std::size_t parte = 0, cifre = 0;
    for (const char c : winhttp) {
        if (c == '.') {
            if (cifre == 0 || ++parte > 3) return SuportTls::NuSeAplica;
            cifre = 0;
            continue;
        }
        if (c < '0' || c > '9' || ++cifre > 6) return SuportTls::NuSeAplica;
        v[parte] = v[parte] * 10 + static_cast<unsigned>(c - '0');
    }
    if (parte != 3 || cifre == 0) return SuportTls::NuSeAplica;
    if (v[0] != 6 || v[1] != 1) return SuportTls::NuSeAplica;  // winhttp.dll 6.1 = Windows 7 (Server 2008 R2 never runs the launcher)
    if (v[2] < 7601) return SuportTls::NuSeAplica;  // Windows 7 without SP1: the launcher does not start there (WindowsVersion)
    constexpr std::string_view kSetOption = ":set_option";  // WinHTTP refused TLS 1.2 (Http.cpp, PasHttp::SetOption)
    const bool refuzat = unde.size() >= kSetOption.size() && unde.substr(unde.size() - kSetOption.size()) == kSetOption;
    if (refuzat || (v[2] == 7601 && v[3] < 23375)) return SuportTls::Lipseste;
    return SuportTls::Exista;
}

}  // namespace aero::update
