// Aero Game Launcher - JSON. See Json.h.
#include "Json.h"

#include <windows.h>

#include <charconv>
#include <cmath>
#include <limits>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace aero::json {

// ---- Valoare ----

Valoare Valoare::Bool(bool b) {
    Valoare v;
    v.tip_ = Tip::Bool;
    v.bool_ = b;
    return v;
}
Valoare Valoare::Intreg(std::int64_t n) {
    Valoare v;
    v.tip_ = Tip::Numar;
    v.intreg_ = true;
    v.int_ = n;
    v.real_ = static_cast<double>(n);
    return v;
}
Valoare Valoare::Real(double d) {
    Valoare v;
    v.tip_ = Tip::Numar;
    v.real_ = d;
    return v;
}
Valoare Valoare::Text(std::string utf8) {
    Valoare v;
    v.tip_ = Tip::Text;
    v.text_ = std::move(utf8);
    return v;
}
Valoare Valoare::Lista() {
    Valoare v;
    v.tip_ = Tip::Lista;
    return v;
}
Valoare Valoare::Obiect() {
    Valoare v;
    v.tip_ = Tip::Obiect;
    return v;
}

bool Valoare::CaIntreg(std::int64_t& out) const noexcept {
    if (tip_ != Tip::Numar || !intreg_) return false;
    out = int_;
    return true;
}

const Valoare& Valoare::operator[](std::size_t i) const noexcept {
    static const Valoare kNul;
    return (tip_ == Tip::Lista && i < elemente_.size()) ? elemente_[i] : kNul;
}

void Valoare::Adauga(Valoare v) {
    if (tip_ == Tip::Nul) tip_ = Tip::Lista;
    if (tip_ == Tip::Lista) elemente_.push_back(std::move(v));
}

const Valoare* Valoare::Cauta(std::string_view cheie) const noexcept {
    if (tip_ != Tip::Obiect) return nullptr;
    for (std::size_t i = 0; i < chei_.size(); ++i)
        if (chei_[i] == cheie) return &elemente_[i];
    return nullptr;
}

const std::string& Valoare::Cheie(std::size_t i) const noexcept {
    static const std::string kGol;
    return (tip_ == Tip::Obiect && i < chei_.size()) ? chei_[i] : kGol;
}

const Valoare& Valoare::ValoareLa(std::size_t i) const noexcept {
    static const Valoare kNul;
    return (tip_ == Tip::Obiect && i < elemente_.size()) ? elemente_[i] : kNul;
}

void Valoare::Pune(std::string cheie, Valoare v) {
    if (tip_ == Tip::Nul) tip_ = Tip::Obiect;
    if (tip_ != Tip::Obiect) return;
    for (std::size_t i = 0; i < chei_.size(); ++i) {
        if (chei_[i] == cheie) {
            elemente_[i] = std::move(v);
            return;
        }
    }
    chei_.push_back(std::move(cheie));
    elemente_.push_back(std::move(v));
}

void Valoare::PuneNoua(std::string cheie, Valoare v) {
    if (tip_ != Tip::Obiect) return;
    chei_.push_back(std::move(cheie));
    elemente_.push_back(std::move(v));
}

bool Valoare::Text(std::string_view cheie, std::string& out) const {
    const Valoare* v = Cauta(cheie);
    if (v == nullptr || !v->EsteText()) return false;
    out = v->CaText();
    return true;
}

bool Valoare::Intreg(std::string_view cheie, std::int64_t& out) const noexcept {
    const Valoare* v = Cauta(cheie);
    return v != nullptr && v->CaIntreg(out);
}

// ---- the parser ----
namespace {

constexpr int kAdancimeMaxima = 64;

void PuneUtf8(std::string& s, std::uint32_t cp) {
    if (cp < 0x80) {
        s += static_cast<char>(cp);
    } else if (cp < 0x800) {
        s += static_cast<char>(0xC0 | (cp >> 6));
        s += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        s += static_cast<char>(0xE0 | (cp >> 12));
        s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        s += static_cast<char>(0xF0 | (cp >> 18));
        s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

class Parser {
public:
    explicit Parser(std::string_view s) : s_(s) {}

    bool Document(Valoare& out) {
        if (s_.size() >= 3 && static_cast<unsigned char>(s_[0]) == 0xEF && static_cast<unsigned char>(s_[1]) == 0xBB &&
            static_cast<unsigned char>(s_[2]) == 0xBF)
            i_ = 3;
        Spatii();
        if (!Element(out, 0)) return false;
        Spatii();
        if (i_ != s_.size()) return Esec("unexpected data after the JSON value");
        return true;
    }

    const std::string& Eroare() const { return eroare_; }
    std::size_t Pozitie() const { return i_; }

private:
    bool Esec(const char* m) {
        if (eroare_.empty()) eroare_ = m;
        return false;
    }
    bool Gata() const { return i_ >= s_.size(); }
    char C() const { return s_[i_]; }
    void Spatii() {
        while (!Gata() && (C() == ' ' || C() == '\t' || C() == '\n' || C() == '\r')) ++i_;
    }

    bool Element(Valoare& v, int adancime) {
        if (Gata()) return Esec("unexpected end");
        // a list or an object opened at depth d is level d + 1: at most kAdancimeMaxima levels
        if ((C() == '{' || C() == '[') && adancime >= kAdancimeMaxima) return Esec("nested too deep");
        switch (C()) {
            case '{': return Obiect(v, adancime);
            case '[': return Lista(v, adancime);
            case '"': {
                std::string t;
                if (!Text(t)) return false;
                v = Valoare::Text(std::move(t));
                return true;
            }
            case 't': return Literal("true", v, Valoare::Bool(true));
            case 'f': return Literal("false", v, Valoare::Bool(false));
            case 'n': return Literal("null", v, Valoare());
            default: return Numar(v);
        }
    }

    bool Literal(const char* lit, Valoare& v, Valoare val) {
        const std::string_view l(lit);
        if (s_.substr(i_, l.size()) != l) return Esec("invalid literal");
        i_ += l.size();
        v = std::move(val);
        return true;
    }

    bool Obiect(Valoare& v, int adancime) {
        ++i_;  // {
        v = Valoare::Obiect();
        Spatii();
        if (!Gata() && C() == '}') {
            ++i_;
            return true;
        }
        std::unordered_set<std::string> stiute;  // past 32 keys they are looked up here: compared one by one, a file of some megabytes would never end
        for (;;) {
            Spatii();
            if (Gata() || C() != '"') return Esec("expected a key");
            std::string cheie;
            if (!Text(cheie)) return false;
            if (v.Marime() >= 32 && stiute.empty())
                for (std::size_t i = 0; i < v.Marime(); ++i) stiute.insert(v.Cheie(i));
            if (stiute.empty() ? v.Cauta(cheie) != nullptr : !stiute.insert(cheie).second) return Esec("duplicate key");
            Spatii();
            if (Gata() || C() != ':') return Esec("expected ':'");
            ++i_;
            Spatii();
            Valoare val;
            if (!Element(val, adancime + 1)) return false;
            v.PuneNoua(std::move(cheie), std::move(val));
            Spatii();
            if (Gata()) return Esec("unexpected end in an object");
            if (C() == ',') {
                ++i_;
                continue;
            }
            if (C() == '}') {
                ++i_;
                return true;
            }
            return Esec("expected ',' or '}'");
        }
    }

    bool Lista(Valoare& v, int adancime) {
        ++i_;  // [
        v = Valoare::Lista();
        Spatii();
        if (!Gata() && C() == ']') {
            ++i_;
            return true;
        }
        for (;;) {
            Spatii();
            Valoare val;
            if (!Element(val, adancime + 1)) return false;
            v.Adauga(std::move(val));
            Spatii();
            if (Gata()) return Esec("unexpected end in a list");
            if (C() == ',') {
                ++i_;
                continue;
            }
            if (C() == ']') {
                ++i_;
                return true;
            }
            return Esec("expected ',' or ']'");
        }
    }

    bool Hex4(std::uint32_t& cp) {
        if (s_.size() - i_ < 4) return Esec("short \\u escape");
        cp = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = s_[i_++];
            cp <<= 4;
            if (c >= '0' && c <= '9') cp |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') cp |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') cp |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return Esec("invalid \\u escape");
        }
        return true;
    }

    // one UTF-8 sequence starting at a byte >= 0x80, validated (no overlong forms, no surrogates, at most U+10FFFF)
    bool Utf8Secventa(std::string& out) {
        const auto b0 = static_cast<unsigned char>(C());
        int n = 0;
        std::uint32_t cp = 0, minim = 0;
        if (b0 >= 0xC2 && b0 <= 0xDF) { n = 1; cp = b0 & 0x1Fu; minim = 0x80; }
        else if (b0 >= 0xE0 && b0 <= 0xEF) { n = 2; cp = b0 & 0x0Fu; minim = 0x800; }
        else if (b0 >= 0xF0 && b0 <= 0xF4) { n = 3; cp = b0 & 0x07u; minim = 0x10000; }
        else return Esec("invalid UTF-8");
        if (s_.size() - i_ < static_cast<std::size_t>(n) + 1) return Esec("invalid UTF-8");
        for (int k = 1; k <= n; ++k) {
            const auto b = static_cast<unsigned char>(s_[i_ + static_cast<std::size_t>(k)]);
            if ((b & 0xC0) != 0x80) return Esec("invalid UTF-8");
            cp = (cp << 6) | (b & 0x3Fu);
        }
        if (cp < minim || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return Esec("invalid UTF-8");
        out.append(s_.substr(i_, static_cast<std::size_t>(n) + 1));
        i_ += static_cast<std::size_t>(n) + 1;
        return true;
    }

    bool Text(std::string& out) {
        ++i_;  // "
        for (;;) {
            if (Gata()) return Esec("unterminated string");
            const auto c = static_cast<unsigned char>(C());
            if (c == '"') {
                ++i_;
                return true;
            }
            if (c < 0x20) return Esec("control character in a string");
            if (c >= 0x80) {
                if (!Utf8Secventa(out)) return false;
                continue;
            }
            if (c != '\\') {
                out += static_cast<char>(c);
                ++i_;
                continue;
            }
            ++i_;
            if (Gata()) return Esec("unterminated escape");
            const char e = C();
            ++i_;
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    std::uint32_t cp = 0;
                    if (!Hex4(cp)) return false;
                    if (cp >= 0xDC00 && cp <= 0xDFFF) return Esec("lone low surrogate");
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        std::uint32_t lo = 0;
                        if (s_.substr(i_, 2) != "\\u") return Esec("lone high surrogate");
                        i_ += 2;
                        if (!Hex4(lo)) return false;
                        if (lo < 0xDC00 || lo > 0xDFFF) return Esec("lone high surrogate");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    // U+0000 is refused: it would cut a path or a name short in the Windows API
                    if (cp == 0) return Esec("\\u0000 in a string");
                    PuneUtf8(out, cp);
                    break;
                }
                default: return Esec("invalid escape");
            }
        }
    }

    bool Numar(Valoare& v) {
        const std::size_t start = i_;
        bool intreg = true;
        if (!Gata() && C() == '-') ++i_;
        if (Gata()) return Esec("invalid number");
        if (C() == '0') {
            ++i_;
        } else if (C() >= '1' && C() <= '9') {
            while (!Gata() && C() >= '0' && C() <= '9') ++i_;
        } else {
            return Esec("invalid value");
        }
        if (!Gata() && C() == '.') {
            intreg = false;
            ++i_;
            if (Gata() || C() < '0' || C() > '9') return Esec("invalid number");
            while (!Gata() && C() >= '0' && C() <= '9') ++i_;
        }
        if (!Gata() && (C() == 'e' || C() == 'E')) {
            intreg = false;
            ++i_;
            if (!Gata() && (C() == '+' || C() == '-')) ++i_;
            if (Gata() || C() < '0' || C() > '9') return Esec("invalid number");
            while (!Gata() && C() >= '0' && C() <= '9') ++i_;
        }
        const char* a = s_.data() + start;
        const char* b = s_.data() + i_;
        if (intreg) {
            std::int64_t n = 0;
            const auto r = std::from_chars(a, b, n);
            if (r.ec == std::errc() && r.ptr == b) {
                v = Valoare::Intreg(n);
                return true;
            }
            // too large for int64: kept as a real number (not an exact integer)
        }
        double d = 0;
        const auto r = std::from_chars(a, b, d);
        if (r.ptr != b || !std::isfinite(d)) return Esec("number out of range");
        v = Valoare::Real(d);
        return true;
    }

    std::string_view s_;
    std::size_t i_ = 0;
    std::string eroare_;
};

void ScrieText(std::string& o, const std::string& t) {
    static const char kCifre[] = "0123456789abcdef";
    o += '"';
    for (const char ch : t) {
        const auto c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            case '\b': o += "\\b"; break;
            case '\f': o += "\\f"; break;
            default:
                if (c < 0x20) {
                    o += "\\u00";
                    o += kCifre[c >> 4];
                    o += kCifre[c & 15];
                } else {
                    o += ch;
                }
        }
    }
    o += '"';
}

void Rand(std::string& o, bool indentat, int nivel) {
    if (!indentat) return;
    o += '\n';
    o.append(static_cast<std::size_t>(nivel) * 2, ' ');
}

void ScrieValoare(std::string& o, const Valoare& v, bool indentat, int nivel) {
    switch (v.tip()) {
        case Valoare::Tip::Nul: o += "null"; break;
        case Valoare::Tip::Bool: o += v.CaBool() ? "true" : "false"; break;
        case Valoare::Tip::Numar: {
            std::int64_t n = 0;
            if (v.CaIntreg(n)) {
                o += std::to_string(n);
            } else if (!std::isfinite(v.CaReal())) {
                o += "null";
            } else {
                char buf[64];
                const auto r = std::to_chars(buf, buf + sizeof buf, v.CaReal());
                o.append(buf, r.ptr);
            }
            break;
        }
        case Valoare::Tip::Text: ScrieText(o, v.CaText()); break;
        case Valoare::Tip::Lista: {
            o += '[';
            for (std::size_t i = 0; i < v.Marime(); ++i) {
                if (i) o += ',';
                Rand(o, indentat, nivel + 1);
                ScrieValoare(o, v[i], indentat, nivel + 1);
            }
            if (v.Marime()) Rand(o, indentat, nivel);
            o += ']';
            break;
        }
        case Valoare::Tip::Obiect: {
            o += '{';
            for (std::size_t i = 0; i < v.Marime(); ++i) {
                if (i) o += ',';
                Rand(o, indentat, nivel + 1);
                ScrieText(o, v.Cheie(i));
                o += indentat ? ": " : ":";
                ScrieValoare(o, v.ValoareLa(i), indentat, nivel + 1);
            }
            if (v.Marime()) Rand(o, indentat, nivel);
            o += '}';
            break;
        }
    }
}

}  // namespace

bool Parseaza(std::string_view text, Valoare& out, std::string* eroare) {
    Parser p(text);
    Valoare v;
    if (!p.Document(v)) {
        if (eroare) *eroare = p.Eroare() + " (at byte " + std::to_string(p.Pozitie()) + ")";
        return false;
    }
    out = std::move(v);
    return true;
}

std::string Scrie(const Valoare& v, bool indentat) {
    std::string o;
    ScrieValoare(o, v, indentat, 0);
    return o;
}

std::wstring Utf16(std::string_view utf8) {
    if (utf8.empty() || utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) return {};
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), w.data(), n);
    return w;
}

std::string Utf8(std::wstring_view utf16) {
    if (utf16.empty() || utf16.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) return {};
    const int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, utf16.data(), static_cast<int>(utf16.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, utf16.data(), static_cast<int>(utf16.size()), s.data(), n, nullptr, nullptr);
    return s;
}

}  // namespace aero::json
