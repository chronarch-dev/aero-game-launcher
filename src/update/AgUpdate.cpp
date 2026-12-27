// Aero Game Launcher - update packages. See AgUpdate.h.
#include "AgUpdate.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <tuple>

#include "common/Ed25519.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "common/WindowsVersion.h"
#include "common/Zip.h"

namespace aero::update {
namespace {

constexpr const char* kProdus = "Aero Game Launcher";
constexpr std::size_t kFisiereMaxime = 20000;
constexpr std::size_t kManifestMaxim = 16u * 1024 * 1024;

Rezultat Cu(Problema p, std::string detaliu) {
    Rezultat r;
    r.problema = p;
    r.detaliu = std::move(detaliu);
    return r;
}

Rezultat Rau(Motiv m, std::string detaliu) {
    Rezultat r = Cu(Problema::Deteriorat, std::move(detaliu));
    r.motiv = m;
    return r;
}

Motiv DinZip(const aero::zip::Arhiva& z) {
    switch (z.DeCe()) {
        case aero::zip::Motiv::Trunchiat: return Motiv::Trunchiat;
        case aero::zip::Motiv::Suma: return Motiv::SumaFisier;
        case aero::zip::Motiv::Citire: return Motiv::Citire;
        default: return Motiv::Structura;
    }
}

// for the functions that return a bool: the reason and the text, then false
bool Pica(std::string* eroare, Motiv* motiv, Motiv m, const std::string& text) {
    if (eroare) *eroare = text;
    if (motiv) *motiv = m;
    return false;
}

bool EsteHexMic(const std::string& s) {
    if (s.size() != 64) return false;
    for (const char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

// ASCII case folding is enough for the comparison below: Windows folds more, but the paths of a real package are ASCII,
// and a non-ASCII pair that Windows would fold together only makes us refuse a package that agupdate.py would accept.
std::string MiciAscii(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

bool EsteNumeRezervat(const std::string& parte) {
    // CON, PRN, AUX, NUL, COM1-9, LPT1-9, with or without an extension ("nul.txt" is still the NUL device)
    const std::string baza = MiciAscii(parte.substr(0, parte.find('.')));
    if (baza == "con" || baza == "prn" || baza == "aux" || baza == "nul") return true;
    if (baza.size() == 4 && (baza.compare(0, 3, "com") == 0 || baza.compare(0, 3, "lpt") == 0) && baza[3] >= '1' && baza[3] <= '9') return true;
    return false;
}

bool ChangelogBun(const Manifest& m, const std::vector<std::uint8_t>& cl) {
    if (!m.areChangelog) return cl.empty();
    if (cl.size() != m.changelogMarime) return false;
    aero::sha256::Hash h;
    h.Adauga(cl.data(), cl.size());
    return aero::sha256::Hex(h.Final()) == m.changelogSha256;
}

std::wstring CaleWindows(const std::wstring& dosar, const std::string& rel) {
    std::wstring w = aero::json::Utf16(rel);
    std::replace(w.begin(), w.end(), L'/', L'\\');
    return dosar + L"\\" + w;
}

Rezultat VerificaArhiva(const aero::zip::Arhiva& z, const std::uint8_t cheie[32]) {
    // 1. only the entries a package may have (agupdate.py verify)
    std::vector<std::string> mici;
    for (const auto& e : z.Intrari()) {
        const std::string& n = e.nume;
        const bool bun = n == "manifest.json" || n == "manifest.sig" || n == "changelog.json" ||
                         (n.compare(0, 6, "files/") == 0 && CaleSigura(n.substr(6)));
        if (!bun) return Rau(Motiv::Structura, "unexpected or unsafe entry: " + n);
        mici.push_back(MiciAscii(n));
    }
    // two entries that are one file on Windows ("files/A.dll" and "files/a.dll")
    std::sort(mici.begin(), mici.end());
    if (std::adjacent_find(mici.begin(), mici.end()) != mici.end()) return Rau(Motiv::Structura, "entries that differ only in case");

    const aero::zip::Intrare* em = z.Cauta("manifest.json");
    const aero::zip::Intrare* es = z.Cauta("manifest.sig");
    if (em == nullptr || es == nullptr) return Cu(Problema::AltProdus, "manifest or signature missing");

    std::vector<std::uint8_t> mb, sig;
    std::string err;
    if (!z.CitesteTot(*em, mb, kManifestMaxim, &err)) return Rau(DinZip(z), err);
    if (!z.CitesteTot(*es, sig, 64, &err)) return Rau(DinZip(z), err);
    Rezultat r = VerificaManifest(mb, sig, cheie);
    if (!r.Ok()) return r;
    Manifest& man = r.manifest;

    // 4. every listed file: present, same size, same SHA-256
    for (const FisierManifest& fm : man.fisiere) {
        const aero::zip::Intrare* e = z.Cauta("files/" + fm.cale);
        if (e == nullptr) return Rau(Motiv::Structura, "missing file: " + fm.cale);
        if (e->marime != fm.marime) return Rau(Motiv::SumaFisier, "hash/size mismatch: " + fm.cale);
        aero::sha256::Hash h;
        if (!z.Citeste(*e, [&h](const std::uint8_t* p, std::size_t n) {
                h.Adauga(p, n);
                return true;
            }, &err))
            return Rau(DinZip(z), err);
        if (aero::sha256::Hex(h.Final()) != fm.sha256) return Rau(Motiv::SumaFisier, "hash/size mismatch: " + fm.cale);
    }
    // 5. nothing in files/ that the manifest does not list
    std::size_t inFiles = 0;
    for (const auto& e : z.Intrari())
        if (e.nume.compare(0, 6, "files/") == 0) ++inFiles;
    if (inFiles != man.fisiere.size()) return Rau(Motiv::Structura, "files not in manifest");

    // 6. the changelog: exactly the one the signed manifest describes (or none on both sides)
    const aero::zip::Intrare* ec = z.Cauta("changelog.json");
    if (ec != nullptr && !man.areChangelog) return Rau(Motiv::Manifest, "changelog not signed");
    if (ec == nullptr && man.areChangelog) return Rau(Motiv::Structura, "missing changelog");
    if (ec != nullptr) {
        std::vector<std::uint8_t> cl;
        if (!z.CitesteTot(*ec, cl, kManifestMaxim, &err)) return Rau(DinZip(z), err);
        if (!ChangelogBun(man, cl)) return Rau(Motiv::SumaFisier, "changelog hash/size mismatch");
    }
    return r;
}

}  // namespace

const char* NumeMotiv(Motiv m) noexcept {
    switch (m) {
        case Motiv::Niciunul: return "none";
        case Motiv::Structura: return "structure";
        case Motiv::Trunchiat: return "truncated";
        case Motiv::Semnatura: return "signature";
        case Motiv::Manifest: return "manifest";
        case Motiv::SumaFisier: return "checksum";
        case Motiv::Citire: return "read";
        case Motiv::Scriere: return "write";
    }
    return "none";
}

Rezultat VerificaManifest(const std::vector<std::uint8_t>& mb, const std::vector<std::uint8_t>& sig, const std::uint8_t cheie[32]) {
    // 2. the signature, over the exact bytes of manifest.json
    if (mb.size() > kManifestMaxim) return Rau(Motiv::Manifest, "manifest too large");
    if (sig.size() != 64 || !aero::ed25519::Verifica(sig.data(), cheie, mb.data(), mb.size()))
        return Rau(Motiv::Semnatura, "SIGNATURE INVALID");

    // 3. the manifest (signed by us, still checked: a key leak must not become a path traversal)
    std::string err;
    aero::json::Valoare m;
    if (!aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(mb.data()), mb.size()), m, &err) || !m.EsteObiect())
        return Rau(Motiv::Manifest, "manifest is not valid JSON: " + err);
    std::string produs;
    if (!m.Text("product", produs) || produs != kProdus) return Cu(Problema::AltProdus, "wrong product");
    Rezultat r;
    Manifest& man = r.manifest;
    std::int64_t format = 0;
    if (!m.Intreg("format", format) || format != 1) return Rau(Motiv::Manifest, "unknown manifest format");
    if (!m.Text("version", man.versiune) || !m.Intreg("build", man.build) || !m.Intreg("rev", man.rev) || !m.Text("name", man.nume) ||
        !m.Text("channel", man.canal) || !m.Text("arch", man.arhitectura) || !m.Text("min_windows", man.minWindows) ||
        !m.Intreg("min_build", man.minBuild))
        return Rau(Motiv::Manifest, "manifest field missing or of the wrong type");
    if (man.build < 0 || man.build > kBuildMaxim || man.rev < 0 || man.rev > kRevMaxim || man.minBuild < 0 || man.minBuild > kBuildMaxim)
        return Rau(Motiv::Manifest, "build number out of range");
    if (VersiuneWindows w; !CitesteWindows(man.minWindows, w)) return Rau(Motiv::Manifest, "min_windows is not a version of Windows");
    if (man.canal != "stable" && man.canal != "beta" && man.canal != "alpha") return Rau(Motiv::Manifest, "unknown channel");
    if (man.arhitectura != "x86" && man.arhitectura != "x64") return Rau(Motiv::Manifest, "unknown architecture");
    const aero::json::Valoare* fis = m.Cauta("files");
    if (fis == nullptr || !fis->EsteLista() || fis->Marime() == 0 || fis->Marime() > kFisiereMaxime)
        return Rau(Motiv::Manifest, "bad file list");

    // every listed file: a safe path, a size, a SHA-256; nothing listed twice
    std::vector<std::string> listate;
    for (std::size_t i = 0; i < fis->Marime(); ++i) {
        const aero::json::Valoare& f = (*fis)[i];
        FisierManifest fm;
        std::int64_t marime = -1;
        if (!f.EsteObiect() || !f.Text("path", fm.cale) || !f.Intreg("size", marime) || marime < 0 || !f.Text("sha256", fm.sha256))
            return Rau(Motiv::Manifest, "bad file entry in the manifest");
        if (!CaleSigura(fm.cale)) return Rau(Motiv::Manifest, "unsafe path in manifest: " + fm.cale);
        if (fm.cale.size() > kMaxCaleInPachet) return Rau(Motiv::Manifest, "path too long in manifest: " + fm.cale);
        if (!EsteHexMic(fm.sha256)) return Rau(Motiv::Manifest, "bad SHA-256 in the manifest: " + fm.cale);
        fm.marime = static_cast<std::uint64_t>(marime);
        listate.push_back(MiciAscii(fm.cale));
        man.fisiere.push_back(std::move(fm));
    }
    std::sort(listate.begin(), listate.end());
    if (std::adjacent_find(listate.begin(), listate.end()) != listate.end()) return Rau(Motiv::Manifest, "file listed twice");

    // the changelog, when the package has one: its size and SHA-256 (optional field; absent = no changelog)
    if (const aero::json::Valoare* cl = m.Cauta("changelog")) {
        std::int64_t marime = -1;
        if (!cl->EsteObiect() || !cl->Intreg("size", marime) || marime < 0 || static_cast<std::uint64_t>(marime) > kManifestMaxim ||
            !cl->Text("sha256", man.changelogSha256) || !EsteHexMic(man.changelogSha256))
            return Rau(Motiv::Manifest, "bad changelog entry in the manifest");
        man.areChangelog = true;
        man.changelogMarime = static_cast<std::uint64_t>(marime);
    }
    r.problema = Problema::Niciuna;
    r.detaliu = "VALID";
    return r;
}

bool CaleSigura(const std::string& cale) {
    // agupdate.py safe_rel(): not empty, not absolute, no backslash, no colon, no empty / "." / ".." part
    if (cale.empty() || cale.size() > 240 || cale[0] == '/' || cale.find('\\') != std::string::npos || cale.find(':') != std::string::npos)
        return false;
    std::size_t start = 0;
    for (;;) {
        const std::size_t slash = cale.find('/', start);
        const std::string parte = cale.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (parte.empty() || parte == "." || parte == ".." || parte.size() > 120) return false;
        // Windows: control characters and <>"|?* are not allowed; a trailing dot or space is silently dropped
        for (const char ch : parte) {
            const auto c = static_cast<unsigned char>(ch);
            if (c < 0x20 || c == 0x7F || std::strchr("<>\"|?*", ch) != nullptr) return false;
        }
        if (parte.back() == '.' || parte.back() == ' ') return false;
        if (EsteNumeRezervat(parte)) return false;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return true;
}

Rezultat Verifica(const std::wstring& cale, const std::uint8_t cheiePublica[32]) {
    // not a ZIP at all: some other file, not a damaged package
    HANDLE h = INVALID_HANDLE_VALUE;
    if (!fs::CuRabdare(cale, [&] {
            h = CreateFileW(cale.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            return h != INVALID_HANDLE_VALUE;
        }))
        return Rau(Motiv::Citire, "cannot open the file (error " + std::to_string(GetLastError()) + ")");
    std::uint8_t cap[4] = {};
    DWORD citit = 0;
    const bool ok = ReadFile(h, cap, sizeof cap, &citit, nullptr) != 0;
    const DWORD cod = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(h);
    if (!ok) return Rau(Motiv::Citire, "cannot read the file (error " + std::to_string(cod) + ")");
    if (citit < 4 || std::memcmp(cap, "PK\x03\x04", 4) != 0) return Cu(Problema::AltProdus, "not a ZIP file");
    aero::zip::Arhiva z;
    std::string err;
    if (!z.DeschideFisier(cale, &err)) return Rau(DinZip(z), err);
    return VerificaArhiva(z, cheiePublica);
}

Rezultat VerificaMemorie(const void* date, std::size_t n, const std::uint8_t cheiePublica[32]) {
    if (date == nullptr || n < 4 || std::memcmp(date, "PK\x03\x04", 4) != 0) return Cu(Problema::AltProdus, "not a ZIP file");
    aero::zip::Arhiva z;
    std::string err;
    if (!z.DeschideMemorie(date, n, &err)) return Rau(DinZip(z), err);
    return VerificaArhiva(z, cheiePublica);
}

bool CitesteWindows(std::string_view text, VersiuneWindows& w) {
    unsigned parti[3] = {};
    std::size_t cate = 0, cifre = 0;
    for (const char c : text) {
        if (c == '.') {
            if (cifre == 0 || ++cate == 3) return false;
            cifre = 0;
        } else if (c >= '0' && c <= '9' && ++cifre <= 5) {
            parti[cate] = parti[cate] * 10 + static_cast<unsigned>(c - '0');
        } else {
            return false;
        }
    }
    if (cifre == 0 || cate == 0 || parti[0] == 0) return false;
    w = {parti[0], parti[1], parti[2]};
    return true;
}

std::wstring NumeWindows(std::string_view minWindows) {
    VersiuneWindows w;
    if (!CitesteWindows(minWindows, w)) return L"Windows";
    if (w.major == 6 && w.minor == 1) return L"Windows 7 SP1";
    const bool zece = w.major == 10 && w.minor == 0;
    const std::wstring nume = L"Windows " + (zece ? std::wstring(w.build >= 22000 ? L"11" : L"10") : std::to_wstring(w.major) + L"." + std::to_wstring(w.minor));
    return w.build ? nume + L" (build " + std::to_wstring(w.build) + L")" : nume;
}

VersiuneWindows WindowsulDeAcum() noexcept {
    const os::Profil p = os::Citeste();
    return {p.major, p.minor, p.build};
}

bool MergePe(const Manifest& m, const VersiuneWindows& w) {
    VersiuneWindows cere;
    return CitesteWindows(m.minWindows, cere) && std::tie(w.major, w.minor, w.build) >= std::tie(cere.major, cere.minor, cere.build);
}

Problema Potrivire(const Manifest& m, const char* arhitecturaLauncher, std::int64_t buildInstalat, std::int64_t revInstalat, bool cuBuildMinim,
                   const VersiuneWindows& w) {
    if (m.arhitectura != arhitecturaLauncher) return m.arhitectura == "x86" ? Problema::Pentru32 : Problema::Pentru64;
    if (m.build < buildInstalat || (m.build == buildInstalat && m.rev <= revInstalat)) return Problema::MaiVechi;
    if (!MergePe(m, w)) return Problema::Windows;
    if (cuBuildMinim && buildInstalat < m.minBuild) return Problema::BuildMinim;
    return Problema::Niciuna;
}

bool CitesteSemnat(const std::wstring& cale, const Manifest& asteptat, const std::uint8_t cheiePublica[32],
                   std::vector<std::uint8_t>& manifest, std::vector<std::uint8_t>& semnatura, std::vector<std::uint8_t>& changelog,
                   std::string* eroare, Motiv* motiv) {
    manifest.clear();
    semnatura.clear();
    changelog.clear();
    aero::zip::Arhiva z;
    std::string err;
    if (!z.DeschideFisier(cale, &err)) return Pica(eroare, motiv, DinZip(z), err);
    const aero::zip::Intrare* em = z.Cauta("manifest.json");
    const aero::zip::Intrare* es = z.Cauta("manifest.sig");
    const aero::zip::Intrare* ec = z.Cauta("changelog.json");
    if (em == nullptr || es == nullptr) return Pica(eroare, motiv, Motiv::Structura, "manifest or signature missing");
    if (!z.CitesteTot(*em, manifest, kManifestMaxim, &err) || !z.CitesteTot(*es, semnatura, 64, &err) ||
        (ec != nullptr && !z.CitesteTot(*ec, changelog, kManifestMaxim, &err)))
        return Pica(eroare, motiv, DinZip(z), err);
    // the same package Verifica() accepted: signed with the key, the same version and file list, the changelog it describes
    const Rezultat r = VerificaManifest(manifest, semnatura, cheiePublica);
    bool acelasi = r.Ok() && r.manifest.build == asteptat.build && r.manifest.rev == asteptat.rev &&
                   r.manifest.arhitectura == asteptat.arhitectura && r.manifest.fisiere.size() == asteptat.fisiere.size() &&
                   r.manifest.areChangelog == asteptat.areChangelog && r.manifest.changelogSha256 == asteptat.changelogSha256;
    for (std::size_t i = 0; acelasi && i < asteptat.fisiere.size(); ++i)
        acelasi = r.manifest.fisiere[i].cale == asteptat.fisiere[i].cale && r.manifest.fisiere[i].sha256 == asteptat.fisiere[i].sha256;
    if (!acelasi || !ChangelogBun(r.manifest, changelog))
        return Pica(eroare, motiv, Motiv::SumaFisier, "the package changed since it was verified");
    return true;
}

bool Extrage(const std::wstring& cale, const Manifest& m, const std::wstring& destinatie, std::string* eroare, Motiv* motiv) {
    aero::zip::Arhiva z;
    std::string err;
    if (!z.DeschideFisier(cale, &err)) return Pica(eroare, motiv, DinZip(z), err);
    for (const FisierManifest& f : m.fisiere) {
        if (!CaleSigura(f.cale)) return Pica(eroare, motiv, Motiv::Manifest, "unsafe path: " + f.cale);
        const aero::zip::Intrare* e = z.Cauta("files/" + f.cale);
        if (e == nullptr || e->marime != f.marime)
            return Pica(eroare, motiv, Motiv::SumaFisier, "the package changed since it was verified: " + f.cale);
        const std::wstring tinta = CaleWindows(destinatie, f.cale);
        const std::wstring dosar = tinta.substr(0, tinta.find_last_of(L'\\'));
        aero::fs::FisierNou out;
        if (!aero::fs::CreeazaDosare(dosar, &err) || !out.Deschide(tinta, &err)) return Pica(eroare, motiv, Motiv::Scriere, err);
        aero::sha256::Hash h;
        bool scris = true;
        std::string errScriere;
        if (!z.Citeste(*e, [&](const std::uint8_t* p, std::size_t n) {
                h.Adauga(p, n);
                scris = out.Scrie(p, n, &errScriere);
                return scris;
            }, &err))
            return scris ? Pica(eroare, motiv, DinZip(z), err) : Pica(eroare, motiv, Motiv::Scriere, errScriere);
        if (aero::sha256::Hex(h.Final()) != f.sha256)  // `out` deletes its temporary file
            return Pica(eroare, motiv, Motiv::SumaFisier, "the package changed since it was verified: " + f.cale);
        if (!out.Termina(&err)) return Pica(eroare, motiv, Motiv::Scriere, err);
    }
    return true;
}

}  // namespace aero::update
