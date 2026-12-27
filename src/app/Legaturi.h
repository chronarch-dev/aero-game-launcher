// Aero Game Launcher - the only addresses the launcher opens in the browser (the version card's links, the paragraph links of
// "About the project"). Built here, never taken from data: a game's name or a file cannot become a link.
#pragma once
#include <string>
#include <string_view>

namespace aero::app {

// These two are written here and nowhere else: tools/new_release.py reads them from this file, and AeroTests compares the site's own with them
inline constexpr const wchar_t* kSite = L"https://aerogamelauncher.pages.dev";
inline constexpr const wchar_t* kDepozit = L"chronarch-dev/aero-game-launcher";  // the GitHub repository, "owner/name"

// "#/story" in Romanian ("ro") -> ".../ro/story/": each page of the site has a folder in each of its languages. "" = the site itself, which finds the language alone
inline std::wstring LegaturaSite(std::wstring_view pagina, std::string_view limba) {
    std::wstring u = kSite;
    if (pagina.rfind(L"#/", 0) == 0) pagina.remove_prefix(2);
    if (!pagina.empty()) {
        u += L"/";
        u.append(limba.begin(), limba.end());
        u += L"/";
        u += pagina;
        u += L"/";
    }
    return u;
}
// The only outside pages a paragraph may link to: Microsoft's own pages for KB3140245 (the Windows 7 help on the version card).
// We link to them and host nothing of Microsoft's.
inline constexpr const wchar_t* kArticolKB3140245 = L"https://support.microsoft.com/kb/3140245";
inline constexpr const wchar_t* kCatalogKB3140245 = L"https://www.catalog.update.microsoft.com/Search.aspx?q=KB3140245";

// A paragraph's link ("[text](#/page)" or one of the two addresses above, exactly) -> the address opened; anything else -> "".
inline std::wstring LegaturaParagraf(std::wstring_view u, std::string_view limba) {
    if (u.rfind(L"#/", 0) == 0) return LegaturaSite(u, limba);
    if (u == kArticolKB3140245 || u == kCatalogKB3140245) return std::wstring(u);
    return {};
}
inline std::wstring LegaturaCod() { return std::wstring(L"https://github.com/") + kDepozit; }
inline std::wstring LegaturaLicenta() { return LegaturaCod() + L"/blob/main/LICENSE"; }

}  // namespace aero::app
