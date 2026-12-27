// Aero Game Launcher - see CaiReale.h.
#include "app/CaiReale.h"

#include <windows.h>

#include "common/Fs.h"

namespace aero::app {
namespace {

std::wstring Mic(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}

bool Egale(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }

}  // namespace

void CaiReale::Afla(const std::wstring& cale) {
    const auto [loc, nou] = reale_.try_emplace(Mic(cale));
    if (nou) loc->second = fs::CaleReala(cale);
}

std::wstring CaiReale::Stiuta(const std::wstring& cale) const {
    const auto i = reale_.find(Mic(cale));
    return i == reale_.end() ? cale : i->second;
}

bool CaiReale::Aceeasi(const std::wstring& a, const std::wstring& b) const { return Egale(a, b) || Egale(Stiuta(a), Stiuta(b)); }

}  // namespace aero::app
