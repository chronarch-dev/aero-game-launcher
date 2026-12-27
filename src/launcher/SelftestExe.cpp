// Aero Game Launcher - see SelftestExe.h. Dos, RData, Pe and Ne are make_corpus.py's dos(), rdata(), pe() and ne(), only with
// the arguments these seven samples use; change both together (AeroTests compares the bytes with tests\pe\*.bin).
#include "launcher/SelftestExe.h"

#include <algorithm>
#include <map>
#include <string>
#include <string_view>

#include "common/Fs.h"

namespace aero::launcher::exe {
namespace {

using Octeti = std::vector<std::uint8_t>;

constexpr std::uint32_t kLfanew = 0x80;

std::uint32_t Aliniaza(std::size_t n, std::uint32_t a = 0x200) { return static_cast<std::uint32_t>((n + a - 1) / a * a); }

void Pune16(Octeti& b, std::size_t o, std::uint16_t v) {
    b[o] = static_cast<std::uint8_t>(v);
    b[o + 1] = static_cast<std::uint8_t>(v >> 8);
}
void Pune32(Octeti& b, std::size_t o, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b[o + i] = static_cast<std::uint8_t>(v >> (8 * i));
}
void Adauga16(Octeti& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v));
    b.push_back(static_cast<std::uint8_t>(v >> 8));
}
void Adauga32(Octeti& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}
void Zerouri(Octeti& b, std::size_t n) { b.insert(b.end(), n, 0); }

// dos(): an MZ header with e_lfanew, zeros up to `marime`
Octeti Dos(std::uint32_t lfanew = kLfanew, std::size_t marime = kLfanew) {
    Octeti h(std::max<std::size_t>(marime, 0x40), 0);
    h[0] = 'M';
    h[1] = 'Z';
    Pune16(h, 2, 0x90);  // bytes on the last page, pages (like a linker's stub; not read)
    Pune16(h, 4, 3);
    Pune32(h, 0x3C, lfanew);
    return h;
}

struct Dir {
    std::uint32_t rva, marime;
};

// rdata(): the import descriptors, the delay-import ones, the CLR header, then the DLL names
Octeti RData(std::uint32_t baza, const std::vector<std::string>& importuri, const std::vector<std::string>& intarziate, bool areClr,
             std::uint32_t clr, std::map<int, Dir>& dirs) {
    const std::size_t nImp = importuri.empty() ? 0 : 20 * (importuri.size() + 1);
    const std::size_t nDel = intarziate.empty() ? 0 : 32 * (intarziate.size() + 1);
    const std::size_t start = nImp + nDel + (areClr ? 72 : 0);
    Octeti nume;
    std::map<std::string, std::uint32_t> rva;
    for (const auto* lista : {&importuri, &intarziate})
        for (const std::string& n : *lista)
            if (!rva.count(n)) {
                rva[n] = static_cast<std::uint32_t>(baza + start + nume.size());
                nume.insert(nume.end(), n.begin(), n.end());
                nume.push_back(0);
            }
    Octeti out;
    if (!importuri.empty()) {
        dirs[1] = {static_cast<std::uint32_t>(baza + out.size()), static_cast<std::uint32_t>(nImp)};
        for (const std::string& n : importuri)
            for (const std::uint32_t v : {0x1000u, 0u, 0u, rva[n], 0x1000u}) Adauga32(out, v);
        Zerouri(out, 20);
    }
    if (!intarziate.empty()) {
        dirs[13] = {static_cast<std::uint32_t>(baza + out.size()), static_cast<std::uint32_t>(nDel)};
        for (const std::string& n : intarziate)
            for (const std::uint32_t v : {1u, rva[n], 0u, 0u, 0u, 0u, 0u, 0u}) Adauga32(out, v);
        Zerouri(out, 32);
    }
    if (areClr) {
        dirs[14] = {static_cast<std::uint32_t>(baza + out.size()), 72};
        Adauga32(out, 72);  // cb
        Adauga16(out, 2);   // the runtime's version
        Adauga16(out, 5);
        Adauga32(out, 0);  // metadata (none)
        Adauga32(out, 0);
        Adauga32(out, clr);  // Flags: ILONLY 1, 32BITREQUIRED 2, 32BITPREFERRED 0x20000
        Adauga32(out, 0x06000001);
        Zerouri(out, 72 - 24);
    }
    out.insert(out.end(), nume.begin(), nume.end());
    return out;
}

struct OptiuniPe {
    std::uint16_t masina = 0x014C;
    bool plus = false;
    std::uint16_t caracteristici = 0x0102;
    std::uint16_t subsistem = 2;
    std::uint16_t ss[2] = {6, 1}, os[2] = {6, 1};
    std::vector<std::string> importuri, intarziate;
    bool areClr = false;
    std::uint32_t clr = 0;
};

// pe(): the headers, .text (one RET), .rdata
Octeti Pe(const OptiuniPe& o) {
    const std::uint32_t optMarime = o.plus ? 240 : 224;
    const Octeti text = {0xC3};
    const std::uint32_t rdataVa = Aliniaza(0x1000 + text.size(), 0x1000);
    std::map<int, Dir> dirs;
    const Octeti rd = RData(rdataVa, o.importuri, o.intarziate, o.areClr, o.clr, dirs);
    struct Sectiune {
        const char* nume;
        std::uint32_t va, vsize;
        const Octeti* date;
    };
    const Sectiune sectiuni[] = {{".text", 0x1000, static_cast<std::uint32_t>(text.size()), &text},
                                 {".rdata", rdataVa, static_cast<std::uint32_t>(std::max<std::size_t>(rd.size(), 1)), &rd}};
    const std::uint32_t raw = Aliniaza(kLfanew + 24 + optMarime + 40 * 2);
    Octeti corp, tabel;
    for (const Sectiune& s : sectiuni) {
        const std::uint32_t rawMarime = s.date->empty() ? 0 : Aliniaza(s.date->size());
        const std::uint32_t rawPoz = s.date->empty() ? 0 : static_cast<std::uint32_t>(raw + corp.size());
        char nume[8] = {};
        for (std::size_t i = 0; i < 8 && s.nume[i]; ++i) nume[i] = s.nume[i];
        tabel.insert(tabel.end(), nume, nume + 8);
        for (const std::uint32_t v : {s.vsize, s.va, rawMarime, rawPoz, 0u, 0u}) Adauga32(tabel, v);
        Adauga16(tabel, 0);
        Adauga16(tabel, 0);
        Adauga32(tabel, 0x40000040);
        corp.insert(corp.end(), s.date->begin(), s.date->end());
        Zerouri(corp, rawMarime - s.date->size());
    }
    Octeti opt(optMarime, 0);
    Pune16(opt, 0, o.plus ? 0x20B : 0x10B);
    Pune32(opt, 16, 0x1000);  // AddressOfEntryPoint
    Pune32(opt, 32, 0x1000);  // SectionAlignment, FileAlignment
    Pune32(opt, 36, 0x200);
    Pune16(opt, 40, o.os[0]);  // OperatingSystemVersion
    Pune16(opt, 42, o.os[1]);
    Pune16(opt, 48, o.ss[0]);  // SubsystemVersion
    Pune16(opt, 50, o.ss[1]);
    Pune32(opt, 56, 0x3000);  // SizeOfImage, SizeOfHeaders
    Pune32(opt, 60, raw);
    Pune16(opt, 68, o.subsistem);
    Pune32(opt, o.plus ? 108 : 92, 16);  // NumberOfRvaAndSizes
    for (const auto& [i, d] : dirs) {
        Pune32(opt, (o.plus ? 112 : 96) + 8 * static_cast<std::size_t>(i), d.rva);
        Pune32(opt, (o.plus ? 112 : 96) + 8 * static_cast<std::size_t>(i) + 4, d.marime);
    }
    Octeti f = Dos();
    for (const char c : {'P', 'E', '\0', '\0'}) f.push_back(static_cast<std::uint8_t>(c));
    Adauga16(f, o.masina);
    Adauga16(f, 2);  // NumberOfSections
    Adauga32(f, 0x5F5E1000);
    Adauga32(f, 0);
    Adauga32(f, 0);
    Adauga16(f, static_cast<std::uint16_t>(optMarime));
    Adauga16(f, o.caracteristici);
    f.insert(f.end(), opt.begin(), opt.end());
    f.insert(f.end(), tabel.begin(), tabel.end());
    f.resize(raw, 0);
    f.insert(f.end(), corp.begin(), corp.end());
    return f;
}

// ne(): MZ, then "NE" with the target OS at 0x36
Octeti Ne(std::uint8_t tinta) {
    Octeti f = Dos();
    Octeti h(0x40, 0);
    h[0] = 'N';
    h[1] = 'E';
    h[0x36] = tinta;
    f.insert(f.end(), h.begin(), h.end());
    return f;
}

}  // namespace

std::vector<Mostra> Mostre() {
    std::vector<Mostra> r;
    // MS-DOS: e_lfanew 0, then "exit" code
    Octeti dos = Dos(0, 0x40);
    for (const std::uint8_t b : {std::uint8_t{0xB4}, std::uint8_t{0x4C}, std::uint8_t{0xCD}, std::uint8_t{0x21}}) dos.push_back(b);
    Zerouri(dos, 28);
    r.push_back({"mz_dos.bin", std::move(dos), pe::Tip::MsDos});
    r.push_back({"ne_windows.bin", Ne(2), pe::Tip::Biti16});

    OptiuniPe x86;
    x86.caracteristici = 0x0122;
    x86.importuri = {"kernel32.dll", "user32.dll", "d3d9.dll"};
    x86.intarziate = {"xinput1_3.dll"};
    r.push_back({"pe32_x86_gui.bin", Pe(x86), pe::Tip::Biti32});

    OptiuniPe x64;
    x64.masina = 0x8664;
    x64.plus = true;
    x64.caracteristici = 0x0022;
    x64.subsistem = 3;
    x64.ss[0] = x64.os[0] = 10;
    x64.ss[1] = x64.os[1] = 0;
    x64.importuri = {"KERNEL32.dll"};
    r.push_back({"pe32p_x64_consola.bin", Pe(x64), pe::Tip::Biti64});

    OptiuniPe arm;  // pe(machine=0xAA64, plus=True, imports=("kernel32.dll",)): the rest are pe()'s defaults
    arm.masina = 0xAA64;
    arm.plus = true;
    arm.importuri = {"kernel32.dll"};
    r.push_back({"pe_arm64.bin", Pe(arm), pe::Tip::Arm64});

    OptiuniPe net;
    net.importuri = {"mscoree.dll"};
    net.areClr = true;
    net.clr = 0x1;
    r.push_back({"net_anycpu.bin", Pe(net), pe::Tip::NetAnyCpu});
    net.clr = 0x20003;
    r.push_back({"net_32_preferat.bin", Pe(net), pe::Tip::Net32Preferat});
    return r;
}

std::span<const FisierTest> BibliotecaTest() {
    static constexpr FisierTest kFisiere[] = {
        {L"Aurora Drift\\AuroraDrift.exe", "pe32p_x64_consola.bin", L"Aurora Drift", pe::Tip::Biti64},
        {L"Aurora Drift\\_CommonRedist\\vcredist_x64.exe", "pe32p_x64_consola.bin", nullptr, pe::Tip::Biti64},
        {L"Copper Valley\\CopperValley.exe", "pe32_x86_gui.bin", L"Copper Valley", pe::Tip::Biti32},
        {L"Copper Valley\\unins000.exe", "pe32_x86_gui.bin", nullptr, pe::Tip::Biti32},
        {L"Jocuri cu diacritice ăîșțâ\\Joc Ăla.exe", "pe32_x86_gui.bin", L"Jocuri cu diacritice ăîșțâ", pe::Tip::Biti32},
        {L"Lantern Keep\\LanternKeep.exe", "net_32_preferat.bin", L"Lantern Keep", pe::Tip::Net32Preferat},
        {L"Net Racer\\NetRacer.exe", "net_anycpu.bin", L"Net Racer", pe::Tip::NetAnyCpu},
        {L"Old Tunnels\\TUNNELS.EXE", "mz_dos.bin", L"Old Tunnels", pe::Tip::MsDos},
        {L"Pixel Harbor\\Binaries\\Win64\\PixelHarbor.exe", "pe32p_x64_consola.bin", L"Pixel Harbor", pe::Tip::Biti64},
        {L"Rally Arm\\RallyArm.exe", "pe_arm64.bin", L"Rally Arm", pe::Tip::Arm64},
        {L"Setup Files\\setup.exe", "pe32_x86_gui.bin", nullptr, pe::Tip::Biti32},
        {L"Sixteen Colors\\COLORS.EXE", "ne_windows.bin", L"Sixteen Colors", pe::Tip::Biti16},
    };
    return kFisiere;
}

bool ScrieBibliotecaTest(const std::wstring& dosar, std::string* e) {
    fs::StergeArbore(dosar, e);  // fresh every run: nothing left from an older layout
    const std::vector<Mostra> mostre = Mostre();
    for (const FisierTest& f : BibliotecaTest()) {
        const Mostra* m = nullptr;
        for (const Mostra& x : mostre)
            if (std::string_view(x.nume) == f.mostra) m = &x;
        const std::wstring cale = dosar + L"\\" + f.cale;
        if (!m) {
            *e = std::string("no sample ") + f.mostra;
            return false;
        }
        if (!fs::CreeazaDosare(cale.substr(0, cale.find_last_of(L'\\')), e) || !fs::ScrieFisier(cale, m->date.data(), m->date.size(), e))
            return false;
    }
    return true;
}

}  // namespace aero::launcher::exe
