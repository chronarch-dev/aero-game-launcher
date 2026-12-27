// Aero Game Launcher - which folder a path really leads to (fs::CaleReala), asked once and remembered. Asking opens the folder: a disk that sleeps
// or a server that is gone holds the one who asks, for seconds. So only the search's own thread asks (Afla); the window compares what the last search
// found out, and never waits for a disk.
#pragma once
#include <map>
#include <string>

namespace aero::app {

class CaiReale {
public:
    void Afla(const std::wstring& cale);  // asks Windows, once for each path
    // what is known, without asking: the path as it is written when nobody asked about it yet
    std::wstring Stiuta(const std::wstring& cale) const;
    // the same folder: written the same, or known to be the same by another way (a junction, a SUBST letter)
    bool Aceeasi(const std::wstring& a, const std::wstring& b) const;
    // what nobody asked this one, as an older one knew it
    void Completeaza(const CaiReale& dinainte) { reale_.insert(dinainte.reale_.begin(), dinainte.reale_.end()); }

private:
    std::map<std::wstring, std::wstring> reale_;  // the path in lower case -> the folder itself
};

}  // namespace aero::app
