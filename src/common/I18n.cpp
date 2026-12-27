// Aero Game Launcher - the interface languages. See I18n.h; the texts are in I18nTexte.inc.
#include "I18n.h"

#include <windows.h>

#include <atomic>
#include <iterator>
#include <utility>
#include <vector>

#include "Json.h"

namespace aero::i18n {
namespace {

struct Rand {
    const char* cheie;
    const wchar_t* en;
    const wchar_t* ro;
};

constexpr Rand kTexte[] = {
#define X(id, cheie, en, ro) {cheie, en, ro},
#include "I18nTexte.inc"
#undef X
};
static_assert(std::size(kTexte) == static_cast<std::size_t>(Text::Numar_), "one row per text");

std::atomic<std::uint8_t> g_limba{static_cast<std::uint8_t>(Limba::En)};

const Rand& R(Text t) noexcept {
    const auto i = static_cast<std::size_t>(t);
    return kTexte[i < std::size(kTexte) ? i : 0];
}

char Mic(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// "{name}" or "{name, plural, one {...} other {...}}"
struct Bloc {
    std::wstring_view nume;
    std::vector<std::pair<std::wstring_view, std::wstring_view>> forme;  // empty = a plain placeholder
    std::size_t sfarsit = 0;                                             // the first character after it
};

std::wstring_view FaraSpatii(std::wstring_view s) {
    while (!s.empty() && s.front() == L' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == L' ') s.remove_suffix(1);
    return s;
}

// where the '{' at `i` is closed; npos = nowhere
std::size_t Pereche(std::wstring_view s, std::size_t i) {
    int adancime = 0;
    for (; i < s.size(); ++i) {
        if (s[i] == L'{') ++adancime;
        if (s[i] == L'}' && --adancime == 0) return i;
    }
    return std::wstring_view::npos;
}

// the block whose '{' is at `i`; false = not well formed
bool CitesteBloc(std::wstring_view s, std::size_t i, Bloc& b) {
    const std::size_t j = Pereche(s, i);
    if (j == std::wstring_view::npos) return false;
    b = {};
    b.sfarsit = j + 1;
    std::wstring_view x = s.substr(i + 1, j - i - 1);
    const std::size_t v = x.find(L',');
    if (v == std::wstring_view::npos) {
        b.nume = x;
        return !x.empty() && x.find(L'{') == std::wstring_view::npos;
    }
    b.nume = FaraSpatii(x.substr(0, v));
    x.remove_prefix(v + 1);
    const std::size_t w = x.find(L',');
    if (b.nume.empty() || w == std::wstring_view::npos || FaraSpatii(x.substr(0, w)) != L"plural") return false;
    bool altele = false;
    for (x = FaraSpatii(x.substr(w + 1)); !x.empty(); x = FaraSpatii(x)) {
        const std::size_t a = x.find(L'{');
        if (a == std::wstring_view::npos) return false;
        const std::size_t z = Pereche(x, a);
        const std::wstring_view forma = FaraSpatii(x.substr(0, a));
        if (forma.empty() || z == std::wstring_view::npos) return false;
        const std::wstring_view text = x.substr(a + 1, z - a - 1);
        if (text.find(L'{') != std::wstring_view::npos) return false;  // a value inside a form: not needed, so not supported
        for (const auto& f : b.forme)
            if (f.first == forma) return false;
        b.forme.emplace_back(forma, text);
        altele = altele || forma == L"other";
        x.remove_prefix(z + 1);
    }
    return altele;  // ICU's rule: "other" is always there
}

bool Intreg(std::wstring_view s, std::uint64_t& n) {
    if (s.empty() || s.size() > 18) return false;
    n = 0;
    for (const wchar_t c : s) {
        if (c < L'0' || c > L'9') return false;
        n = n * 10 + static_cast<std::uint64_t>(c - L'0');
    }
    return true;
}

}  // namespace

const char* Cod(Limba l) noexcept { return l == Limba::Ro ? "ro" : "en"; }
const wchar_t* NumeNativ(Limba l) noexcept { return l == Limba::Ro ? L"Română" : L"English"; }

bool DinCod(std::string_view cod, Limba& out) noexcept {
    if (cod.size() < 2 || (cod.size() > 2 && cod[2] != '-' && cod[2] != '_')) return false;
    const char a = Mic(cod[0]), b = Mic(cod[1]);
    if (a == 'e' && b == 'n') {
        out = Limba::En;
        return true;
    }
    if (a == 'r' && b == 'o') {
        out = Limba::Ro;
        return true;
    }
    return false;
}

Limba DinLangId(std::uint16_t langId) noexcept { return PRIMARYLANGID(langId) == LANG_ROMANIAN ? Limba::Ro : Limba::En; }
Limba DinSistem() noexcept { return DinLangId(GetUserDefaultUILanguage()); }

void Seteaza(Limba l) noexcept { g_limba = static_cast<std::uint8_t>(l == Limba::Ro ? Limba::Ro : Limba::En); }
Limba Curenta() noexcept { return static_cast<Limba>(g_limba.load()); }

const char* Cheie(Text t) noexcept { return R(t).cheie; }
const wchar_t* T(Text t, Limba l) noexcept { return l == Limba::Ro ? R(t).ro : R(t).en; }
const wchar_t* T(Text t) noexcept { return T(t, Curenta()); }

std::vector<std::wstring_view> FormePlural(Limba l) {
    if (l == Limba::Ro) return {L"one", L"few", L"other"};
    return {L"one", L"other"};
}

std::wstring_view FormaPlural(std::uint64_t n, Limba l) noexcept {
    if (n == 1) return L"one";
    if (l == Limba::Ro && (n == 0 || (n % 100 >= 1 && n % 100 <= 19))) return L"few";
    return L"other";
}

std::wstring Formateaza(std::wstring_view s, Limba l, Valori valori) {
    std::wstring out;
    out.reserve(s.size() + 32);
    Bloc b;
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] == L'{' && CitesteBloc(s, i, b)) {
            const std::pair<std::wstring_view, std::wstring_view>* gasit = nullptr;
            for (const auto& v : valori)
                if (v.first == b.nume) gasit = &v;
            std::uint64_t n = 0;
            if (gasit && b.forme.empty()) {  // the value is copied as it is: a "{x}" inside a value is never expanded
                out += gasit->second;
                i = b.sfarsit;
                continue;
            }
            if (gasit && Intreg(gasit->second, n)) {
                const std::wstring_view forma = FormaPlural(n, l);
                std::wstring_view text;
                for (const auto& f : b.forme)
                    if (f.first == L"other") text = f.second;
                for (const auto& f : b.forme)
                    if (f.first == forma) text = f.second;
                for (const wchar_t c : text) {
                    if (c == L'#') out += gasit->second;
                    else out += c;
                }
                i = b.sfarsit;
                continue;
            }
            out += s.substr(i, b.sfarsit - i);  // nothing to put there: the whole block stays, its forms are not placeholders
            i = b.sfarsit;
            continue;
        }
        out += s[i++];
    }
    return out;
}

bool Analizeaza(std::wstring_view s, std::vector<LocInText>& locuri) {
    locuri.clear();
    Bloc b;
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] == L'}') return false;
        if (s[i] != L'{') {
            ++i;
            continue;
        }
        if (!CitesteBloc(s, i, b)) return false;
        LocInText x{std::wstring(b.nume), {}};
        for (const auto& f : b.forme) x.forme.emplace_back(f.first);
        locuri.push_back(std::move(x));
        i = b.sfarsit;
    }
    return true;
}

std::wstring F(Text t, Limba l, Valori valori) { return Formateaza(T(t, l), l, valori); }
std::wstring F(Text t, Valori valori) { return F(t, Curenta(), valori); }

std::wstring TextWindows(unsigned long eroare) {
    // Windows' own words for these leave a "%1" where the program's name goes, and tell nobody that a 16-bit game does not run on a 64-bit Windows
    // (https://learn.microsoft.com/windows/win32/debug/system-error-codes--0-499-)
    switch (eroare) {
        case ERROR_CHILD_NOT_COMPLETE:
        case ERROR_INVALID_EXE_SIGNATURE:
        case ERROR_EXE_MARKED_INVALID:
        case ERROR_BAD_EXE_FORMAT:
        case ERROR_EXE_MACHINE_TYPE_MISMATCH: return T(Text::WhyNotThisWindows);
        default: break;
    }
    wchar_t* b = nullptr;
    const DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                                   eroare, 0, reinterpret_cast<LPWSTR>(&b), 0, nullptr);
    std::wstring s = n && b ? std::wstring(b, n) : L"error " + std::to_wstring(eroare);
    if (b) LocalFree(b);
    for (std::size_t p = s.find(L'%'); p != std::wstring::npos; p = s.find(L'%', p + 1))
        if (p + 1 < s.size() && s[p + 1] >= L'1' && s[p + 1] <= L'9') return L"error " + std::to_wstring(eroare);  // any other one with a hole in it
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L' ' || s.back() == L'.')) s.pop_back();
    return s;
}

std::wstring DeCe(std::string_view tehnic) {
    if (tehnic.find("path too long") != std::string_view::npos) return T(Text::WhyPathTooLong);
    if (tehnic.find("an update is still being installed there") != std::string_view::npos) return T(Text::UpdateInProgress);  // update/Instalator.cpp
    constexpr std::string_view kCod = "(error ";
    std::size_t p = tehnic.rfind(kCod);
    unsigned long cod = 0;
    bool este = false;
    for (p = p == std::string_view::npos ? tehnic.size() : p + kCod.size(); p < tehnic.size() && tehnic[p] >= '0' && tehnic[p] <= '9' && cod < 100000000; ++p) {
        cod = cod * 10 + static_cast<unsigned long>(tehnic[p] - '0');
        este = true;
    }
    if (!este) return json::Utf16(tehnic);
    switch (cod) {
        case ERROR_DISK_FULL:
        case ERROR_HANDLE_DISK_FULL: return T(Text::WhyDiskFull);
        case ERROR_SHARING_VIOLATION:
        case ERROR_LOCK_VIOLATION: return T(Text::WhyInUse);
        case ERROR_ACCESS_DENIED:
        case ERROR_WRITE_PROTECT: return T(Text::WhyNotAllowed);
        default: return TextWindows(cod);
    }
}

}  // namespace aero::i18n
