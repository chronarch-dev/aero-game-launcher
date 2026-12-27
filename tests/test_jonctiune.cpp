// Tests: the files' guard (src/common/Fs, fs.inside) against a junction: a junction inside an allowed folder must not let a write
// out of it. Runs ONLY on the work PC, which has a folder for such tests that is not published (so not in CI; AeroTests never ships).
// The junctions live there (two of them beside AeroTests.exe, in teste_usa\), and every one leads into that folder. This program
// never deletes them: it reuses them on the next run. A junction is removed only as a link, never with what it leads to.
#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "PornireLauncher.h"
#include "Test.h"
#include "app/Biblioteca.h"
#include "app/Cerinte.h"
#include "app/Discuri.h"
#include "app/Locuri.h"
#include "app/Setari.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "update/Lacat.h"

namespace aero::test {
namespace {

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Exista(const std::wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool EsteLegatura(const std::wstring& c) {
    const DWORD a = GetFileAttributesW(c.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

// an empty folder `leg` turned into a junction to `tinta` (both absolute); no administrator needed for a junction. "" = done, else what Windows refused
std::string FaJonctiune(const std::wstring& leg, const std::wstring& tinta) {
    const auto Refuzat = [](const char* pas, DWORD eroare) { return std::string(pas) + " (error " + std::to_string(eroare) + ")"; };
    if (!CreateDirectoryW(leg.c_str(), nullptr)) return Refuzat("the folder was not made", GetLastError());
    const HANDLE h = CreateFileW(leg.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                                 nullptr);
    if (h == INVALID_HANDLE_VALUE) return Refuzat("the folder was not opened", GetLastError());
    const std::wstring sub = L"\\??\\" + tinta;
    const std::size_t subB = sub.size() * sizeof(wchar_t), printB = tinta.size() * sizeof(wchar_t);
    const std::size_t lungimeDate = 8 + subB + 2 + printB + 2;  // the four offsets/lengths, then both names with their zeros
    std::vector<BYTE> b(8 + lungimeDate, 0);
    const DWORD tag = IO_REPARSE_TAG_MOUNT_POINT;
    const WORD campuri[] = {static_cast<WORD>(lungimeDate), 0, 0, static_cast<WORD>(subB), static_cast<WORD>(subB + 2), static_cast<WORD>(printB)};
    std::memcpy(b.data(), &tag, 4);
    std::memcpy(b.data() + 4, campuri, sizeof campuri);
    std::memcpy(b.data() + 16, sub.data(), subB);
    std::memcpy(b.data() + 16 + subB + 2, tinta.data(), printB);
    DWORD n = 0;
    const BOOL ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, b.data(), static_cast<DWORD>(b.size()), nullptr, 0, &n, nullptr);
    const DWORD eroare = GetLastError();
    CloseHandle(h);
    return ok ? std::string() : Refuzat("the folder was not turned into a link", eroare);
}

// A junction may lead only below this test's own folder, "_intern\tmp\teste_fs_jonctiune" or its "_x86": whoever deletes through one by mistake reaches nothing else
bool InDosarulTestului(const std::wstring& tinta) {
    const std::wstring t = aero::fs::CaleReala(aero::fs::CaleCompleta(tinta)),
                       d = aero::fs::CaleReala(aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\_intern\\tmp")) + L"\\teste_fs_jonctiune";
    for (const wchar_t* x : {L"\\", L"_x86\\"}) {
        const std::wstring p = d + x;
        if (t.size() > p.size() && _wcsnicmp(t.c_str(), p.c_str(), p.size()) == 0) return true;
    }
    return false;
}

// The junction is there and leads to a folder that is there too, left by the last run or made now. One check either way: the number of checks is the same
// the first time and every other time
bool Leaga(const std::wstring& leg, const std::wstring& tinta) {
    std::string deCe;
    if (!InDosarulTestului(tinta)) deCe = "it would lead out of the test's own folder: not made";
    else if (!Exista(leg)) deCe = FaJonctiune(leg, tinta);
    if (deCe.empty()) {
        SetLastError(ERROR_SUCCESS);
        if (EsteLegatura(leg) && Exista(tinta) && Exista(leg + L"\\") && aero::fs::CaleReala(leg) == aero::fs::CaleReala(tinta)) return true;
        deCe = "it does not lead where it should (error " + std::to_string(GetLastError()) + ")";
    }
    std::printf("  the junction %ls: %s\n", leg.c_str(), deCe.c_str());
    return false;
}

}  // namespace

void TestJonctiune() {
    constexpr int kVerificari = 125;
    const int rulate = Rulate();
    const std::wstring tmp = aero::fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\_intern\\tmp");
    if (!Exista(tmp)) return Sarite(kVerificari, "the junction test runs only on the work PC");
    // a folder for each platform: the two AeroTests can run at the same time
    const std::wstring d = tmp + L"\\teste_fs_jonctiune" + (sizeof(void*) == 8 ? L"" : L"_x86"), tinta = d + L"\\tinta", leg = d + L"\\leg";
    const std::wstring plecata = d + L"\\leg_away";  // the junction's other name, for a while (below)
    CreateDirectoryW(d.c_str(), nullptr);
    CreateDirectoryW(tinta.c_str(), nullptr);
    if (!Exista(leg)) MoveFileW(plecata.c_str(), leg.c_str());  // a run that was cut meanwhile
    // the guard on the junctions' targets is asked here too, without making any: the folder itself, the one above it, one beside it and a way out through ".." are refused
    AERO_CHECK(Leaga(leg, tinta) && InDosarulTestului(d + L"\\a\\b") && !InDosarulTestului(d) && !InDosarulTestului(tmp) && !InDosarulTestului(tmp + L"\\other\\x") &&
               !InDosarulTestului(d + L"2\\x") && !InDosarulTestului(d + L"\\..\\other\\x"));
    AERO_CHECK(EsteLegatura(leg));  // reused from the last run, or made now
    if (!EsteLegatura(leg)) return;
    DeleteFileW((tinta + L"\\x.txt").c_str());  // a plain file in the real folder (never through the link)

    aero::fs::Reseteaza();
    aero::fs::PermiteDosar(d);
    std::string e;
    const aero::fs::Contoare inainte = aero::fs::Stare();
    // through the junction: refused, and nothing reaches the folder it points to
    AERO_CHECK(!aero::fs::EsteInauntru(leg + L"\\x.txt"));
    AERO_CHECK(!aero::fs::EsteInauntru(leg));
    AERO_CHECK(!aero::fs::ScrieFisier(leg + L"\\x.txt", "x", 1, &e));
    AERO_CHECK(!aero::fs::CreeazaDosare(leg + L"\\sub", &e));
    AERO_CHECK(!Exista(tinta + L"\\x.txt") && !Exista(tinta + L"\\sub"));
    AERO_CHECK(aero::fs::Stare().refuzate >= inainte.refuzate + 2);
    // the real folder next to it: allowed
    AERO_CHECK(aero::fs::ScrieFisier(tinta + L"\\y.txt", "y", 1, &e));
    // an allowed folder that IS a junction (the person chose where the data lives): writing inside it is allowed, by design
    aero::fs::Reseteaza();
    aero::fs::PermiteDosar(leg);
    AERO_CHECK(aero::fs::EsteInauntru(leg + L"\\z.txt"));
    AERO_CHECK(aero::fs::ScrieFisier(leg + L"\\z.txt", "z", 1, &e) && Exista(tinta + L"\\z.txt"));
    aero::fs::Reseteaza();

    // the way to a folder does not matter, only the folder: a launcher in `leg` is the one in `tinta`, and an update in one is seen from the other.
    // Also for a folder that is not made yet
    AERO_CHECK(aero::fs::CaleReala(leg) == aero::fs::CaleReala(tinta) && aero::fs::CaleReala(leg) != aero::fs::CaleReala(d));
    AERO_CHECK(aero::app::NumeMutex(leg + L"\\new\\data") == aero::app::NumeMutex(tinta + L"\\new\\data"));
    const aero::update::Loc direct{tinta + L"\\p", tinta + L"\\p\\data"}, prinLegatura{leg + L"\\p", leg + L"\\p\\data"};
    const aero::update::Lacat eu(direct, 0);
    bool altul = true, lucreaza = false;
    std::thread([&] {
        altul = aero::update::Lacat(prinLegatura, 50).Luat();
        lucreaza = aero::update::SeLucreaza(prinLegatura);
    }).join();
    AERO_CHECK(eu.Luat() && !altul && lucreaza);

    // the library too: games moved to another place, with a junction left in the old one, are not two games each, and a folder removed by one way
    // is removed by the other
    namespace app = aero::app;
    const std::wstring jocuri = tinta + L"\\lib", prinLeg = leg + L"\\lib", mostra = DosarExe() + L"\\..\\..\\..\\tests\\pe\\pe32_x86_gui.bin";
    aero::fs::PermiteDosar(d);
    std::vector<std::uint8_t> exe;
    AERO_CHECK(aero::fs::CitesteFisier(mostra, exe, 1u << 20, &e));
    for (const wchar_t* n : {L"Alfa", L"Beta"}) {
        const std::wstring j = jocuri + L"\\" + n;
        AERO_CHECK(aero::fs::CreeazaDosare(j, &e) && aero::fs::ScrieFisier(j + L"\\" + n + L".exe", exe.data(), exe.size(), &e) &&
                   aero::fs::ScrieFisier(j + L"\\main.pak", "", 0, &e));
    }
    app::OptiuniScanare o;
    o.dosare = {prinLeg};
    o.discuri = {jocuri};
    const std::vector<app::Joc> tot = app::Scaneaza(o);
    AERO_CHECK(tot.size() == 2 && tot[0].exe == prinLeg + L"\\Alfa\\Alfa.exe" && tot[0].sursa == app::Sursa::Dosar && !tot[0].cheie.empty());
    app::OptiuniScanare doarDisc;
    doarDisc.discuri = {jocuri};
    const std::vector<app::Joc> dePeDisc = app::Scaneaza(doarDisc);
    AERO_CHECK(dePeDisc.size() == 2 && dePeDisc[0].cheie == tot[0].cheie && dePeDisc[0].exe != tot[0].exe);
    // Epic's list has the old way to a game that was moved, with a junction left in its place: it is that game, with its name, its exe and its number
    const std::wstring lista = d + L"\\epic items";
    std::string unde, item;
    for (const char x : aero::json::Utf8(prinLeg + L"\\Alfa")) unde += x == '\\' ? "\\\\" : std::string(1, x);
    item = R"({"bIsApplication":true,"DisplayName":"Alfa: the First","LaunchExecutable":"Alfa.exe","AppCategories":["games"],"CatalogNamespace":"n","CatalogItemId":"i","AppName":"a","InstallLocation":")" + unde + "\"}";
    AERO_CHECK(aero::fs::CreeazaDosare(lista, &e) && aero::fs::ScrieFisier(lista + L"\\1.item", item.data(), item.size(), &e));
    app::OptiuniScanare cuEpic = doarDisc;
    cuEpic.epic = lista;
    const std::vector<app::Joc> mutat = app::Scaneaza(cuEpic);
    AERO_CHECK(mutat.size() == 2 && mutat[0].nume == L"Alfa: the First" && mutat[0].exe == jocuri + L"\\Alfa\\Alfa.exe" && mutat[0].idMagazin == "n:i:a" && mutat[1].nume == L"Beta" && mutat[1].idMagazin.empty());
    app::StatScanare oprita;
    oprita.oprita = oprita.opritaDeUtilizator = true;
    AERO_CHECK(app::DupaScanare(tot, dePeDisc, true, oprita, o).size() == 2);  // the same two games, not four
    doarDisc.excluse = {prinLeg};
    app::StatScanare st;
    AERO_CHECK(app::Scaneaza(doarDisc, &st).empty());
    oprita.cai = st.cai;
    const std::wstring alfa = jocuri + L"\\Alfa";
    AERO_CHECK(app::DupaScanare({}, dePeDisc, true, oprita, doarDisc).empty() && !app::EsteExclus(alfa, doarDisc));  // nothing known: only as written
    st.cai.Afla(alfa);
    AERO_CHECK(app::EsteExclus(alfa, doarDisc, st.cai));
    // the key survives the cache
    std::vector<app::Joc> citite;
    AERO_CHECK(app::DinJson(app::InJson(tot), citite) && citite.size() == 2 && citite[0].cheie == tot[0].cheie && citite[1].cheie == tot[1].cheie);
    // the settings, at a click: only what is written counts, no folder is opened for it. The end of the search puts them right
    using V = std::vector<std::wstring>;
    app::Setari s;
    app::CaiReale cai;
    const unsigned intrebari = aero::fs::IntrebariReale();
    const V amandoua{jocuri, prinLeg};
    AERO_CHECK(app::AdaugaDosar(s, jocuri) && app::AdaugaDosar(s, prinLeg) && s.dosare == amandoua && !app::ScoateReadaugate(s, cai));
    AERO_CHECK(aero::fs::IntrebariReale() == intrebari);
    cai.Afla(jocuri);
    cai.Afla(prinLeg);
    cai.Afla(prinLeg);
    AERO_CHECK(aero::fs::IntrebariReale() == intrebari + 2);
    // put twice, by two ways: both stay, whatever the search knows now
    AERO_CHECK(!app::ScoateReadaugate(s, cai) && s.dosare == amandoua && s.excluse.empty());
    // one of the two removed: the folder is still in the library, so it is not a removed one
    AERO_CHECK(app::EliminaDosar(s, 0) && s.excluse == V{jocuri} && app::ScoateReadaugate(s, cai) && s.excluse.empty() && s.dosare == V{prinLeg});
    // removed, and added again by the other way
    AERO_CHECK(app::EliminaDosar(s, 0) && !app::ScoateReadaugate(s, cai) && app::AdaugaDosar(s, jocuri) && s.excluse == V{prinLeg});
    AERO_CHECK(app::ScoateReadaugate(s, cai) && s.excluse.empty() && s.dosare == V{jocuri});
    // removed by both ways: both are remembered, or its games would come back when one of them is not there
    AERO_CHECK(app::EliminaDosar(s, 0) && app::AdaugaDosar(s, prinLeg) && app::EliminaDosar(s, 0) && !app::ScoateReadaugate(s, cai) && s.excluse == amandoua);
    AERO_CHECK(aero::fs::IntrebariReale() == intrebari + 2);

    // the same, day after day, with a way that comes and goes (a network letter Windows did not connect again; here the junction gets another name).
    // One day = the search, what the window does at its end, and the settings as the next start reads them
    app::Setari zile;
    const auto Zi = [&] {
        app::OptiuniScanare q;
        q.dosare = zile.dosare;
        q.excluse = zile.excluse;
        app::StatScanare sq;
        std::vector<app::Joc> g = app::Scaneaza(q, &sq);
        app::ScoateReadaugate(zile, sq.cai);
        zile = app::DinJson(app::InJson(zile));
        return g;
    };
    const auto Prin = [](const std::vector<app::Joc>& g, const std::wstring& dosar) {  // the two games, once each, through this folder
        return g.size() == 2 && g[0].exe == dosar + L"\\Alfa\\Alfa.exe" && g[1].exe == dosar + L"\\Beta\\Beta.exe";
    };
    AERO_CHECK(app::AdaugaDosar(zile, prinLeg) && Prin(Zi(), prinLeg));
    AERO_CHECK(MoveFileW(leg.c_str(), plecata.c_str()) && Zi().empty() && zile.dosare == V{prinLeg});
    AERO_CHECK(app::AdaugaDosar(zile, jocuri) && Prin(Zi(), jocuri));
    const V drumuri{prinLeg, jocuri};
    AERO_CHECK(MoveFileW(plecata.c_str(), leg.c_str()) && Prin(Zi(), prinLeg) && zile.dosare == drumuri);
    AERO_CHECK(MoveFileW(leg.c_str(), plecata.c_str()) && Prin(Zi(), jocuri) && zile.dosare == drumuri);
    // the same day, and Stop after the folders, while the drive is still walked: the games that were shown through the way that is gone now are the ones found
    // through the other, so each is there once. Stopped before the second folder too, and at the folder limit
    app::OptiuniScanare q;
    q.dosare = drumuri;
    q.discuri = {tinta};
    app::StatScanare sq;
    const std::size_t toate = (app::Scaneaza(q, &sq), sq.dosare);
    // One check for all the places it can be stopped at: how many there are depends on what the last runs left here. It says at which one, what was wrong there
    // and what Windows said; and the folders have to be there still, or the walk is shorter and nobody knows
    std::string gresit;
    for (std::size_t n = 1; n < toate && gresit.empty(); ++n) {
        q.opresteDupa = n;
        SetLastError(ERROR_SUCCESS);
        std::vector<app::Joc> g = app::Scaneaza(q, &sq), aratate = tot;
        const DWORD eroare = GetLastError();
        app::Improspateaza(aratate, sq, q);
        const std::vector<app::Joc> r = app::DupaScanare(std::move(g), aratate, true, sq, q);
        const char* ce = !sq.opritaDeUtilizator ? "it was not stopped"
                         : r.size() < 2         ? "a game is missing"
                         : r[0].nume != L"Alfa" || r[1].nume != L"Beta" ? "other games are in their place"
                         : std::count_if(r.begin(), r.end(), [](const app::Joc& j) { return j.nume == L"Alfa"; }) != 1 ? "a game is there twice"
                                                                                                                       : nullptr;
        if (ce) gresit = "stopped after folder " + std::to_string(n) + " of " + std::to_string(toate) + ": " + ce + " (error " + std::to_string(eroare) + ")";
    }
    for (const std::wstring& x : {jocuri, jocuri + L"\\Alfa", jocuri + L"\\Beta"})
        if (gresit.empty() && !Exista(x)) gresit = aero::json::Utf8(x) + " is gone (error " + std::to_string(GetLastError()) + ")";
    if (!gresit.empty()) std::printf("  %s\n", gresit.c_str());
    std::printf("info: the search through the junction was stopped at each of %zu folders\n", toate - 1);
    AERO_CHECK(gresit.empty());
    AERO_CHECK(toate > 4);
    AERO_CHECK(MoveFileW(plecata.c_str(), leg.c_str()) && EsteLegatura(leg));
    {  // what this search has found out stays over what the last one knew: the way leads somewhere else today
        app::CaiReale ieri, azi;
        ieri.Afla(jocuri);
        ieri.Afla(prinLeg);
        AERO_CHECK(ieri.Aceeasi(jocuri, prinLeg) && MoveFileW(leg.c_str(), plecata.c_str()));
        azi.Afla(prinLeg);  // not there now: only as it is written
        azi.Completeaza(ieri);
        AERO_CHECK(!azi.Aceeasi(jocuri, prinLeg));
        AERO_CHECK(MoveFileW(plecata.c_str(), leg.c_str()) && EsteLegatura(leg));
    }
    // one of the two ways removed, and Stop before the search knew again that they are the same folder: the last search knew it. The games stay
    app::OptiuniScanare unul;
    unul.dosare = {jocuri};
    unul.excluse = {prinLeg};
    unul.opresteDupaIntrebari = 0;
    AERO_CHECK(app::Scaneaza(unul, &sq).empty() && sq.neintrebate && app::DupaScanare({}, tot, true, sq, unul).empty());  // nobody told it
    app::OptiuniScanare inainteDe;
    inainteDe.dosare = drumuri;
    app::Scaneaza(inainteDe, &sq);
    unul.stiute = sq.cai;
    AERO_CHECK(app::Scaneaza(unul, &sq).empty() && sq.neintrebate && Prin(app::DupaScanare({}, tot, true, sq, unul), prinLeg));

    // Stop before it knew that `prinLeg` is another way to `tinta`: the games found through it stay, and go only with it
    app::OptiuniScanare devreme;
    devreme.dosare = {prinLeg};
    devreme.opresteDupaIntrebari = 1;
    AERO_CHECK(app::Scaneaza(devreme, &st).empty() && st.neintrebate);
    st.cai = {};  // as if the one it had asked about were another
    AERO_CHECK(app::DupaScanare({}, tot, true, st, devreme).size() == 2 && app::DupaScanare({}, tot, true, st, {}).empty());

    // the order the drives are walked in: the one that holds the others first, whatever their letters; a second letter of the same place (here a
    // folder) is left out, first or last. The others stay as they are
    const auto Ordine = [](const V& radacini) {
        app::CaiReale c;
        for (const std::wstring& x : radacini) c.Afla(x);
        V r;
        for (const std::size_t i : app::OrdineDiscuri(radacini, c)) r.push_back(radacini[i]);
        return r;
    };
    AERO_CHECK((Ordine({tinta, leg}) == V{tinta} && Ordine({leg, L"", tinta}) == V{leg} && Ordine({}).empty()));
    AERO_CHECK((Ordine({prinLeg, tinta}) == V{tinta, prinLeg} && Ordine({jocuri, tinta, d}) == V{d, tinta, jocuri} && Ordine({d, L"", tinta}) == V{d, tinta}));
    AERO_CHECK((Ordine({d + L"\\bb", d + L"\\aa"}) == V{d + L"\\bb", d + L"\\aa"} && Ordine({d + L"\\aa", d + L"\\bb"}) == V{d + L"\\aa", d + L"\\bb"}));
    // a letter for a folder of a drive is walked too, because the drive's own walk does not reach everything there: too deep, or in a folder it
    // skips. What both reach is there once
    const std::wstring adanc = tinta + L"\\1\\2\\3", sarit = tinta + L"\\Temp", vechi = tinta + L"\\old", alMeu = tinta + L"\\ProgramData";
    AERO_CHECK(aero::fs::StergeArbore(vechi, &e) && aero::fs::StergeArbore(alMeu, &e));
    const auto Fa = [&](const std::wstring& dosar, const std::wstring& nume) {
        AERO_CHECK(aero::fs::CreeazaDosare(dosar, &e) && aero::fs::ScrieFisier(dosar + L"\\" + nume + L".exe", exe.data(), exe.size(), &e) &&
                   aero::fs::ScrieFisier(dosar + L"\\main.pak", "", 0, &e));
    };
    Fa(adanc + L"\\4\\5\\6\\7\\Deep", L"a");
    Fa(sarit + L"\\Skipped", L"a");
    // old games with a letter of their own: what is inside them is not another game, wherever their exe is
    Fa(vechi + L"\\Gama", L"Gama");
    Fa(vechi + L"\\Gama\\extra", L"a");
    Fa(vechi + L"\\Omega\\bin", L"Omega");
    Fa(vechi + L"\\Omega\\data\\1\\2\\3\\viewer", L"a");  // too deep for the drive's walk, not for the one of a letter for "old"
    const auto Nume = [](const std::vector<app::Joc>& jocuriGasite) {
        V r;
        for (const app::Joc& j : jocuriGasite) r.push_back(j.nume);
        return r;
    };
    app::OptiuniScanare litere;
    litere.discuri = {leg + L"\\old\\Omega", tinta, prinLeg, adanc, sarit, leg, leg + L"\\old\\Gama", vechi};
    AERO_CHECK((Nume(app::Scaneaza(litere, &st)) == V{L"Alfa", L"Beta", L"Deep", L"Gama", L"Omega", L"Skipped"}));
    AERO_CHECK(st.discuri.size() == 7 && st.discuri[0].radacina == tinta);
    litere.discuri = {tinta};
    AERO_CHECK((Nume(app::Scaneaza(litere)) == V{L"Alfa", L"Beta", L"Gama", L"Omega"}));
    // a game of a folder the person added, in a place the drive's walk skips, and a letter for that game: the same. A subfolder that holds many games is
    // a place with games in the folder's own search too
    Fa(alMeu + L"\\Own", L"Own");
    Fa(alMeu + L"\\Own\\extra", L"a");
    Fa(alMeu + L"\\Many\\Many", L"Many");
    Fa(alMeu + L"\\Many\\Other", L"Other");
    AERO_CHECK(aero::fs::ScrieFisier(alMeu + L"\\Many\\notes.exe", exe.data(), exe.size(), &e));  // a program that lies there makes it no single game
    litere.dosare = {alMeu};
    for (const V& discuri : {V{tinta, alMeu + L"\\Own"}, V{alMeu + L"\\Own", tinta}}) {
        litere.discuri = discuri;
        AERO_CHECK((Nume(app::Scaneaza(litere)) == V{L"Alfa", L"Beta", L"Gama", L"Many", L"Omega", L"Other", L"Own"}));
    }
    litere.discuri = {alMeu + L"\\Own", alMeu + L"\\Many"};
    AERO_CHECK((Nume(app::Scaneaza(litere)) == V{L"Many", L"Other", L"Own"}));
    // a letter for a game of the added folder, or for the added folder that is the game itself; its exe in "bin", the signs there too or only in the game's
    // folder: never its "extra"
    const std::wstring inBin = alMeu + L"\\In bin", semneSus = alMeu + L"\\Signs above";
    Fa(inBin + L"\\bin", L"In bin");
    Fa(inBin + L"\\extra", L"a");
    Fa(semneSus, L"start");
    AERO_CHECK(aero::fs::CreeazaDosare(semneSus + L"\\bin", &e) && aero::fs::ScrieFisier(semneSus + L"\\bin\\Signs above.exe", exe.data(), exe.size(), &e));
    Fa(semneSus + L"\\extra", L"a");
    for (const auto& [dosar, nume] : std::vector<std::pair<std::wstring, std::wstring>>{{alMeu + L"\\Own", L"Own"}, {inBin, L"In bin"}, {semneSus, L"Signs above"}}) {
        app::OptiuniScanare unu;
        unu.dosare = unu.discuri = {dosar};
        AERO_CHECK(Nume(app::Scaneaza(unu)) == V{nume});
        unu.dosare = {alMeu};
        AERO_CHECK((Nume(app::Scaneaza(unu)) == V{L"In bin", L"Many", L"Other", L"Own", L"Signs above"}));
    }
    // a program without signs of a game that lies in a folder with games makes it no game, also when nothing there is called as its folder
    const std::wstring set = alMeu + L"\\Set", loose = set + L"\\Loose";
    Fa(loose + L"\\X", L"start");
    Fa(loose + L"\\Y", L"start");
    AERO_CHECK(aero::fs::ScrieFisier(loose + L"\\notes.exe", exe.data(), exe.size(), &e));
    app::OptiuniScanare amestec;
    amestec.dosare = {set};
    amestec.discuri = {loose};
    AERO_CHECK((Nume(app::Scaneaza(amestec)) == V{L"X", L"Y"}));

    // Program Files seen through a junction is still Program Files: one library that other programs use too makes no game there
    const std::wstring pf = d + L"\\pf\\Program Files", pfLeg = d + L"\\pf_leg";
    aero::fs::PermiteDosar(d + L"\\pf");
    Fa(pf + L"\\Alfa", L"Alfa");
    AERO_CHECK(aero::fs::CreeazaDosare(pf + L"\\Lumini", &e) && aero::fs::ScrieFisier(pf + L"\\Lumini\\LM_Support.exe", exe.data(), exe.size(), &e) &&
               aero::fs::ScrieFisier(pf + L"\\Lumini\\bass.dll", "", 0, &e));
    AERO_CHECK(Leaga(pfLeg, pf));
    AERO_CHECK(EsteLegatura(pfLeg));
    app::OptiuniScanare prin;
    prin.discuri = {pfLeg};
    AERO_CHECK((Nume(app::Scaneaza(prin)) == V{L"Alfa"}));
    // a link inside a game's folder that leads out of it: the program behind it is not this game's, also when the store's file says so. Its name is still good
    const std::wstring gog = d + L"\\gog", lie = gog + L"\\Lie", afara = d + L"\\gog_out";
    const std::string info = R"({"name":"Truth","playTasks":[{"type":"FileTask","isPrimary":true,"path":"way\\out.exe"}]})";
    Fa(lie, L"lie");
    AERO_CHECK(aero::fs::CreeazaDosare(afara, &e) && aero::fs::ScrieFisier(afara + L"\\out.exe", exe.data(), exe.size(), &e) &&
               aero::fs::ScrieFisier(lie + L"\\goggame-1.info", info.data(), info.size(), &e));
    AERO_CHECK(Leaga(lie + L"\\way", afara));
    prin.discuri = {gog};
    const std::vector<app::Joc> alLui = app::Scaneaza(prin);
    AERO_CHECK(alLui.size() == 1 && alLui[0].exe == lie + L"\\lie.exe" && alLui[0].nume == L"Truth");
    // the person's shortcut through a junction leads to the same game the drive gave
    app::OptiuniScanare drept;
    drept.discuri = {d + L"\\pf"};
    const app::Potrivire potrivire = app::Potriveste({{L"Alfa", pfLeg + L"\\Alfa\\Alfa.exe", L""}}, app::Scaneaza(drept), drept.discuri);
    AERO_CHECK(potrivire.gasite == 1 && potrivire.ratate.empty() && potrivire.nesocotite.empty());

    // the tests' door to the launcher looks at where a folder leads, not at how it is written. These two junctions stay, as `leg` does
    const std::wstring usa = DosarExe() + L"\\teste_usa", rad = usa + L"\\rad", temp = usa + L"\\temp_leg", date = usa + L"\\rad2\\data";
    aero::fs::PermiteDosar(usa);
    AERO_CHECK(aero::fs::CreeazaDosare(rad, &e) && aero::fs::CreeazaDosare(usa + L"\\rad2", &e));
    AERO_CHECK(Leaga(temp, tinta));
    AERO_CHECK(Leaga(date, tinta));
    AERO_CHECK(EsteLegatura(temp) && EsteLegatura(date));
    PornireLauncher p = Pregateste(usa, rad + L"\\AeroGame.exe", L"");
    AERO_CHECK(CeLipseste(p).empty());
    p.mediu[L"TEMP"] = temp;
    AERO_CHECK(CeLipseste(p).find("TEMP does") == 0);
    // its data folder is one: everything it needs is put there first, through the real folder, so only the way out is left to be refused
    app::Setari oprite;
    oprite.updateuri = app::ModUpdate::Oprit;
    AERO_CHECK(app::Salveaza(tinta + L"\\settings.json", oprite, &e));
    p = Pregateste(usa, usa + L"\\rad2\\AeroGame.exe", L"");
    AERO_CHECK(CeLipseste(p).find("its data would not") == 0);

    // the requirements tool deletes data\cerinte\ at its end: not when that, or the data folder above it, leads somewhere else
    const std::wstring masurat = d + L"\\cerinte", prinDate = d + L"\\cerinte_date", alOmului = tinta + L"\\cerinte\\keep.txt";
    AERO_CHECK(aero::fs::CreeazaDosare(masurat + L"\\data", &e) && aero::fs::CreeazaDosare(prinDate, &e) && aero::fs::CreeazaDosare(tinta + L"\\cerinte", &e) &&
               aero::fs::ScrieFisier(alOmului, "x", 1, &e));
    AERO_CHECK(Leaga(masurat + L"\\data\\cerinte", tinta + L"\\cerinte"));
    AERO_CHECK(Leaga(prinDate + L"\\data", tinta));
    for (const std::wstring& x : {masurat, prinDate}) {
        app::Locuri loc;
        loc.dosarExe = x;
        loc.date = x + L"\\data";
        aero::fs::Reseteaza();
        aero::fs::PermiteDosar(loc.date);  // as the launcher allows it
        e.clear();
        AERO_CHECK(!app::cerinte::StergeCerinte(loc, &e) && !e.empty() && Exista(alOmului) && Exista(x + L"\\data\\cerinte"));
        AERO_CHECK(!app::cerinte::DateleLaLocul(loc));  // and nothing is measured there: the first run would leave its files in the other place
        AERO_CHECK(app::cerinte::DusInAltaParte(loc) == loc.date + (x == masurat ? L"\\cerinte" : L""));
        // The tool itself, without --report: what is in the other place stays as it is, a good measurement too, and nobody is told to delete it. Why is said on the screen; in a
        // file only where the data folder itself is ours
        const std::wstring acolo = tinta + L"\\requirements.json", refuz = loc.date + L"\\requirements_refuz.json", langa = d + L"\\r_refuz.json";
        AERO_CHECK(aero::fs::PermiteDosar(d) && aero::fs::ScrieFisier(acolo, "good", 4, &e) && aero::fs::StergeFisier(langa, &e));
        aero::fs::Reseteaza();
        DeleteFileW((masurat + L"\\data\\requirements_refuz.json").c_str());
        std::string ecran;
        std::vector<std::uint8_t> bun;
        AERO_CHECK(UnealtaRefuza(x, L"", &ecran) == 2 && ecran.rfind("NU: ", 0) == 0 && ecran.find("duce in alt loc") != std::string::npos && ecran.find("sterge-l") == std::string::npos);
        AERO_CHECK(Exista(alOmului) && aero::fs::CitesteFisier(acolo, bun, 100, &e) && std::string(bun.begin(), bun.end()) == "good" && !Exista(tinta + L"\\requirements_refuz.json"));
        AERO_CHECK(Exista(refuz) == (x == masurat));
        // with a --report that leads into the other place, the same; with one that is somewhere else, beside it
        ecran.clear();
        AERO_CHECK(UnealtaRefuza(x, (x == masurat ? loc.date + L"\\cerinte" : loc.date) + L"\\q.json", &ecran) == 2 && !ecran.empty() && !Exista(tinta + L"\\q_refuz.json") &&
                   !Exista(tinta + L"\\cerinte\\q_refuz.json"));
        AERO_CHECK(UnealtaRefuza(x, d + L"\\r.json", &ecran) == 2 && Exista(langa));
    }
    aero::fs::Reseteaza();
    if (Rulate() - rulate != kVerificari) AERO_CHECK(Rulate() - rulate == kVerificari);  // the number said when they are skipped is the number that run
}

}  // namespace aero::test
