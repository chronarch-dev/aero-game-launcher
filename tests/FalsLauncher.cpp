// Tests - see FalsLauncher.h.
#include "FalsLauncher.h"

#include <windows.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <sstream>

#include "Consum.h"
#include "LucruPlaca.h"
#include "PornireLauncher.h"
#include "app/Cerinte.h"
#include "app/DirectXAparte.h"
#include "app/Locuri.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "common/WindowsVersion.h"
#include "launcher/SelftestExe.h"

namespace aero::test {
namespace {

namespace cerinte = app::cerinte;

std::wstring DosarExe() {
    wchar_t b[MAX_PATH] = {};
    const std::wstring s(b, GetModuleFileNameW(nullptr, b, MAX_PATH));
    return s.substr(0, s.find_last_of(L'\\'));
}

std::string CeMinte(const std::string& scenariu) {
    std::vector<std::uint8_t> b;
    std::string e, nume, ce;
    if (!fs::CitesteFisier(DosarExe() + L"\\false.txt", b, 1u << 16, &e)) return {};
    std::istringstream s(std::string(b.begin(), b.end()));
    while (s >> nume >> ce)
        if (nume == scenariu) return ce;
    return {};
}

bool Scrie(const std::wstring& cale, const std::string& text) {
    std::string e;
    return fs::ScrieFisier(cale, text.data(), text.size(), &e);
}

int Ruleaza(const app::Scenariu& s, const std::string& nivel, const app::Marime& marime) {
    // so that three runs are within 10% of one another; twice as much in the run in a window, so that its figures cannot be taken for those of a level
    const std::vector<unsigned char> memoria((marime.w == app::kProba.w ? 120u : 60u) << 20, 1);
    const std::wstring d = DosarExe() + L"\\data\\" + app::kDosarCerinte + L"\\" + s.nume;
    std::string e;
    if (!fs::PermiteDosar(d) || !fs::CreeazaDosare(d, &e)) return 9;
    // the library that the tool writes for it: with none the real one would have nothing to show, and what it uses would be too little
    const std::wstring biblioteca = DosarExe() + L"\\data\\" + app::kDosarCerinte + L"\\" + launcher::exe::kDosarBiblioteca + L"\\";
    for (const launcher::exe::FisierTest& f : launcher::exe::BibliotecaTest())
        if (GetFileAttributesW((biblioteca + f.cale).c_str()) == INVALID_FILE_ATTRIBUTES) return 8;
    const std::string minte = CeMinte(json::Utf8(s.nume));
    if (minte == "closed" && !SeInchide()) return 9;
    const bool software = minte == "software", proba = marime.w == app::kProba.w;
    cerinte::Pornit p{kFalsStartMs, software ? "Direct3D 11 software" : minte == "other_engine" ? "Direct3D 9" : "Direct3D 11", minte == "wrong_level" ? "another" : nivel, 0xb000, 2147483648u,
                      software, marime.w, minte == "wrong_size" ? marime.h - 1 : marime.h, minte == "covered_first"};
    std::unique_ptr<LucruPlaca> placa;  // as the real one: by the time it says that it has started, its first image has been drawn
    if (minte == "draws") {
        placa = std::make_unique<LucruPlaca>();
        placa->Lucreaza(50);
    }
    if (!Scrie(d + L"\\" + cerinte::kFisierPornit, InJson(p))) return 9;
    if (minte == "child")
        if (const HANDLE h = PornesteConsum({1, 0, 10})) CloseHandle(h);
    if (minte == "early") {
        Sleep(200);
        return 0;
    }
    const unsigned ms = s.secunde * 1000 + app::kPauzaLaCapatMs;  // as long as the real one: the tool has that long for its own readings
    static volatile unsigned ture = 0;
    if (placa) placa->LucreazaSauAsteapta(ms);
    else if (minte == "busy" || (minte == "probe_busy" && proba)) for (const ULONGLONG capat = GetTickCount64() + ms; GetTickCount64() < capat;) ture = ture + 1;
    else Sleep(ms);
    cerinte::Masurat m;
    m.videoVarf = m.videoAcum = static_cast<std::uint64_t>(kFalsVideoMb) << 20;
    m.videoWindows = static_cast<std::uint64_t>(kFalsVideoWindowsMb) << 20;
    m.placaMs = kFalsPlacaMs;
    m.cadruMs = kFalsCadruMs;
    m.cadrePierdute = kFalsPierdute;
    m.motor = minte == "engine" ? "Direct3D 9" : p.motor;
    m.acoperita = minte == "covered";
    if (!Scrie(d + L"\\" + cerinte::kFisierMasurat, minte == "garbage" ? "{\"video_now\":" : InJson(m))) return 9;
    static volatile unsigned char pastrata = 0;  // the memory is used to the end, or the compiler could leave it out
    pastrata = memoria.back();
    return minte == "exit_code" || (minte == "probe_exit_code" && proba) ? 3 : 0;
}

}  // namespace

std::wstring SemnDirectX() { return L"Local\\AeroTests.directx." + std::to_wstring(std::hash<std::wstring>{}(DosarExe())); }

std::optional<int> CaLauncher(const std::vector<std::wstring>& a) {
    const auto Dupa = [&](const wchar_t* ce) {
        const auto i = std::find(a.begin(), a.end(), ce);
        return i == a.end() || i + 1 == a.end() ? std::wstring() : *(i + 1);
    };
    if (!Dupa(L"--dummy-game").empty()) {
        if (CeMinte("dummy") == "draws") LucruPlaca().Lucreaza(300000);
        return Consuma({0, 50, 300});  // half a core: it must not be counted as somebody else's
    }
    if (const std::wstring placa = Dupa(app::kDirectX); !placa.empty()) {  // asked about DirectX (test_motor.cpp): these cards are none of Windows', each does one thing
        std::uint64_t care = 0;
        if (!app::PlacaDinText(placa, care)) return 2;
        const HANDLE semn = CreateEventW(nullptr, TRUE, FALSE, SemnDirectX().c_str());  // there for as long as this process is
        if (care == kPlacaCareAsteapta) Sleep(60000);
        if (care == kPlacaCareCrapa) TerminateProcess(GetCurrentProcess(), 0xC0000005);
        if (care == kPlacaCareMinte) return 12;
        if (care == kPlacaCareIntarzie) {
            Sleep(400);
            return app::InCod({12, 0xc100});
        }
        const int cod = app::RaspundeDirectX(care, os::Verifica().build >= 10240);
        if (semn) CloseHandle(semn);
        return cod;
    }
    const std::wstring scenariu = Dupa(L"--scenario");
    if (scenariu.empty() || std::find(a.begin(), a.end(), L"--portable") == a.end()) return std::nullopt;
    const auto Are = [&](const wchar_t* ce) { return std::find(a.begin(), a.end(), ce) != a.end(); };
    if (Are(L"--offscreen") && Are(L"--window-probe")) return 9;  // the real one refuses that
    for (const app::Scenariu& s : kScurte)
        if (scenariu == s.nume) return Ruleaza(s, json::Utf8(Dupa(L"--level")), Are(L"--offscreen") ? app::k4K : Are(L"--window-probe") ? app::kProba : app::kFullHd);
    return 9;
}

}  // namespace aero::test
