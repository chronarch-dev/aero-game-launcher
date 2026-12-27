// Aero Game Launcher - see Argumente.h.
#include "app/Argumente.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <iterator>

#include "app/DirectXAparte.h"
#include "app/Scenarii.h"
#include "app/Setari.h"
#include "common/I18n.h"
#include "common/Json.h"

namespace aero::app {
namespace {

// "--lang ro", "--lang en-US": a language the launcher has; nothing else (without this check, "--lang zz" ran in English and said "OK")
bool LimbaBuna(const std::wstring& v) {
    if (v.empty() || v.size() > 16) return false;
    std::string cod;
    for (const wchar_t c : v) {
        if (c < 0x21 || c > 0x7E) return false;
        cod += static_cast<char>(c);
    }
    i18n::Limba l{};
    return i18n::DinCod(cod, l);
}

bool GrupBun(const std::wstring& v) {
    for (const wchar_t* g : kGrupuriSelftest)
        if (v == g) return true;
    return false;
}

template <class Lista>
bool UnaDin(const std::wstring& v, const Lista& lista) {
    return std::find(std::begin(lista), std::end(lista), v) != std::end(lista);
}
template <class Lista>
std::wstring Insirate(const Lista& lista) {
    std::wstring s;
    for (const std::wstring& x : lista) s += (s.empty() ? L"" : L", ") + x;
    return s;
}

bool Numar(const std::wstring& s, int minim, int maxim, int& out) {
    if (s.empty() || s.size() > 6) return false;
    int v = 0;
    for (wchar_t c : s) {
        if (c < L'0' || c > L'9') return false;
        v = v * 10 + (c - L'0');
    }
    if (v < minim || v > maxim) return false;
    out = v;
    return true;
}

}  // namespace

bool Citeste(const std::vector<std::wstring>& args, Argumente& out, std::wstring* eroare) {
    using i18n::F;
    using i18n::T;
    using i18n::Text;
    out = Argumente{};
    // the message box shows these as they are: in the current language (main sets the Windows display language first)
    auto rau = [&](const std::wstring& m) {
        if (eroare) *eroare = m;
        return false;
    };
    std::vector<std::wstring> puse;  // the options that were given
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::wstring& a = args[i];
        if (a.rfind(L"--", 0) == 0) puse.push_back(a);
        // an option with a value: the next argument, which must exist and must not be another option
        auto valoare = [&](std::wstring& v) {
            if (i + 1 >= args.size() || args[i + 1].empty() || args[i + 1].rfind(L"--", 0) == 0) return false;
            v = args[++i];
            return true;
        };
        if (a == L"--portable") {
            out.portabil = true;
        } else if (a == L"--selftest") {
            out.selftest = out.portabil = true;
        } else if (a == L"--after-update") {
            out.dupaUpdate = true;
        } else if (a == L"--scan-real") {
            out.scanReal = true;
        } else if (a == L"--perf") {
            out.perf = true;
        } else if (a == L"--games") {
            out.jocuri = true;
        } else if (a == L"--requirements") {
            out.cerinte = true;
        } else if (a == L"--only-check") {
            out.doarVerifica = true;
        } else if (a == L"--offscreen") {
            out.inAfaraEcranului = true;
        } else if (a == L"--window-probe") {
            out.probaFereastra = true;
        } else if (a == L"--report" || a == L"--shots" || a == L"--library" || a == L"--only" || a == L"--lang" || a == L"--expect" ||
                   a == L"--sysinfo" || a == L"--history" || a == L"--result" || a == L"--summary" || a == L"--update-feed" || a == L"--role" ||
                   a == L"--level" || a == L"--scenario") {
            std::wstring v;
            if (!valoare(v)) return rau(F(Text::ArgsNeedsValue, {{L"option", a}}));
            std::wstring* tinta = a == L"--report"    ? &out.raport
                                  : a == L"--shots"   ? &out.capturi
                                  : a == L"--library" ? &out.biblioteca
                                  : a == L"--only"    ? &out.doar
                                  : a == L"--lang"    ? &out.limba
                                  : a == L"--expect"  ? &out.asteptat
                                  : a == L"--sysinfo" ? &out.sysinfo
                                  : a == L"--history" ? &out.istoric
                                  : a == L"--result"  ? &out.rezultat
                                  : a == L"--summary" ? &out.rezumat
                                  : a == L"--role"    ? &out.rol
                                  : a == L"--level"   ? &out.nivel
                                  : a == L"--scenario" ? &out.scenariu
                                                      : &out.updateFeed;
            if (!tinta->empty()) return rau(F(Text::ArgsTwice, {{L"option", a}}));
            *tinta = v;
        } else if (a == L"--dpi") {
            std::wstring v;
            if (!valoare(v) || !Numar(v, 100, 200, out.dpi) || (out.dpi != 100 && out.dpi != 125 && out.dpi != 150 && out.dpi != 200))
                return rau(T(Text::ArgsDpi));
        } else if (a == L"--dummy-game") {
            std::wstring v;
            if (!valoare(v) || !Numar(v, 1, 3600, out.jocFalsSec)) return rau(T(Text::ArgsDummyGame));
        } else if (a == kDirectX) {
            std::wstring v;
            std::uint64_t placa = 0;
            if (!valoare(v) || !PlacaDinText(v, placa)) return rau(F(Text::ArgsNeedsValue, {{L"option", a}}));
            out.directx = placa;
        } else if (a.rfind(L"-", 0) == 0) {
            return rau(F(Text::ArgsUnknown, {{L"option", a}}));
        } else {
            if (!out.fisier.empty()) return rau(T(Text::ArgsOneFile));
            out.fisier = a;
        }
    }
    if (out.directx && args.size() != 2) return rau(F(Text::ArgsNotWith, {{L"option", args[0] == kDirectX ? args[2] : args[0]}, {L"other", kDirectX}}));
    const auto DoarCu = [&](const std::wstring& ce, const std::wstring& cu) { return rau(F(Text::ArgsOnlyWith, {{L"option", ce}, {L"other", cu}})); };
    // the requirements tool, and the launcher it starts: each with its own options and no others, in a portable copy that says so itself
    const std::wstring cerinte = L"--requirements", scenariu = L"--scenario";
    const std::vector<std::wstring> aleCerintelor{cerinte, L"--portable", L"--role", L"--report", L"--level", L"--only-check"},
        aleScenariului{scenariu, L"--portable", L"--level", L"--offscreen", L"--window-probe"};
    for (const auto* ale : {&aleCerintelor, &aleScenariului}) {
        const std::wstring& unealta = ale->front();
        if (!UnaDin(unealta, puse)) continue;
        if (!UnaDin(L"--portable", puse)) return DoarCu(unealta, L"--portable");
        for (const std::wstring& x : puse)
            if (!UnaDin(x, *ale)) return rau(F(Text::ArgsNotWith, {{L"option", x}, {L"other", unealta}}));
        if (!out.fisier.empty()) return rau(F(Text::ArgsNotWith, {{L"option", out.fisier}, {L"other", unealta}}));
    }
    if (out.cerinte && out.rol.empty()) return DoarCu(cerinte, L"--role");
    if (!out.scenariu.empty() && out.nivel.empty()) return DoarCu(scenariu, L"--level");
    if (!out.cerinte && (!out.rol.empty() || out.doarVerifica)) return DoarCu(out.doarVerifica ? L"--only-check" : L"--role", cerinte);
    if (out.scenariu.empty() && out.inAfaraEcranului) return DoarCu(L"--offscreen", scenariu);
    if (out.scenariu.empty() && out.probaFereastra) return DoarCu(L"--window-probe", scenariu);
    if (out.inAfaraEcranului && out.probaFereastra) return rau(F(Text::ArgsNotWith, {{L"option", L"--window-probe"}, {L"other", L"--offscreen"}}));
    if (!out.cerinte && out.scenariu.empty() && !out.nivel.empty()) return DoarCu(L"--level", cerinte);
    const auto UnaDintre = [&](const wchar_t* ce, const std::wstring& lista) { return rau(F(Text::ArgsOneOf, {{L"option", ce}, {L"list", lista}})); };
    if (!out.rol.empty() && !UnaDin(out.rol, kRoluri)) return UnaDintre(L"--role", Insirate(kRoluri));
    std::vector<std::wstring> scenarii;
    for (const Scenariu& x : kScenarii) scenarii.push_back(x.nume);
    if (!out.scenariu.empty() && !UnaDin(out.scenariu, scenarii)) return UnaDintre(scenariu.c_str(), Insirate(scenarii));
    if (!out.nivel.empty()) {
        std::vector<std::wstring> niveluri;
        for (const NumeMod& x : NiveluriGrafice()) niveluri.push_back(json::Utf16(x.cod));
        if (!UnaDin(out.nivel, niveluri)) return UnaDintre(L"--level", Insirate(niveluri));
    }
    // the selftest's options mean nothing without --selftest: refused, so a half-typed command does not start the launcher
    if (!out.selftest && (out.perf || out.jocuri || (!out.raport.empty() && !out.cerinte) || !out.capturi.empty() || !out.doar.empty() ||
                          !out.asteptat.empty() || !out.sysinfo.empty() || !out.istoric.empty() || !out.rezultat.empty() ||
                          !out.rezumat.empty() || out.dpi != 0))
        return rau(T(Text::ArgsSelftestOnly));
    // the same interface on every PC, whatever its monitor's scale
    if (!out.scenariu.empty()) out.dpi = (out.inAfaraEcranului ? k4K : out.probaFereastra ? kProba : kFullHd).dpi;
    if (out.selftest && !out.fisier.empty()) return rau(T(Text::ArgsSelftestNoFile));
    if (!out.limba.empty() && !LimbaBuna(out.limba)) {
        std::wstring lista;
        for (const i18n::Limba l : i18n::kLimbi) {
            if (!lista.empty()) lista += L", ";
            for (const char* c = i18n::Cod(l); *c; ++c) lista += static_cast<wchar_t>(*c);
        }
        return rau(F(Text::ArgsLang, {{L"list", lista}}));
    }
    if (!out.doar.empty() && !GrupBun(out.doar)) {
        std::wstring lista;
        for (const wchar_t* g : kGrupuriSelftest) lista += (lista.empty() ? L"" : L", ") + std::wstring(g);
        return rau(F(Text::ArgsOnly, {{L"list", lista}}));
    }
    return true;
}

std::vector<std::wstring> ArgumenteProces() {
    std::vector<std::wstring> v;
    int n = 0;
    LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!a) return v;
    for (int i = 1; i < n; ++i) v.emplace_back(a[i]);
    LocalFree(a);
    return v;
}

}  // namespace aero::app
