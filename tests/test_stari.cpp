// Tests: what the first start after a power cut may find on the disk. tests\update\states.json
// holds 440 states of the program and data folders, one of each kind, taken from a model of the transaction: A = the old version, B = the
// update, C = the installer's (state_a / state_b / state_c.agupdate, make_packages.py). Each one is put on the disk twice: the next start
// must make of it exactly what the table says, and the full installer must always end with C, whole, with nothing left behind.
// A state that comes out otherwise is a mistake in the transaction or in the model: the table is never changed to fit the code.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "Test.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "update/AgUpdate.h"
#include "update/Instalator.h"
#include "update/Tranzactie.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

using aero::json::Valoare;
using Octeti = std::vector<std::uint8_t>;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

Octeti Citeste(const std::wstring& c) {
    Octeti b;
    std::string e;
    if (!aero::fs::CitesteFisier(c, b, 4u << 20, &e)) b.clear();
    return b;
}

// a file of the table: its letter ("u"), where it is in its folder
struct Fisier {
    char litera;
    std::wstring cale;
};
using Fisiere = std::vector<Fisier>;

class Masa {
public:
    Masa(const std::wstring& baza) : l{baza + L"\\program", baza + L"\\data"}, baza_(baza) {}

    aero::update::Loc l;
    Fisiere program;                                                                                          // u w v n c e
    const Fisiere next{{'c', L"changelog.json"}, {'m', L"manifest.json"}, {'s', L"manifest.sig"}};            // update\next
    const Fisiere instalate{{'c', L"changelog.json"}, {'m', L"installed.json"}, {'s', L"installed.sig"}};     // update
    Octeti semnate[3][3];                                                                                     // [A B C][c m s]
    std::int64_t build[3] = {};
    std::string pachetC;

    // false = the state could not be written, or it says something this test does not know
    bool PuneStarea(const Valoare& s) const {
        std::string e;
        if (!aero::fs::StergeArbore(baza_, &e)) return false;
        const std::wstring upd = aero::update::DosarUpdate(l), nou = l.radacina + L"\\.aero-new", vechi = l.radacina + L"\\.aero-old",
                           dn = aero::update::DosarNext(l);
        return PuneDosar(l.radacina, s.Cauta("root"), program, false) && PuneDosar(nou, s.Cauta("new"), program, false) &&
               PuneDosar(vechi, s.Cauta("old"), program, false) && PuneDosar(nou + L"-prev", s.Cauta("new_prev"), program, false) &&
               PuneDosar(vechi + L"-prev", s.Cauta("old_prev"), program, false) && PuneDosar(dn, s.Cauta("next"), next, true) &&
               PuneDosar(dn + L"-prev", s.Cauta("next_prev"), next, true) && PuneDosar(upd, s.Cauta("installed"), instalate, true) &&
               PuneDosar(aero::update::DosarCopie(l, build[0], 0), s.Cauta("backup_A"), program, false) &&
               PuneJurnal(aero::update::FisierJurnal(l), s.Cauta("journal")) && PuneJurnal(aero::update::FisierJurnalPrev(l), s.Cauta("journal_prev"));
    }

    // what a program folder holds, as the table writes it: "eA uB", "" = empty, "null" = not there; a file nobody knows: "?app\x.dll"
    std::string Program(const std::wstring& dosar) const {
        if (!Exista(dosar)) return "null";
        std::vector<std::wstring> cai;
        Arbore(dosar, L"", cai);
        std::vector<std::string> r;
        for (const std::wstring& c : cai) {
            const auto f = std::find_if(program.begin(), program.end(), [&](const Fisier& x) { return x.cale == c; });
            const Octeti b = Citeste(dosar + L"\\" + c);
            const bool stiut = f != program.end() && b.size() == 2 && b[0] == static_cast<std::uint8_t>(f->litera) && b[1] >= 'A' && b[1] <= 'C';
            r.push_back(stiut ? std::string(b.begin(), b.end()) : "?" + aero::json::Utf8(c));
        }
        return Lipite(r);
    }
    // the installed manifest, signature and changelog: whose they are
    std::string Instalate() const {
        std::vector<std::string> r;
        for (std::size_t i = 0; i < instalate.size(); ++i) {
            const std::wstring c = aero::update::DosarUpdate(l) + L"\\" + instalate[i].cale;
            if (!Exista(c)) continue;
            const Octeti b = Citeste(c);
            char v = '?';
            for (int k = 0; k < 3; ++k)
                if (b == semnate[k][i]) v = static_cast<char>('A' + k);
            r.push_back({instalate[i].litera, v});
        }
        return Lipite(r);
    }

private:
    std::wstring baza_;

    static std::string Lipite(std::vector<std::string> v) {
        std::sort(v.begin(), v.end());
        std::string r;
        for (const std::string& s : v) r += (r.empty() ? "" : " ") + s;
        return r;
    }

    // every file below `dosar`, without the transaction's own folders
    static void Arbore(const std::wstring& dosar, const std::wstring& rel, std::vector<std::wstring>& r) {
        WIN32_FIND_DATAW f{};
        const HANDLE h = FindFirstFileW((dosar + (rel.empty() ? L"" : L"\\" + rel) + L"\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            const std::wstring n = f.cFileName, c = rel.empty() ? n : rel + L"\\" + n;
            if (n == L"." || n == L".." || (rel.empty() && n.rfind(L".aero-", 0) == 0)) continue;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) Arbore(dosar, c, r);
            else r.push_back(c);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }

    // written directly, not through the file layer: it is the power cut's work, and nothing here needs to reach the disk's surface
    bool Dosar(const std::wstring& d) const {
        for (std::size_t p = baza_.size(); p != std::wstring::npos; p = d.find(L'\\', p + 1)) CreateDirectoryW(d.substr(0, p).c_str(), nullptr);
        return CreateDirectoryW(d.c_str(), nullptr) || Exista(d);
    }
    bool Pune(const std::wstring& c, const void* date, std::size_t n) const {
        if (!Dosar(c.substr(0, c.find_last_of(L'\\')))) return false;
        const HANDLE h = CreateFileW(c.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DWORD scris = 0;
        const bool ok = WriteFile(h, date, static_cast<DWORD>(n), &scris, nullptr) && scris == n;
        CloseHandle(h);
        return ok;
    }

    bool PuneDosar(const std::wstring& dosar, const Valoare* v, const Fisiere& fisiere, bool aleManifestului) const {
        if (!v) return false;
        if (v->EsteNul()) return true;
        if (!v->EsteText() || !Dosar(dosar)) return false;
        const std::string& t = v->CaText();
        for (std::size_t i = 0; i < t.size(); i += 3) {  // "eA uB wB"
            if (i + 2 > t.size() || (i + 2 < t.size() && t[i + 2] != ' ') || t[i + 1] < 'A' || t[i + 1] > 'C') return false;
            const auto f = std::find_if(fisiere.begin(), fisiere.end(), [&](const Fisier& x) { return x.litera == t[i]; });
            if (f == fisiere.end()) return false;
            const Octeti& s = semnate[t[i + 1] - 'A'][static_cast<std::size_t>(f - fisiere.begin()) % 3];
            if (!(aleManifestului ? Pune(dosar + L"\\" + f->cale, s.data(), s.size()) : Pune(dosar + L"\\" + f->cale, t.data() + i, 2))) return false;
        }
        return true;
    }

    bool PuneJurnal(const std::wstring& cale, const Valoare* v) const {
        if (!v) return false;
        if (v->EsteNul()) return true;
        std::string stare, drum, plan;
        if (!v->Text("state", stare) || !v->Text("drum", drum) || !v->Text("plan", plan) || drum.size() != 2) return false;
        std::size_t stiute = 3;
        Valoare j = Valoare::Obiect(), lista = Valoare::Lista();
        j.Pune("format", Valoare::Intreg(1));
        j.Pune("state", Valoare::Text(stare));
        j.Pune("from_build", Valoare::Intreg(build[drum[0] - 'A']));
        j.Pune("from_rev", Valoare::Intreg(0));
        j.Pune("to_build", Valoare::Intreg(build[drum[1] - 'A']));
        j.Pune("to_rev", Valoare::Intreg(0));
        for (const char* semn : {"reparatie", "pierdut", "anuntat"})
            if (const Valoare* x = v->Cauta(semn)) {
                j.Pune(semn, Valoare::Bool(x->CaBool()));
                ++stiute;
            }
        for (std::size_t i = 0; i < plan.size(); i += 4) {  // "u11 n01": the file, existed, new
            if (i + 3 > plan.size()) return false;
            const auto f = std::find_if(program.begin(), program.end(), [&](const Fisier& x) { return x.litera == plan[i]; });
            if (f == program.end()) return false;
            std::string c = aero::json::Utf8(f->cale);
            std::replace(c.begin(), c.end(), '\\', '/');
            Valoare x = Valoare::Obiect();
            x.Pune("path", Valoare::Text(c));
            x.Pune("existed", Valoare::Bool(plan[i + 1] == '1'));
            x.Pune("new", Valoare::Bool(plan[i + 2] == '1'));
            lista.Adauga(std::move(x));
        }
        j.Pune("files", std::move(lista));
        const std::string t = aero::json::Scrie(j, true);
        return v->Marime() == stiute && Pune(cale, t.data(), t.size());
    }
};

std::string TextSauNul(const Valoare& s, const char* cheie) {
    const Valoare* v = s.Cauta(cheie);
    return !v ? "?" : v->EsteNul() ? "null" : v->CaText();
}

}  // namespace

void TestStari() {
    const std::wstring pachete = aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\tests\\update");
    Valoare tabel, exp;
    std::string e, hex;
    const Octeti bt = Citeste(pachete + L"\\states.json"), be = Citeste(pachete + L"\\expected.json");
    const bool citite = aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(bt.data()), bt.size()), tabel, &e) &&
                        aero::json::Parseaza(std::string_view(reinterpret_cast<const char*>(be.data()), be.size()), exp, &e) &&
                        exp.Text("public_key", hex) && hex.size() == 64;
    if (!citite) std::printf("  tests\\update\\states.json: %s\n", e.c_str());
    AERO_CHECK(citite);
    if (!citite) return;
    Octeti pub;
    for (std::size_t i = 0; i < 64; i += 2) pub.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));

    aero::fs::Reseteaza();
    const std::wstring baza = DosarExe() + L"\\teste_stari_tmp";
    aero::fs::PermiteDosar(baza);
    Masa m(baza);
    const Valoare* fisiere = tabel.Cauta("fisiere");
    AERO_CHECK(fisiere && fisiere->EsteObiect() && fisiere->Marime() == 6);
    for (std::size_t i = 0; fisiere && i < fisiere->Marime(); ++i) {
        std::wstring c = aero::json::Utf16(fisiere->ValoareLa(i).CaText());
        std::replace(c.begin(), c.end(), L'/', L'\\');
        m.program.push_back({fisiere->Cheie(i)[0], c});
    }
    std::string intregi[3];  // what each version's program folder holds, from its own package
    for (int v = 0; v < 3; ++v) {
        const std::wstring p = pachete + L"\\state_" + static_cast<wchar_t>(L'a' + v) + L".agupdate";
        const aero::update::Rezultat r = aero::update::Verifica(p, pub.data());
        const bool bun = r.Ok() && aero::update::CitesteSemnat(p, r.manifest, pub.data(), m.semnate[v][1], m.semnate[v][2], m.semnate[v][0], &e);
        AERO_CHECK(bun && !m.semnate[v][0].empty());
        if (!bun) return;
        m.build[v] = r.manifest.build;
        AERO_CHECK(aero::fs::StergeArbore(baza, &e) && aero::fs::CreeazaDosare(m.l.radacina, &e) && aero::update::Extrage(p, r.manifest, m.l.radacina, &e));
        intregi[v] = m.Program(m.l.radacina);
        if (v == 2) {
            const Octeti b = Citeste(p);
            m.pachetC.assign(b.begin(), b.end());
        }
    }
    AERO_CHECK(intregi[0] == "eA uA vA wA" && intregi[1] == "eB nB uB wB" && intregi[2] == "cC eC uC wC");

    aero::update::Tinta tinta;
    tinta.loc = m.l;
    const ULONGLONG t0 = GetTickCount64();
    const Valoare* stari = tabel.Cauta("stari");
    AERO_CHECK(stari && stari->EsteLista() && stari->Marime() == 440);
    std::string altfel;
    for (std::size_t i = 0; stari && i < stari->Marime(); ++i) {
        const Valoare& s = (*stari)[i];
        std::string dif;
        const auto compara = [&](const char* ce, const std::string& este, const std::string& asteptat) {
            if (este != asteptat) dif += std::string(dif.empty() ? "" : "; ") + ce + " is \"" + este + "\", expected \"" + asteptat + "\"";
        };
        std::int64_t nr = 0;
        const bool stiuta = s.Marime() == 16 && s.Intreg("nr", nr) && nr == static_cast<std::int64_t>(i) + 1;

        // 1. the next start
        if (!stiuta || !m.PuneStarea(s)) {
            dif = "the state could not be put on the disk";
        } else {
            aero::update::RezultatInstalare r;
            const bool avea = aero::update::Reia(m.l, &r, pub.data());
            const std::string rad = m.Program(m.l.radacina), inst = m.Instalate();
            std::string nume = avea ? aero::update::NumeRezultat(r) : "nothing to do";
            if (nume.empty()) {
                nume = "ok, ?";
                for (int v = 0; v < 3; ++v)
                    if (rad == intregi[v]) nume.back() = static_cast<char>('A' + v);
                const std::string x(1, nume.back());
                compara("installed", inst, "c" + x + " m" + x + " s" + x);
            }
            std::string ramase, asteptate;
            for (const std::wstring& j : {aero::update::FisierJurnal(m.l), aero::update::FisierJurnalPrev(m.l)})
                if (Exista(j)) ramase += aero::json::Utf8(j.substr(j.find_last_of(L'\\') + 1)) + " ";
            if (const Valoare* v = s.Cauta("reia_raman"))
                for (std::size_t k = 0; k < v->Marime(); ++k) asteptate += (*v)[k].CaText() + " ";
            compara("the result", nume, TextSauNul(s, "reia"));
            compara("the program folder", rad, TextSauNul(s, "reia_root"));
            compara("the journals", ramase, asteptate);
            compara("the backup of A", m.Program(aero::update::DosarCopie(m.l, m.build[0], 0)), TextSauNul(s, "reia_backup_A"));
        }
        // 2. the full installer, over the same state
        if (!stiuta || !m.PuneStarea(s)) {
            dif += "; again";
        } else {
            const aero::update::RezultatSetup r =
                aero::update::InstaleazaComplet(m.pachetC.data(), m.pachetC.size(), tinta, true, pub.data());
            compara("the installer", r.ok ? "ok" : "not ok: " + r.detaliu, "ok");
            compara("after it the program folder", m.Program(m.l.radacina), intregi[2]);
            compara("after it the installed manifest", m.Instalate(), "cC mC sC");
            const aero::update::Resturi x = aero::update::ResturiTranzactie(m.l);
            std::string ramase;
            for (const auto* v : {&x.dosare, &x.fisiere})
                for (const std::wstring& c : *v)
                    if (Exista(c)) ramase += aero::json::Utf8(c.substr(c.find_last_of(L'\\') + 1)) + " ";
            compara("left behind", ramase, "");
        }
        if (!dif.empty()) {
            std::printf("  state %lld: %s\n", static_cast<long long>(nr), dif.c_str());
            altfel += " " + std::to_string(nr);
        }
        AERO_CHECK(dif.empty());
    }
    std::printf("  states of an interrupted update: %zu in %.1f s%s%s\n", stari ? stari->Marime() : 0, static_cast<double>(GetTickCount64() - t0) / 1000.0,
                altfel.empty() ? "" : "; otherwise than the table:", altfel.c_str());
    AERO_CHECK(aero::fs::StergeArbore(baza, &e) && !Exista(baza));
    AERO_CHECK(aero::fs::Stare().refuzate == 0);
    aero::fs::Reseteaza();
}

}  // namespace aero::test
