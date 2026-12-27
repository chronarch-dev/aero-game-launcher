// Aero Game Launcher - the selftest's update groups (upd, upd.over). Everything happens in a folder of the data
// folder (removed at the end), with packages the test makes itself and signs with a throw-away key (random bytes, forgotten when it
// ends; the launcher's own key is never used to sign and never trusts these packages). The same code the updater and the
// installer run: update/AgUpdate (the checks), update/Tranzactie (the transaction, the rollback), update/Instalator (the installer).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace aero::launcher {

// data\su, and in it "J", the folder a person "chose" for a portable copy: short, because these tests install a launcher inside the data
// folder of another one, and must still work in every folder an update fits in (update/LimiteCai.h). AeroTests runs them in the longest one.
inline constexpr wchar_t kDosarUpdate[] = L"su";

struct VerificareUpdate {
    std::string nume;
    bool ok = false;
    std::int64_t ms = 0;
    std::string detaliu;
};

// upd: a good package accepted; a bad signature, a cut file, a file changed after signing, an older version, the other Windows
// refused; a failed install rolled back; a good install. upd.over: the installer over an old portable install (the data stays, the
// label changes; over a newer version it asks first) and the uninstaller's files (the program goes, the data stays).
std::vector<VerificareUpdate> TesteUpdate(const std::wstring& dosar, bool upd, bool peste);

}  // namespace aero::launcher
