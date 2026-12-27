// Aero Game Launcher - the interface languages. English is the main one; each language is here only whole, every text of it.
// The texts are compiled into the exe (I18nTexte.inc); the language is the user's choice, else the Windows display language
// (Romanian -> Romanian, anything else -> English).
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aero::i18n {

enum class Limba : std::uint8_t { En, Ro };
constexpr Limba kLimbi[] = {Limba::En, Limba::Ro};  // the order of the language list in Settings

enum class Text : std::uint16_t {
#define X(id, cheie, en, ro) id,
#include "I18nTexte.inc"
#undef X
    Numar_  // not a text: how many there are
};

const char* Cod(Limba l) noexcept;            // "en", "ro" (the settings file stores this)
const wchar_t* NumeNativ(Limba l) noexcept;   // "English", "Română" (the language list shows each in its own language)
bool DinCod(std::string_view cod, Limba& out) noexcept;  // "en", "RO", "ro-RO", "en_US"; false for a language we do not have
Limba DinLangId(std::uint16_t langId) noexcept;          // a Windows LANGID: Romanian (ro-RO, ro-MD) -> Ro, anything else -> En
Limba DinSistem() noexcept;                              // GetUserDefaultUILanguage()

void Seteaza(Limba l) noexcept;
Limba Curenta() noexcept;

const char* Cheie(Text t) noexcept;                  // "update.damaged": stable, never changes once published
const wchar_t* T(Text t) noexcept;                   // in the current language
const wchar_t* T(Text t, Limba l) noexcept;
// T() with {name} placeholders replaced: F(Text::UpdateVerified, {{L"label", eticheta}}). A count that changes the words next to it is
// written as ICU MessageFormat has it, the form translators know, with whole numbers only:
//   {n, plural, one {# character} other {# characters}}      # = the number; each language has its own forms (FormePlural)
// A value that is missing (or, for a count, not a whole number) and a block that is not well formed stay visible, as they are written.
using Valori = std::initializer_list<std::pair<std::wstring_view, std::wstring_view>>;
std::wstring F(Text t, Valori valori);
std::wstring F(Text t, Limba l, Valori valori);
std::wstring Formateaza(std::wstring_view sablon, Limba l, Valori valori);  // F() on a pattern (the tests)

// Windows' own words for one of its error codes, in Windows' language, without the full stop at the end
std::wstring TextWindows(unsigned long eroare);
// What the file layer says when something fails ("cannot write (error 112)", Fs.h) for the person: the usual reasons in the launcher's language, any other code in Windows' words.
// Where there is no code it comes back as it is. The technical text itself belongs in a report or a journal
std::wstring DeCe(std::string_view tehnic);

// The plural forms of a language and the one a number takes: the CLDR rules, kept here because Windows 7 has no library for them.
//   en: one 1 · other            ro: one 1 · few 0, 2-19, 101-119, ... ("caractere") · other 20, 21, 100, ... ("de caractere")
std::vector<std::wstring_view> FormePlural(Limba l);
std::wstring_view FormaPlural(std::uint64_t n, Limba l) noexcept;

// What a pattern asks for: its placeholders' names and, for a count, the forms it has. false = a brace without its pair, or a block that
// is not well formed (the tests check every text with it, so that a translation cannot lose a form or rename a value).
struct LocInText {
    std::wstring nume;
    std::vector<std::wstring> forme;  // empty = a plain {name}
};
bool Analizeaza(std::wstring_view sablon, std::vector<LocInText>& locuri);

}  // namespace aero::i18n
