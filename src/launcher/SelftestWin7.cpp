// Aero Game Launcher - see SelftestWin7.h (and RuleazaJocFals from Selftest.h).
#include "launcher/SelftestWin7.h"

#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "common/Fs.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "launcher/Selftest.h"

namespace aero::launcher {

namespace win7 {
namespace {

using json::Valoare;

std::string Taie(std::string s) {
    const auto spatiu = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!s.empty() && spatiu(static_cast<unsigned char>(s.back()))) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && spatiu(static_cast<unsigned char>(s[i]))) ++i;
    return s.substr(i);
}

std::string UnSpatiu(const std::string& s) {
    std::string r;
    for (const char c : s) {
        if (c == ' ' && (r.empty() || r.back() == ' ')) continue;
        r += c;
    }
    return Taie(r);
}

void Inlocuieste(std::string& s, const std::string& din, const std::string& cu) {
    for (std::size_t p = s.find(din); p != std::string::npos; p = s.find(din, p + cu.size())) s.replace(p, din.size(), cu);
}

bool Utf8Valid(const std::string& s) {
    return !s.empty() && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0) > 0;
}

std::string F(const char* format, double x) {
    char b[64];
    std::snprintf(b, sizeof b, format, x);
    return b;
}

// "Intel(R) Core(TM)2 Quad CPU    Q9400  @ 2.66GHz" -> "Intel Core2 Quad Q9400" (+ "2.66 GHz" in `ghz`)
std::string NumeProcesor(std::string& ghz) {
    int r[4] = {};
    __cpuid(r, static_cast<int>(0x80000000u));
    if (static_cast<unsigned>(r[0]) < 0x80000004u) return "";
    char b[49] = {};
    for (unsigned i = 0; i < 3; ++i) {
        __cpuid(r, static_cast<int>(0x80000002u + i));
        std::memcpy(b + i * 16, r, 16);
    }
    std::string s = b;
    const std::size_t at = s.find('@');
    if (at != std::string::npos) {
        std::string f = Taie(s.substr(at + 1));
        Inlocuieste(f, "GHz", " GHz");
        ghz = UnSpatiu(f);
        s.erase(at);
    }
    for (const char* x : {"(R)", "(r)", "(TM)", "(tm)", " CPU", " Processor"}) Inlocuieste(s, x, "");
    return UnSpatiu(s);
}

int Nuclee() {
    DWORD n = 0;
    GetLogicalProcessorInformation(nullptr, &n);
    if (n == 0) return 0;
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> v(n / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION) + 1);
    if (!GetLogicalProcessorInformation(v.data(), &n)) return 0;
    int c = 0;
    for (std::size_t i = 0; i < n / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION); ++i)
        if (v[i].Relationship == RelationProcessorCore) ++c;
    return c;
}

// the value after "Key:" in dxdiag's text (the first one after `dupa`, if given)
std::string DupaCheie(const std::string& text, const std::string& cheie, const std::string& dupa = "") {
    std::size_t p = dupa.empty() ? 0 : text.find(dupa);
    if (p == std::string::npos) p = 0;
    p = text.find(cheie, p);
    if (p == std::string::npos) return "";
    p += cheie.size();
    const std::size_t e = text.find_first_of("\r\n", p);
    return Taie(text.substr(p, e == std::string::npos ? std::string::npos : e - p));
}

bool LaFel(const std::string& a, const std::string& b) {
    return !a.empty() && a.size() == b.size() &&
           CompareStringOrdinal(json::Utf16(a).c_str(), -1, json::Utf16(b).c_str(), -1, TRUE) == CSTR_EQUAL;
}

}  // namespace

std::string CitesteText(const std::wstring& fisier) {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(fisier, b, 8u << 20, &e) || b.empty()) return "";
    std::size_t start = 0;
    bool utf16 = false;
    if (b.size() >= 2 && b[0] == 0xFF && b[1] == 0xFE) {
        utf16 = true;
        start = 2;
    } else if (b.size() >= 4 && b[1] == 0 && b[3] == 0 && b[0] != 0) {
        utf16 = true;  // wmic without a BOM: ASCII text with a zero after every letter
    }
    if (utf16) {
        std::wstring w((b.size() - start) / 2, L'\0');
        std::memcpy(w.data(), b.data() + start, w.size() * 2);
        return json::Utf8(w);
    }
    if (b.size() >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) start = 3;
    std::string s(b.begin() + static_cast<std::ptrdiff_t>(start), b.end());
    if (Utf8Valid(s)) return s;
    // systeminfo writes in the console's code page
    const int n = MultiByteToWideChar(CP_OEMCP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_OEMCP, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return json::Utf8(w);
}

std::vector<std::map<std::string, std::string>> TabelWmic(const std::string& text) {
    // wmic lines its columns up in characters, not in UTF-8 bytes: a localized name ("Adaptor de afișare de bază Microsoft" on a
    // Romanian Windows) must not move the columns after it, so the cutting is done in UTF-16
    std::vector<std::wstring> linii;
    std::size_t p = 0;
    while (p <= text.size()) {
        const std::size_t e = text.find('\n', p);
        std::string l = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        while (!l.empty() && l.back() == '\r') l.pop_back();
        if (!Taie(l).empty()) linii.push_back(json::Utf16(l));
        if (e == std::string::npos) break;
        p = e + 1;
    }
    std::vector<std::map<std::string, std::string>> r;
    if (linii.size() < 2) return r;
    // the columns start where the header's names start
    const std::wstring& h = linii[0];
    std::vector<std::pair<std::size_t, std::string>> col;
    for (std::size_t i = 0; i < h.size();) {
        if (h[i] == L' ') {
            ++i;
            continue;
        }
        const std::size_t s = i;
        while (i < h.size() && h[i] != L' ') ++i;
        col.emplace_back(s, json::Utf8(h.substr(s, i - s)));
    }
    for (std::size_t k = 1; k < linii.size(); ++k) {
        std::map<std::string, std::string> rand;
        for (std::size_t c = 0; c < col.size(); ++c) {
            const std::size_t s = col[c].first, e = c + 1 < col.size() ? col[c + 1].first : std::wstring::npos;
            rand[col[c].second] =
                s < linii[k].size() ? Taie(json::Utf8(linii[k].substr(s, e == std::wstring::npos ? std::wstring::npos : e - s))) : "";
        }
        r.push_back(std::move(rand));
    }
    return r;
}

Pc CitestePc(const std::wstring& sysinfo, const std::wstring& placa, std::uint64_t vram, int nivelD3D, const std::string& windows) {
    Pc pc;
    pc.windows = windows;
    pc.cpu = NumeProcesor(pc.ghz);
    const auto procesor = sysinfo.empty() ? decltype(TabelWmic("")){} : TabelWmic(CitesteText(sysinfo + L"\\procesor.txt"));
    const auto video = sysinfo.empty() ? decltype(TabelWmic("")){} : TabelWmic(CitesteText(sysinfo + L"\\placa_video.txt"));
    const std::string dx = sysinfo.empty() ? "" : CitesteText(sysinfo + L"\\dxdiag.txt");
    if (!procesor.empty()) {
        const auto& p = procesor[0];
        if (pc.cpu.empty() && p.count("Name")) pc.cpu = UnSpatiu(p.at("Name"));
        if (p.count("MaxClockSpeed") && !p.at("MaxClockSpeed").empty())
            pc.ghz = F("%.1f GHz", std::atof(p.at("MaxClockSpeed").c_str()) / 1000.0);
    }
    const int n = Nuclee();
    if (n > 0) pc.nuclee = std::to_string(n);
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    if (GlobalMemoryStatusEx(&m)) pc.memorie = std::to_string((m.ullTotalPhys + (512ull << 20)) >> 30) + " GB";
    // the video card: DXGI's name and memory; the driver from wmic (the row of that card), else from dxdiag
    pc.placa = UnSpatiu(json::Utf8(placa));
    // the row of that card; with no name to match, or one card only, the single row. Several cards and no match: none (a wrong
    // driver in the fingerprint would say "PC changed" on every run)
    const std::map<std::string, std::string>* rand = nullptr;
    int cuNume = 0;
    for (const auto& r : video)
        if (r.count("Name") && !r.at("Name").empty()) ++cuNume;
    for (const auto& r : video) {
        if (!r.count("Name") || r.at("Name").empty()) continue;
        if (LaFel(UnSpatiu(r.at("Name")), pc.placa)) {
            rand = &r;
            break;
        }
        if (cuNume == 1 || pc.placa.empty()) rand = rand ? rand : &r;
    }
    if (pc.placa.empty() && rand && rand->count("Name")) pc.placa = UnSpatiu(rand->at("Name"));
    if (vram == 0 && rand && rand->count("AdapterRAM")) vram = std::strtoull(rand->at("AdapterRAM").c_str(), nullptr, 10);
    if (vram) pc.vram = std::to_string(vram >> 20) + " MB";
    pc.proces32 = sizeof(void*) == 4;  // DXGI gives the memory as a SIZE_T
    if (nivelD3D) pc.dx = "DX " + std::to_string((nivelD3D >> 12) & 0xF) + "." + std::to_string((nivelD3D >> 8) & 0xF);
    else if (const std::string ddi = DupaCheie(dx, "DDI Version:"); !ddi.empty()) pc.dx = "DX " + ddi;
    if (rand && rand->count("DriverVersion")) pc.driver = rand->at("DriverVersion");
    if (pc.driver.empty()) pc.driver = DupaCheie(dx, "Driver Version:", "Card name:");
    DEVMODEW d{};
    d.dmSize = sizeof d;
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d))
        pc.ecran = std::to_string(d.dmPelsWidth) + "x" + std::to_string(d.dmPelsHeight) + " " + std::to_string(d.dmDisplayFrequency) + " Hz";
    return pc;
}

DxDiag CitesteDxDiag(const std::string& text, const std::string& placa) {
    DxDiag r;
    const std::string v = DupaCheie(text, "DirectX Version:");  // "DirectX 12"
    if (const std::size_t p = v.find_first_of("0123456789"); p != std::string::npos) r.versiune = std::atoi(v.c_str() + p);
    // the part about that card: from its name to the next card's (or the end)
    constexpr const char* kCard = "Card name:";
    for (std::size_t p = text.find(kCard); p != std::string::npos; p = text.find(kCard, p + 1)) {
        const std::string parte = text.substr(p, text.find(kCard, p + 1) - p);
        if (!LaFel(UnSpatiu(DupaCheie(parte, kCard)), UnSpatiu(placa))) continue;
        r.ddi = std::atoi(DupaCheie(parte, "DDI Version:").c_str());
        int a = 0, b = 0;
        if (sscanf_s(DupaCheie(parte, "Feature Levels:").c_str(), "%d_%d", &a, &b) == 2) r.nivel = a << 12 | b << 8;
        break;
    }
    return r;
}

bool AcelasiDirectX(const gfx::DirectX& fisa, const DxDiag& dx) {
    if (dx.versiune && fisa.versiune > dx.versiune) return false;
    if (dx.versiune && dx.ddi && fisa.versiune != std::max(std::min(dx.versiune, dx.ddi), 11)) return false;  // an old driver ("10.1") still answers to DirectX 11
    return !dx.nivel || fisa.nivel == dx.nivel;
}

std::string Pc::Linie() const {
    std::string s = "PC: " + (cpu.empty() ? std::string("procesor necunoscut") : cpu);
    if (!ghz.empty()) s += " " + ghz;
    if (!nuclee.empty()) s += ", " + nuclee + " nuclee";
    if (!memorie.empty()) s += " | " + memorie;
    s += " | " + (placa.empty() ? std::string("placa video necunoscuta") : placa);
    if (!vram.empty()) s += ", " + vram + (proces32 ? " (proces pe 32 de biti: poate fi mai mica decat valoarea reala)" : "");
    if (!dx.empty()) s += ", " + dx;
    if (!driver.empty()) s += ", driver " + driver;
    if (!ecran.empty()) s += " | " + ecran;
    if (!windows.empty()) s += " | " + windows;
    return s;
}

std::string Pc::Amprenta() const {
    const std::string s = cpu + "|" + placa + "|" + driver + "|" + memorie + "|" + ecran;
    return sha256::Hex(sha256::Calculeaza(s.data(), s.size())).substr(0, 12);
}

std::string Pc::Schimbat(const Pc& v) const {
    std::string r;
    const struct {
        const char* nume;
        const std::string *nou, *vechi;
    } parti[] = {{"procesor", &cpu, &v.cpu}, {"placa video", &placa, &v.placa}, {"driver", &driver, &v.driver},
                 {"memorie", &memorie, &v.memorie}, {"ecran", &ecran, &v.ecran}};
    for (const auto& p : parti)
        if (*p.nou != *p.vechi) r += std::string(r.empty() ? "" : "; ") + p.nume + ": " + *p.vechi + " -> " + *p.nou;
    return r;
}

std::string InJson(const Rulare& r) {
    Valoare pc = Valoare::Obiect();
    const std::pair<const char*, const std::string*> parti[] = {{"cpu", &r.pc.cpu},         {"ghz", &r.pc.ghz},     {"cores", &r.pc.nuclee},
                                                                {"memory", &r.pc.memorie},  {"card", &r.pc.placa},  {"vram", &r.pc.vram},
                                                                {"dx", &r.pc.dx},           {"driver", &r.pc.driver}, {"screen", &r.pc.ecran},
                                                                {"windows", &r.pc.windows}};
    for (const auto& p : parti) pc.Pune(p.first, Valoare::Text(*p.second));
    Valoare perf = Valoare::Obiect();
    for (const auto& [k, v] : r.perf) perf.Pune(k, Valoare::Real(v));
    Valoare jocuri = Valoare::Lista();
    for (const JocIstoric& j : r.jocuri) {
        Valoare x = Valoare::Obiect();
        x.Pune("n", Valoare::Text(j.nume));
        x.Pune("e", Valoare::Text(j.exe));
        x.Pune("b", Valoare::Text(j.insigna));
        x.Pune("s", Valoare::Intreg(static_cast<std::int64_t>(j.marime)));
        x.Pune("t", Valoare::Intreg(static_cast<std::int64_t>(j.data)));
        jocuri.Adauga(std::move(x));
    }
    Valoare v = Valoare::Obiect();
    v.Pune("label", Valoare::Text(r.eticheta));
    v.Pune("date", Valoare::Text(r.data));
    if (!r.exeSha256.empty()) v.Pune("exe_sha256", Valoare::Text(r.exeSha256));
    v.Pune("code", Valoare::Intreg(r.cod));
    v.Pune("fingerprint", Valoare::Text(r.pc.Amprenta()));
    v.Pune("pc", std::move(pc));
    v.Pune("perf", std::move(perf));
    v.Pune("games", std::move(jocuri));
    return json::Scrie(v, false);
}

bool DinJson(const std::string& linie, Rulare& r) {
    Valoare v;
    std::int64_t cod = 0;
    if (!json::Parseaza(linie, v) || !v.EsteObiect() || !v.Text("label", r.eticheta) || !v.Intreg("code", cod)) return false;
    r.cod = static_cast<int>(cod);
    v.Text("date", r.data);
    v.Text("exe_sha256", r.exeSha256);
    if (const Valoare* pc = v.Cauta("pc"); pc && pc->EsteObiect()) {
        pc->Text("cpu", r.pc.cpu);
        pc->Text("ghz", r.pc.ghz);
        pc->Text("cores", r.pc.nuclee);
        pc->Text("memory", r.pc.memorie);
        pc->Text("card", r.pc.placa);
        pc->Text("vram", r.pc.vram);
        pc->Text("dx", r.pc.dx);
        pc->Text("driver", r.pc.driver);
        pc->Text("screen", r.pc.ecran);
        pc->Text("windows", r.pc.windows);
    }
    if (const Valoare* p = v.Cauta("perf"); p && p->EsteObiect())
        for (std::size_t i = 0; i < p->Marime(); ++i)
            if (p->ValoareLa(i).EsteNumar()) r.perf[p->Cheie(i)] = p->ValoareLa(i).CaReal();
    if (const Valoare* j = v.Cauta("games"); j && j->EsteLista())
        for (std::size_t i = 0; i < j->Marime(); ++i) {
            const Valoare& x = (*j)[i];
            JocIstoric g;
            std::int64_t s = 0, t = 0;
            if (!x.Text("e", g.exe)) continue;
            x.Text("n", g.nume);
            x.Text("b", g.insigna);
            if (x.Intreg("s", s)) g.marime = static_cast<std::uint64_t>(s);
            if (x.Intreg("t", t)) g.data = static_cast<std::uint64_t>(t);
            r.jocuri.push_back(std::move(g));
        }
    return true;
}

std::vector<Rulare> CitesteIstoric(const std::wstring& fisier, bool* necitit) {
    std::vector<Rulare> r;
    std::vector<std::uint8_t> b;
    std::string deCe;
    const bool citit = fs::CitesteFisier(fisier, b, 64u << 20, &deCe);  // once: what is said of it is about what was read
    if (necitit) *necitit = !citit && GetFileAttributesW(fisier.c_str()) != INVALID_FILE_ATTRIBUTES;
    const std::string text(b.begin(), b.end());
    std::size_t p = 0;
    while (p < text.size()) {
        const std::size_t e = text.find('\n', p);
        const std::string l = Taie(text.substr(p, e == std::string::npos ? std::string::npos : e - p));
        Rulare x;
        if (!l.empty() && DinJson(l, x)) r.push_back(std::move(x));
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return r;
}

Text Baza(const Rulare* r, const std::string& eticheta, const std::string& sha) {
    if (!r) return {};
    const std::string s = r->exeSha256.substr(0, 8);
    const Text exe{s.empty() ? " (exe unknown)" : " (exe " + s + ")", s.empty() ? " (exe necunoscut)" : " (exe " + s + ")"};
    if (r->eticheta == eticheta && !s.empty() && r->exeSha256 != sha)
        return Text{"another build with the same label", "un alt build cu aceeași etichetă"} + exe;
    return Text{r->eticheta, r->eticheta} + exe;
}

Cerute Judeca(const std::vector<Ceruta>& cerute) {
    Cerute r;
    for (const Ceruta& c : cerute) {
        ++r.total;
        const Text ce{" (" + c.ce + ")", " (" + c.ce + ")"};
        if (!c.exista) r.rele.push_back(Text{c.test + ": not in this build", c.test + ": nu există în acest build"} + ce);
        else if (!c.ok) r.rele.push_back(Text{c.test + ": failed", c.test + ": picat"} + ce);
        else if (!c.sarita) ++r.bune;
        else {
            r.sarite.push_back(Text{c.test + ": ", c.test + ": "} + c.motiv);
            if (!c.obligatorie) continue;
            r.rele.push_back(Text{c.test + ": skipped, but obligatory: ", c.test + ": sărit, dar obligatoriu: "} + c.motiv);
            if (!c.dacaSarita.empty() && std::find(r.deFacut.begin(), r.deFacut.end(), c.dacaSarita) == r.deFacut.end()) r.deFacut.push_back(c.dacaSarita);
        }
    }
    return r;
}

Text Cerute::Detaliu() const {
    const std::string n = std::to_string(bune), t = std::to_string(total);
    Text d{"this update's own checks passed: " + n + " of " + t, "verificări ale acestui update trecute: " + n + " din " + t};
    if (!sarite.empty()) d += Text{", skipped: " + std::to_string(sarite.size()), ", sărite: " + std::to_string(sarite.size())};
    for (const Text& x : rele) d += Text{" · ", " · "} + x;
    for (const Text& x : sarite) d += Text{" · skipped: ", " · sărit: "} + x;
    return d;
}

std::string DeCe(const std::vector<Picata>& rele, bool deFacut) {
    const Picata* p = nullptr;  // the first one the list has words for, else the first of the others; "expect.auto" only says again what they say
    std::size_t altele = 0;
    for (const Picata& x : rele) {
        if (x.nume == "expect.auto") continue;
        ++altele;
        if (!p || (p->ce.empty() && !x.ce.empty())) p = &x;
    }
    std::string s = "NU. De ce: ";
    if (!p) return s + (deFacut ? "ceva cerut nu s-a putut verifica pe acest PC. Ce faci: scrie mai jos, la DE FACUT." : "ceva cerut nu s-a putut verifica pe acest PC. Ce anume, mai jos.");
    if (!p->ce.empty()) s += "nu a trecut verificarea „" + p->ce + "”.";
    if (!p->ro.empty()) s += (p->ce.empty() ? "" : " Ce a ieșit: ") + p->ro + ".";
    if (p->ce.empty() && p->ro.empty()) s += "o verificare a launcherului nu a trecut. Care, mai jos.";
    if (altele > 1) s += altele == 2 ? " Mai este una, mai jos." : " Mai sunt " + std::to_string(altele - 1) + ", mai jos.";
    return s;
}

std::string Ascii(const std::string& utf8) {
    // not json::Utf16: that one refuses the whole text over one broken character, and a line of the summary must never vanish
    // (a broken character becomes U+FFFD here, then '?')
    std::wstring w;
    if (!utf8.empty() && utf8.size() < (1u << 30)) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (n > 0) {
            w.resize(static_cast<std::size_t>(n));
            MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), n);
        }
    }
    std::wstring d(w.size() * 4 + 4, L'\0');
    const int n = w.empty() ? 0 : FoldStringW(MAP_COMPOSITE, w.c_str(), static_cast<int>(w.size()), d.data(), static_cast<int>(d.size()));
    if (n > 0) d.resize(static_cast<std::size_t>(n));
    else d = w;
    std::string r;
    for (const wchar_t c : d) {
        if (c >= 0x300 && c <= 0x36F) continue;  // the marks FoldString separated from their letters
        if (c >= 0x20 && c < 0x7F) r += static_cast<char>(c);
        else if (c == L'\t') r += ' ';
        else if (c == 0x00B7 || c == 0x2013 || c == 0x2014 || c == 0x2022) r += '-';  // · – — •
        else if (c == 0x2192) r += "->";
        else if (c == 0x201C || c == 0x201D || c == 0x201E) r += '"';  // “ ” „
        else if (c == 0x2026) r += "...";
        else r += '?';
    }
    return r;
}

}  // namespace win7

// --dummy-game N
namespace {

LRESULT CALLBACK ProcJocFals(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default: return DefWindowProcW(h, m, w, l);
    }
}

}  // namespace

int RuleazaJocFals(int secunde) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.lpfnWndProc = &ProcJocFals;
    c.hInstance = GetModuleHandleW(nullptr);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    c.lpszClassName = L"AeroGameLauncher.JocFals";
    if (!RegisterClassExW(&c)) return 2;
    const HWND h = CreateWindowExW(0, c.lpszClassName, L"Aero Game Launcher - selftest game", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                   CW_USEDEFAULT, 640, 360, nullptr, nullptr, c.hInstance, nullptr);
    if (!h) return 2;
    ShowWindow(h, SW_SHOWNORMAL);
    SetTimer(h, 1, static_cast<UINT>(secunde) * 1000u, nullptr);
    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return 0;
}

}  // namespace aero::launcher
