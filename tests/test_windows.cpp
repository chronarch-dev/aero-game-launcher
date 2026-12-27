// Tests: the Windows check. Every profile of the table -> the expected decision, through the pure Decide().
// The real PC is only read here, never judged: these tests also run on GitHub's Windows Server machines.
#include <windows.h>

#include <cstdio>
#include <string>

#include "Test.h"
#include "common/WindowsVersion.h"

namespace aero::test {
namespace {

using aero::os::Decide;
using aero::os::Profil;
using aero::os::Stare;

constexpr unsigned kStatie = 1, kControler = 2, kServer = 3;

Profil P(unsigned major, unsigned minor, unsigned build, unsigned tip = kStatie, bool wine = false) {
    Profil p;
    p.major = major;
    p.minor = minor;
    p.build = build;
    p.tip = tip;
    p.wine = wine;
    p.rtlMajor = major;  // no compatibility mode, unless a test says so
    p.rtlMinor = minor;
    p.rtlBuild = build;
    return p;
}

struct Caz {
    const char* ce;
    Profil p;
    Stare asteptat;
    const wchar_t* nume;  // nullptr = not checked
};

void Verifica(const Caz& c) {
    const aero::os::Decizie d = Decide(c.p);
    const bool ok = d.stare == c.asteptat && (c.nume == nullptr || d.nume == c.nume);
    if (!ok) std::printf("     profile '%s': got %d '%ls'\n", c.ce, static_cast<int>(d.stare), d.nume.c_str());
    AERO_CHECK(ok);
}

}  // namespace

void TestWindows() {
    const Stare O = Stare::Oficial, B = Stare::Blocat;
    Profil wine = P(10, 0, 19045, kStatie, true);
    Profil viitor = P(11, 0, 30000);
    const Caz cazuri[] = {
        {"2000", P(5, 0, 2195), B, L"Windows 2000"},
        {"XP", P(5, 1, 2600), B, L"Windows XP"},
        {"XP x64", P(5, 2, 3790), B, L"Windows XP x64"},
        {"Vista SP2", P(6, 0, 6002), B, L"Windows Vista"},
        {"7 beta", P(6, 1, 7000), B, nullptr},
        {"7 RTM (no SP1)", P(6, 1, 7600), B, L"Windows 7"},
        {"7 SP1", P(6, 1, 7601), O, L"Windows 7 SP1"},
        {"7, build unreadable", P(6, 1, 0), B, L"Windows 7"},
        {"Server 2008 R2", P(6, 1, 7601, kServer), B, L"Windows Server 2008 R2"},
        {"8", P(6, 2, 9200), B, L"Windows 8"},
        {"8.1", P(6, 3, 9600), B, L"Windows 8.1"},
        {"Server 2012 R2", P(6, 3, 9600, kServer), B, L"Windows Server 2012 R2"},
        {"10 Technical Preview (6.4)", P(6, 4, 9841), B, L"Windows 10 Technical Preview"},
        {"10 Technical Preview", P(10, 0, 9926), B, L"Windows 10 Technical Preview"},
        {"10, the last build before 1507", P(10, 0, 10239), B, L"Windows 10 Technical Preview"},
        {"10 1507", P(10, 0, 10240), O, L"Windows 10 1507"},
        {"10 1607", P(10, 0, 14393), O, L"Windows 10 1607"},
        {"10 LTSC 2019", P(10, 0, 17763), O, L"Windows 10 1809"},
        {"10 LTSC 2021", P(10, 0, 19044), O, L"Windows 10 21H2"},
        {"10 22H2", P(10, 0, 19045), O, L"Windows 10 22H2"},
        {"Server 2016", P(10, 0, 14393, kServer), B, L"Windows Server 2016"},
        {"Server 2019", P(10, 0, 17763, kServer), B, L"Windows Server 2019"},
        {"Server 2022", P(10, 0, 20348, kServer), B, L"Windows Server 2022"},
        {"10, the first build after 22H2", P(10, 0, 19046), B, L"Windows 10 Insider Preview"},
        {"10 Insider", P(10, 0, 20190), B, L"Windows 10 Insider Preview"},
        {"10, the last build before 11", P(10, 0, 21999), B, L"Windows 10 Insider Preview"},
        {"11 21H2", P(10, 0, 22000), O, L"Windows 11 21H2"},
        {"11 23H2", P(10, 0, 22631), O, L"Windows 11 23H2"},
        {"11 26H2", P(10, 0, 26300), O, L"Windows 11 26H2"},
        {"11 26H1", P(10, 0, 28000), O, L"Windows 11 26H1"},
        {"11 Insider", P(10, 0, 29712), O, L"Windows 11 (build 29712)"},
        {"a future NT 11.0", viitor, O, L"Windows (NT 11.0)"},
        {"Server 2025", P(10, 0, 26100, kServer), B, L"Windows Server 2025"},
        {"domain controller", P(10, 0, 20348, kControler), B, L"Windows Server 2022 (domain controller)"},
        {"product type not valid", P(10, 0, 26300, 0), B, nullptr},
        {"Wine", wine, B, L"Wine"},
    };
    for (const Caz& c : cazuri) Verifica(c);

    // the compatibility mode lies upwards (really 8.1, says 7 SP1): still blocked, and noted
    Profil sus = P(6, 3, 9600);
    sus.rtlMajor = 6;
    sus.rtlMinor = 1;
    sus.rtlBuild = 7601;
    const aero::os::Decizie dSus = Decide(sus);
    AERO_CHECK(dSus.stare == Stare::Blocat && dSus.compat);
    // ... and downwards (really 11 26H2, says 7 SP1): still official, with the note
    Profil jos = P(10, 0, 26300);
    jos.rtlMajor = 6;
    jos.rtlMinor = 1;
    jos.rtlBuild = 7601;
    const aero::os::Decizie dJos = Decide(jos);
    AERO_CHECK(dJos.stare == Stare::Oficial && dJos.compat && dJos.nume == L"Windows 11 26H2");
    // no compatibility mode: no note
    AERO_CHECK(!Decide(P(10, 0, 26300)).compat);
    AERO_CHECK(!Decide(P(6, 1, 7601)).compat);

    // the selftest's os.sources: do the sources agree with each other
    struct {
        const char* ce;
        aero::os::Surse s;
        bool bine, compat;
    } surse[] = {
        {"11 26H2", {10, 0, 26300, 0, 0, 0, 10, 0, 26300}, true, false},
        {"7 SP1", {6, 1, 0, 6, 1, 7601, 6, 1, 7601}, true, false},
        {"11, compatibility mode", {10, 0, 26300, 0, 0, 0, 6, 1, 7601}, true, true},
        {"7 SP1, ntdll of another Windows", {6, 1, 0, 6, 3, 9600, 6, 1, 7601}, false, true},
        {"7, ntdll not read", {6, 1, 0, 0, 0, 0, 6, 1, 7601}, false, false},
        {"11, no build", {10, 0, 0, 0, 0, 0, 10, 0, 26300}, false, false},
        {"RtlGetVersion not read", {10, 0, 26300, 0, 0, 0, 0, 0, 0}, false, false},
        {"nothing read", {}, false, false},
    };
    for (const auto& x : surse) {
        bool compat = false;
        const bool ok = aero::os::SePotrivesc(x.s, compat) == x.bine && compat == x.compat;
        if (!ok) std::printf("     sources '%s'\n", x.ce);
        AERO_CHECK(ok);
    }
    // this PC's, read on their own, give the profile the decision is made from (any Windows: GitHub's servers too)
    const aero::os::Surse a = aero::os::CitesteSurse();
    const Profil eu = aero::os::Citeste();
    AERO_CHECK(a.kMajor == eu.major && a.kMinor == eu.minor && (a.kMajor >= 10 ? a.kBuild : a.ntBuild) == eu.build && a.rtlMajor == eu.rtlMajor &&
               a.rtlMinor == eu.rtlMinor && a.rtlBuild == eu.rtlBuild);

    // the message: English by default, the language of Windows if it is one of the 25, the name and the build filled in
    aero::os::Decizie d81 = Decide(P(6, 3, 9600));
    const std::wstring en = aero::os::MesajBlocat(d81, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
    AERO_CHECK(en ==
               L"Aero Game Launcher runs on Windows 7 SP1, Windows 10 (version 1507 to 22H2) and Windows 11 (21H2 or newer).\n\n"
               L"This PC: Windows 8.1 (build 9600).\nNothing was installed or changed.");
    const std::wstring ro = aero::os::MesajBlocat(d81, MAKELANGID(LANG_ROMANIAN, SUBLANG_DEFAULT));
    AERO_CHECK(ro.find(L"Acest PC: Windows 8.1 (build 9600).") != std::wstring::npos);
    AERO_CHECK(aero::os::MesajBlocat(d81, MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL)) == en);  // not one of the 25
    // Windows 7 without SP1 (simulated): the same stop message as Vista and 8, nothing installed; an unreadable build too
    AERO_CHECK(aero::os::MesajBlocat(Decide(P(6, 1, 7600)), MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US)) ==
               L"Aero Game Launcher runs on Windows 7 SP1, Windows 10 (version 1507 to 22H2) and Windows 11 (21H2 or newer).\n\n"
               L"This PC: Windows 7 (build 7600).\nNothing was installed or changed.");
    AERO_CHECK(aero::os::MesajBlocat(Decide(P(6, 1, 0)), MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US)) ==
               L"Aero Game Launcher runs on Windows 7 SP1, Windows 10 (version 1507 to 22H2) and Windows 11 (21H2 or newer).\n\n"
               L"This PC: Windows 7 (build ?).\nNothing was installed or changed.");
    AERO_CHECK(aero::os::MesajBlocat(Decide(P(6, 1, 7600)), MAKELANGID(LANG_ROMANIAN, SUBLANG_DEFAULT)).find(
                   L"Acest PC: Windows 7 (build 7600).") != std::wstring::npos);
    AERO_CHECK(aero::os::MesajBlocat(d81, MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE_BRAZILIAN)) !=
               aero::os::MesajBlocat(d81, MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE)));
    const unsigned short limbi[] = {
        MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_UK), MAKELANGID(LANG_ROMANIAN, SUBLANG_DEFAULT), MAKELANGID(LANG_GERMAN, SUBLANG_GERMAN),
        MAKELANGID(LANG_FRENCH, SUBLANG_FRENCH), MAKELANGID(LANG_SPANISH, SUBLANG_SPANISH_MODERN), MAKELANGID(LANG_ITALIAN, SUBLANG_ITALIAN),
        MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE), MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE_BRAZILIAN),
        MAKELANGID(LANG_DUTCH, SUBLANG_DUTCH), MAKELANGID(LANG_POLISH, SUBLANG_DEFAULT), MAKELANGID(LANG_CZECH, SUBLANG_DEFAULT),
        MAKELANGID(LANG_HUNGARIAN, SUBLANG_DEFAULT), MAKELANGID(LANG_GREEK, SUBLANG_DEFAULT), MAKELANGID(LANG_BULGARIAN, SUBLANG_DEFAULT),
        MAKELANGID(LANG_SWEDISH, SUBLANG_SWEDISH), MAKELANGID(LANG_DANISH, SUBLANG_DEFAULT), MAKELANGID(LANG_FINNISH, SUBLANG_DEFAULT),
        MAKELANGID(LANG_NORWEGIAN, SUBLANG_NORWEGIAN_BOKMAL), MAKELANGID(LANG_UKRAINIAN, SUBLANG_DEFAULT),
        MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT), MAKELANGID(LANG_TURKISH, SUBLANG_DEFAULT), MAKELANGID(LANG_ARABIC, SUBLANG_ARABIC_SAUDI_ARABIA),
        MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED), MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT), MAKELANGID(LANG_KOREAN, SUBLANG_DEFAULT),
    };
    int diferite = 0;
    for (const unsigned short l : limbi) {
        const std::wstring m = aero::os::MesajBlocat(d81, l);
        AERO_CHECK(m.find(L"Windows 8.1") != std::wstring::npos && m.find(L"9600") != std::wstring::npos &&
                   m.find(L"Windows 7 SP1") != std::wstring::npos && m.find(L'{') == std::wstring::npos);
        if (m != en) ++diferite;
    }
    AERO_CHECK(diferite == 24);  // every language except English has its own text
    // the Arabic message reads right to left and stands on the right (every Arabic variant); the others do not
    const unsigned int rtl = MB_RTLREADING | MB_RIGHT;
    AERO_CHECK((aero::os::StilMesajBlocat(MAKELANGID(LANG_ARABIC, SUBLANG_ARABIC_SAUDI_ARABIA)) & rtl) == rtl);
    AERO_CHECK((aero::os::StilMesajBlocat(MAKELANGID(LANG_ARABIC, SUBLANG_ARABIC_EGYPT)) & rtl) == rtl);
    for (const unsigned short l : limbi) {
        const unsigned int s = aero::os::StilMesajBlocat(l);
        AERO_CHECK((s & (MB_ICONERROR | MB_SETFOREGROUND)) == (MB_ICONERROR | MB_SETFOREGROUND));
        AERO_CHECK(((s & rtl) == rtl) == (PRIMARYLANGID(l) == LANG_ARABIC));
    }
    // the Arabic text itself: Arabic letters, and the Windows names stay in Latin letters inside it
    const std::wstring ar = aero::os::MesajBlocat(d81, MAKELANGID(LANG_ARABIC, SUBLANG_ARABIC_SAUDI_ARABIA));
    AERO_CHECK(ar.find_first_of(L"المن") != std::wstring::npos && ar.find(L"Windows 7 SP1") != std::wstring::npos);

    // the real PC: only read (major >= 6, a valid product type, a build); not judged (GitHub runs this on Windows Server)
    const Profil real = aero::os::Citeste();
    AERO_CHECK(real.major >= 6);
    AERO_CHECK(real.tip >= 1 && real.tip <= 3);
    AERO_CHECK(real.build > 0);
    const aero::os::Decizie dReal = aero::os::Decide(real);
    AERO_CHECK(!dReal.nume.empty());
    static const char* const kStari[] = {"official", "blocked"};  // the order of aero::os::Stare
    std::printf("info: this PC is %ls (NT %u.%u, build %u, product type %u): %s%s\n", dReal.nume.c_str(), real.major, real.minor,
                real.build, real.tip, kStari[static_cast<int>(dReal.stare)], dReal.compat ? ", compatibility mode on" : "");
}

}  // namespace aero::test
