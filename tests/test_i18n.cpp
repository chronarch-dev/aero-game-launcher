// Tests: the interface languages (English + Romanian today). Every text exists in both, with the same placeholders,
// the update messages are exactly these, and nothing says "stick", "USB" or asks for donations.
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cwctype>
#include <iterator>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "common/PeProbe.h"
#include "update/Changelog.h"

namespace aero::test {
namespace {

using aero::i18n::Limba;
using aero::i18n::Text;

// the placeholders of a text, a count as "name#" (a language must not turn a count into a plain value, or the reverse). bun = false: braces
// that do not match, or a plural that does not have exactly the forms this language needs
std::set<std::wstring> Locuri(const std::wstring& s, Limba l, bool& bun) {
    std::set<std::wstring> r;
    std::vector<aero::i18n::LocInText> locuri;
    bun = aero::i18n::Analizeaza(s, locuri);
    const std::vector<std::wstring_view> f = aero::i18n::FormePlural(l);
    const std::set<std::wstring> cerute(f.begin(), f.end());
    for (const auto& x : locuri) {
        r.insert(x.forme.empty() ? x.nume : x.nume + L"#");
        bun = bun && (x.forme.empty() || std::set<std::wstring>(x.forme.begin(), x.forme.end()) == cerute);
    }
    return r;
}

std::wstring Mic(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

void TestToateTextele() {
    const std::size_t n = static_cast<std::size_t>(Text::Numar_);
    AERO_CHECK(n >= 50);
    std::set<std::string> chei;
    // updates are installed "from file": the medium is never named; and no donations (the same words as tools/site_check.py)
    const wchar_t* interzise[] = {L"stick", L"usb", L"flash drive", L"flashdrive", L"pen drive", L"pendrive", L"donat", L"sponsor",
                                  L"ko-fi", L"paypal", L"revolut"};
    for (std::size_t i = 0; i < n; ++i) {
        const Text t = static_cast<Text>(i);
        const std::string cheie = aero::i18n::Cheie(t);
        AERO_CHECK(!cheie.empty() && cheie.find('.') != std::string::npos);
        AERO_CHECK(cheie.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") == std::string::npos);
        AERO_CHECK(chei.insert(cheie).second);  // unique
        const std::wstring en = aero::i18n::T(t, Limba::En), ro = aero::i18n::T(t, Limba::Ro);
        AERO_CHECK(!en.empty() && !ro.empty());
        AERO_CHECK(en.front() != L' ' && en.back() != L' ' && ro.front() != L' ' && ro.back() != L' ');
        bool okEn = false, okRo = false;
        AERO_CHECK(Locuri(en, Limba::En, okEn) == Locuri(ro, Limba::Ro, okRo));
        AERO_CHECK(okEn && okRo);
        for (const wchar_t* w : interzise) {
            AERO_CHECK(Mic(en).find(w) == std::wstring::npos);
            AERO_CHECK(Mic(ro).find(w) == std::wstring::npos);
        }
        // Romanian with comma below (ș ț), never the cedilla look-alikes (ş ţ); English without Romanian letters
        AERO_CHECK(ro.find_first_of(L"\x015E\x015F\x0162\x0163") == std::wstring::npos);
        AERO_CHECK(en.find_first_of(L"ăâîșțĂÂÎȘȚşţ") == std::wstring::npos);
        // The language rule: every text, in EVERY language the launcher has at that moment, the launcher's own
        // site_check. Today the X-macro gives each text EN + RO; when another language comes, a missing key
        // must fail here, never fall back to English quietly.
        for (const Limba l : aero::i18n::kLimbi) {
            const std::wstring x = aero::i18n::T(t, l);
            bool okX = false;
            AERO_CHECK(!x.empty() && x.front() != L' ' && x.back() != L' ');
            AERO_CHECK(Locuri(x, l, okX) == Locuri(en, Limba::En, okEn) && okX);
            for (const wchar_t* w : interzise) AERO_CHECK(Mic(x).find(w) == std::wstring::npos);
        }
    }
}

// Why something did not work, in the person's words and language: from the errors the file layer really gives, not from sentences written for the test
void TestDeCe() {
    const Limba inainte = aero::i18n::Curenta();
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    const std::wstring d = exe.substr(0, exe.find_last_of(L'\\')) + L"\\teste_dece_tmp", f = d + L"\\a.txt";
    std::string e, tinut, marcat, lung;
    AERO_CHECK(aero::fs::PermiteDosar(d) && aero::fs::CreeazaDosare(d, &e) && aero::fs::ScrieFisier(f, "x", 1, &e));
    const HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    aero::fs::Rabdare(0);
    AERO_CHECK(h != INVALID_HANDLE_VALUE && !aero::fs::ScrieFisier(f, "y", 1, &tinut));
    aero::fs::Rabdare(1000);
    CloseHandle(h);
    // nobody holds it, and it cannot be replaced: another reason, and said as another one
    AERO_CHECK(SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_READONLY) && !aero::fs::ScrieFisier(f, "y", 1, &marcat) && SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL));
    // the reasons that are the file layer's own, not Windows': they have a code too, so they are said in words
    std::vector<std::uint8_t> b;
    std::string mare, nume;
    AERO_CHECK(!aero::fs::CitesteFisier(f, b, 0, &mare) && !aero::fs::CreeazaDosare(f, &nume));
    for (const std::string& s : {mare, nume}) AERO_CHECK(aero::i18n::DeCe(s) != aero::json::Utf16(s) && aero::i18n::DeCe(s).size() > 10);
    AERO_CHECK(!aero::fs::ScrieFisier(d + L"\\" + std::wstring(300, L'x'), "y", 1, &lung) && aero::fs::StergeArbore(d, &e));
    struct Caz {
        std::string tehnic;
        Text text;
        const wchar_t *en, *ro;
    };
    const Caz cazuri[] = {{tinut, Text::WhyInUse, nullptr, nullptr},  // Windows' own code for it is "access denied": the file layer asks which of the two it is
                          {marcat, Text::WhyNotAllowed, nullptr, nullptr},
                          {lung, Text::WhyPathTooLong, L"the folder's path is too long", L"calea dosarului este prea lungă"},
                          {"cannot write (error 112)", Text::WhyDiskFull, L"the disk is full", L"discul este plin"},
                          {"the package could not be written: cannot flush (error 39)", Text::WhyDiskFull, L"the disk is full", L"discul este plin"},
                          {"delete app/a.dll: cannot delete (error 32)", Text::WhyInUse, L"another program is using the file", L"fișierul este folosit de alt program"},
                          {"cannot start (error 193)", Text::WhyNotThisWindows, L"it does not run on this Windows, or its file is damaged", L"nu merge pe acest Windows sau fișierul este deteriorat"},
                          {"cannot start (error 216)", Text::WhyNotThisWindows, nullptr, nullptr},
                          {"an update is still being installed there", Text::UpdateInProgress, nullptr, nullptr}};
    // Windows' own words for a program that it cannot run have a "%1" in them, for the name; no message of ours is left with one, whatever the code
    wchar_t brut[512] = {};
    AERO_CHECK(FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, ERROR_BAD_EXE_FORMAT, 0, brut, 512, nullptr) && std::wstring(brut).find(L"%1") != std::wstring::npos);
    int cuGol = 0;
    for (DWORD cod = 1; cod < 16000; ++cod) {
        const std::wstring s = aero::i18n::TextWindows(cod);
        for (std::size_t p = s.find(L'%'); p != std::wstring::npos; p = s.find(L'%', p + 1))
            if (p + 1 < s.size() && s[p + 1] >= L'1' && s[p + 1] <= L'9') ++cuGol;
    }
    AERO_CHECK(cuGol == 0);
    for (const Limba l : aero::i18n::kLimbi) {
        aero::i18n::Seteaza(l);
        for (const Caz& c : cazuri) {
            const std::wstring s = aero::i18n::DeCe(c.tehnic);
            if (s != aero::i18n::T(c.text)) std::printf("  \"%s\" is said as \"%s\"\n", c.tehnic.c_str(), aero::json::Utf8(s).c_str());
            AERO_CHECK(s == aero::i18n::T(c.text) && (!c.en || s == (l == Limba::Ro ? c.ro : c.en)));
        }
        // another code: Windows' own words; no code at all: as it is, for a bug report
        AERO_CHECK(aero::i18n::DeCe("cannot open the file (error 1392)") == aero::i18n::TextWindows(1392) && aero::i18n::TextWindows(1392).size() > 10);
        AERO_CHECK(aero::i18n::DeCe("feed:json") == L"feed:json" && aero::i18n::DeCe("").empty() && aero::i18n::DeCe("(error )") == L"(error )");
    }
    aero::i18n::Seteaza(inainte);
}

// A text nobody shows is a message somebody forgot to say ("Installing…" was written in both languages, and the screen stayed empty): each one has its place
// in the launcher, the updater or the installer
void TestTexteFolosite() {
#define X(nume, cheie, en, ro) #nume,
    const char* const nume[] = {
#include "common/I18nTexte.inc"
    };
#undef X
    AERO_CHECK(std::size(nume) == static_cast<std::size_t>(Text::Numar_));
    wchar_t buf[MAX_PATH] = {};
    const std::wstring exe(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    const std::wstring rad = aero::fs::CaleCompleta(exe.substr(0, exe.find_last_of(L'\\')) + L"\\..\\..\\..");
    std::set<std::string> folosite;
    std::vector<std::wstring> dosare = {rad + L"\\src", rad + L"\\setup"};
    std::size_t fisiere = 0;
    while (!dosare.empty()) {
        const std::wstring d = dosare.back();
        dosare.pop_back();
        WIN32_FIND_DATAW f{};
        const HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            const std::wstring n = f.cFileName, cale = d + L"\\" + n;
            if (n == L"." || n == L"..") continue;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                dosare.push_back(cale);
                continue;
            }
            const std::wstring ext = n.substr(std::min(n.size(), n.find_last_of(L'.')));
            std::vector<std::uint8_t> b;
            std::string e;
            if ((ext != L".cpp" && ext != L".h") || !aero::fs::CitesteFisier(cale, b, 8u << 20, &e)) continue;
            ++fisiere;
            std::string s(b.begin(), b.end());
            // a text that only a comment speaks of is shown by nobody ("//" of an address in a string takes the rest of that line with it: no text is there)
            for (std::size_t p = s.find("//"); p != std::string::npos; p = s.find("//", p)) s.erase(p, s.find('\n', p) - p);
            for (std::size_t p = s.find("Text::"); p != std::string::npos; p = s.find("Text::", p + 6)) {
                std::size_t q = p + 6;
                while (q < s.size() && (std::isalnum(static_cast<unsigned char>(s[q])) || s[q] == '_')) ++q;
                folosite.insert(s.substr(p + 6, q - p - 6));
            }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    AERO_CHECK(fisiere > 50);
    for (const char* n : nume) {
        if (!folosite.count(n)) std::printf("  nobody shows the text %s\n", n);
        AERO_CHECK(folosite.count(n) == 1);
    }
}

std::wstring Radacina() {  // the project's folder, three above the exe's
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring exe(buf, n);
    return aero::fs::CaleCompleta(exe.substr(0, exe.find_last_of(L'\\')) + L"\\..\\..\\..");
}

// the languages of the first release, the same in the launcher, on the site and in the changelog
constexpr const char* kLimbiLansare[] = {"en", "ro", "de", "es", "fr", "ar"};

// The language rule: the launcher and the site have the same languages. The launcher's are among those of the first release, and the site, where it has been built, has a folder for
// each of those and for no other
void TestLimbileSite() {
    for (const Limba l : aero::i18n::kLimbi) AERO_CHECK(std::find_if(std::begin(kLimbiLansare), std::end(kLimbiLansare), [&](const char* x) { return std::string(aero::i18n::Cod(l)) == x; }) != std::end(kLimbiLansare));
    const std::wstring iesire = Radacina() + L"\\site_nou\\iesire\\";
    if (GetFileAttributesW((iesire + L"index.html").c_str()) == INVALID_FILE_ATTRIBUTES) return Sarite(1, "the new site has not been built here");
    std::set<std::string> dinSite;
    WIN32_FIND_DATAW fd;
    const HANDLE h = FindFirstFileW((iesire + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (GetFileAttributesW((iesire + fd.cFileName + L"\\404.html").c_str()) != INVALID_FILE_ATTRIBUTES && fd.cFileName[0] != L'.') dinSite.insert(aero::json::Utf8(fd.cFileName));
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    AERO_CHECK(dinSite == std::set<std::string>(std::begin(kLimbiLansare), std::end(kLimbiLansare)));
}

void TestMesajeleDinSpec() {
    // the update messages, word for word
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateDamaged, Limba::En)) == L"The update package is damaged. Copy it again and retry.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateOlder, Limba::En)) == L"This update is older than your version.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateFor32, Limba::En)) == L"This package is for 32-bit Windows.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateFor64, Limba::En)) == L"This package is for 64-bit Windows.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateNotOurs, Limba::En)) == L"This file is not an Aero Game Launcher update.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateVerified, Limba::En)) == L"Verified: {label}");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateInstall, Limba::En)) == L"Install");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::UpdateRolledBack, Limba::En)) ==
               L"The update could not be installed. Your previous version was restored.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::InstallFromFile, Limba::En)) == L"Install update from file");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::VersionCard, Limba::En)) == L"Version card");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::VersionCard, Limba::Ro)) == L"Fișa versiunii");
    // the English badge is exactly the kind of the EXE detection
    using aero::pe::Tip;
    const std::pair<Text, Tip> insigne[] = {{Text::Badge16, Tip::Biti16}, {Text::Badge32, Tip::Biti32}, {Text::Badge64, Tip::Biti64},
                                            {Text::BadgeArm64, Tip::Arm64}, {Text::BadgeNetAnyCpu, Tip::NetAnyCpu},
                                            {Text::BadgeNet32Preferred, Tip::Net32Preferat}, {Text::BadgeMsDos, Tip::MsDos}};
    for (const auto& p : insigne) {
        const std::string k = aero::pe::Nume(p.second);
        AERO_CHECK(std::wstring(aero::i18n::T(p.first, Limba::En)) == std::wstring(k.begin(), k.end()));
    }
}

// The Romanian of the installer's windows: polite, impersonal, buttons as nouns ("Instalare", "Anulare"), as Windows writes it. A word
// of the other register in one of these texts would mix the two in the same window.
void TestRegistrulRo() {
    const wchar_t* interzise[] = {L"ta", L"tău", L"tale", L"tăi", L"ți", L"tine", L"te", L"e", L"alege", L"închide", L"descarcă", L"încearcă",
                                  L"reîncearcă", L"folosește", L"copiază", L"apasă", L"verifică", L"pun", L"caut", L"descarc", L"instalez",
                                  L"dezinstalez", L"anulează", L"update", L"instalator", L"instalatorul", L"instalează", L"launcherul", L"ai"};
    int cate = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(Text::Numar_); ++i) {
        const Text t = static_cast<Text>(i);
        const std::string cheie = aero::i18n::Cheie(t);
        if (cheie.rfind("setup.", 0) != 0 && cheie.rfind("uninstall.", 0) != 0 && cheie.rfind("update.", 0) != 0 && cheie.rfind("card.win7", 0) != 0 &&
            cheie != "common.cancel")
            continue;
        ++cate;
        std::wstring ro = aero::i18n::T(t, Limba::Ro), cuvant, inainte;
        for (std::size_t a = 0; (a = ro.find(L"](", a)) != std::wstring::npos;) ro.erase(a, ro.find(L')', a) - a);  // a link's address
        const std::wstring nume = L"Microsoft Update Catalog";
        if (const std::size_t a = ro.find(nume); a != std::wstring::npos) ro.erase(a, nume.size());
        CharLowerBuffW(ro.data(), static_cast<DWORD>(ro.size()));
        bool bun = true;
        for (const wchar_t c : ro + L" ") {
            if (IsCharAlphaW(c)) {
                cuvant += c;
                continue;
            }
            if (cuvant.empty()) continue;
            if (inainte != L"se")  // "Se instalează…" is impersonal; "Instalează" is an order
                for (const wchar_t* w : interzise) bun = bun && cuvant != w;
            inainte = cuvant;
            cuvant.clear();
        }
        if (!bun) std::printf("  %s: the other register\n", cheie.c_str());
        AERO_CHECK(bun);
    }
    AERO_CHECK(cate >= 50);
    // a text that names a button uses the button's own words, in every language
    const std::pair<Text, Text> perechi[] = {{Text::UpdateAvailable, Text::CheckForUpdates}, {Text::UpdateNoSecure, Text::InstallFromFile},
                                             {Text::Win7TlsMissing, Text::InstallFromFile}, {Text::Win7TlsPresent, Text::InstallFromFile},
                                             {Text::Win7Help, Text::InstallFromFile}};
    for (const auto& [text, buton] : perechi)
        for (const Limba l : aero::i18n::kLimbi) {
            const bool are = std::wstring(aero::i18n::T(text, l)).find(aero::i18n::T(buton, l)) != std::wstring::npos;
            if (!are) std::printf("  %s (%s): not the button's words\n", aero::i18n::Cheie(text), aero::i18n::Cod(l));
            AERO_CHECK(are);
        }
    AERO_CHECK(std::wstring(aero::i18n::T(Text::SetupInstall, Limba::Ro)) == L"Instalare");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::SetupUnpack, Limba::Ro)) == L"Despachetare");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::Cancel, Limba::Ro)) == L"Anulare");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::SetupTitle, Limba::Ro)) == L"Instalare {label}");
    // Windows itself may write to the registry when a program runs: the installer does not promise otherwise
    AERO_CHECK(std::wstring(aero::i18n::T(Text::SetupPortableHint, Limba::En)) == L"This copy keeps its settings in its own folder.");
    AERO_CHECK(std::wstring(aero::i18n::T(Text::SetupPortableHint, Limba::Ro)) == L"Această copie își păstrează setările în propriul dosar.");
}

void TestFormat() {
    const std::wstring et = L"V0.9 Build 0 (ALEXANDRIA) Pre-release";
    AERO_CHECK(aero::i18n::F(Text::UpdateVerified, Limba::En, {{L"label", et}}) == L"Verified: " + et);
    AERO_CHECK(aero::i18n::F(Text::UpdateVerified, Limba::Ro, {{L"label", et}}) == L"Verificat: " + et);
    // a value is never expanded again, a missing one stays visible (a bug to see, not a crash)
    AERO_CHECK(aero::i18n::F(Text::UpdateVerified, Limba::En, {{L"label", L"{label}"}}) == L"Verified: {label}");
    AERO_CHECK(aero::i18n::F(Text::UpdateVerified, Limba::En, {}) == L"Verified: {label}");
    AERO_CHECK(aero::i18n::F(Text::SetupNewerInstalled, Limba::En, {{L"installed", L"V1.0 Build 2"}, {L"label", L"V1.0 Build 1"}}) ==
               L"A newer version is installed (V1.0 Build 2). Install the older V1.0 Build 1 over it?");
    AERO_CHECK(aero::i18n::F(Text::Play, Limba::Ro, {{L"x", L"y"}}) == L"Joacă");
    // the progress and the end of a stopped search, with the count's own form
    const struct {
        const wchar_t *n, *en, *ro, *opritEn, *opritRo;
    } scanari[] = {
        {L"0", L"0 folders", L"0 dosare", L"0 games", L"0 jocuri găsite"},
        {L"1", L"1 folder", L"1 dosar", L"1 game", L"1 joc găsit"},
        {L"2", L"2 folders", L"2 dosare", L"2 games", L"2 jocuri găsite"},
        {L"20", L"20 folders", L"20 de dosare", L"20 games", L"20 de jocuri găsite"},
        {L"101", L"101 folders", L"101 dosare", L"101 games", L"101 jocuri găsite"},
        {L"1000", L"1000 folders", L"1000 de dosare", L"1000 games", L"1000 de jocuri găsite"},
    };
    for (const auto& s : scanari) {
        AERO_CHECK(aero::i18n::F(Text::LibraryScanning, Limba::En, {{L"where", L"D:\\"}, {L"n", s.n}}) == std::wstring(L"Looking for games… D:\\ · ") + s.en);
        AERO_CHECK(aero::i18n::F(Text::LibraryScanning, Limba::Ro, {{L"where", L"D:\\"}, {L"n", s.n}}) == std::wstring(L"Se caută jocuri… D:\\ · ") + s.ro);
        AERO_CHECK(aero::i18n::F(Text::LibraryStopped, Limba::En, {{L"n", s.n}}) == std::wstring(L"Search stopped: ") + s.opritEn + L" found so far.");
        AERO_CHECK(aero::i18n::F(Text::LibraryStopped, Limba::Ro, {{L"n", s.n}}) == std::wstring(L"Căutare oprită: ") + s.opritRo + L" până acum.");
        AERO_CHECK(aero::i18n::F(Text::LibraryScanLimit, Limba::En, {{L"drives", L"C:\\, D:\\"}}) ==
                   L"The search reached its folder limit on C:\\, D:\\. If a game is missing, add its folder in Settings.");
        AERO_CHECK(aero::i18n::F(Text::LibraryScanLimitFolder, Limba::Ro, {{L"folder", L"Jocuri"}}) ==
                   L"Limita de dosare a fost atinsă în Jocuri. Dacă lipsește un joc, adăugați și dosarul lui.");
    }
    AERO_CHECK(std::wstring(aero::i18n::T(Text::LibraryStop, Limba::En)) == L"Stop" && std::wstring(aero::i18n::T(Text::LibraryStop, Limba::Ro)) == L"Oprire");
}

// a count and the words next to it: the CLDR rules of each language, in the form translators know (ICU MessageFormat)
void TestPlural() {
    using aero::i18n::Formateaza;
    const std::wstring ro = L"{n, plural, one {# caracter} few {# caractere} other {# de caractere}}", en = L"{n, plural, one {# character} other {# characters}}";
    const struct {
        const wchar_t *n, *ro, *en;
    } tabel[] = {{L"0", L"0 caractere", L"0 characters"},          {L"1", L"1 caracter", L"1 character"},
                 {L"2", L"2 caractere", L"2 characters"},          {L"3", L"3 caractere", L"3 characters"},
                 {L"5", L"5 caractere", L"5 characters"},          {L"11", L"11 caractere", L"11 characters"},
                 {L"19", L"19 caractere", L"19 characters"},       {L"20", L"20 de caractere", L"20 characters"},
                 {L"21", L"21 de caractere", L"21 characters"},    {L"100", L"100 de caractere", L"100 characters"},
                 {L"101", L"101 caractere", L"101 characters"},    {L"119", L"119 caractere", L"119 characters"},
                 {L"120", L"120 de caractere", L"120 characters"}, {L"1000", L"1000 de caractere", L"1000 characters"},
                 {L"1001", L"1001 caractere", L"1001 characters"}};
    for (const auto& x : tabel) {
        const std::wstring r = Formateaza(ro, Limba::Ro, {{L"n", x.n}}), e = Formateaza(en, Limba::En, {{L"n", x.n}});
        if (r != x.ro || e != x.en) std::printf("  plural of %ls: \"%ls\", \"%ls\"\n", x.n, r.c_str(), e.c_str());
        AERO_CHECK(r == x.ro && e == x.en);
    }
    // in a sentence, twice, next to a plain value
    AERO_CHECK(Formateaza(L"{a}: " + ro + L" ({m, plural, one {#} few {#} other {#}})!", Limba::Ro, {{L"a", L"{n}"}, {L"n", L"20"}, {L"m", L"3"}}) ==
               L"{n}: 20 de caractere (3)!");
    // no value, or one that is not a whole number: the block stays as it is written; so does a block that is not well formed
    AERO_CHECK(Formateaza(ro, Limba::Ro, {}) == ro);
    for (const wchar_t* n : {L"", L"-1", L"1.5", L"two", L"1234567890123456789"}) AERO_CHECK(Formateaza(en, Limba::En, {{L"n", n}}) == en);
    // planted mistakes: the check every text goes through must see each of them
    const auto bun = [](const std::wstring& s, Limba l) {
        bool ok = false;
        Locuri(s, l, ok);
        return ok;
    };
    AERO_CHECK(bun(ro, Limba::Ro) && bun(en, Limba::En) && bun(L"no place", Limba::En) && bun(L"{a} {b}", Limba::Ro));
    AERO_CHECK(!bun(en, Limba::Ro) && !bun(ro, Limba::En));                                // the English forms in Romanian, and the reverse
    AERO_CHECK(!bun(L"{n, plural, one {# caracter} other {# de caractere}}", Limba::Ro));  // a form is missing
    for (const wchar_t* s : {L"{n, plural, one {# character} other {# characters}", L"{n", L"n}", L"{}", L"{a {b}}", L"{n, plural, one {#}}",
                             L"{n, plural}", L"{n, plural, }", L"{n, select, one {#} other {#}}", L"{, plural, one {#} other {#}}",
                             L"{n, plural, one {#} one {#} other {#}}", L"{n, plural, one {#} {#} other {#}}", L"{n, plural, one {{x}} other {#}}",
                             L"{n, plural, one {#} other}"}) {
        if (bun(s, Limba::En)) std::printf("  a broken text passes: %ls\n", s);
        AERO_CHECK(!bun(s, Limba::En));
        AERO_CHECK(Formateaza(s, Limba::En, {{L"n", L"2"}}).find(L"2") == std::wstring::npos);
    }
    bool a = false, b = false;
    AERO_CHECK(Locuri(en, Limba::En, a) != Locuri(L"{nr, plural, one {#} few {#} other {#}}", Limba::Ro, b) && a && b);  // another name
    AERO_CHECK(Locuri(en, Limba::En, a) != Locuri(L"{n} caractere", Limba::Ro, b) && a && b);                              // the plural lost
}

void TestAlegereaLimbii() {
    Limba l = Limba::En;
    AERO_CHECK(aero::i18n::DinCod("ro", l) && l == Limba::Ro);
    AERO_CHECK(aero::i18n::DinCod("EN", l) && l == Limba::En);
    AERO_CHECK(aero::i18n::DinCod("ro-RO", l) && l == Limba::Ro);
    AERO_CHECK(aero::i18n::DinCod("en_US", l) && l == Limba::En);
    l = Limba::Ro;
    AERO_CHECK(!aero::i18n::DinCod("de", l) && l == Limba::Ro);  // not ours yet: unchanged
    AERO_CHECK(!aero::i18n::DinCod("", l));
    AERO_CHECK(!aero::i18n::DinCod("r", l));
    AERO_CHECK(!aero::i18n::DinCod("rom", l));  // "ro" followed by a letter is another language code, not Romanian
    AERO_CHECK(aero::i18n::DinLangId(0x0418) == Limba::Ro);  // ro-RO
    AERO_CHECK(aero::i18n::DinLangId(0x0818) == Limba::Ro);  // ro-MD
    AERO_CHECK(aero::i18n::DinLangId(0x0409) == Limba::En);  // en-US
    AERO_CHECK(aero::i18n::DinLangId(0x0407) == Limba::En);  // de-DE: German is not in the launcher yet
    AERO_CHECK(aero::i18n::DinLangId(0) == Limba::En);
    AERO_CHECK(std::string(aero::i18n::Cod(Limba::Ro)) == "ro" && std::string(aero::i18n::Cod(Limba::En)) == "en");
    AERO_CHECK(std::wstring(aero::i18n::NumeNativ(Limba::Ro)) == L"Română");
    AERO_CHECK(std::size(aero::i18n::kLimbi) == 2);
    const Limba inainte = aero::i18n::Curenta();
    aero::i18n::Seteaza(Limba::Ro);
    AERO_CHECK(aero::i18n::Curenta() == Limba::Ro && std::wstring(aero::i18n::T(Text::Settings)) == L"Setări");
    aero::i18n::Seteaza(Limba::En);
    AERO_CHECK(std::wstring(aero::i18n::T(Text::Settings)) == L"Settings");
    aero::i18n::Seteaza(static_cast<Limba>(7));  // garbage from a broken settings file -> English
    AERO_CHECK(aero::i18n::Curenta() == Limba::En);
    aero::i18n::Seteaza(inainte);
    AERO_CHECK(std::wstring(aero::i18n::T(static_cast<Text>(60000), Limba::En)) == L"Aero Game Launcher");  // out of range: the name
}

// a file of the project that is not published, looked for in the folders above the tests' own; "" = it is not here
std::wstring Nepublicat(const std::wstring& cale) {
    wchar_t buf[MAX_PATH] = {};
    std::wstring d(buf, GetModuleFileNameW(nullptr, buf, MAX_PATH));
    for (std::size_t p = d.find_last_of(L'\\'); p != std::wstring::npos; p = d.find_last_of(L'\\')) {
        d.resize(p);
        if (aero::fs::Raspunde(d + cale)) return d + cale;
    }
    return {};
}

// The words that would say who the author is are not here, or this file would say them: they are in one that is not published, a line for each, "cuvant" (a piece of a text),
// "tipar" (an expression), "cu" (a text that has to be seen as personal) and "fara" (one that must not be). Where that file is not, only the ages and the dates are looked for
struct Ascunse {
    std::vector<std::wstring> cuvinte, cu, fara;
    std::vector<std::wregex> tipare;
};
const Ascunse& CeleAscunse() {
    static const Ascunse a = [] {
        Ascunse r;
        std::vector<std::uint8_t> b;
        std::string e;
        const std::wstring f = Nepublicat(L"\\_intern\\unelte\\texte_ascunse.txt");
        if (f.empty() || !aero::fs::CitesteFisier(f, b, 1u << 20, &e)) return r;
        std::wstring rand;
        for (const wchar_t c : aero::json::Utf16(std::string(b.begin(), b.end())) + L"\n") {
            if (c != L'\n' && c != L'\r') {
                rand += c;
                continue;
            }
            const std::size_t s = rand.find(L' ');
            const std::wstring ce = rand.substr(0, s), rest = s == std::wstring::npos ? std::wstring() : rand.substr(s + 1);
            if (!rest.empty() && ce == L"cuvant") r.cuvinte.push_back(rest);
            else if (!rest.empty() && ce == L"tipar") r.tipare.emplace_back(rest);
            else if (!rest.empty() && ce == L"cu") r.cu.push_back(rest);
            else if (!rest.empty() && ce == L"fara") r.fara.push_back(rest);
            rand.clear();
        }
        return r;
    }();
    return a;
}

// What is personal in a text, "" = nothing: one of those words, somebody's age, a date (or the year of one). Such things are on the site only, on the author's own page. (`t` in
// small letters)
std::wstring Personal(const std::wstring& t) {
    std::wsmatch gasit;
    for (const std::wstring& w : CeleAscunse().cuvinte)
        if (t.find(w) != std::wstring::npos) return w;
    for (const std::wregex& s : CeleAscunse().tipare)
        if (std::regex_search(t, gasit, s)) return gasit.str();
    static const std::wregex sabloane[] = {
        std::wregex(L"\\b\\d{1,3}[ -](de ani|ani|years? old|year-old|jahre alt|años|ans)\\b"),  // "40 de ani"
        std::wregex(L"\\b(i'm|i am|am|ich bin|tengo|j[’']ai) \\d{1,3}\\b"),                      // "I'm 40"
        std::wregex(L"\\b\\d{1,2}[./-]\\d{1,2}[./-](19|20)?\\d\\d\\b(?![.\\d])"),                 // "1.2.1990"
        std::wregex(L"\\b(19\\d\\d|200\\d)\\b"),                                                  // a year of birth
    };
    std::wsmatch m;
    for (const std::wregex& s : sabloane)
        if (std::regex_search(t, m, s)) return m.str();
    return {};
}

// Nothing personal of the author's in any text of the launcher, in any language; and what stands there instead: who made it, and where to read more
void TestFaraDatePersonale() {
    // the eye itself first
    std::vector<std::wstring> cuDate{L"I am 31 and", L"I'm 31, from", L"Am 31 de ani", L"un om de 31 ani", L"a 31-year-old", L"Ich bin 31", L"J’ai 31 ans", L"născut la 1.2.1990", L"born in 1990"};
    std::vector<std::wstring> faraDate{L"Windows 7 SP1, 10 and 11", L"after 2016 (winhttp.dll 6.1.7601.23375 or newer)", L"V1.0 Build 1", L"64 de biți", L"60 FPS"};
    const Ascunse& a = CeleAscunse();
    if (a.cuvinte.empty()) Sarite(1, "the list of the author's own words is not published: only ages and dates are looked for");
    else AERO_CHECK(a.cuvinte.size() > 15 && !a.tipare.empty() && a.cu.size() > 5 && !a.fara.empty());
    cuDate.insert(cuDate.end(), a.cu.begin(), a.cu.end());
    faraDate.insert(faraDate.end(), a.fara.begin(), a.fara.end());
    for (const std::wstring& cu : cuDate) {
        if (Personal(Mic(cu)).empty()) std::printf("  \"%s\" is not seen as personal\n", aero::json::Utf8(cu).c_str());
        AERO_CHECK(!Personal(Mic(cu)).empty());
    }
    for (const std::wstring& fara : faraDate) AERO_CHECK(Personal(Mic(fara)).empty());
    for (const Limba l : aero::i18n::kLimbi) {
        for (std::size_t i = 0; i < static_cast<std::size_t>(Text::Numar_); ++i) {
            const std::wstring gasit = Personal(Mic(aero::i18n::T(static_cast<Text>(i), l)));
            if (!gasit.empty()) std::printf("  %s, %s: \"%s\" is personal: it stands only on the site\n", aero::i18n::Cod(l), aero::i18n::Cheie(static_cast<Text>(i)), aero::json::Utf8(gasit).c_str());
            AERO_CHECK(gasit.empty());
        }
        AERO_CHECK(std::wstring(aero::i18n::T(Text::OwnerName, l)) == L"Chronarch");
        const std::wstring despre = aero::i18n::T(Text::AboutWho2, l);
        AERO_CHECK(despre.find(L"](#/about)") != std::wstring::npos && despre.find(L"](#/story)") != std::wstring::npos);
    }
    // the texts that wait to be put here, in the launcher's next languages too: where they are, because that file is not published either
    const std::wstring f = Nepublicat(L"\\_intern\\plan\\REBORN\\TEXTE_LAUNCHER_6_LIMBI.json");
    if (f.empty()) return Sarite(1, "the texts for the launcher's next languages are not published");
    std::vector<std::uint8_t> b;
    std::string e;
    aero::json::Valoare v;
    AERO_CHECK(aero::fs::CitesteFisier(f, b, 4u << 20, &e) && aero::json::Parseaza(std::string(b.begin(), b.end()), v));
    const aero::json::Valoare* const texte = v.Cauta("texte");
    AERO_CHECK(texte && texte->EsteObiect() && texte->Marime() > 100);
    for (std::size_t i = 0; texte && i < texte->Marime(); ++i)
        for (std::size_t k = 0; k < texte->ValoareLa(i).Marime(); ++k) {
            const std::wstring gasit = Personal(Mic(aero::json::Utf16(texte->ValoareLa(i).ValoareLa(k).CaText())));
            if (!gasit.empty()) std::printf("  the texts to come, %s, %s: \"%s\" is personal\n", texte->Cheie(i).c_str(), texte->ValoareLa(i).Cheie(k).c_str(), aero::json::Utf8(gasit).c_str());
            AERO_CHECK(gasit.empty());
        }
}

// The changelog is translated: every changelog in the repository (changelog/*.json, the file that goes signed into the package; and the tests' sample of one) has, for every language
// of the launcher and of the site, an "i18n" translation with the English shape, read by the same code the update window uses. A missing or misshapen one fails the build here,
// instead of the launcher quietly showing the English (changelog_registry.py checks the same thing, with the same languages: TITLURI)
void TestChangelogTradus() {
    std::set<std::string> limbi(std::begin(kLimbiLansare), std::end(kLimbiLansare));
    for (const Limba l : aero::i18n::kLimbi) limbi.insert(aero::i18n::Cod(l));
    limbi.erase("en");
    AERO_CHECK(limbi.count("ro") == 1);
    WIN32_FIND_DATAW fd;
    int fisiere = 0, butoane = 0;
    for (const wchar_t* unde : {L"\\changelog\\", L"\\tests\\changelog\\"}) {
        const std::wstring dosar = Radacina() + unde;
        const HANDLE h = FindFirstFileW((dosar + L"*.json").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            const std::wstring nume = fd.cFileName;
            std::vector<std::uint8_t> b;
            std::string e;
            AERO_CHECK(aero::fs::CitesteFisier(dosar + nume, b, 1u << 20, &e));
            const std::string_view text(reinterpret_cast<const char*>(b.data()), b.size());
            aero::update::Changelog en;
            AERO_CHECK(aero::update::CitesteChangelog(text, en) && en.limba == "en");
            ++fisiere;
            for (const std::string& cod : limbi) {
                aero::update::Changelog t;
                const bool ok = aero::update::CitesteChangelog(text, t, cod) && t.limba == cod;
                if (!ok) std::printf("  changelog/%ls: the \"%s\" translation is missing or has another shape than the English\n", nume.c_str(), cod.c_str());
                AERO_CHECK(ok);
                AERO_CHECK(t.sectiuni.size() == en.sectiuni.size() && t.eticheta == en.eticheta && t.tag == en.tag);
                for (std::size_t i = 0; ok && i < t.sectiuni.size(); ++i) {
                    AERO_CHECK(t.sectiuni[i].randuri.size() == en.sectiuni[i].randuri.size());
                    // a title left in English over translated lines
                    const bool tradus = t.sectiuni[i].titlu != en.sectiuni[i].titlu;
                    if (!tradus) std::printf("  changelog/%ls: the title \"%s\" is not translated (%s)\n", nume.c_str(), en.sectiuni[i].titlu.c_str(), cod.c_str());
                    AERO_CHECK(tradus);
                    // a line that names a button: in the launcher's languages, by the name that button has there
                    Limba l = Limba::En;
                    if (!aero::i18n::DinCod(cod, l) || cod != aero::i18n::Cod(l)) continue;
                    for (std::size_t k = 0; k < t.sectiuni[i].randuri.size() && k < en.sectiuni[i].randuri.size(); ++k)
                        for (const Text buton : {Text::CheckForUpdates, Text::InstallFromFile, Text::UpdatesNotifyOnly, Text::GraphicsMode}) {
                            if (en.sectiuni[i].randuri[k].find(aero::json::Utf8(aero::i18n::T(buton, Limba::En))) == std::string::npos) continue;
                            ++butoane;
                            const bool are = t.sectiuni[i].randuri[k].find(aero::json::Utf8(aero::i18n::T(buton, l))) != std::string::npos;
                            if (!are) std::printf("  changelog/%ls (%s): \"%s\" is not called that in the launcher\n", nume.c_str(), cod.c_str(), t.sectiuni[i].randuri[k].c_str());
                            AERO_CHECK(are);
                        }
                }
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    AERO_CHECK(fisiere >= 1 && butoane >= 1);  // else nothing was compared
}

}  // namespace

void TestI18n() {
    TestToateTextele();
    TestTexteFolosite();
    TestDeCe();
    TestMesajeleDinSpec();
    TestRegistrulRo();
    TestFormat();
    TestPlural();
    TestAlegereaLimbii();
    TestFaraDatePersonale();
    TestLimbileSite();
    TestChangelogTradus();
}

}  // namespace aero::test
