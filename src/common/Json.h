// Aero Game Launcher - JSON (RFC 8259), strict: the update manifest, latest-<channel>.json, settings, selftest reports.
// Parsing refuses what could make two readers disagree: invalid UTF-8, lone surrogates, duplicate keys, trailing data,
// nesting deeper than 64. Numbers keep their exact integer value when they are integers (the manifest's sizes and builds).
// Text is UTF-8 (std::string); Utf8/Utf16 convert for the Windows API.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aero::json {

class Valoare {
public:
    enum class Tip { Nul, Bool, Numar, Text, Lista, Obiect };

    Valoare() = default;  // null
    static Valoare Bool(bool b);
    static Valoare Intreg(std::int64_t n);
    static Valoare Real(double d);
    static Valoare Text(std::string utf8);
    static Valoare Lista();
    static Valoare Obiect();

    Tip tip() const noexcept { return tip_; }
    bool EsteNul() const noexcept { return tip_ == Tip::Nul; }
    bool EsteBool() const noexcept { return tip_ == Tip::Bool; }
    bool EsteNumar() const noexcept { return tip_ == Tip::Numar; }
    bool EsteText() const noexcept { return tip_ == Tip::Text; }
    bool EsteLista() const noexcept { return tip_ == Tip::Lista; }
    bool EsteObiect() const noexcept { return tip_ == Tip::Obiect; }

    bool CaBool() const noexcept { return bool_; }
    double CaReal() const noexcept { return real_; }
    // true and the value only if the number is an integer that fits in int64 (written without fraction or exponent)
    bool CaIntreg(std::int64_t& out) const noexcept;
    const std::string& CaText() const noexcept { return text_; }

    // lists
    std::size_t Marime() const noexcept { return tip_ == Tip::Lista ? elemente_.size() : (tip_ == Tip::Obiect ? chei_.size() : 0); }
    const Valoare& operator[](std::size_t i) const noexcept;  // null if out of range or not a list
    void Adauga(Valoare v);

    // objects: the keys keep their order
    const Valoare* Cauta(std::string_view cheie) const noexcept;  // nullptr if missing or not an object
    const std::string& Cheie(std::size_t i) const noexcept;
    const Valoare& ValoareLa(std::size_t i) const noexcept;
    void Pune(std::string cheie, Valoare v);  // replaces an existing key
    void PuneNoua(std::string cheie, Valoare v);  // a key that whoever calls knows not to be there (the parser): it is not looked for again

    // shortcuts for objects: the field if it exists and has the right type
    bool Text(std::string_view cheie, std::string& out) const;
    bool Intreg(std::string_view cheie, std::int64_t& out) const noexcept;

private:
    Tip tip_ = Tip::Nul;
    bool bool_ = false;
    bool intreg_ = false;
    std::int64_t int_ = 0;
    double real_ = 0;
    std::string text_;
    std::vector<Valoare> elemente_;   // list items, or object values
    std::vector<std::string> chei_;   // object keys (same order as elemente_)
};

// Parses `text` (UTF-8; a leading UTF-8 BOM is skipped). On error returns false and, if asked, the reason and the byte offset.
bool Parseaza(std::string_view text, Valoare& out, std::string* eroare = nullptr);

// Writes compact JSON, or indented by 2 spaces. Non-ASCII stays UTF-8; control characters are escaped.
std::string Scrie(const Valoare& v, bool indentat = false);

// UTF-8 <-> UTF-16 for the Windows API (invalid input -> empty string)
std::wstring Utf16(std::string_view utf8);
std::string Utf8(std::wstring_view utf16);

}  // namespace aero::json
