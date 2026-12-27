// Aero Game Launcher - the Windows check. See WindowsVersion.h.
#include "WindowsVersion.h"

#include <windows.h>
#include <winver.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "Dll.h"

namespace aero::os {
namespace {

struct NumeBuild {
    unsigned build;
    const wchar_t* versiune;
};

// The version names. An unknown build gets "(build N)".
constexpr NumeBuild kWindows10[] = {
    {10240, L"1507"}, {10586, L"1511"}, {14393, L"1607"}, {15063, L"1703"}, {16299, L"1709"}, {17134, L"1803"},
    {17763, L"1809"}, {18362, L"1903"}, {18363, L"1909"}, {19041, L"2004"}, {19042, L"20H2"}, {19043, L"21H1"},
    {19044, L"21H2"}, {19045, L"22H2"},
};
constexpr NumeBuild kWindows11[] = {
    {22000, L"21H2"}, {22621, L"22H2"}, {22631, L"23H2"}, {26100, L"24H2"}, {26200, L"25H2"}, {26300, L"26H2"}, {28000, L"26H1"},
};

template <std::size_t N>
const wchar_t* Cauta(const NumeBuild (&t)[N], unsigned build) noexcept {
    for (const NumeBuild& x : t)
        if (x.build == build) return x.versiune;
    return nullptr;
}

std::wstring CuVersiune(const wchar_t* baza, const wchar_t* versiune, unsigned build) {
    std::wstring s = baza;
    if (versiune) {
        s += L' ';
        s += versiune;
    } else {
        s += L" (build ";
        s += std::to_wstring(build);
        s += L')';
    }
    return s;
}

std::wstring NumeNt(unsigned major, unsigned minor) {
    return L"Windows NT " + std::to_wstring(major) + L'.' + std::to_wstring(minor);
}

// Windows Server (any version) and domain controllers: blocked, named as precisely as the build allows
std::wstring NumeServer(const Profil& p) {
    std::wstring s;
    if (p.major == 5 && p.minor == 2) s = L"Windows Server 2003";
    else if (p.major == 6 && p.minor == 0) s = L"Windows Server 2008";
    else if (p.major == 6 && p.minor == 1) s = L"Windows Server 2008 R2";
    else if (p.major == 6 && p.minor == 2) s = L"Windows Server 2012";
    else if (p.major == 6 && p.minor == 3) s = L"Windows Server 2012 R2";
    else if (p.major == 10 && p.minor == 0 && p.build == 14393) s = L"Windows Server 2016";
    else if (p.major == 10 && p.minor == 0 && p.build == 17763) s = L"Windows Server 2019";
    else if (p.major == 10 && p.minor == 0 && p.build == 20348) s = L"Windows Server 2022";
    else if (p.major == 10 && p.minor == 0 && p.build == 26100) s = L"Windows Server 2025";
    else s = L"Windows Server";
    if (p.tip == 2) s += L" (domain controller)";
    return s;
}

Decizie Cu(Stare stare, std::wstring nume, const Profil& p, bool compat) {
    Decizie d;
    d.stare = stare;
    d.nume = std::move(nume);
    d.build = p.build;
    d.compat = compat;
    return d;
}

// ---- the message, in 25 languages. {nume} and {build} are filled in. ----
struct Texte {
    const wchar_t* regula;  // which Windows versions it runs on
    const wchar_t* pc;      // this PC: {nume} (build {build})
    const wchar_t* nimic;   // nothing was installed or changed
};

constexpr Texte kEn = {
    L"Aero Game Launcher runs on Windows 7 SP1, Windows 10 (version 1507 to 22H2) and Windows 11 (21H2 or newer).",
    L"This PC: {nume} (build {build}).",
    L"Nothing was installed or changed."};
constexpr Texte kRo = {
    L"Aero Game Launcher rulează pe Windows 7 SP1, Windows 10 (versiunea 1507 până la 22H2) și Windows 11 (21H2 sau mai nou).",
    L"Acest PC: {nume} (build {build}).",
    L"Nu s-a instalat și nu s-a schimbat nimic."};
constexpr Texte kDe = {
    L"Aero Game Launcher läuft unter Windows 7 SP1, Windows 10 (Version 1507 bis 22H2) und Windows 11 (21H2 oder neuer).",
    L"Dieser PC: {nume} (Build {build}).",
    L"Es wurde nichts installiert oder geändert."};
constexpr Texte kFr = {
    L"Aero Game Launcher fonctionne sous Windows 7 SP1, Windows 10 (version 1507 à 22H2) et Windows 11 (21H2 ou plus récent).",
    L"Ce PC : {nume} (build {build}).",
    L"Rien n’a été installé ni modifié."};
constexpr Texte kEs = {
    L"Aero Game Launcher funciona en Windows 7 SP1, Windows 10 (versión 1507 a 22H2) y Windows 11 (21H2 o posterior).",
    L"Este PC: {nume} (compilación {build}).",
    L"No se ha instalado ni cambiado nada."};
constexpr Texte kIt = {
    L"Aero Game Launcher funziona su Windows 7 SP1, Windows 10 (versione da 1507 a 22H2) e Windows 11 (21H2 o successive).",
    L"Questo PC: {nume} (build {build}).",
    L"Non è stato installato né modificato nulla."};
constexpr Texte kPtPt = {
    L"O Aero Game Launcher funciona no Windows 7 SP1, no Windows 10 (versão 1507 a 22H2) e no Windows 11 (21H2 ou mais recente).",
    L"Este PC: {nume} (compilação {build}).",
    L"Nada foi instalado nem alterado."};
constexpr Texte kPtBr = {
    L"O Aero Game Launcher funciona no Windows 7 SP1, no Windows 10 (versão 1507 a 22H2) e no Windows 11 (21H2 ou mais recente).",
    L"Este PC: {nume} (build {build}).",
    L"Nada foi instalado nem alterado."};
constexpr Texte kNl = {
    L"Aero Game Launcher werkt op Windows 7 SP1, Windows 10 (versie 1507 tot en met 22H2) en Windows 11 (21H2 of nieuwer).",
    L"Deze pc: {nume} (build {build}).",
    L"Er is niets geïnstalleerd of gewijzigd."};
constexpr Texte kPl = {
    L"Aero Game Launcher działa w systemach Windows 7 SP1, Windows 10 (wersje od 1507 do 22H2) i Windows 11 (21H2 lub nowszy).",
    L"Ten komputer: {nume} (kompilacja {build}).",
    L"Niczego nie zainstalowano ani nie zmieniono."};
constexpr Texte kCs = {
    L"Aero Game Launcher funguje ve Windows 7 SP1, Windows 10 (verze 1507 až 22H2) a Windows 11 (21H2 nebo novější).",
    L"Tento počítač: {nume} (sestavení {build}).",
    L"Nic nebylo nainstalováno ani změněno."};
constexpr Texte kHu = {
    L"Az Aero Game Launcher Windows 7 SP1, Windows 10 (1507-es verziótól 22H2-ig) és Windows 11 (21H2 vagy újabb) rendszeren fut.",
    L"Ez a számítógép: {nume} (build: {build}).",
    L"Semmi nem lett telepítve vagy megváltoztatva."};
constexpr Texte kEl = {
    L"Το Aero Game Launcher λειτουργεί σε Windows 7 SP1, Windows 10 (έκδοση 1507 έως 22H2) και Windows 11 (21H2 ή νεότερη).",
    L"Αυτός ο υπολογιστής: {nume} (έκδοση δόμησης {build}).",
    L"Δεν εγκαταστάθηκε και δεν άλλαξε τίποτα."};
constexpr Texte kBg = {
    L"Aero Game Launcher работи на Windows 7 SP1, Windows 10 (версия от 1507 до 22H2) и Windows 11 (21H2 или по-нова).",
    L"Този компютър: {nume} (компилация {build}).",
    L"Нищо не е инсталирано или променено."};
constexpr Texte kSv = {
    L"Aero Game Launcher fungerar på Windows 7 SP1, Windows 10 (version 1507 till 22H2) och Windows 11 (21H2 eller senare).",
    L"Den här datorn: {nume} (build {build}).",
    L"Ingenting har installerats eller ändrats."};
constexpr Texte kDa = {
    L"Aero Game Launcher kører på Windows 7 SP1, Windows 10 (version 1507 til 22H2) og Windows 11 (21H2 eller nyere).",
    L"Denne pc: {nume} (build {build}).",
    L"Intet er blevet installeret eller ændret."};
constexpr Texte kFi = {
    L"Aero Game Launcher toimii Windows 7 SP1:ssä, Windows 10:ssä (versiot 1507–22H2) ja Windows 11:ssä (21H2 tai uudempi).",
    L"Tämä tietokone: {nume} (koontiversio {build}).",
    L"Mitään ei asennettu eikä muutettu."};
constexpr Texte kNo = {
    L"Aero Game Launcher kjører på Windows 7 SP1, Windows 10 (versjon 1507 til 22H2) og Windows 11 (21H2 eller nyere).",
    L"Denne PC-en: {nume} (build {build}).",
    L"Ingenting ble installert eller endret."};
constexpr Texte kUk = {
    L"Aero Game Launcher працює у Windows 7 SP1, Windows 10 (версії від 1507 до 22H2) і Windows 11 (21H2 або новіша).",
    L"Цей ПК: {nume} (збірка {build}).",
    L"Нічого не встановлено й не змінено."};
constexpr Texte kRu = {
    L"Aero Game Launcher работает в Windows 7 SP1, Windows 10 (версии с 1507 по 22H2) и Windows 11 (21H2 или новее).",
    L"Этот компьютер: {nume} (сборка {build}).",
    L"Ничего не было установлено или изменено."};
constexpr Texte kTr = {
    L"Aero Game Launcher; Windows 7 SP1, Windows 10 (1507 ile 22H2 arası sürümler) ve Windows 11 (21H2 veya daha yenisi) üzerinde çalışır.",
    L"Bu bilgisayar: {nume} (derleme {build}).",
    L"Hiçbir şey yüklenmedi veya değiştirilmedi."};
constexpr Texte kAr = {
    L"يعمل Aero Game Launcher على Windows 7 SP1 وWindows 10 (الإصدار 1507 إلى 22H2) وWindows 11 (21H2 أو أحدث).",
    L"هذا الكمبيوتر: {nume} (البنية {build}).",
    L"لم يُثبَّت أو يُغيَّر أي شيء."};
constexpr Texte kZhHans = {
    L"Aero Game Launcher 可在 Windows 7 SP1、Windows 10（版本 1507 至 22H2）和 Windows 11（21H2 或更高版本）上运行。",
    L"此电脑：{nume}（内部版本 {build}）。",
    L"未安装或更改任何内容。"};
constexpr Texte kJa = {
    L"Aero Game Launcher は Windows 7 SP1、Windows 10 (バージョン 1507 ～ 22H2)、Windows 11 (21H2 以降) で動作します。",
    L"この PC: {nume} (ビルド {build})",
    L"何もインストールまたは変更されていません。"};
constexpr Texte kKo = {
    L"Aero Game Launcher는 Windows 7 SP1, Windows 10(버전 1507~22H2), Windows 11(21H2 이상)에서 실행됩니다.",
    L"이 PC: {nume}(빌드 {build})",
    L"아무것도 설치하거나 변경하지 않았습니다."};

const Texte& TextePentru(unsigned short langId) noexcept {
    const unsigned primar = langId & 0x3FFu;  // PRIMARYLANGID
    const unsigned sub = langId >> 10;        // SUBLANGID
    switch (primar) {
        case LANG_ROMANIAN: return kRo;
        case LANG_GERMAN: return kDe;
        case LANG_FRENCH: return kFr;
        case LANG_SPANISH: return kEs;
        case LANG_ITALIAN: return kIt;
        case LANG_PORTUGUESE: return sub == SUBLANG_PORTUGUESE_BRAZILIAN ? kPtBr : kPtPt;
        case LANG_DUTCH: return kNl;
        case LANG_POLISH: return kPl;
        case LANG_CZECH: return kCs;
        case LANG_HUNGARIAN: return kHu;
        case LANG_GREEK: return kEl;
        case LANG_BULGARIAN: return kBg;
        case LANG_SWEDISH: return kSv;
        case LANG_DANISH: return kDa;
        case LANG_FINNISH: return kFi;
        case LANG_NORWEGIAN: return kNo;  // bokmål and nynorsk
        case LANG_UKRAINIAN: return kUk;
        case LANG_RUSSIAN: return kRu;
        case LANG_TURKISH: return kTr;
        case LANG_ARABIC: return kAr;
        // only Simplified Chinese is one of the 25 (China, Singapore); Traditional falls back to English
        case LANG_CHINESE: return (sub == SUBLANG_CHINESE_SIMPLIFIED || sub == SUBLANG_CHINESE_SINGAPORE) ? kZhHans : kEn;
        case LANG_JAPANESE: return kJa;
        case LANG_KOREAN: return kKo;
        default: return kEn;
    }
}

void Inlocuieste(std::wstring& s, const wchar_t* ce, const std::wstring& cu) {
    const std::wstring c = ce;
    const std::size_t i = s.find(c);
    if (i != std::wstring::npos) s.replace(i, c.size(), cu);
}

struct Trei {
    unsigned major = 0, minor = 0, build = 0;
};

// NT 6.x: the file version of ntdll.dll in the system folder (its build decides). Zeros if it cannot be read.
Trei VersiuneNtdll() noexcept {
    try {
        wchar_t dir[MAX_PATH] = {};
        const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) return {};
        std::wstring cale(dir, n);
        cale += L"\\ntdll.dll";
        const FunctiiVersiuneDll* v = FunctiiVersiune();  // version.dll from System32, never imported
        if (!v) return {};
        DWORD ignorat = 0;
        const DWORD marime = v->marime(cale.c_str(), &ignorat);
        if (marime == 0) return {};
        std::vector<std::uint8_t> buf(marime);
        if (!v->citeste(cale.c_str(), 0, marime, buf.data())) return {};
        VS_FIXEDFILEINFO* fi = nullptr;
        UINT lung = 0;
        if (!v->cauta(buf.data(), L"\\", reinterpret_cast<void**>(&fi), &lung) || fi == nullptr || lung < sizeof(VS_FIXEDFILEINFO))
            return {};
        return {HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS)};
    } catch (...) {
        return {};
    }
}

// KUSER_SHARED_DATA: mapped read-only by the kernel into every process, at the same address in 32 and 64 bits
unsigned Kuser(std::size_t offset) noexcept {
    const volatile std::uint8_t* k = reinterpret_cast<const volatile std::uint8_t*>(static_cast<std::uintptr_t>(0x7FFE0000u));
    return static_cast<unsigned>(*reinterpret_cast<const volatile std::uint32_t*>(k + offset));
}

Trei VersiuneRtl() noexcept {
    using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    const auto rtl = nt ? reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlGetVersion"))) : nullptr;
    RTL_OSVERSIONINFOW vi = {};
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (!rtl || rtl(&vi) != 0) return {};
    return {vi.dwMajorVersion, vi.dwMinorVersion, vi.dwBuildNumber & 0xFFFFu};
}

}  // namespace

Decizie Decide(const Profil& p) {
    // the compatibility mode: RtlGetVersion lies, the sources above do not. Only noted, never decides.
    const bool compat = p.rtlMajor != 0 &&
                        (p.rtlMajor != p.major || p.rtlMinor != p.minor || (p.build != 0 && p.rtlBuild != p.build));

    if (p.wine) return Cu(Stare::Blocat, L"Wine", p, compat);
    if (p.tip != 1) {
        // a server, a domain controller, or a product type Windows did not mark as valid: not "7, 10 or 11"
        return Cu(Stare::Blocat, p.tip == 0 ? NumeNt(p.major, p.minor) : NumeServer(p), p, compat);
    }
    if (p.major < 6) {
        std::wstring nume = (p.major == 5 && p.minor == 0)   ? std::wstring(L"Windows 2000")
                            : (p.major == 5 && p.minor == 1) ? std::wstring(L"Windows XP")
                            : (p.major == 5 && p.minor == 2) ? std::wstring(L"Windows XP x64")
                                                             : NumeNt(p.major, p.minor);
        return Cu(Stare::Blocat, std::move(nume), p, compat);
    }
    if (p.major == 6) {
        switch (p.minor) {
            case 0: return Cu(Stare::Blocat, L"Windows Vista", p, compat);
            case 1:
                if (p.build >= 7601) return Cu(Stare::Oficial, L"Windows 7 SP1", p, compat);
                // 7600 = Windows 7 without SP1: blocked, like Vista and 8 (SP1 is required). An unreadable build (0) is blocked
                // too: SP1 cannot be proven, and a version that cannot be read must never open the door.
                if (p.build == 7600 || p.build == 0) return Cu(Stare::Blocat, L"Windows 7", p, compat);
                return Cu(Stare::Blocat, L"Windows 7 (pre-release)", p, compat);
            case 2: return Cu(Stare::Blocat, L"Windows 8", p, compat);
            case 3: return Cu(Stare::Blocat, L"Windows 8.1", p, compat);
            default: return Cu(Stare::Blocat, L"Windows 10 Technical Preview", p, compat);  // 6.4: the first Windows 10 previews
        }
    }
    if (p.major == 10 && p.minor == 0) {
        const unsigned b = p.build;
        if (b >= 22000) return Cu(Stare::Oficial, CuVersiune(L"Windows 11", Cauta(kWindows11, b), b), p, compat);
        if (b >= 10240 && b <= 19045) return Cu(Stare::Oficial, CuVersiune(L"Windows 10", Cauta(kWindows10, b), b), p, compat);
        if (b < 10240) return Cu(Stare::Blocat, L"Windows 10 Technical Preview", p, compat);
        return Cu(Stare::Blocat, L"Windows 10 Insider Preview", p, compat);  // 19046-21999
    }
    // a future Windows (NT 11 or newer, or 10.x with x > 0): "and the future versions"
    if (p.major >= 10) return Cu(Stare::Oficial, L"Windows (NT " + std::to_wstring(p.major) + L'.' + std::to_wstring(p.minor) + L')', p, compat);
    return Cu(Stare::Blocat, NumeNt(p.major, p.minor), p, compat);  // NT 7, 8, 9 never existed
}

Profil Citeste() noexcept {
    Profil p;
    p.major = Kuser(0x26C);
    p.minor = Kuser(0x270);
    p.tip = (Kuser(0x268) & 0xFFu) != 0 ? Kuser(0x264) : 0u;
    p.build = p.major >= 10 ? Kuser(0x260) & 0xFFFFu : VersiuneNtdll().build;
    if (const HMODULE nt = GetModuleHandleW(L"ntdll.dll")) p.wine = GetProcAddress(nt, "wine_get_version") != nullptr;
    const Trei r = VersiuneRtl();
    p.rtlMajor = r.major;
    p.rtlMinor = r.minor;
    p.rtlBuild = r.build;
    return p;
}

Decizie Verifica() { return Decide(Citeste()); }

Surse CitesteSurse() noexcept {
    Surse s;
    s.kMajor = Kuser(0x26C);
    s.kMinor = Kuser(0x270);
    if (s.kMajor >= 10) {
        s.kBuild = Kuser(0x260) & 0xFFFFu;
    } else {
        const Trei n = VersiuneNtdll();
        s.ntMajor = n.major;
        s.ntMinor = n.minor;
        s.ntBuild = n.build;
    }
    const Trei r = VersiuneRtl();
    s.rtlMajor = r.major;
    s.rtlMinor = r.minor;
    s.rtlBuild = r.build;
    return s;
}

bool SePotrivesc(const Surse& s, bool& compat) noexcept {
    const unsigned build = s.kMajor >= 10 ? s.kBuild : s.ntBuild;
    compat = s.rtlMajor != 0 && (s.rtlMajor != s.kMajor || s.rtlMinor != s.kMinor || (build != 0 && s.rtlBuild != build));
    if (s.kMajor == 0 || s.rtlMajor == 0 || build == 0) return false;
    return s.kMajor >= 10 || (s.ntMajor == s.kMajor && s.ntMinor == s.kMinor);
}

std::wstring MesajBlocat(const Decizie& d, unsigned short langId) {
    const Texte& t = TextePentru(langId);
    std::wstring pc = t.pc;
    Inlocuieste(pc, L"{nume}", d.nume);
    Inlocuieste(pc, L"{build}", d.build ? std::to_wstring(d.build) : std::wstring(L"?"));
    std::wstring m = t.regula;
    m += L"\n\n";
    m += pc;
    m += L"\n";
    m += t.nimic;
    return m;
}

unsigned int StilMesajBlocat(unsigned short langId) {
    UINT stil = MB_OK | MB_ICONERROR | MB_SETFOREGROUND;
    if (PRIMARYLANGID(langId) == LANG_ARABIC) stil |= MB_RTLREADING | MB_RIGHT;
    return stil;
}

Decizie VerificaLaPornire() {
    DoarDllurileSistemului();  // before anything that can make Windows load a DLL: the message below is a window already
    Decizie d = Verifica();
    if (d.stare == Stare::Blocat) {
        const LANGID lang = GetUserDefaultUILanguage();
        MessageBoxW(nullptr, MesajBlocat(d, lang).c_str(), L"Aero Game Launcher", StilMesajBlocat(lang));
        ExitProcess(1);
    }
    return d;
}

}  // namespace aero::os
