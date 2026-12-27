// Tests: the core (#0 phase 3): SHA-256, Ed25519, JSON, ZIP, update packages, the file layer and the registry layer.
// Files are written only next to AeroTests.exe (out\<Platform>\<Configuration>\teste_tmp\) and removed at the end.
// The registry is never touched: only the refusals (portable mode, keys that are not the launcher's) are tested.
// The Ed25519 key used to sign test packages is the public test vector of RFC 8032 (section 7.1, TEST 1): it is not a secret
// and no launcher build trusts it.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "Test.h"
#include "common/Ed25519.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/Reg.h"
#include "common/Sha256.h"
#include "common/Zip.h"
#include "monocypher-ed25519.h"
#include "update/AgUpdate.h"

namespace aero::test {
namespace {

using Octeti = std::vector<std::uint8_t>;

Octeti DinHex(const char* h) {
    Octeti o;
    for (std::size_t i = 0; h[i] && h[i + 1]; i += 2) {
        auto v = [](char c) { return static_cast<std::uint8_t>(c <= '9' ? c - '0' : c - 'a' + 10); };
        o.push_back(static_cast<std::uint8_t>((v(h[i]) << 4) | v(h[i + 1])));
    }
    return o;
}

Octeti Din(const std::string& s) { return Octeti(s.begin(), s.end()); }

// ---- a tiny ZIP writer for the tests, the same layout as Python's zipfile with ZIP_STORED ----
struct IntrareTest {
    std::string nume;
    Octeti date;
    std::uint16_t metoda = 0;
    std::uint16_t flag = 0;
};

void Pune16(Octeti& o, std::uint32_t v) {
    o.push_back(static_cast<std::uint8_t>(v));
    o.push_back(static_cast<std::uint8_t>(v >> 8));
}
void Pune32(Octeti& o, std::uint32_t v) {
    Pune16(o, v & 0xFFFF);
    Pune16(o, v >> 16);
}

Octeti FaZip(const std::vector<IntrareTest>& intrari) {
    Octeti o, cd;
    for (const IntrareTest& e : intrari) {
        const std::uint32_t off = static_cast<std::uint32_t>(o.size());
        const std::uint32_t crc = aero::zip::Crc32(e.date.data(), e.date.size());
        const std::uint32_t n = static_cast<std::uint32_t>(e.date.size());
        Pune32(o, 0x04034b50); Pune16(o, 20); Pune16(o, e.flag); Pune16(o, e.metoda); Pune16(o, 0); Pune16(o, 0x2821);
        Pune32(o, crc); Pune32(o, n); Pune32(o, n); Pune16(o, static_cast<std::uint32_t>(e.nume.size())); Pune16(o, 0);
        o.insert(o.end(), e.nume.begin(), e.nume.end());
        o.insert(o.end(), e.date.begin(), e.date.end());
        Pune32(cd, 0x02014b50); Pune16(cd, 20); Pune16(cd, 20); Pune16(cd, e.flag); Pune16(cd, e.metoda); Pune16(cd, 0); Pune16(cd, 0x2821);
        Pune32(cd, crc); Pune32(cd, n); Pune32(cd, n); Pune16(cd, static_cast<std::uint32_t>(e.nume.size())); Pune16(cd, 0); Pune16(cd, 0);
        Pune16(cd, 0); Pune16(cd, 0); Pune32(cd, 0); Pune32(cd, off);
        cd.insert(cd.end(), e.nume.begin(), e.nume.end());
    }
    const std::uint32_t offCd = static_cast<std::uint32_t>(o.size());
    o.insert(o.end(), cd.begin(), cd.end());
    Pune32(o, 0x06054b50); Pune16(o, 0); Pune16(o, 0);
    Pune16(o, static_cast<std::uint32_t>(intrari.size())); Pune16(o, static_cast<std::uint32_t>(intrari.size()));
    Pune32(o, static_cast<std::uint32_t>(cd.size())); Pune32(o, offCd); Pune16(o, 0);
    return o;
}

// ---- test packages, signed with the RFC 8032 test key ----
const char* kSeedTest = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
const char* kPubTest = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";

struct Pachet {
    std::string produs = "Aero Game Launcher";
    std::string arch = "x64";
    std::int64_t build = 5;
    std::int64_t rev = 0;
    std::int64_t minBuild = 0;
    std::vector<std::pair<std::string, Octeti>> fisiere = {
        {"app/AeroGame.exe", Din("MZ launcher")},
        {"app/lang/ro.json", Din("{\"hello\": \"salut\"}")},
    };
    std::vector<std::pair<std::string, Octeti>> inPlus;  // entries added to the ZIP without being in the manifest
    bool stricaSemnatura = false;
};

std::string Manifest(const Pachet& p) {
    aero::json::Valoare m = aero::json::Valoare::Obiect();
    m.Pune("arch", aero::json::Valoare::Text(p.arch));
    m.Pune("build", aero::json::Valoare::Intreg(p.build));
    m.Pune("channel", aero::json::Valoare::Text("stable"));
    aero::json::Valoare lista = aero::json::Valoare::Lista();
    for (const auto& f : p.fisiere) {
        aero::json::Valoare o = aero::json::Valoare::Obiect();
        o.Pune("path", aero::json::Valoare::Text(f.first));
        o.Pune("sha256", aero::json::Valoare::Text(aero::sha256::Hex(aero::sha256::Calculeaza(f.second.data(), f.second.size()))));
        o.Pune("size", aero::json::Valoare::Intreg(static_cast<std::int64_t>(f.second.size())));
        lista.Adauga(std::move(o));
    }
    m.Pune("files", std::move(lista));
    m.Pune("format", aero::json::Valoare::Intreg(1));
    m.Pune("min_build", aero::json::Valoare::Intreg(p.minBuild));
    m.Pune("min_windows", aero::json::Valoare::Text("6.1"));
    m.Pune("name", aero::json::Valoare::Text("ALEXANDRIA"));
    m.Pune("product", aero::json::Valoare::Text(p.produs));
    m.Pune("rev", aero::json::Valoare::Intreg(p.rev));
    m.Pune("version", aero::json::Valoare::Text("V1.0"));
    return aero::json::Scrie(m, true);
}

Octeti FaPachet(const Pachet& p) {
    const std::string man = Manifest(p);
    Octeti seed = DinHex(kSeedTest);
    std::uint8_t secret[64], pub[32], sig[64];
    crypto_ed25519_key_pair(secret, pub, seed.data());
    crypto_ed25519_sign(sig, secret, reinterpret_cast<const std::uint8_t*>(man.data()), man.size());
    if (p.stricaSemnatura) sig[10] ^= 1;
    std::vector<IntrareTest> z;
    z.push_back({"manifest.json", Din(man)});
    z.push_back({"manifest.sig", Octeti(sig, sig + 64)});
    for (const auto& f : p.fisiere) z.push_back({"files/" + f.first, f.second});
    for (const auto& f : p.inPlus) z.push_back({f.first, f.second});
    return FaZip(z);
}

aero::update::Rezultat Verif(const Octeti& o) {
    const Octeti pub = DinHex(kPubTest);
    return aero::update::VerificaMemorie(o.data(), o.size(), pub.data());
}

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

void TestSha256() {
    AERO_CHECK(aero::sha256::Hex(aero::sha256::Calculeaza("", 0)) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    AERO_CHECK(aero::sha256::Hex(aero::sha256::Calculeaza("abc", 3)) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Octeti mare(1000003);
    for (std::size_t i = 0; i < mare.size(); ++i) mare[i] = static_cast<std::uint8_t>(i * 7);
    aero::sha256::Hash h;
    h.Adauga(mare.data(), 500000);
    h.Adauga(mare.data() + 500000, mare.size() - 500000);
    AERO_CHECK(h.Final() == aero::sha256::Calculeaza(mare.data(), mare.size()));
}

void TestEd25519() {
    // RFC 8032, 7.1: TEST 1 (empty message) and TEST 2 (one byte)
    Octeti pub1 = DinHex(kPubTest);
    Octeti sig1 = DinHex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
    AERO_CHECK(aero::ed25519::Verifica(sig1.data(), pub1.data(), "", 0));
    Octeti pub2 = DinHex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c");
    Octeti sig2 = DinHex("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
    const std::uint8_t m2 = 0x72;
    AERO_CHECK(aero::ed25519::Verifica(sig2.data(), pub2.data(), &m2, 1));
    AERO_CHECK(!aero::ed25519::Verifica(sig2.data(), pub1.data(), &m2, 1));  // another key
    sig2[0] ^= 1;
    AERO_CHECK(!aero::ed25519::Verifica(sig2.data(), pub2.data(), &m2, 1));  // one bit changed
    // the key pair from the seed is the RFC's: Monocypher's optional module is standard Ed25519 (not BLAKE2b EdDSA)
    Octeti seed = DinHex(kSeedTest);
    std::uint8_t secret[64], pub[32];
    crypto_ed25519_key_pair(secret, pub, seed.data());
    AERO_CHECK(std::memcmp(pub, pub1.data(), 32) == 0);
    // our wrappers (the selftest's throw-away key): the same pair, the RFC's signatures byte for byte, the seed left as it was
    Octeti seed2 = DinHex(kSeedTest);
    std::uint8_t s2[64], p2[32], semn[64];
    aero::ed25519::Pereche(seed2.data(), s2, p2);
    AERO_CHECK(std::memcmp(p2, pub1.data(), 32) == 0 && seed2 == DinHex(kSeedTest));
    aero::ed25519::Semneaza(semn, s2, "", 0);
    AERO_CHECK(std::memcmp(semn, sig1.data(), 64) == 0);
    AERO_CHECK(aero::ed25519::Verifica(semn, p2, "", 0) && !aero::ed25519::Verifica(semn, p2, "x", 1));
}

void TestJson() {
    using aero::json::Parseaza;
    using aero::json::Valoare;
    Valoare v;
    AERO_CHECK(Parseaza(R"({"a": [1, -2, 3.5, true, false, null, "x"], "b": {"c": "d"}})", v) && v.EsteObiect() && v.Marime() == 2);
    std::int64_t n = 0;
    AERO_CHECK(v.Cauta("a") && (*v.Cauta("a"))[1].CaIntreg(n) && n == -2);
    AERO_CHECK(v.Cauta("a") && !(*v.Cauta("a"))[2].CaIntreg(n) && (*v.Cauta("a"))[2].CaReal() == 3.5);
    AERO_CHECK(Parseaza("9223372036854775807", v) && v.CaIntreg(n) && n == INT64_MAX);
    AERO_CHECK(Parseaza("9223372036854775808", v) && !v.CaIntreg(n));  // too large: a real number, not an exact integer
    std::string err;
    AERO_CHECK(!Parseaza(R"({"a": 1, "a": 2})", v, &err) && err.find("duplicate") != std::string::npos);
    // the same in an object of any size; and one as large as a store's catalog may be is read in the time that reading takes: no key is compared with all those before it
    const auto CuChei = [](int cate) {
        std::string r = "{\"k0\":0";
        for (int i = 1; i < cate; ++i) r += ",\"k" + std::to_string(i) + "\":" + std::to_string(i);
        return r;
    };
    for (const int cate : {1, 31, 32, 33, 34, 100}) {
        AERO_CHECK(Parseaza(CuChei(cate) + "}", v) && v.Marime() == static_cast<std::size_t>(cate) && v.Cheie(static_cast<std::size_t>(cate) - 1) == "k" + std::to_string(cate - 1));
        for (const int iar : {0, cate / 2, cate - 1}) AERO_CHECK(!Parseaza(CuChei(cate) + ",\"k" + std::to_string(iar) + "\":1}", v, &err) && err.find("duplicate") != std::string::npos);
    }
    const std::string mare = CuChei(200000) + "}";
    const ULONGLONG t0 = GetTickCount64();
    AERO_CHECK(Parseaza(mare, v) && v.Marime() == 200000 && GetTickCount64() - t0 < 5000);
    AERO_CHECK(!Parseaza("[1, 2,]", v));
    AERO_CHECK(!Parseaza("{\"a\": 1} x", v));
    AERO_CHECK(!Parseaza("01", v));
    AERO_CHECK(!Parseaza("\"\\ud800\"", v));                  // lone surrogate
    AERO_CHECK(!Parseaza("\"\\u0000\"", v));                  // NUL refused
    AERO_CHECK(!Parseaza("\"a\x01b\"", v));                   // raw control character
    AERO_CHECK(!Parseaza("\"\xC0\xAF\"", v));                 // overlong UTF-8
    AERO_CHECK(!Parseaza("\"\xED\xA0\x80\"", v));             // a surrogate written as UTF-8
    AERO_CHECK(Parseaza("\"\\ud83d\\ude00\"", v) && v.CaText() == "\xF0\x9F\x98\x80");
    AERO_CHECK(Parseaza("\xEF\xBB\xBF{\"ț\": \"ă\"}", v) && v.Cauta("ț") != nullptr);  // BOM skipped, UTF-8 kept
    std::string adanc64(64, '['), adanc65(65, '[');
    adanc64 += std::string(64, ']');
    adanc65 += std::string(65, ']');
    AERO_CHECK(Parseaza(adanc64, v));
    AERO_CHECK(!Parseaza(adanc65, v));
    // written and read back the same
    Valoare o = Valoare::Obiect();
    o.Pune("text", Valoare::Text("ghilimele \" și \\ și \n rând nou"));
    o.Pune("n", Valoare::Intreg(-42));
    o.Pune("r", Valoare::Real(0.1));
    Valoare inapoi;
    AERO_CHECK(Parseaza(aero::json::Scrie(o, true), inapoi) && inapoi.Cauta("text") && inapoi.Cauta("text")->CaText() == o.Cauta("text")->CaText());
    AERO_CHECK(inapoi.Cauta("r") && inapoi.Cauta("r")->CaReal() == 0.1);
    AERO_CHECK(aero::json::Utf8(aero::json::Utf16("ăîșțâ ĂÎȘȚÂ")) == "ăîșțâ ĂÎȘȚÂ");
}

void TestZip() {
    const Octeti bun = FaZip({{"manifest.json", Din("{}")}, {"files/a.txt", Din("hello")}});
    aero::zip::Arhiva z;
    std::string err;
    AERO_CHECK(z.DeschideMemorie(bun.data(), bun.size(), &err) && z.Intrari().size() == 2);
    Octeti date;
    AERO_CHECK(z.Cauta("files/a.txt") && z.CitesteTot(*z.Cauta("files/a.txt"), date, 100, &err) && date == Din("hello"));
    // one byte of data changed: the CRC catches it when read
    Octeti stricat = bun;
    stricat[30 + 13 + 2 + 30 + 11] ^= 0x20;  // inside "hello" (after manifest.json's header, name and data, then a.txt's header and name)
    aero::zip::Arhiva z2;
    AERO_CHECK(z2.DeschideMemorie(stricat.data(), stricat.size(), &err));
    AERO_CHECK(z2.Cauta("files/a.txt") && !z2.CitesteTot(*z2.Cauta("files/a.txt"), date, 100, &err) && err.find("CRC") != std::string::npos);
    // cut short (a download that stopped)
    aero::zip::Arhiva z3;
    AERO_CHECK(!z3.DeschideMemorie(bun.data(), bun.size() - 5, &err));
    // compressed, encrypted, duplicate, empty, not a ZIP
    aero::zip::Arhiva z4;
    IntrareTest comprimat{"files/a.txt", Din("x"), 8, 0};
    const Octeti c = FaZip({comprimat});
    AERO_CHECK(!z4.DeschideMemorie(c.data(), c.size(), &err) && err.find("compressed") != std::string::npos);
    IntrareTest criptat{"files/a.txt", Din("x"), 0, 1};
    const Octeti k = FaZip({criptat});
    AERO_CHECK(!z4.DeschideMemorie(k.data(), k.size(), &err));
    const Octeti d = FaZip({{"files/a.txt", Din("1")}, {"files/a.txt", Din("2")}});
    AERO_CHECK(!z4.DeschideMemorie(d.data(), d.size(), &err) && err.find("duplicate") != std::string::npos);
    const Octeti gol = FaZip({});
    AERO_CHECK(!z4.DeschideMemorie(gol.data(), gol.size(), &err));
    AERO_CHECK(!z4.DeschideMemorie("nu e un zip deloc, doar text", 28, &err));
    // too many entries for the limits
    aero::zip::Limite mic;
    mic.intrariMaxime = 1;
    AERO_CHECK(!z4.DeschideMemorie(bun.data(), bun.size(), &err, mic));
    // the local header says another size than the central directory
    Octeti alt = bun;
    alt[18] ^= 1;  // compressed size in manifest.json's local header
    AERO_CHECK(!z4.DeschideMemorie(alt.data(), alt.size(), &err));
    AERO_CHECK(aero::zip::Crc32("123456789", 9) == 0xCBF43926u);  // the standard check value

    // the writer (the selftest's packages): the same bytes as the test helper's ZIP, read back by the strict reader, a UTF-8 name
    const std::vector<std::uint8_t> scris = aero::zip::Creeaza({{"manifest.json", "{}"}, {"files/ăș.txt", "hello"}});
    aero::zip::Arhiva z5;
    AERO_CHECK(z5.DeschideMemorie(scris.data(), scris.size(), &err) && z5.Intrari().size() == 2 && z5.Intrari()[1].nume == "files/ăș.txt");
    AERO_CHECK(z5.Cauta("files/ăș.txt") && z5.CitesteTot(*z5.Cauta("files/ăș.txt"), date, 100, &err) && date == Din("hello"));
    AERO_CHECK(aero::zip::Creeaza({}).empty() && aero::zip::Creeaza({{"", "x"}}).empty());

    // why it is refused: cut, changed, or built wrong
    using aero::zip::Motiv;
    AERO_CHECK(z.DeCe() == Motiv::Niciunul && z2.DeCe() == Motiv::Suma && z3.DeCe() == Motiv::Trunchiat && z4.DeCe() == Motiv::Structura);
    // a read that failed: past the end = the file is shorter than it says; anything else = the disk, or another program
    const struct {
        bool reusit;
        DWORD eroare, citit, cerut;
        Motiv motiv;
    } citiri[] = {{true, 0, 10, 10, Motiv::Niciunul},   {true, 0, 0, 0, Motiv::Niciunul},          {true, 0, 4, 10, Motiv::Trunchiat},
                  {true, 0, 0, 10, Motiv::Trunchiat},   {false, ERROR_HANDLE_EOF, 0, 10, Motiv::Trunchiat},
                  {false, ERROR_CRC, 0, 10, Motiv::Citire}, {false, ERROR_LOCK_VIOLATION, 0, 10, Motiv::Citire},
                  {false, ERROR_DEVICE_NOT_CONNECTED, 4, 10, Motiv::Citire}};
    for (const auto& x : citiri) AERO_CHECK(aero::zip::MotivCitire(x.reusit, x.eroare, x.citit, x.cerut) == x.motiv);
    // and what Windows really answers there, on a file of 10 bytes: after its end, and across it (the way the archive reads, OVERLAPPED)
    const std::wstring f = DosarExe() + L"\\teste_zip_tmp.bin";
    aero::fs::Reseteaza();
    aero::fs::PermiteFisier(f);
    AERO_CHECK(aero::fs::ScrieFisier(f, "0123456789", 10, &err));
    const HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    AERO_CHECK(h != INVALID_HANDLE_VALUE);
    for (const DWORD unde : {0u, 5u, 10u, 1000u}) {
        char b[8] = {};
        DWORD n = 0;
        OVERLAPPED o{};
        o.Offset = unde;
        const BOOL ok = ReadFile(h, b, 8, &n, &o);
        AERO_CHECK(aero::zip::MotivCitire(ok != FALSE, ok ? 0 : GetLastError(), n, 8) == (unde == 0 ? Motiv::Niciunul : Motiv::Trunchiat));
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    AERO_CHECK(aero::fs::StergeFisier(f, &err));
    aero::fs::Reseteaza();
}

void TestAgUpdate() {
    using aero::update::Problema;
    Pachet p;
    const aero::update::Rezultat r = Verif(FaPachet(p));
    AERO_CHECK(r.Ok());
    AERO_CHECK(r.manifest.build == 5 && r.manifest.arhitectura == "x64" && r.manifest.fisiere.size() == 2);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.stricaSemnatura = true; return x; }())).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.produs = "Other Launcher"; return x; }())).problema == Problema::AltProdus);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.inPlus = {{"files/extra.dll", Din("x")}}; return x; }())).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.inPlus = {{"readme.txt", Din("x")}}; return x; }())).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.fisiere = {{"../evil.exe", Din("x")}}; return x; }())).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(FaPachet([] { Pachet x; x.fisiere = {{"app/A.dll", Din("1")}, {"app/a.dll", Din("2")}}; return x; }())).problema ==
               Problema::Deteriorat);
    // a file changed after signing (its CRC is right, its SHA-256 is not)
    Octeti modificat = FaPachet(p);
    const std::string cautat = "MZ launcher";
    for (std::size_t i = 0; i + cautat.size() <= modificat.size(); ++i) {
        if (std::memcmp(modificat.data() + i, cautat.data(), cautat.size()) == 0) {
            modificat[i + 3] = 'L';
            break;
        }
    }
    AERO_CHECK(Verif(modificat).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(Din("Not a package")).problema == Problema::AltProdus);
    AERO_CHECK(Verif(FaZip({{"something.txt", Din("x")}})).problema == Problema::Deteriorat);
    AERO_CHECK(Verif(FaZip({{"manifest.json", Din("{}")}})).problema == Problema::AltProdus);  // no signature: not an update
    Octeti trunchiat = FaPachet(p);
    trunchiat.resize(trunchiat.size() - 30);
    AERO_CHECK(Verif(trunchiat).problema == Problema::Deteriorat);

    // whether it fits this launcher
    aero::update::Manifest m = r.manifest;
    AERO_CHECK(aero::update::Potrivire(m, "x64", 4, 0) == Problema::Niciuna);
    AERO_CHECK(aero::update::Potrivire(m, "x64", 5, 0) == Problema::MaiVechi);
    AERO_CHECK(aero::update::Potrivire(m, "x64", 6, 0) == Problema::MaiVechi);
    AERO_CHECK(aero::update::Potrivire(m, "x86", 4, 0) == Problema::Pentru64);
    m.rev = 1;
    AERO_CHECK(aero::update::Potrivire(m, "x64", 5, 0) == Problema::Niciuna);  // 5.1 over 5.0
    m.arhitectura = "x86";
    AERO_CHECK(aero::update::Potrivire(m, "x64", 4, 0) == Problema::Pentru32);
    m.arhitectura = "x64";
    m.minBuild = 3;
    AERO_CHECK(aero::update::Potrivire(m, "x64", 2, 0) == Problema::BuildMinim);
    AERO_CHECK(aero::update::Potrivire(m, "x64", 2, 0, false) == Problema::Niciuna);  // the full installer
    // the Windows it needs, against the one it would run on: also for the full installer, and an older package is still only older
    m.minBuild = 0;
    const aero::update::VersiuneWindows sapte{6, 1, 7601}, vechi10{10, 0, 10240}, nou10{10, 0, 17763}, unsprezece{10, 0, 22000};
    const auto Pe = [&](const char* cere, const aero::update::VersiuneWindows& w) {
        m.minWindows = cere;
        return aero::update::Potrivire(m, "x64", 4, 0, false, w) == Problema::Niciuna;
    };
    AERO_CHECK(Pe("6.1", sapte) && Pe("6.1", vechi10) && Pe("10.0", vechi10) && Pe("10.0.17763", nou10) && Pe("10.0.17763", unsprezece) && Pe("6.1.7601", sapte));
    AERO_CHECK(!Pe("10.0", sapte) && !Pe("10.0.17763", vechi10) && !Pe("10.0.17764", nou10) && !Pe("10.0.22000", nou10) && !Pe("11.0", unsprezece) && !Pe("6.1.7602", sapte));
    m.minWindows = "10.0";
    AERO_CHECK(aero::update::Potrivire(m, "x64", 4, 0, true, sapte) == Problema::Windows && aero::update::Potrivire(m, "x64", 9, 0, true, sapte) == Problema::MaiVechi);
    aero::update::VersiuneWindows w;
    for (const char* rau : {"", "6", "6.", ".1", "6.1.", "6..1", "6.1.7601.0", "a.b", "6.1 ", "-6.1", "0.0", "123456.0", "10.0.x"}) AERO_CHECK(!aero::update::CitesteWindows(rau, w));
    AERO_CHECK(aero::update::NumeWindows("6.1") == L"Windows 7 SP1" && aero::update::NumeWindows("10.0") == L"Windows 10" &&
               aero::update::NumeWindows("10.0.17763") == L"Windows 10 (build 17763)" && aero::update::NumeWindows("10.0.22631") == L"Windows 11 (build 22631)" &&
               aero::update::NumeWindows("12.0") == L"Windows 12.0");
    // the one these tests run on: a real one
    AERO_CHECK(aero::update::WindowsulDeAcum().major >= 6 && aero::update::WindowsulDeAcum().build >= 7601);

    // safe paths
    AERO_CHECK(aero::update::CaleSigura("app/AeroGame.exe"));
    AERO_CHECK(aero::update::CaleSigura("app/lang/ro.json"));
    const char* rele[] = {"", "/app/x", "a/../b", "a/./b", "a//b", "a\\b", "C:x", "con", "app/NUL.txt", "app/com1", "a./b", "a /b",
                          "a/b.", "a|b", "a?b", "a*b", "a\"b", "a<b"};
    for (const char* c : rele) AERO_CHECK(!aero::update::CaleSigura(c));
}

void TestFsSiExtragere() {
    aero::fs::Reseteaza();
    const std::wstring tmp = DosarExe() + L"\\teste_tmp";
    CreateDirectoryW(tmp.c_str(), nullptr);
    aero::fs::PermiteDosar(tmp);
    AERO_CHECK(aero::fs::EsteInauntru(tmp + L"\\a.txt"));
    AERO_CHECK(aero::fs::EsteInauntru(tmp + L"\\x\\y\\z.txt"));
    AERO_CHECK(aero::fs::EsteInauntru(tmp));  // the folder itself (to create it)
    AERO_CHECK(!aero::fs::EsteInauntru(tmp + L"\\..\\afara.txt"));
    AERO_CHECK(!aero::fs::EsteInauntru(tmp + L"_vecin\\a.txt"));  // a folder whose name only starts the same
    AERO_CHECK(!aero::fs::EsteInauntru(L"C:\\Windows\\System32\\x.dll"));
    AERO_CHECK(!aero::fs::EsteInauntru(L"\\\\?\\" + tmp + L"\\a.txt"));
    AERO_CHECK(!aero::fs::EsteInauntru(L""));
    std::string err;
    const aero::fs::Contoare inainte = aero::fs::Stare();
    AERO_CHECK(!aero::fs::ScrieFisier(tmp + L"\\..\\afara.txt", "x", 1, &err));
    AERO_CHECK(aero::fs::Stare().refuzate == inainte.refuzate + 1);
    AERO_CHECK(aero::fs::ScrieFisier(tmp + L"\\a.txt", "abc", 3, &err));
    Octeti citit;
    AERO_CHECK(aero::fs::CitesteFisier(tmp + L"\\a.txt", citit, 100, &err) && citit == Din("abc"));
    AERO_CHECK(aero::fs::ScrieFisier(tmp + L"\\a.txt", "abcd", 4, &err));  // replaced in place
    AERO_CHECK(aero::fs::CitesteFisier(tmp + L"\\a.txt", citit, 100, &err) && citit == Din("abcd"));
    AERO_CHECK(!aero::fs::CitesteFisier(tmp + L"\\a.txt", citit, 2, &err));  // over the size limit

    // a whole folder renamed: never over another one, never a file, never out of the allowed folders; a file open in it stops it
    const std::wstring d1 = tmp + L"\\dosar", d2 = tmp + L"\\dosar-prev";
    AERO_CHECK(aero::fs::CreeazaDosare(d1 + L"\\in", &err) && aero::fs::ScrieFisier(d1 + L"\\in\\b.txt", "b", 1, &err));
    AERO_CHECK(aero::fs::MutaDosar(d1, d2, &err) && aero::fs::CitesteFisier(d2 + L"\\in\\b.txt", citit, 9, &err) && citit == Din("b"));
    AERO_CHECK(!aero::fs::MutaDosar(d1, d2, &err));  // nothing there any more
    AERO_CHECK(aero::fs::CreeazaDosare(d1, &err) && !aero::fs::MutaDosar(d1, d2, &err) && aero::fs::EsteInauntru(d2));
    AERO_CHECK(!aero::fs::MutaDosar(tmp + L"\\a.txt", tmp + L"\\c", &err));
    AERO_CHECK(aero::fs::StergeArbore(d1, &err));
    const std::uint64_t refuzate = aero::fs::Stare().refuzate;
    AERO_CHECK(!aero::fs::MutaDosar(d2, tmp + L"\\..\\afara", &err) && aero::fs::Stare().refuzate == refuzate + 1);
    AERO_CHECK(!aero::fs::EFolosit(d2 + L"\\in\\b.txt") && !aero::fs::EFolosit(d2 + L"\\nothing.txt"));
    const HANDLE tinut = CreateFileW((d2 + L"\\in\\b.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    AERO_CHECK(tinut != INVALID_HANDLE_VALUE && aero::fs::EFolosit(d2 + L"\\in\\b.txt"));
    AERO_CHECK(!aero::fs::MutaDosar(d2, d1, &err) && GetFileAttributesW(d1.c_str()) == INVALID_FILE_ATTRIBUTES);
    if (tinut != INVALID_HANDLE_VALUE) CloseHandle(tinut);
    AERO_CHECK(aero::fs::MutaDosar(d2, d1, &err) && aero::fs::StergeArbore(d1, &err));

    // extraction: a real package file, verified, then written into an allowed folder
    Pachet p;
    const Octeti pachet = FaPachet(p);
    const std::wstring fisPachet = tmp + L"\\test.agupdate";
    AERO_CHECK(aero::fs::ScrieFisier(fisPachet, pachet.data(), pachet.size(), &err));
    const Octeti pub = DinHex(kPubTest);
    const aero::update::Rezultat r = aero::update::Verifica(fisPachet, pub.data());
    AERO_CHECK(r.Ok());
    const std::wstring dest = tmp + L"\\staging";
    AERO_CHECK(aero::fs::CreeazaDosare(dest, &err));
    AERO_CHECK(aero::update::Extrage(fisPachet, r.manifest, dest, &err));
    AERO_CHECK(aero::fs::CitesteFisier(dest + L"\\app\\lang\\ro.json", citit, 100, &err) && citit == p.fisiere[1].second);
    // the same extraction into a folder the layer does not allow
    aero::fs::Reseteaza();
    aero::fs::PermiteDosar(tmp + L"\\altceva");
    AERO_CHECK(!aero::update::Extrage(fisPachet, r.manifest, dest, &err));
    AERO_CHECK(aero::fs::Stare().refuzate >= 1);

    // clean up what this test wrote (only these files and folders)
    DeleteFileW((dest + L"\\app\\lang\\ro.json").c_str());
    DeleteFileW((dest + L"\\app\\AeroGame.exe").c_str());
    RemoveDirectoryW((dest + L"\\app\\lang").c_str());
    RemoveDirectoryW((dest + L"\\app").c_str());
    RemoveDirectoryW(dest.c_str());
    DeleteFileW(fisPachet.c_str());
    DeleteFileW((tmp + L"\\a.txt").c_str());
    AERO_CHECK(RemoveDirectoryW(tmp.c_str()) != 0);  // empty: nothing was left behind (no temporary file either)
    aero::fs::Reseteaza();
}

void TestReg() {
    aero::reg::Reseteaza();
    AERO_CHECK(aero::reg::EstePermisa(L"Software\\Classes\\.agupdate"));
    AERO_CHECK(aero::reg::EstePermisa(L"Software\\Classes\\AeroGameLauncher.agupdate\\shell\\open\\command"));
    AERO_CHECK(aero::reg::EstePermisa(L"software\\microsoft\\windows\\currentversion\\uninstall\\AeroGameLauncher"));
    AERO_CHECK(!aero::reg::EstePermisa(L"Software\\Classes\\.agupdatex"));
    AERO_CHECK(!aero::reg::EstePermisa(L"Software\\Classes\\.exe"));
    AERO_CHECK(!aero::reg::EstePermisa(L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"));
    AERO_CHECK(!aero::reg::EstePermisa(L"Software\\Classes\\.agupdate\\..\\.exe"));
    AERO_CHECK(!aero::reg::EstePermisa(L"\\Software\\Classes\\.agupdate"));
    AERO_CHECK(!aero::reg::EstePermisa(L""));
    // portable: every call refused before it reaches the registry (nothing is read or written here)
    aero::reg::SeteazaPortabil(true);
    std::wstring t;
    std::uint32_t d = 0;
    AERO_CHECK(!aero::reg::ScrieText(L"Software\\Classes\\.agupdate", L"", L"AeroGameLauncher.agupdate"));
    AERO_CHECK(!aero::reg::CitesteText(L"Software\\Classes\\.agupdate", L"", t));
    AERO_CHECK(!aero::reg::CitesteUbr(d));
    AERO_CHECK(!aero::reg::CitesteSteam(t) && t.empty());
    AERO_CHECK(!aero::reg::StergeArbore(L"Software\\Classes\\.agupdate"));
    AERO_CHECK(aero::reg::Stare().apeluri == 0 && aero::reg::Stare().refuzate == 5);
    AERO_CHECK(!aero::reg::EstePermisa(L"Software\\Valve\\Steam"));  // read as one value, never through the others, and never written
    // installed, but not the launcher's key: refused the same way (never reaches the registry)
    aero::reg::SeteazaPortabil(false);
    AERO_CHECK(!aero::reg::ScrieText(L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"x", L"y"));
    AERO_CHECK(aero::reg::Stare().apeluri == 0 && aero::reg::Stare().refuzate == 6);
    aero::reg::Reseteaza();
}

}  // namespace

void TestCore() {
    TestSha256();
    TestEd25519();
    TestJson();
    TestZip();
    TestAgUpdate();
    TestFsSiExtragere();
    TestReg();
}

}  // namespace aero::test
