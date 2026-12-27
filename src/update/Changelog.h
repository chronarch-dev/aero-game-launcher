// Aero Game Launcher - the changelog an update package carries (changelog.json = changelog/<tag>.json of the repository, signed
// through the manifest: AgUpdate.h). The update window shows it before the install ("what this version brings"), and the launcher
// keeps the installed version's (update\changelog.json) to show once after the restart.
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace aero::update {

struct SectiuneChangelog {
    std::string titlu;                 // "New", "Squashed bugs" (or its translation, from "i18n"; as on the site)
    std::vector<std::string> randuri;  // UTF-8
};

struct Changelog {
    std::string eticheta;  // "V1.0 Build 33 (AQUA_APPIA) Beta update"
    std::string tip;       // "stable", "bugfix", "security", "beta", "alpha", "pre-release"
    std::string nota;      // what is said about this version above its changes (empty = nothing)
    std::string tag;       // "v0.9-build0" (empty when missing)
    std::vector<SectiuneChangelog> sectiuni;  // only the sections with lines, in the file's order
    std::string limba = "en";  // the language of "nota" and "sectiuni": "en", or the code of the "i18n" translation used
};

// {"label", "note", "sections": [{"title", "lines": [...]}], "i18n": {"ro": {"note", "sections"}, ...}}; anything else in the file
// is ignored. Limits (a signed file, still kept small for the window): 64 sections, 400 lines in all, 2000 characters per line.
// false = the English part is not that shape. limba = the launcher's language ("ro"): its "i18n" translation (the
// changelog is translated) is used only when it has the English shape: the same sections, the same
// number of lines in each, every title and line not empty, and a note when the English has one. Otherwise the English stays
// (changelog_registry.py and TestChangelogTradus stop such a file before it is ever signed; this is only the last guard).
bool CitesteChangelog(std::string_view json, Changelog& out, std::string_view limba = "en");

}  // namespace aero::update
