// Aero Game Launcher - see Updater.h.
#include "update/Updater.h"

#include <windows.h>

#include <vector>

#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "update/Instalator.h"
#include "update/Lacat.h"
#include "update/Online.h"

namespace aero::update {
namespace {

// the package itself is bad, however often it is read
bool EPachetStricat(Motiv m) {
    return m == Motiv::Structura || m == Motiv::Trunchiat || m == Motiv::Semnatura || m == Motiv::Manifest || m == Motiv::SumaFisier;
}

void DinInstalare(const RezultatInstalare& i, RezultatUpdater& r) {
    r.ok = i.ok;
    r.restaurat = i.restaurat;
    r.problema = NumeRezultat(i);
    r.detaliu = i.detaliu;
}

}  // namespace

std::wstring FisierRezultat(const Loc& l) { return DosarUpdate(l) + L"\\result.json"; }
std::wstring ExeUpdater(const Loc& l) { return DosarUpdate(l) + L"\\AeroUpdater.exe"; }

bool ScrieRezultat(const Loc& l, const RezultatUpdater& r, std::string* eroare) {
    json::Valoare v = json::Valoare::Obiect();
    v.Pune("ok", json::Valoare::Bool(r.ok));
    v.Pune("restored", json::Valoare::Bool(r.restaurat));
    v.Pune("problem", json::Valoare::Text(r.problema));
    v.Pune("label", json::Valoare::Text(r.eticheta));
    v.Pune("source", json::Valoare::Text(r.sursa));
    v.Pune("detail", json::Valoare::Text(r.detaliu));
    const std::string s = json::Scrie(v, true);
    return fs::CreeazaDosare(DosarUpdate(l), eroare) && fs::ScrieFisier(FisierRezultat(l), s.data(), s.size(), eroare);
}

bool CitesteRezultat(const Loc& l, RezultatUpdater& r) {
    r = {};
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(FisierRezultat(l), b, 1u << 16, &e)) return false;
    json::Valoare v;
    if (!json::Parseaza(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), v) || !v.EsteObiect()) return false;
    const json::Valoare* ok = v.Cauta("ok");
    const json::Valoare* re = v.Cauta("restored");
    if (ok == nullptr || !ok->EsteBool() || re == nullptr || !re->EsteBool()) return false;
    r.ok = ok->CaBool();
    r.restaurat = re->CaBool();
    v.Text("problem", r.problema);
    v.Text("label", r.eticheta);
    v.Text("source", r.sursa);
    v.Text("detail", r.detaliu);
    return true;
}

const char* NumeRefuz(Problema p, Motiv m) {
    switch (p) {
        case Problema::Niciuna: return "";
        case Problema::Deteriorat: break;
        case Problema::AltProdus: return "not_ours";
        case Problema::MaiVechi: return "older";
        case Problema::Pentru32: return "for_32";
        case Problema::Pentru64: return "for_64";
        case Problema::BuildMinim: return "min_build";
        case Problema::Windows: return "min_windows";
    }
    return EDinDisc(m) ? "not_installed" : "damaged";
}

const char* NumeRezultat(const RezultatInstalare& r) {
    if (r.ok) return r.anuntat ? "cleanup" : "";
    if (r.restaurat) return "failed";
    if (r.schimbat) return "rollback_failed";
    if (r.jurnal) return "journal";
    return EPachetStricat(r.motiv) ? "damaged" : "not_installed";
}

const char* SursaPachetului(const Loc& l, const std::wstring& pachet) {
    const std::wstring p = fs::CaleCompleta(pachet), d = fs::CaleCompleta(DosarDescarcari(l)) + L"\\";
    return d.size() > 1 && p.size() > d.size() &&
                   CompareStringOrdinal(p.c_str(), static_cast<int>(d.size()), d.c_str(), static_cast<int>(d.size()), TRUE) == CSTR_EQUAL
               ? "download"
               : "file";
}

bool Lucreaza(const Loc& l, const std::wstring& pachet, const char* arhitectura, const std::uint8_t cheie[32], RezultatUpdater& r) {
    r = {};
    const Lacat lacat(l, kAsteptareLacat);
    if (!lacat.Luat()) {  // the one that works in there tells its own result; only a package the person asked for needs an answer
        if (pachet.empty()) return false;
        r.sursa = SursaPachetului(l, pachet);
        r.problema = "not_installed";
        r.detaliu = "another updater or installer still works in the program folder: nothing was changed";
        return true;
    }
    StergeTemporare(l);
    RezultatInstalare i;
    const bool reluat = Reia(l, &i, cheie);
    if (pachet.empty()) {
        if (reluat) DinInstalare(i, r);
        return reluat;
    }
    if (reluat && (ExistaNeterminat(l) || (!i.ok && !i.restaurat))) {
        DinInstalare(i, r);
        if (r.problema == "cleanup") {  // the person asked for a package now: silence would be a lie
            r.ok = false;
            r.problema = "not_installed";
        }
        return true;
    }
    r.sursa = SursaPachetului(l, pachet);
    const Rezultat v = Verifica(pachet, cheie);
    if (!v.Ok()) {
        r.problema = NumeRefuz(v.problema, v.motiv);
        r.detaliu = v.detaliu;
        return true;
    }
    r.eticheta = EtichetaManifest(v.manifest);  // the launcher shows the one of its changelog when it has it
    std::int64_t build = 0, rev = 0;
    if (!VersiuneInstalata(l, build, rev)) {
        r.problema = "not_ours";
        r.detaliu = "no launcher in the program folder";
        return true;
    }
    if (const Problema p = Potrivire(v.manifest, arhitectura, build, rev); p != Problema::Niciuna) {
        r.problema = NumeRefuz(p, Motiv::Niciunul);
        r.detaliu = p == Problema::Windows ? v.manifest.minWindows : "the package does not fit this launcher";
        return true;
    }
    DinInstalare(Instaleaza(pachet, v.manifest, l, cheie), r);
    return true;
}

bool Anunta(const Loc& l, const RezultatUpdater& r, std::string* eroare) {
    if (!ScrieRezultat(l, r, eroare)) return false;
    if (r.ok && r.problema.empty()) MarcheazaAnuntat(l);
    return true;
}

bool TrebuieReluat(const Loc& l, bool dupaUpdate) {
    return !dupaUpdate && ExistaNeterminat(l) && GetFileAttributesW(FisierRezultat(l).c_str()) == INVALID_FILE_ATTRIBUTES;
}

std::wstring Argument(const std::wstring& s) {
    // a path has no quotes; the only trap is a trailing backslash, which would escape the closing quote
    std::wstring a = L"\"" + s;
    std::size_t n = 0;
    while (n < s.size() && s[s.size() - 1 - n] == L'\\') ++n;
    a.append(n, L'\\');
    return a + L"\"";
}

std::wstring LinieUpdater(const std::wstring& exe, const std::wstring& pachet, const Loc& l, std::uint32_t pid, bool portabil,
                          const std::wstring& deschide) {
    std::wstring s = Argument(exe);
    s += pachet.empty() ? L" --resume" : L" --install " + Argument(pachet);
    s += L" --root " + Argument(l.radacina) + L" --data " + Argument(l.date) + L" --wait " + std::to_wstring(pid);
    if (portabil) s += L" --portable";
    if (pachet.empty() && !deschide.empty()) s += L" --open " + Argument(deschide);
    return s;
}

bool PornesteProgram(const std::wstring& exe, std::wstring linie, const std::wstring& dosar, std::wstring* eroare) {
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    const bool pornit = fs::CuRabdare(exe, [&] {
        return CreateProcessW(exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, dosar.empty() ? nullptr : dosar.c_str(), &si, &pi) != FALSE;
    });
    if (!pornit) {
        if (eroare) *eroare = i18n::TextWindows(GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

}  // namespace aero::update
