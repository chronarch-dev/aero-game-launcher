// Aero Game Launcher - the last online update check, kept only on this PC:
// <data>\update_check.json, one small file replaced whole at every online check (it never grows). The version card shows it and
// can delete it; it is never sent anywhere. What is in it is only about the check and this Windows: the time on this PC's clock,
// the result, where it stopped and Windows' error code, the Windows version and build, the version of winhttp.dll, the launcher's
// label and channel. Never a path, a user or PC name, an address (the reader refuses '\' and '/', so a path cannot hide in it).
// Why: on Windows 7 an update over the internet can fail at several steps (TLS 1.2 refused, the clock, the network); the step and
// the code say which, without asking the person anything.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

#include "update/Online.h"

namespace aero::update {

struct UltimaVerificare {
    std::string ora;        // "2026-12-07T16:32:05+02:00": this PC's clock (a wrong date breaks the secure connection)
    std::string rezultat;   // NumeStare(): "up_to_date", "no_secure_connection", ...
    std::string pas;        // RezultatOnline::unde: "feed:set_option", "package:read", ... ("" = it stopped nowhere)
    std::uint32_t cod = 0;  // Windows' error code there (12175 the secure channel, 87 a refused option); 0 = none
    std::uint32_t http = 0; // the HTTP status, when an answer came (0 = none)
    std::string windows;    // "Windows 7 SP1, build 7601"
    std::string winhttp;    // "6.1.7601.24000" ("" = not read)
    std::string launcher;   // "V0.9 Build 0 (ALEXANDRIA) Pre-release"
    std::string canal;      // "beta": the feed this launcher reads
};

const char* NumeStare(StareOnline s) noexcept;  // "up_to_date", "available", "downloaded", "no_connection", "no_secure_connection", ...

// A stopped check (the window closed) says nothing new: it is not recorded, the one before stays.
bool SeInregistreaza(StareOnline s) noexcept;

// The record of a check. `ora` from OraLocala(); the rest from the launcher (os::Decizie, VersiuneDllSistem, build::Label/Canal).
UltimaVerificare Inregistrare(const RezultatOnline& r, std::string ora, std::string windows, std::string winhttp, std::string launcher,
                              std::string canal);

std::string OraLocala();                         // now, on this PC's clock: "2026-12-07T16:32:05+02:00"
std::wstring OraAfisata(std::string_view ora);   // "2026-12-07 16:32:05 (UTC+02:00)"

std::wstring FisierUltimaVerificare(const std::wstring& date);  // <date>\update_check.json

std::string ScrieJson(const UltimaVerificare& u);                // indented, under 1 KB
bool CitesteJson(std::string_view json, UltimaVerificare& u);    // false: not ours or damaged (then nothing is shown)

bool Salveaza(const std::wstring& date, const UltimaVerificare& u, std::string* eroare);  // replaced whole (fs::ScrieFisier)
bool Incarca(const std::wstring& date, UltimaVerificare& u);     // false: none, or not readable
bool StergeUltimaVerificare(const std::wstring& date, std::string* eroare);  // true also when there was none

}  // namespace aero::update
