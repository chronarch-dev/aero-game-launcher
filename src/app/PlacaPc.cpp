// Aero Game Launcher - see PlacaPc.h.
#include "app/PlacaPc.h"

#include <dxgi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <winternl.h>

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <string_view>

#pragma warning(push)
#pragma warning(disable : 4201 4324)  // Windows' own header: structures without a name, and padding it asks for
#include <d3dkmthk.h>
#pragma warning(pop)

#include "common/Dll.h"

namespace aero::app {
namespace {

using PFabrica = HRESULT(WINAPI*)(REFIID, void**);
using PStatistici = decltype(&D3DKMTQueryStatistics);

// Windows writes the answer in the question itself. A newer one may know of more fields than this header does: there is room for them
union Intrebare {
    D3DKMT_QUERYSTATISTICS q;
    unsigned char loc[sizeof(D3DKMT_QUERYSTATISTICS) + 4096];
};

bool Intreaba(Intrebare& i) {
    static const auto statistici = Functie<PStatistici>(IncarcaDllSistem(L"gdi32.dll"), "D3DKMTQueryStatistics");
    return statistici && statistici(&i.q) >= 0;
}
Intrebare Despre(std::uint64_t placa, D3DKMT_QUERYSTATISTICS_TYPE ce) {
    Intrebare i;
    std::memset(&i, 0, sizeof i);
    i.q.Type = ce;
    i.q.AdapterLuid = LUID{static_cast<DWORD>(placa), static_cast<LONG>(static_cast<std::uint32_t>(placa >> 32))};
    return i;
}

std::vector<std::uint64_t> CautaPlacile() {
    std::vector<std::uint64_t> r;
    const auto fabrica = Functie<PFabrica>(IncarcaDllSistem(L"dxgi.dll"), "CreateDXGIFactory1");
    IDXGIFactory1* f = nullptr;
    if (!fabrica || FAILED(fabrica(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f)))) return r;
    IDXGIAdapter1* a = nullptr;
    for (UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND && a; ++i) {
        DXGI_ADAPTER_DESC1 d{};
        if (SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            r.push_back(static_cast<std::uint64_t>(static_cast<std::uint32_t>(d.AdapterLuid.HighPart)) << 32 | d.AdapterLuid.LowPart);
        a->Release();
        a = nullptr;
    }
    f->Release();
    return r;
}

std::uint64_t Ceas() {
    LARGE_INTEGER f{}, t{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    const auto frecventa = static_cast<std::uint64_t>(f.QuadPart), acum = static_cast<std::uint64_t>(t.QuadPart);
    return acum / frecventa * 10000000 + acum % frecventa * 10000000 / frecventa;
}

std::optional<std::uint32_t> CateMotoare(std::uint64_t placa) {
    Intrebare i = Despre(placa, D3DKMT_QUERYSTATISTICS_ADAPTER);
    if (!Intreaba(i)) return std::nullopt;
    return i.q.QueryResult.AdapterInformation.NodeCount;
}
std::optional<std::int64_t> TimpulMotorului(std::uint64_t placa, std::uint32_t nod, HANDLE proces) {
    Intrebare i = Despre(placa, proces ? D3DKMT_QUERYSTATISTICS_PROCESS_NODE : D3DKMT_QUERYSTATISTICS_NODE);
    i.q.hProcess = proces;
    if (proces) i.q.QueryProcessNode.NodeId = nod;
    else i.q.QueryNode.NodeId = nod;
    if (!Intreaba(i)) return std::nullopt;
    return proces ? i.q.QueryResult.ProcessNodeInformation.RunningTime.QuadPart : i.q.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;
}
// The cards are looked for once: they do not come and go while a PC is measured; after a driver starts again the old ones do not answer, and that is seen
const std::vector<std::uint64_t>& Placile() {
    static const std::vector<std::uint64_t> placi = CautaPlacile();
    return placi;
}
IntrebariPlaca Windows(const std::function<std::optional<std::int64_t>(std::uint64_t, std::uint32_t)>& timp) { return {Placile(), CateMotoare, timp}; }

// The counters of the engines, of every program, all of them read at once; none = this Windows has none (before Windows 10 1709), or they do not answer
void PeContoare(const std::function<void(const PDH_RAW_COUNTER_ITEM_W&)>& vede) {
    static const HMODULE dll = IncarcaDllSistem(L"pdh.dll");  // not imported: Windows 7 would look for it next to the exe first
    static const auto deschide = Functie<decltype(&PdhOpenQueryW)>(dll, "PdhOpenQueryW");
    static const auto adauga = Functie<decltype(&PdhAddEnglishCounterW)>(dll, "PdhAddEnglishCounterW");
    static const auto aduna = Functie<decltype(&PdhCollectQueryData)>(dll, "PdhCollectQueryData");
    static const auto ia = Functie<decltype(&PdhGetRawCounterArrayW)>(dll, "PdhGetRawCounterArrayW");
    static const auto inchide = Functie<decltype(&PdhCloseQuery)>(dll, "PdhCloseQuery");
    PDH_HQUERY q = nullptr;
    PDH_HCOUNTER c = nullptr;
    if (!deschide || !adauga || !aduna || !ia || !inchide || deschide(nullptr, 0, &q) != ERROR_SUCCESS) return;
    DWORD octeti = 0, n = 0;
    if (adauga(q, L"\\GPU Engine(*)\\Running Time", 0, &c) == ERROR_SUCCESS && aduna(q) == ERROR_SUCCESS && ia(c, &octeti, &n, nullptr) == static_cast<PDH_STATUS>(PDH_MORE_DATA)) {
        std::vector<std::uint64_t> loc(octeti / sizeof(std::uint64_t) + 1);
        auto* const x = reinterpret_cast<PDH_RAW_COUNTER_ITEM_W*>(loc.data());
        if (ia(c, &octeti, &n, x) == ERROR_SUCCESS)
            for (DWORD i = 0; i < n; ++i) vede(x[i]);
    }
    inchide(q);
}
std::vector<MotorPlaca> Contoare(DWORD pid) {
    std::vector<MotorPlaca> r;
    PeContoare([&](const PDH_RAW_COUNTER_ITEM_W& x) {
        DWORD alCui = 0;
        MotorPlaca m;
        if ((x.RawValue.CStatus != PDH_CSTATUS_VALID_DATA && x.RawValue.CStatus != PDH_CSTATUS_NEW_DATA) || !CitesteContor(x.szName, alCui, m) || alCui != pid) return;
        m.timp = static_cast<std::uint64_t>(std::max<LONGLONG>(x.RawValue.FirstValue, 0));
        r.push_back(m);
    });
    return r;
}

bool AceleasiMotoare(const TimpiPlaca& a, const TimpiPlaca& b) {
    return a.motoare.size() == b.motoare.size() &&
           std::equal(a.motoare.begin(), a.motoare.end(), b.motoare.begin(), [](const MotorPlaca& x, const MotorPlaca& y) { return x.placa == y.placa && x.nod == y.nod; });
}

}  // namespace

std::optional<TimpiPlaca> CitestePlaca(const IntrebariPlaca& windows, bool unProgram) {
    TimpiPlaca r;
    r.ceas = Ceas();
    bool raspuns = false;
    for (const std::uint64_t placa : windows.placi) {
        const std::optional<std::uint32_t> n = windows.motoare(placa);
        if (!n || *n == 0 || *n > 256) return std::nullopt;  // no card has so many: these are not the fields that were expected
        for (std::uint32_t nod = 0; nod < *n; ++nod) {
            const std::optional<std::int64_t> t = windows.timp(placa, nod);
            if (!t && !unProgram) return std::nullopt;
            raspuns = raspuns || t;
            r.motoare.push_back({placa, nod, static_cast<std::uint64_t>(std::max<std::int64_t>(t.value_or(0), 0)), t.has_value()});
        }
    }
    return raspuns ? std::optional(r) : std::nullopt;
}
std::optional<TimpiPlaca> PlacaAcum() {
    return CitestePlaca(Windows([](std::uint64_t placa, std::uint32_t nod) { return TimpulMotorului(placa, nod, nullptr); }), false);
}
std::optional<TimpiPlaca> PlacaAcum(HANDLE proces) {
    if (!proces) return std::nullopt;
    return CitestePlaca(Windows([proces](std::uint64_t placa, std::uint32_t nod) { return TimpulMotorului(placa, nod, proces); }), true);
}
std::optional<TimpiPlaca> PlacaProgram(DWORD pid) {
    if (const HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid)) {
        const std::optional<TimpiPlaca> r = PlacaAcum(p);
        CloseHandle(p);
        if (r) return r;
    }
    return PlacaDinContoare(pid);
}
std::optional<TimpiPlaca> PlacaDinContoare(DWORD pid) {
    const std::vector<MotorPlaca> ale = Contoare(pid);
    return CitestePlaca(Windows([&ale](std::uint64_t placa, std::uint32_t nod) -> std::optional<std::int64_t> {
        for (const MotorPlaca& m : ale)
            if (m.placa == placa && m.nod == nod) return static_cast<std::int64_t>(m.timp);
        return std::nullopt;
    }), true);
}

bool CitesteContor(const wchar_t* nume, DWORD& pid, MotorPlaca& motor) {
    unsigned long p = 0, sus = 0, jos = 0, bucata = 0, nod = 0;
    if (!nume || swscanf_s(nume, L"pid_%lu_luid_0x%lx_0x%lx_phys_%lu_eng_%lu_", &p, &sus, &jos, &bucata, &nod) != 5 || bucata != 0) return false;
    pid = p;
    motor = {std::uint64_t{sus} << 32 | jos, nod, 0};
    return true;
}

std::optional<double> AltiiPlaca(const TimpiPlaca& a, const TimpiPlaca& b, const std::vector<std::pair<TimpiPlaca, TimpiPlaca>>& aleNoastre) {
    if (b.ceas <= a.ceas || a.motoare.empty() || !AceleasiMotoare(a, b)) return std::nullopt;
    double celMaiMult = 0;
    bool raspuns = false;
    for (std::size_t i = 0; i < a.motoare.size(); ++i) {
        if (b.motoare[i].timp < a.motoare[i].timp || a.motoare[i].stiut != b.motoare[i].stiut) return std::nullopt;
        if (!a.motoare[i].stiut) continue;  // MotoareMute
        raspuns = true;
        std::uint64_t alLor = b.motoare[i].timp - a.motoare[i].timp;
        for (const auto& [inainte, dupa] : aleNoastre) {
            if (!AceleasiMotoare(a, inainte) || !AceleasiMotoare(a, dupa) || dupa.motoare[i].timp < inainte.motoare[i].timp || inainte.motoare[i].stiut != dupa.motoare[i].stiut) continue;  // stays among the others
            alLor -= std::min(alLor, dupa.motoare[i].timp - inainte.motoare[i].timp);
        }
        celMaiMult = std::max(celMaiMult, 100.0 * static_cast<double>(alLor) / static_cast<double>(b.ceas - a.ceas));
    }
    if (!raspuns) return std::nullopt;
    return std::min(celMaiMult, 100.0);
}

std::vector<std::uint64_t> PlacilePc() { return Placile(); }

std::vector<MotorPlaca> MotoareMute(const TimpiPlaca& a, const TimpiPlaca& b) {
    std::vector<MotorPlaca> r;
    for (std::size_t i = 0; AceleasiMotoare(a, b) && i < a.motoare.size(); ++i)
        if (!a.motoare[i].stiut && !b.motoare[i].stiut) r.push_back(a.motoare[i]);
    return r;
}

std::string FelulDinContor(const wchar_t* nume) {
    constexpr std::wstring_view kSemn = L"engtype_";
    const std::wstring_view tot = nume ? nume : L"";
    const std::size_t p = tot.find(kSemn);
    if (p == std::wstring_view::npos) return {};
    const std::wstring_view fel = tot.substr(p + kSemn.size()).substr(0, tot.substr(p + kSemn.size()).find(L'_'));  // "Compute_0": the first of its kind
    for (const char* x : kFeluriMotoare) {
        const std::wstring w(x, x + std::strlen(x));
        if (CompareStringOrdinal(fel.data(), static_cast<int>(fel.size()), w.c_str(), -1, TRUE) == CSTR_EQUAL) return x;
    }
    return {};
}
std::string FelulMotorului(std::uint64_t placa, std::uint32_t nod) {
    std::string r;
    PeContoare([&](const PDH_RAW_COUNTER_ITEM_W& x) {
        DWORD pid = 0;
        MotorPlaca m;
        if (r.empty() && CitesteContor(x.szName, pid, m) && m.placa == placa && m.nod == nod) r = FelulDinContor(x.szName);
    });
    return r;
}

}  // namespace aero::app
