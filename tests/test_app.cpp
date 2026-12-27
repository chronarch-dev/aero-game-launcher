// Aero Game Launcher - tests for the launcher's logic without a window: the command line, the settings file, where the data goes,
// and the library (the classifier and a scan of a test folder built here from the tests\pe samples, with real .lnk shortcuts, a
// broken one, diacritics, an installer in disguise and redistributables). Everything is written only next to AeroTests.exe
// (teste_app_tmp\) and removed at the end.
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <winioctl.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "Test.h"
#include "app/Argumente.h"
#include "app/Biblioteca.h"
#include "app/Cautari.h"
#include "app/DialogFisier.h"
#include "app/Discuri.h"
#include "app/Locuri.h"
#include "app/Magazine.h"
#include "app/Setari.h"
#include "app/Zona.h"
#include "common/Dll.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"

namespace aero::test {
namespace {

using namespace aero::app;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool Args(std::initializer_list<const wchar_t*> l, Argumente& a, std::wstring* e = nullptr) {
    std::vector<std::wstring> v;
    for (const wchar_t* x : l) v.emplace_back(x);
    return Citeste(v, a, e);
}

void TestArgumente() {
    Argumente a;
    std::wstring e;
    AERO_CHECK(Args({}, a) && !a.portabil && !a.selftest && a.fisier.empty());
    AERO_CHECK(Args({L"--portable"}, a) && a.portabil && !a.selftest);
    AERO_CHECK(Args({L"--selftest"}, a) && a.portabil && a.selftest);  // the selftest is always portable
    AERO_CHECK(Args({L"--portable", L"--selftest", L"--report", L"r.json", L"--shots", L"c", L"--library", L"D:\\lib", L"--dpi", L"150",
                     L"--lang", L"ro", L"--only", L"gfx"},
                    a));
    AERO_CHECK(a.raport == L"r.json" && a.capturi == L"c" && a.biblioteca == L"D:\\lib" && a.dpi == 150 && a.limba == L"ro" && a.doar == L"gfx");
    AERO_CHECK(Args({L"D:\\x\\AeroGameLauncher_V1.0_Build1_ALEXANDRIA_x64.agupdate"}, a) && a.fisier.size() > 10 && !a.portabil);
    AERO_CHECK(Args({L"--portable", L"--library", L"tests\\biblioteca"}, a) && a.biblioteca == L"tests\\biblioteca");
    AERO_CHECK(Args({L"--dummy-game", L"20"}, a) && a.jocFalsSec == 20 && !a.dupaUpdate);
    AERO_CHECK(Args({L"--portable", L"--after-update"}, a) && a.dupaUpdate && a.portabil);  // the updater's
    AERO_CHECK(Args({L"--directx", L"000000000001a2b3"}, a) && a.directx == 0x1a2b3 && !a.portabil && Args({}, a) && !a.directx);
    AERO_CHECK(!Args({L"--directx"}, a) && !Args({L"--directx", L"1a2b3"}, a, &e) && e.find(L"--directx") != std::wstring::npos);
    // alone on its line: this one starts no launcher, whatever else is asked of it
    AERO_CHECK(!Args({L"--directx", L"000000000001a2b3", L"--portable"}, a, &e) && e.find(L"--portable") != std::wstring::npos);
    AERO_CHECK(!Args({L"--selftest", L"--directx", L"000000000001a2b3"}, a, &e) && e.find(L"--selftest") != std::wstring::npos && !Args({L"--directx", L"000000000001a2b3", L"a.agupdate"}, a));
    // refused: unknown, mistyped, missing values, the selftest's options alone, two files, out of range
    AERO_CHECK(!Args({L"--portble"}, a, &e) && e.find(L"--portble") != std::wstring::npos);
    AERO_CHECK(!Args({L"-portable"}, a));
    AERO_CHECK(!Args({L"--report"}, a));
    AERO_CHECK(!Args({L"--report", L"--portable"}, a));
    AERO_CHECK(!Args({L"--report", L"r.json"}, a, &e) && e.find(L"--selftest") != std::wstring::npos);
    AERO_CHECK(!Args({L"--perf"}, a));
    AERO_CHECK(!Args({L"a.agupdate", L"b.agupdate"}, a));
    AERO_CHECK(!Args({L"--selftest", L"a.agupdate"}, a));
    AERO_CHECK(!Args({L"--selftest", L"--dpi", L"120"}, a));
    AERO_CHECK(!Args({L"--selftest", L"--dpi", L"abc"}, a));
    AERO_CHECK(!Args({L"--dummy-game", L"0"}, a));
    AERO_CHECK(!Args({L"--dummy-game", L"99999"}, a));
    AERO_CHECK(!Args({L"--selftest", L"--report", L"a", L"--report", L"b"}, a));
    // a language the launcher does not have and a group that does not exist are refused (they used to run and say "OK")
    AERO_CHECK(!Args({L"--selftest", L"--lang", L"zz"}, a, &e) && e.find(L"en, ro") != std::wstring::npos);
    AERO_CHECK(!Args({L"--selftest", L"--lang", L"ar"}, a));  // Arabic is not in the launcher yet
    AERO_CHECK(!Args({L"--selftest", L"--lang", L"rö"}, a));
    AERO_CHECK(!Args({L"--lang", L"zz"}, a));  // the launcher's own --lang too
    AERO_CHECK(Args({L"--selftest", L"--lang", L"en-US"}, a) && Args({L"--lang", L"RO"}, a));
    AERO_CHECK(!Args({L"--selftest", L"--only", L"nonexistent"}, a, &e) && e.find(L"upd.over") != std::wstring::npos);
    AERO_CHECK(!Args({L"--selftest", L"--only", L"UI"}, a) && !Args({L"--selftest", L"--only", L"fb"}, a));
    for (const wchar_t* g : kGrupuriSelftest) AERO_CHECK(Args({L"--selftest", L"--only", g}, a) && a.doar == g);
    // the language rule: these messages are shown as they are, so they come in the launcher's languages
    const i18n::Limba inainte = i18n::Curenta();
    i18n::Seteaza(i18n::Limba::Ro);
    AERO_CHECK(!Args({L"--portble"}, a, &e) && e == L"Opțiune necunoscută: --portble");
    AERO_CHECK(!Args({L"a.agupdate", L"b.agupdate"}, a, &e) && e == L"Se poate deschide un singur fișier odată.");
    AERO_CHECK(!Args({L"--report", L"r.json"}, a, &e) && e == L"Opțiunea asta merge doar cu --selftest.");
    i18n::Seteaza(i18n::Limba::En);
    AERO_CHECK(!Args({L"--report"}, a, &e) && e == L"--report needs a value.");
    i18n::Seteaza(inainte);
    AERO_CHECK(ArgumenteProces().size() + 1 == static_cast<std::size_t>(__argc));  // the test runner's own command line, without its name
}

// The requirements tool and the launcher it starts: each refusal in both languages, word for word
void TestArgumenteCerinte() {
    Argumente a;
    std::wstring e;
    AERO_CHECK(Args({L"--portable", L"--requirements", L"--role", L"minimum"}, a) && a.cerinte && a.portabil && !a.selftest && a.rol == L"minimum" && a.nivel.empty() &&
               !a.doarVerifica && a.scenariu.empty());
    AERO_CHECK(Args({L"--only-check", L"--level", L"modern", L"--report", L"r.json", L"--role", L"recommended", L"--requirements", L"--portable"}, a) && a.doarVerifica &&
               a.nivel == L"modern" && a.raport == L"r.json" && a.rol == L"recommended");
    for (const wchar_t* s : {L"start", L"rest", L"use", L"game"})
        AERO_CHECK(Args({L"--portable", L"--scenario", s, L"--level", L"classic"}, a) && a.scenariu == s && a.nivel == L"classic" && !a.cerinte && !a.inAfaraEcranului);
    AERO_CHECK(a.dpi == 100 && a.FaraOm());
    AERO_CHECK(Args({L"--portable", L"--scenario", L"use", L"--level", L"modern", L"--offscreen"}, a) && a.inAfaraEcranului && !a.probaFereastra && a.dpi == 200);
    AERO_CHECK(Args({L"--portable", L"--scenario", L"use", L"--level", L"modern", L"--window-probe"}, a) && a.probaFereastra && !a.inAfaraEcranului && a.dpi == 100);
    for (const NumeMod& x : NiveluriGrafice())  // every level there is, the next ones too
        AERO_CHECK(Args({L"--portable", L"--scenario", L"rest", L"--level", json::Utf16(x.cod).c_str()}, a));

    const struct {
        std::vector<std::wstring> linie;
        const wchar_t *en, *ro;
    } refuzate[] = {
        {{L"--requirements", L"--role", L"minimum"}, L"--requirements works only together with --portable.", L"--requirements merge doar împreună cu --portable."},
        {{L"--scenario", L"rest", L"--level", L"classic"}, L"--scenario works only together with --portable.", L"--scenario merge doar împreună cu --portable."},
        {{L"--selftest", L"--requirements", L"--role", L"minimum"}, L"--requirements works only together with --portable.", L"--requirements merge doar împreună cu --portable."},
        {{L"--portable", L"--requirements"}, L"--requirements works only together with --role.", L"--requirements merge doar împreună cu --role."},
        {{L"--portable", L"--scenario", L"rest"}, L"--scenario works only together with --level.", L"--scenario merge doar împreună cu --level."},
        {{L"--portable", L"--only-check"}, L"--only-check works only together with --requirements.", L"--only-check merge doar împreună cu --requirements."},
        {{L"--portable", L"--role", L"minimum"}, L"--role works only together with --requirements.", L"--role merge doar împreună cu --requirements."},
        {{L"--portable", L"--level", L"classic"}, L"--level works only together with --requirements.", L"--level merge doar împreună cu --requirements."},
        {{L"--portable", L"--offscreen"}, L"--offscreen works only together with --scenario.", L"--offscreen merge doar împreună cu --scenario."},
        {{L"--portable", L"--window-probe"}, L"--window-probe works only together with --scenario.", L"--window-probe merge doar împreună cu --scenario."},
        {{L"--portable", L"--scenario", L"use", L"--level", L"modern", L"--offscreen", L"--window-probe"}, L"--window-probe cannot be used together with --offscreen.",
         L"--window-probe nu se poate folosi împreună cu --offscreen."},
        {{L"--portable", L"--requirements", L"--role", L"best"}, L"--role takes one of these: minimum, recommended", L"--role primește una dintre acestea: minimum, recommended"},
        {{L"--portable", L"--scenario", L"play", L"--level", L"classic"}, L"--scenario takes one of these: start, rest, use, game",
         L"--scenario primește una dintre acestea: start, rest, use, game"},
        {{L"--portable", L"--scenario", L"rest", L"--level", L"auto"}, L"--level takes one of these: classic, modern", L"--level primește una dintre acestea: classic, modern"},
        {{L"--portable", L"--requirements", L"--role", L"minimum", L"--level", L"Classic"}, L"--level takes one of these: classic, modern",
         L"--level primește una dintre acestea: classic, modern"},
        // together with anything that is not theirs
        {{L"--selftest", L"--portable", L"--requirements", L"--role", L"minimum"}, L"--selftest cannot be used together with --requirements.",
         L"--selftest nu se poate folosi împreună cu --requirements."},
        {{L"--portable", L"--requirements", L"--role", L"minimum", L"--scan-real"}, L"--scan-real cannot be used together with --requirements.",
         L"--scan-real nu se poate folosi împreună cu --requirements."},
        {{L"--portable", L"--requirements", L"--role", L"minimum", L"--scenario", L"rest"}, L"--scenario cannot be used together with --requirements.",
         L"--scenario nu se poate folosi împreună cu --requirements."},
        {{L"--portable", L"--scenario", L"rest", L"--level", L"classic", L"--report", L"r.json"}, L"--report cannot be used together with --scenario.",
         L"--report nu se poate folosi împreună cu --scenario."},
        {{L"--portable", L"--scenario", L"rest", L"--level", L"classic", L"--library", L"D:\\x"}, L"--library cannot be used together with --scenario.",
         L"--library nu se poate folosi împreună cu --scenario."},
        {{L"--portable", L"--requirements", L"--role", L"minimum", L"a.agupdate"}, L"a.agupdate cannot be used together with --requirements.",
         L"a.agupdate nu se poate folosi împreună cu --requirements."},
        {{L"--portable", L"--requirements", L"--role"}, L"--role needs a value.", L"--role are nevoie de o valoare."},
    };
    const i18n::Limba inainte = i18n::Curenta();
    for (const auto& r : refuzate) {
        i18n::Seteaza(i18n::Limba::En);
        const bool en = !Citeste(r.linie, a, &e) && e == r.en;
        i18n::Seteaza(i18n::Limba::Ro);
        const bool ro = !Citeste(r.linie, a, &e) && e == r.ro;
        if (!en || !ro) std::printf("  the refusal of \"%s\": \"%s\"\n", json::Utf8(r.en).c_str(), json::Utf8(e).c_str());
        AERO_CHECK(en && ro);
    }
    i18n::Seteaza(inainte);
    AERO_CHECK(!Args({L"--portable", L"--report", L"r.json"}, a));  // still only the selftest's, and now the tool's
}

void TestSetari() {
    std::vector<std::string> av;
    Setari s = DinJson("", &av);
    AERO_CHECK(!av.empty() && s.modGrafic == ModGrafic::Auto && s.updateuri == ModUpdate::Notifica && s.canal == Canal::Stabil);
    AERO_CHECK(s.limba.empty() && s.dosare.empty() && s.fereastra.w == 0);
    av.clear();
    s = DinJson(R"({"v":1,"language":"ro","graphics":"classic","updates":"notify","channel":"beta",
                   "folders":["C:\\Games","c:\\games","D:\\Jocuri ăîș",""],
                   "window":{"x":10,"y":20,"w":1280,"h":800,"maximized":true},
                   "future_option":{"a":[1,2]}})",
                &av);
    AERO_CHECK(s.limba == "ro" && s.modGrafic == ModGrafic::Classic && s.updateuri == ModUpdate::Notifica && s.canal == Canal::Beta);
    AERO_CHECK(s.dosare.size() == 2 && s.dosare[1] == L"D:\\Jocuri ăîș");  // the same folder twice: once; the empty one: refused
    AERO_CHECK(av.size() == 1);
    AERO_CHECK(s.fereastra.x == 10 && s.fereastra.w == 1280 && s.fereastra.maximizata);
    // the scale the size was saved at: 0 in a file from before it was kept, or one that is not a scale
    AERO_CHECK(s.fereastra.dpi == 0 && InJson(s).find("\"dpi\"") == std::string::npos);
    for (const auto& [scris, citit] : {std::pair{144, 144}, std::pair{5, 0}, std::pair{100000, 0}}) {
        const Setari d = DinJson("{\"window\":{\"x\":10,\"y\":20,\"w\":1280,\"h\":800,\"dpi\":" + std::to_string(scris) + "}}");
        AERO_CHECK(d.fereastra.w == 1280 && d.fereastra.dpi == citit && DinJson(InJson(d)).fereastra.dpi == citit);
    }
    // unknown keys survive the round trip; known ones come back the same
    const std::string t = InJson(s);
    AERO_CHECK(t.find("future_option") != std::string::npos);
    av.clear();
    const Setari s2 = DinJson(t, &av);
    AERO_CHECK(av.empty() && InJson(s2) == t);
    // bad values: each falls back to its default, the others stay
    av.clear();
    s = DinJson(R"({"language":"fr","graphics":"ultra","updates":3,"channel":null,"folders":"C:\\","window":{"x":0,"y":0,"w":50,"h":50}})", &av);
    AERO_CHECK(av.size() == 6);
    // (updates: they had chosen something, and nobody knows what. Only told, never downloaded, until they choose again)
    AERO_CHECK(s.limba.empty() && s.modGrafic == ModGrafic::Auto && s.updateuri == ModUpdate::Notifica && s.canal == Canal::Stabil);
    AERO_CHECK(DinJson("{}").updateuri == ModUpdate::Automat && DinJson("not json").updateuri == ModUpdate::Notifica);  // nothing chosen yet; damaged
    AERO_CHECK(s.dosare.empty() && s.fereastra.w == 0);
    // the games started through their store: each once; what is none is left out, and said
    av.clear();
    s = DinJson(R"({"through_store":["steam:620","epic:a:b:c","steam:620"]})", &av);
    AERO_CHECK(av.empty() && s.prinMagazin == (std::vector<std::string>{"steam:620", "epic:a:b:c"}) && DinJson(InJson(s)).prinMagazin == s.prinMagazin && InJson(Setari{}).find("through_store") == std::string::npos);
    SchimbaPrinMagazin(s, "steam:620");
    SchimbaPrinMagazin(s, "steam:7");
    SchimbaPrinMagazin(s, "");
    AERO_CHECK(s.prinMagazin == (std::vector<std::string>{"epic:a:b:c", "steam:7"}));
    for (const char* rau : {R"({"through_store":[1,"","steam:1"]})", R"({"through_store":[{},"steam:1"]})", R"({"through_store":"steam:1"})"}) {
        av.clear();
        s = DinJson(rau, &av);
        AERO_CHECK(av.size() == 1 && s.prinMagazin.size() <= 1);
    }
    s = DinJson("{\"through_store\":[\"" + std::string(401, 'a') + "\",\"" + std::string(400, 'b') + "\"]}");
    AERO_CHECK(s.prinMagazin.size() == 1 && s.prinMagazin[0][0] == 'b');
    for (int i = 0; i < 5001; ++i) SchimbaPrinMagazin(s, "steam:" + std::to_string(i));
    AERO_CHECK(s.prinMagazin.size() == 5000 && s.prinMagazin.front() == "steam:1" && s.prinMagazin.back() == "steam:5000");
    // each language the launcher has is read back, not only the first two
    for (const i18n::Limba l : i18n::kLimbi) {
        av.clear();
        s = DinJson(std::string("{\"language\":\"") + i18n::Cod(l) + "\"}", &av);
        AERO_CHECK(av.empty() && s.limba == i18n::Cod(l));
    }
    AERO_CHECK(std::string(Cod(ModGrafic::Modern)) == "modern" && std::string(Cod(ModUpdate::Oprit)) == "off" &&
               std::string(Cod(Canal::Alpha)) == "alpha");

    // the file: missing -> defaults; written and read back; damaged -> defaults and a copy kept aside
    const std::wstring dosar = DosarExe() + L"\\teste_app_tmp";
    fs::PermiteDosar(dosar);
    std::string e;
    AERO_CHECK(fs::CreeazaDosare(dosar, &e));
    const std::wstring f = dosar + L"\\settings.json";
    fs::StergeFisier(f, &e);
    Setari citit;
    AERO_CHECK(Incarca(f, citit) == StareSetari::Citite && citit.modGrafic == ModGrafic::Auto);
    Setari scris;
    scris.limba = "ro";
    scris.modGrafic = ModGrafic::Modern;
    scris.dosare = {L"E:\\Jocuri"};
    AERO_CHECK(Salveaza(f, scris, &e));
    AERO_CHECK(Incarca(f, citit) == StareSetari::Citite && citit.limba == "ro" && citit.modGrafic == ModGrafic::Modern && citit.dosare.size() == 1);
    // held by another program (an antivirus) for a moment: waited for. Held for longer: "not read", and it says why; the file stays as it was, for whoever does not write over it
    const auto Tine = [&f](DWORD ms) {
        const HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        AERO_CHECK(h != INVALID_HANDLE_VALUE);
        return std::thread([h, ms] {
            Sleep(ms);
            CloseHandle(h);
        });
    };
    std::thread clipa = Tine(200);
    AERO_CHECK(Incarca(f, citit) == StareSetari::Citite && citit.limba == "ro" && citit.dosare.size() == 1);
    clipa.join();
    fs::Rabdare(100);
    std::thread mult = Tine(1000);
    std::string deCe;
    AERO_CHECK(Incarca(f, citit, nullptr, &deCe) == StareSetari::Necitite && citit.limba.empty() && citit.dosare.empty() && deCe.find("(error 32)") != std::string::npos);
    mult.join();
    fs::Rabdare(1000);
    // these are not the person's: nothing goes on the internet with them, and they are never written over the file, whatever is changed meanwhile
    AERO_CHECK(citit.necitite && citit.updateuri == ModUpdate::Oprit);
    citit.limba = "en";
    std::vector<std::uint8_t> dinainte, dupa;
    AERO_CHECK(fs::CitesteFisier(f, dinainte, 4096, &e) && Salveaza(f, citit, &e) && fs::CitesteFisier(f, dupa, 4096, &e) && !dupa.empty() && dupa == dinainte);
    AERO_CHECK(Incarca(f, citit) == StareSetari::Citite && citit.limba == "ro" && !citit.necitite && citit.updateuri == ModUpdate::Automat);
    citit.limba = "en";
    AERO_CHECK(Salveaza(f, citit, &e) && Incarca(f, citit) == StareSetari::Citite && citit.limba == "en");  // and the ones that were read are saved as before
    const char stricat[] = "{\"language\": \"ro\", ";
    AERO_CHECK(fs::ScrieFisier(f, stricat, sizeof stricat - 1, &e));
    av.clear();
    AERO_CHECK(Incarca(f, citit, &av) == StareSetari::Deteriorate && citit.limba.empty() && !av.empty() && citit.updateuri == ModUpdate::Notifica);
    AERO_CHECK(Salveaza(f, citit, &e) && Incarca(f, citit) == StareSetari::Citite && citit.updateuri == ModUpdate::Notifica);  // at the next start too
    std::vector<std::uint8_t> copie;
    AERO_CHECK(fs::CitesteFisier(f + L".damaged", copie, 1024, &e) && copie.size() == sizeof stricat - 1);
    fs::StergeFisier(f, &e);
    fs::StergeFisier(f + L".damaged", &e);
}

// The graphics choice in settings.json: what an older launcher wrote is read and written back byte for byte, and a value this one does not know falls
// where it always fell. Written by hand here, not taken from the table that is tested
void TestModGrafic() {
    const std::string inainte = "{\n  \"v\": 1,\n  \"language\": \"ro\",\n  \"graphics\": ", dupa = ",\n  \"updates\": \"notify\",\n  \"channel\": \"beta\",\n  \"folders\": [\n    \"D:\\\\Jocuri\"\n  ],\n"
                            "  \"window\": {\n    \"x\": 10,\n    \"y\": 20,\n    \"w\": 1280,\n    \"h\": 800,\n    \"maximized\": false\n  },\n  \"future_option\": 3\n}\n";
    const std::pair<const char*, ModGrafic> stiute[] = {{"auto", ModGrafic::Auto}, {"classic", ModGrafic::Classic}, {"modern", ModGrafic::Modern}};
    for (const auto& [cod, mod] : stiute) {
        const std::string fisier = inainte + "\"" + cod + "\"" + dupa;
        std::vector<std::string> av;
        const Setari s = DinJson(fisier, &av);
        AERO_CHECK(av.empty() && s.modGrafic == mod && InJson(s) == fisier && std::string(Cod(mod)) == cod);
    }
    for (const char* cod : {"\"ultra\"", "\"Classic\"", "\"modern \"", "\"\"", "3", "null", "[\"modern\"]"}) {
        std::vector<std::string> av;
        const Setari s = DinJson(inainte + cod + dupa, &av);
        AERO_CHECK(s.modGrafic == ModGrafic::Auto && av == std::vector<std::string>{"settings: graphics"} && InJson(s) == inainte + "\"auto\"" + dupa);
    }
    AERO_CHECK(InJson(Setari{}) == "{\n  \"v\": 1,\n  \"language\": \"\",\n  \"graphics\": \"auto\",\n  \"updates\": \"auto\",\n  \"channel\": \"stable\",\n  \"folders\": []\n}\n");
    AERO_CHECK(std::string(Cod(static_cast<ModGrafic>(99))) == "auto");
    // the list itself: every name once, and Auto is not a level
    std::vector<std::string> nume;
    for (const NumeMod& x : kModuriGrafice) {
        ModGrafic m = ModGrafic::Auto;
        AERO_CHECK(DinCod(x.cod, m) && m == x.mod && std::find(nume.begin(), nume.end(), x.cod) == nume.end());
        nume.push_back(x.cod);
    }
    const std::vector<NumeMod> niveluri = NiveluriGrafice();
    AERO_CHECK(niveluri.size() == std::size(kModuriGrafice) - 1 && std::none_of(niveluri.begin(), niveluri.end(), [](const NumeMod& x) { return x.mod == ModGrafic::Auto; }));
    ModGrafic neatins = ModGrafic::Modern;
    AERO_CHECK(!DinCod("ultra", neatins) && !DinCod("", neatins) && neatins == ModGrafic::Modern);
}

void TestLocuri() {
    Argumente a;
    Locuri l = Calculeaza(a, L"C:\\Users\\u\\AppData\\Local\\Programs\\AeroGameLauncher\\AeroGame.exe", false, L"C:\\Users\\u\\AppData\\Local");
    AERO_CHECK(!l.portabil && l.date == L"C:\\Users\\u\\AppData\\Local\\AeroGameLauncher");
    AERO_CHECK(l.setari == l.date + L"\\settings.json" && l.biblioteca == l.date + L"\\library.json");
    AERO_CHECK(l.dosarExe == L"C:\\Users\\u\\AppData\\Local\\Programs\\AeroGameLauncher");
    l = Calculeaza(a, L"D:\\Portabil\\AeroGame.exe", true, L"");
    AERO_CHECK(l.portabil && l.date == L"D:\\Portabil\\data");
    a.portabil = true;
    AERO_CHECK(Calculeaza(a, L"E:\\x\\AeroGame.exe", false, L"C:\\L").date == L"E:\\x\\data");
    a = Argumente{};
    a.selftest = true;
    AERO_CHECK(Calculeaza(a, L"E:\\x\\AeroGame.exe", false, L"C:\\L").portabil);
    // the launcher that is measured has everything in a folder of its own, one for each scenario, so also another lock than the one that measures it
    a = Argumente{};
    a.portabil = a.cerinte = true;
    const Locuri unealta = Calculeaza(a, L"E:\\x\\AeroGame.exe", false, L"C:\\L");
    a.cerinte = false;
    a.scenariu = L"rest";
    const Locuri masurat = Calculeaza(a, L"E:\\x\\AeroGame.exe", false, L"C:\\L");
    AERO_CHECK(unealta.date == L"E:\\x\\data" && masurat.date == L"E:\\x\\data\\cerinte\\rest" && masurat.setari == L"E:\\x\\data\\cerinte\\rest\\settings.json" &&
               NumeMutex(unealta.date) != NumeMutex(masurat.date));

    // the exe's own path: up to 259 characters it is used; one more, or a form the launcher does not use, and it does not start,
    // because its data would go to "\data" on the root of the disk
    const std::wstring nume = L"\\AeroGame.exe", d259 = L"E:\\" + std::wstring(259 - 3 - nume.size(), L'd');
    std::wstring exe, e;
    AERO_CHECK(CaleProprie(L"E:\\x" + nume, exe, &e) && exe == L"E:\\x" + nume && e.empty());
    AERO_CHECK(CaleProprie(d259 + nume, exe, &e) && exe.size() == 259 && e.empty());
    AERO_CHECK(!CaleProprie(d259 + L"d" + nume, exe, &e) && exe.empty() && e.find(i18n::T(i18n::Text::WhyPathTooLong)) != std::wstring::npos &&
               e.find(d259 + L"d\\data") != std::wstring::npos);
    AERO_CHECK(!CaleProprie(L"\\\\?\\E:\\x" + nume, exe, &e) && exe.empty() && e.find(L"not a usable path") != std::wstring::npos);
}

void TestClasificator() {
    AERO_CHECK(ClasificaNume(L"Zebu.exe") == TipExe::Joc);
    AERO_CHECK(ClasificaNume(L"CrashButterfly.exe") == TipExe::Joc);
    AERO_CHECK(ClasificaNume(L"CarrotsVsWombats.exe") == TipExe::Joc);
    AERO_CHECK(ClasificaNume(L"unins000.exe") == TipExe::Dezinstalator);
    AERO_CHECK(ClasificaNume(L"Uninstall.exe") == TipExe::Dezinstalator);
    AERO_CHECK(ClasificaNume(L"setup.exe") == TipExe::Instalator);
    AERO_CHECK(ClasificaNume(L"Game_Setup.exe") == TipExe::Instalator);
    AERO_CHECK(ClasificaNume(L"vcredist_x86.exe") == TipExe::Redistribuibil);
    AERO_CHECK(ClasificaNume(L"DXSETUP.exe") == TipExe::Redistribuibil);
    AERO_CHECK(ClasificaNume(L"dotNetFx35setup.exe") == TipExe::Redistribuibil);
    AERO_CHECK(ClasificaNume(L"UE4PrereqSetup_x64.exe") == TipExe::Redistribuibil);
    AERO_CHECK(ClasificaNume(L"UnityCrashHandler64.exe") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"CrashReportClient.exe") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"ZebuConfig.exe") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"AeroGame.exe") == TipExe::Utilitar && ClasificaNume(L"AEROGAME.EXE") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"AeroGame_V1.0_Build1_ALEXANDRIA_x64.exe") == TipExe::Utilitar);  // the installer, as it is downloaded
    AERO_CHECK(ClasificaNume(L"AeroGameLauncher.exe") == TipExe::Utilitar);                     // the test PCs' old copies
    AERO_CHECK(ClasificaNume(L"AeroGameX.exe") == TipExe::Joc && ClasificaNume(L"MyAeroGame.exe") == TipExe::Joc);
    // a tool's name is looked for as a word, not anywhere in the file's name
    for (const wchar_t* x : {L"Observer.exe", L"TheObserver.exe", L"theobserver.exe", L"OBSERVER.EXE", L"anode.exe", L"Powernode.exe", L"LastReport.exe", L"RiseOfTheSettingSun.exe", L"riseofthesettingsun.exe",
                             L"Dispatcher.exe", L"TrainDispatcher3.exe", L"Immigration.exe", L"MontyPython.exe", L"Mission7Zero.exe", L"Ninjava.exe", L"UpdateMe.exe", L"ServerRoom.exe", L"Pythonia.exe"}) {
        AERO_CHECK(ClasificaNume(x) == TipExe::Joc);
        if (ClasificaNume(x) != TipExe::Joc) std::printf("  %ls is a game\n", x);
    }
    for (const wchar_t* x : {L"server.exe", L"GameServer.exe", L"gameserver.exe", L"QF2_server.exe", L"node.exe", L"report.exe", L"BugReport.exe", L"java.exe", L"javaw.exe", L"cmd.exe", L"python.exe", L"python3.exe",
                             L"pythonw.exe", L"7z.exe", L"7za.exe", L"7zFM.exe", L"7z_x64.exe", L"notepad++.exe", L"UnRAR.exe", L"Config.exe", L"KeyConfig.exe", L"config_tool.exe", L"ConfigTool.exe", L"gameconfig.exe",
                             L"OQ3Config.exe", L"HDConfig.exe", L"GAMECONFIG.EXE", L"Configuration.exe", L"Initial Settings.exe", L"Update.exe", L"game_update.exe", L"OQUpdater.exe", L"updater.exe", L"ClientPatcher.exe", L"patcher.exe",
                             L"steamwebhelper2.exe", L"LittleHelper.exe", L"RepairBot.exe", L"Cleanup.exe", L"Touchup.exe", L"migrate.exe", L"DedicatedServer64.exe", L"hldsupdatetool.exe", L"srcds.exe", L"vconsole2.exe",
                             L"regsvr32.exe", L"Register.exe", L"Activation.exe", L"cefsubprocess.exe", L"BugSplatHD64.exe", L"ErrorReporter.exe", L"dxdiag.exe"}) {
        AERO_CHECK(ClasificaNume(x) == TipExe::Utilitar);
        if (ClasificaNume(x) != TipExe::Utilitar) std::printf("  %ls is a tool\n", x);
    }
    // an uninstaller, wherever its name says so: this one is called as its game, and was taken for it
    for (const wchar_t* x : {L"Old Quest_uninst.exe", L"OldQuestUninst.exe", L"old_quest-uninstaller.exe", L"unins001.exe", L"UNINST.EXE"}) AERO_CHECK(ClasificaNume(x) == TipExe::Dezinstalator);
    AERO_CHECK(ClasificaNume(L"Old Quest_uninst.exe", L"Old Quest") == TipExe::Dezinstalator && ClasificaNume(L"UninvitedGuest.exe") == TipExe::Joc);
    // and the ones with names of their own: Wise's, Installer VISE's, and what the launcher's languages call one
    for (const wchar_t* x : {L"UNWISE.EXE", L"unwise32.exe", L"unvise32.exe", L"Deinstall.exe", L"Deinstallieren.exe", L"Dezinstalare.exe", L"Desinstalar.exe", L"D\x00E9sinstaller.exe", L"Disinstalla.exe", L"Remove.exe"})
        AERO_CHECK(ClasificaNume(x) == TipExe::Dezinstalator && !PusDeOm(std::wstring(L"E:\\Quest\\") + x));
    for (const wchar_t* x : {L"RemoveBeforeFlight.exe", L"Wise Quest.exe", L"Destiny.exe", L"The Unwise.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::Joc);
    // an installer, wherever "setup" ends its name, and in the launcher's languages
    for (const wchar_t* x : {L"QuestMicSetup.exe", L"WINSETUP.EXE", L"Instalare.exe", L"Instalar.exe", L"Instalador.exe", L"Installieren.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::Instalator);
    for (const wchar_t* x : {L"SetupTycoonGame2.exe", L"Upsetups.exe", L"Installation 7.exe"}) AERO_CHECK((ClasificaNume(x) == TipExe::Joc) == (x[0] == L'U'));
    // also with a version, a copy's number or a language after the word
    for (const wchar_t* x : {L"QuestMicSetup_1.2.exe", L"QuestSetup(1).exe", L"ccsetup563.exe", L"winsetupEN.exe", L"QuestInstall.exe", L"quest-install.exe", L"D3D11Install_2010.exe", L"Instaleaza.exe", L"Instal.exe"}) {
        AERO_CHECK(ClasificaNume(x) == TipExe::Instalator);
        if (ClasificaNume(x) != TipExe::Instalator) std::printf("  not an installer: %ls\n", x);
    }
    for (const wchar_t* x : {L"Instinct.exe", L"Upsetups.exe", L"Installed Reality 2.exe"}) AERO_CHECK((ClasificaNume(x) == TipExe::Joc) == (x[4] != L'a'));
    // the menu of a disc is no game for a search, but the person may have put it in the list
    AERO_CHECK(ClasificaNume(L"autorun.exe") == TipExe::Instalator && PusDeOm(L"E:\\Pachet\\autorun.exe") && PusDeOm(L"E:\\Pachet\\AutoPlay.exe") && !PusDeOm(L"E:\\Pachet\\setup.exe"));
    AERO_CHECK(ClasificaNume(L"instmsi.exe") == TipExe::Instalator && ClasificaNume(L"InstMsiW.exe") == TipExe::Instalator && ClasificaNume(L"Instinct.exe") == TipExe::Joc);
    for (const wchar_t* x : {L"protect.exe", L"PROTECT.EXE", L"hltv.exe", L"BinkPlay.exe", L"technochunk.exe", L"elementviewer.exe", L"nvstreamer.exe", L"NvStreamService.exe", L"language.changer.exe", L"LanguageChanger.exe"})
        AERO_CHECK(ClasificaNume(x) == TipExe::Utilitar);
    for (const wchar_t* x : {L"Protector.exe", L"ProtectTheCity.exe", L"hl.exe", L"Changeling.exe", L"LanguageQuest.exe", L"Old Quest Mod Manager.exe", L"QuestEd.exe"})
        AERO_CHECK(ClasificaNume(x) == TipExe::Joc);
    // some of them are games' names too: then the game's folder has that name, all of it or more
    AERO_CHECK(ClasificaNume(L"RepairBot.exe", L"Repair Bot") == TipExe::Joc && ClasificaNume(L"CleanUpClyde.exe", L"CleanUpClydeCollection") == TipExe::Joc && ClasificaNume(L"Config Wars.exe", L"Config Wars") == TipExe::Joc);
    AERO_CHECK(ClasificaNume(L"ZebuConfig.exe", L"Zebu") == TipExe::Utilitar && ClasificaNume(L"Config.exe", L"Config Wars") == TipExe::Utilitar && ClasificaNume(L"config.exe", L"config") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"ZebuUpdater.exe", L"Zebu Updater") == TipExe::Utilitar && ClasificaNume(L"ZebuServer.exe", L"Zebu Server") == TipExe::Utilitar && ClasificaNume(L"RepairBot.exe", L"") == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"steam.exe") == TipExe::ClientMagazin);
    AERO_CHECK(ClasificaNume(L"EpicGamesLauncher.exe") == TipExe::ClientMagazin);
    for (const wchar_t* x : {L"Playnite.DesktopApp.exe", L"Playnite.FullscreenApp.exe", L"LaunchBox.exe", L"BigBox.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::ClientMagazin);
    for (const wchar_t* x : {L"PlayNight.exe", L"LaunchBox Quest.exe", L"TheBigBox.exe", L"itch.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::Joc);
    AERO_CHECK(DosarExclus(L"_CommonRedist") && DosarExclus(L"DirectX") && DosarExclus(L"Support") && DosarExclus(L"vcredist_2010"));
    AERO_CHECK(!DosarExclus(L"Binaries") && !DosarExclus(L"Zebu"));
    AERO_CHECK(DosarSistem(L"Windows") && DosarSistem(L"$Recycle.Bin") && DosarSistem(L"AppData") && !DosarSistem(L"Games"));
    AERO_CHECK(SemnDeJoc(L"d3dx9_43.dll") && SemnDeJoc(L"main.pak") && SemnDeJoc(L"bass.dll") && SemnDeJoc(L"steam_api64.dll"));
    AERO_CHECK(SemnDeJoc(L"data.win") && SemnDeJoc(L"intro.bik") && !SemnDeJoc(L"readme.txt") && !SemnDeJoc(L"patch.diff"));
    // Chromium's own files say nothing, those of NW.js do
    AERO_CHECK(!SemnDeJoc(L"chrome_100_percent.pak") && !SemnDeJoc(L"chrome_200_percent.pak") && !SemnDeJoc(L"Resources.pak"));
    for (const wchar_t* x : {L"content_shell.pak", L"pdf_viewer_resources.pak", L"blink_image_resources_200_percent.pak", L"content_resources_200_percent.pak",
                             L"ui_resources_200_percent.pak", L"views_resources_200_percent.pak"})
        AERO_CHECK(!SemnDeJoc(x));
    AERO_CHECK(SemnDeJoc(L"goggame-1000000001.info") && !SemnDeJoc(L"goggame-1000000001.ico") && !SemnDeJoc(L"game.info"));
    AERO_CHECK(SemnDeJoc(L"fuel.json") && SemnDeJoc(L"MicrosoftGame.Config") && !SemnDeJoc(L"fuel.json.bak") && !SemnDeJoc(L".build.info"));
    for (const wchar_t* x : {L"cef.pak", L"cef_100_percent.pak", L"cef_200_percent.pak", L"cef_extensions.pak", L"devtools_resources.pak"}) AERO_CHECK(!SemnDeJoc(x));
    AERO_CHECK(SemnDeJoc(L"nw_100_percent.pak") && SemnDeJoc(L"nw_200_percent.pak"));
    for (const wchar_t* x : {L"UE4Game-Win64-Shipping.exe", L"UnrealGame.exe", L"UE4Editor-Cmd.exe", L"UnrealEditor.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::Utilitar);
    AERO_CHECK(ClasificaNume(L"Unreal.exe") == TipExe::Joc && ClasificaNume(L"UnrealMarathon.exe") == TipExe::Joc);
    pe::Rezultat gui, consola;
    gui.tip = consola.tip = pe::Tip::Biti32;
    gui.subsistem = 2;
    consola.subsistem = 3;
    // the exe named like its folder, at the top, wins over a bigger editor deeper down
    AERO_CHECK(ScorPrincipal(L"Zebu", L"Zebu.exe", 2'000'000, gui) > ScorPrincipal(L"Zebu", L"tools\\LevelEditor.exe", 20'000'000, gui));
    AERO_CHECK(ScorPrincipal(L"Big Game", L"Binaries\\Win64\\BigGame.exe", 50'000'000, gui) >
               ScorPrincipal(L"Big Game", L"Launcher.exe", 1'000'000, gui));
    AERO_CHECK(ScorPrincipal(L"X", L"x.exe", 1'000'000, gui) > ScorPrincipal(L"X", L"x.exe", 1'000'000, consola));
    // a mod manager has the game's name in its own: never before the game's program, nor before its launcher
    AERO_CHECK(ScorPrincipal(L"Old Quest", L"oq.exe", 1'000'000, gui) > ScorPrincipal(L"Old Quest", L"mods\\Old Quest Mod Manager.exe", 60'000'000, gui));
    AERO_CHECK(ScorPrincipal(L"Old Quest", L"launcher.exe", 1'000'000, gui) > ScorPrincipal(L"Old Quest", L"Old Quest ModManager.exe", 1'000'000, gui));
    // what this Windows cannot start comes after what it can: one of 64 bits on a Windows of 32, a DOS one on a Windows of 64, whatever its name and its size
    pe::Rezultat mare = gui, dos;
    mare.tip = pe::Tip::Biti64;
    dos.tip = pe::Tip::MsDos;
    AERO_CHECK(ScorPrincipal(L"Old Farm", L"OldFarm_x64.exe", 60'000'000, mare, false) < ScorPrincipal(L"Old Farm", L"x86\\of.exe", 2'000'000, gui, false));
    AERO_CHECK(ScorPrincipal(L"Old Farm", L"OldFarm_x64.exe", 2'000'000, mare, true) > ScorPrincipal(L"Old Farm", L"OldFarm_x86.exe", 2'000'000, gui, true));
    AERO_CHECK(ScorPrincipal(L"Quest", L"QUEST.EXE", 600'000, dos, true) < ScorPrincipal(L"Quest", L"QUESTW.EXE", 600'000, gui, true));
    AERO_CHECK(ScorPrincipal(L"Quest", L"QUEST.EXE", 600'000, dos, false) > ScorPrincipal(L"Quest", L"QUESTW.EXE", 600'000, gui, false));  // there it starts
    pe::Rezultat arm = mare;  // for another processor: on neither
    arm.tip = pe::Tip::Arm64;
    for (const bool pe64 : {true, false}) AERO_CHECK(ScorPrincipal(L"Old Farm", L"OldFarm_arm64.exe", 60'000'000, arm, pe64) < ScorPrincipal(L"Old Farm", L"OldFarm_x86.exe", 2'000'000, gui, pe64));
    // a tool's word in a game's own name: the end of another word, or what the folder is called too. Beside the game it is a tool all the same
    AERO_CHECK(ScorPrincipal(L"Old Contest", L"contest.exe", 1'000'000, gui) > ScorPrincipal(L"Old Contest", L"player.exe", 5'000'000, gui));
    AERO_CHECK(ScorPrincipal(L"Toolbox Dramas", L"toolbox.exe", 1'000'000, gui) > ScorPrincipal(L"Toolbox Dramas", L"player.exe", 5'000'000, gui));
    AERO_CHECK(ScorPrincipal(L"XJ", L"dispatch.exe", 1'000'000, gui) > ScorPrincipal(L"XJ", L"patch.exe", 1'000'000, gui));
    for (const wchar_t* x : {L"questtest.exe", L"questeditor.exe", L"test.exe", L"Quest Tool.exe"}) AERO_CHECK(ScorPrincipal(L"XJ", L"oq.exe", 1'000'000, gui) > ScorPrincipal(L"XJ", x, 1'000'000, gui));
}

// --- the scan of a test folder ---
bool Copiaza(const std::wstring& mostra, const std::wstring& tinta, const std::string& adaos = "") {
    std::vector<std::uint8_t> b;
    std::string e;
    if (!fs::CitesteFisier(DosarExe() + L"\\..\\..\\..\\tests\\pe\\" + mostra, b, 1 << 20, &e)) return false;
    b.insert(b.end(), adaos.begin(), adaos.end());
    fs::CreeazaDosare(tinta.substr(0, tinta.find_last_of(L'\\')), &e);
    return fs::ScrieFisier(tinta, b.data(), b.size(), &e);
}
bool Gol(const std::wstring& f) {
    std::string e;
    fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &e);
    return fs::ScrieFisier(f, "x", 1, &e);
}
bool Scurtatura(const std::wstring& lnk, const std::wstring& tinta, const wchar_t* argumente = L"", const std::wstring& pornire = L"") {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&sl)))) return false;
    bool ok = false;
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->SetPath(tinta.c_str())) && SUCCEEDED(sl->SetArguments(argumente)) && (pornire.empty() || SUCCEEDED(sl->SetWorkingDirectory(pornire.c_str()))) && SUCCEEDED(sl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pf)))) {
        std::string e;
        fs::CreeazaDosare(lnk.substr(0, lnk.find_last_of(L'\\')), &e);
        ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
        pf->Release();
    }
    sl->Release();
    return ok;
}
// deletes the test folder (built here: no junctions inside)
void Sterge(const std::wstring& d) {
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring n = f.cFileName;
            if (n == L"." || n == L"..") continue;
            const std::wstring c = d + L"\\" + n;
            if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) Sterge(c);
            else DeleteFileW(c.c_str());
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    RemoveDirectoryW(d.c_str());
}

const Joc* Gaseste(const std::vector<Joc>& v, const std::wstring& nume) {
    for (const Joc& j : v)
        if (j.nume == nume) return &j;
    return nullptr;
}

// drives that exist only here, and how many times each question about them was asked
struct CititorFals : CititorDiscuri {
    struct Disc {
        const wchar_t* radacina;
        unsigned tip;
        bool gata;
        int magistrala;
        int volum = 0, intrebari = 0;  // Gata() and Magistrala() calls
    };
    std::vector<Disc> discuri;
    std::atomic<bool>* apasa = nullptr;  // Stop, pressed while the second drive is asked
    int intrebate = 0;
    Disc& Unul(const std::wstring& r) {
        for (Disc& d : discuri)
            if (r == d.radacina) return d;
        AERO_CHECK(false);  // a drive nobody listed
        return discuri.front();
    }
    std::vector<std::wstring> Radacini() override {
        std::vector<std::wstring> r;
        for (const Disc& d : discuri) r.emplace_back(d.radacina);
        return r;
    }
    unsigned Tip(const std::wstring& r) override { return Unul(r).tip; }
    bool Gata(const std::wstring& r) override {
        ++Unul(r).volum;
        if (++intrebate == 2 && apasa) *apasa = true;
        return Unul(r).gata;
    }
    int Magistrala(const std::wstring& r) override {
        ++Unul(r).intrebari;
        return Unul(r).magistrala;
    }
};

void TestDiscuri() {
    CititorFals c;
    c.discuri = {{L"C:\\", DRIVE_FIXED, true, BusTypeSata},   {L"D:\\", DRIVE_FIXED, true, BusTypeUsb},
                 {L"E:\\", DRIVE_FIXED, false, BusTypeSata},  {L"F:\\", DRIVE_CDROM, false, BusTypeAtapi},
                 {L"G:\\", DRIVE_CDROM, false, BusTypeVirtual}, {L"N:\\", DRIVE_REMOTE, true, -1}};
    std::vector<InfoDisc> d = Litere(c);
    AERO_CHECK(d.size() == 6 && DiscuriDeScanat(d).empty());  // the letters alone decide nothing
    std::atomic<bool> da{true};
    OptiuniScanare oprita, inchisa;
    oprita.opresteOmul = &da;
    inchisa.opreste = &da;
    Intreaba(c, d, oprita);  // Stop, or the launcher closes: no drive is asked any more
    Intreaba(c, d, inchisa);
    for (const CititorFals::Disc& x : c.discuri) AERO_CHECK(x.volum == 0 && x.intrebari == 0);
    Intreaba(c, d, {});
    AERO_CHECK((DiscuriDeScanat(d) == std::vector<std::wstring>{L"C:\\"}));
    // the CDs and the network drive are never touched; the one that is not ready is asked if it is, and nothing more
    const int volum[] = {1, 1, 1, 0, 0, 0}, intrebari[] = {1, 1, 0, 0, 0, 0};
    for (std::size_t i = 0; i < 6; ++i) AERO_CHECK(c.discuri[i].volum == volum[i] && c.discuri[i].intrebari == intrebari[i]);

    // every partition of the PC's own disks; a bus the driver did not name is not taken for USB; a card reader and a RAM disk are not walked
    c.discuri = {{L"C:\\", DRIVE_FIXED, true, BusTypeNvme},  {L"D:\\", DRIVE_FIXED, true, -1},      {L"E:\\", DRIVE_FIXED, true, BusTypeRAID},
                 {L"H:\\", DRIVE_REMOVABLE, true, BusTypeSd}, {L"R:\\", DRIVE_RAMDISK, true, -1}, {L"X:\\", DRIVE_NO_ROOT_DIR, false, -1}};
    d = Litere(c);
    Intreaba(c, d, {});
    AERO_CHECK((DiscuriDeScanat(d) == std::vector<std::wstring>{L"C:\\", L"D:\\", L"E:\\"}));

    // Windows itself, asked only about the drive these tests run from (its type and its bus, no file) and about a letter nobody has
    CititorWindows w;
    const std::wstring aici = DosarExe().substr(0, 3);
    const DWORD mod = GetThreadErrorMode();
    const std::vector<std::wstring> litere = w.Radacini();
    AERO_CHECK(std::find(litere.begin(), litere.end(), aici) != litere.end());
    AERO_CHECK(w.Tip(aici) == DRIVE_FIXED && w.Gata(aici));
    const int magistrala = w.Magistrala(aici);
    std::printf("  the tests' drive: bus %d\n", magistrala);
    AERO_CHECK(magistrala >= -1 && magistrala < 64);
    std::wstring nimeni;
    for (wchar_t x = L'Z'; x >= L'D' && nimeni.empty(); --x)
        if (std::find(litere.begin(), litere.end(), std::wstring(1, x) + L":\\") == litere.end()) nimeni = std::wstring(1, x) + L":\\";
    if (nimeni.empty()) Sarite(1, "every drive letter is taken on this PC");
    else AERO_CHECK(w.Tip(nimeni) == DRIVE_NO_ROOT_DIR && !w.Gata(nimeni) && w.Magistrala(nimeni) == -1);
    AERO_CHECK(w.Magistrala(L"") == -1 && w.Magistrala(L"\\\\server\\share\\") == -1);
    AERO_CHECK(GetThreadErrorMode() == mod);  // put back as it was

    // who walks them: an installed copy; a portable one (and every selftest) only with --scan-real
    AERO_CHECK(CautaPeDiscuri(false, false) && !CautaPeDiscuri(true, false) && CautaPeDiscuri(true, true) && CautaPeDiscuri(false, true));
}

bool ToateIn(const std::vector<Joc>& parte, const std::vector<Joc>& tot) {
    return std::all_of(parte.begin(), parte.end(), [&](const Joc& p) {
        return std::any_of(tot.begin(), tot.end(), [&](const Joc& t) { return t.exe == p.exe && t.nume == p.nume; });
    });
}

// as the window does it: the search has asked about the folders and about the games that were shown, then the two lists are put together
std::vector<Joc> Dupa(std::vector<Joc> gasite, std::vector<Joc> aratate, bool cuDiscuri, StatScanare st, const OptiuniScanare& o) {
    for (const auto* v : {&o.dosare, &o.excluse})
        for (const std::wstring& d : *v) st.cai.Afla(d);
    // only DupaScanare sees these keys: the lists made by hand here have none
    for (Joc& j : aratate)
        if (j.cheie.empty()) j.cheie = fs::CaleReala(j.exe);
    for (Joc& j : aratate) CharLowerBuffW(j.cheie.data(), static_cast<DWORD>(j.cheie.size()));
    Improspateaza(aratate, st, o);
    const unsigned intrebari = fs::IntrebariReale();
    std::vector<Joc> r = DupaScanare(std::move(gasite), aratate, cuDiscuri, st, o);
    AERO_CHECK(fs::IntrebariReale() == intrebari);  // the window's part waits for no disk
    return r;
}

// Stop at any moment keeps what was found (and finds nothing wrong), the progress says where the scan is
void TestOprire(const std::wstring& rad) {
    // "Deep": its real exe is one folder further in; the one beside it must not be taken for the game when Stop comes between them
    const std::wstring a = rad + L"\\stop\\a", b = rad + L"\\stop\\b";
    bool ok = Copiaza(L"pe32_x86_gui.bin", a + L"\\Alpha\\Alpha.exe") && Copiaza(L"pe32_x86_gui.bin", a + L"\\Deep\\other.exe");
    ok &= Copiaza(L"pe32p_x64_consola.bin", a + L"\\Deep\\bin\\Deep.exe") && Copiaza(L"pe32_x86_gui.bin", a + L"\\Omega\\Omega.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", b + L"\\Disk Game\\Disk Game.exe") && Gol(b + L"\\Disk Game\\main.pak");
    ok &= Copiaza(L"pe32_x86_gui.bin", b + L"\\Program\\Program.exe");  // no sign of a game
    AERO_CHECK(ok);

    OptiuniScanare o;
    o.dosare = {a};
    o.discuri = {L"", b};  // the first drive was refused (USB): skipped, its index kept
    AERO_CHECK((LocuriScanare(o) == std::vector<std::wstring>{a, L"", b}));
    ProgresScanare p;
    o.progres = &p;
    StatScanare st;
    const std::vector<Joc> tot = Scaneaza(o, &st);
    AERO_CHECK(tot.size() == 4 && !st.oprita && !st.opritaDeUtilizator && st.limite.empty());
    if (const Joc* d = Gaseste(tot, L"Deep")) AERO_CHECK(d->exe == a + L"\\Deep\\bin\\Deep.exe");
    AERO_CHECK(p.unde == 2 && p.dosare == st.dosare && st.dosare > 5);
    AERO_CHECK(st.discuri.size() == 1 && st.discuri[0].radacina == b && st.discuri[0].dosare > 0 && st.discuri[0].dosare < st.dosare);

    // what the window showed before: a game of a drive that is not reached now, one found again, one gone from the folders
    std::vector<Joc> aratate(3);
    aratate[0].nume = L"Old on E";
    aratate[0].exe = L"E:\\Old\\Old.exe";
    aratate[0].sursa = Sursa::Disc;
    aratate[1].nume = L"Alpha (old name)";
    aratate[1].exe = a + L"\\ALPHA\\alpha.EXE";  // the same file: Windows' names have no case
    aratate[2].nume = L"Zed";
    aratate[2].exe = L"D:\\Mine\\Zed.exe";
    OptiuniScanare acum;  // the folders of the library after the search
    acum.dosare = {a, L"D:\\Mine"};

    const std::size_t toate = st.dosare;
    std::size_t celMult = 0;
    for (std::size_t n = 1; n < toate; ++n) {
        o.opresteDupa = n;
        const std::vector<Joc> g = Scaneaza(o, &st);
        AERO_CHECK(st.opritaDeUtilizator && st.oprita && st.limite.empty() && st.dosare == n + 1);
        AERO_CHECK(ToateIn(g, tot) && g.size() >= celMult && g.size() < 5);
        celMult = g.size();
        const std::vector<Joc> dupa = Dupa(g, aratate, true, st, acum);
        AERO_CHECK(ToateIn(g, dupa) && Gaseste(dupa, L"Old on E") && Gaseste(dupa, L"Zed"));
        // the same exe once: the one just found, or, not reached yet, the one that was shown
        const bool gasit = Gaseste(g, L"Alpha") != nullptr;
        AERO_CHECK((Gaseste(dupa, L"Alpha") != nullptr) == gasit && (Gaseste(dupa, L"Alpha (old name)") != nullptr) == !gasit);
        AERO_CHECK(dupa.size() == g.size() + (gasit ? 2u : 3u));
    }
    AERO_CHECK(celMult >= 3);
    o.opresteDupa = 0;
    // also below a folder that holds them: what was read to its end before Stop stays
    const std::wstring tine = rad + L"\\stop\\c";
    for (const std::wstring x : {L"Alfa", L"Beta"}) AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", tine + L"\\Vechi\\" + x + L"\\" + x + L".exe") && Gol(tine + L"\\Vechi\\" + x + L"\\main.pak"));
    OptiuniScanare jos;
    jos.discuri = {tine};
    jos.opresteDupa = 3;  // the drive, "Vechi", "Alfa"
    const std::vector<Joc> primul = Scaneaza(jos, &st);
    AERO_CHECK(st.opritaDeUtilizator && primul.size() == 1 && Gaseste(primul, L"Alfa"));

    // a whole scan replaces the list; one of the folders alone keeps the drives' games, and only those
    const StatScanare intreaga;
    AERO_CHECK(Dupa(tot, aratate, true, intreaga, acum).size() == tot.size());
    const std::vector<Joc> dosare = Dupa(tot, aratate, false, intreaga, acum);
    AERO_CHECK(dosare.size() == tot.size() + 1 && Gaseste(dosare, L"Old on E") && !Gaseste(dosare, L"Zed"));
    AERO_CHECK(std::is_sorted(dosare.begin(), dosare.end(), [](const Joc& x, const Joc& y) { return x.nume < y.nume; }));

    // each drive has the whole folder limit for itself: the first one reaches it, the second is searched to its end all the same.
    // What was shown stays, except a game whose exe is gone
    OptiuniScanare lim;
    lim.discuri = {a, b};
    lim.maxDosare = 4;
    const std::vector<Joc> partial = Scaneaza(lim, &st);
    AERO_CHECK(st.limite == std::vector<std::wstring>{a} && !st.oprita && st.discuri.size() == 2 && Gaseste(partial, L"Disk Game"));
    std::vector<Joc> inainte = tot;
    inainte.push_back(aratate[2]);
    for (const bool cuDiscuri : {true, false}) {
        const std::vector<Joc> dupa = Dupa(partial, inainte, cuDiscuri, st, acum);
        AERO_CHECK(dupa.size() == tot.size() && ToateIn(tot, dupa) && !Gaseste(dupa, L"Zed"));
    }
    // wherever the limit comes, a game read only in part is not taken: "Deep" is never its other.exe
    lim.dosare = {a};
    lim.discuri = {b};
    for (std::size_t n = 1; n < toate; ++n) {
        lim.maxDosare = n;
        AERO_CHECK(ToateIn(Scaneaza(lim, &st), tot));
    }
    // removed from the library, then Stop, or the limit of another folder: its games do not stay for it, only the other folder's
    StatScanare limitat, oprit;
    limitat.limite = {b};
    oprit.oprita = oprit.opritaDeUtilizator = true;
    std::vector<Joc> alMeu(1);
    alMeu[0].nume = L"Kept";
    alMeu[0].exe = b + L"\\Program\\Program.exe";
    std::vector<Joc> cuAlMeu = tot;
    cuAlMeu.push_back(alMeu[0]);
    acum.dosare = {b};
    acum.excluse = {a};
    for (const StatScanare& s : {limitat, oprit})
        for (const bool cuDiscuri : {true, false}) {
            const std::vector<Joc> dupa = Dupa({}, cuAlMeu, cuDiscuri, s, acum);
            AERO_CHECK(dupa.size() == 2 && Gaseste(dupa, L"Kept") && Gaseste(dupa, L"Disk Game"));
        }
    // only a subfolder of a folder that stays was removed: its game goes, the others stay
    acum.dosare = {a, b};
    acum.excluse = {a + L"\\Deep"};
    const std::vector<Joc> faraDeep = Dupa({}, cuAlMeu, true, oprit, acum);
    AERO_CHECK(faraDeep.size() == 4 && !Gaseste(faraDeep, L"Deep"));
    acum.dosare = {b};
    acum.excluse.clear();  // not on the list of removed ones either (it holds a limited number): no folder brings it any more
    AERO_CHECK(Dupa({}, cuAlMeu, true, oprit, acum).size() == 2);

    // another disk took the letter of the old one, so the keys from the last time are nobody's: each game is still there, and once
    acum.dosare = {a};
    std::vector<Joc> alteChei = tot;
    for (Joc& j : alteChei) j.cheie = L"\\\\?\\volume{another}\\" + j.nume;
    for (const StatScanare& s : {limitat, oprit})
        for (const std::vector<Joc>& g : {tot, std::vector<Joc>{}})
            for (const bool cuDiscuri : {true, false}) {
                const std::vector<Joc> dupa = Dupa(g, alteChei, cuDiscuri, s, acum);
                AERO_CHECK(dupa.size() == tot.size() && ToateIn(tot, dupa));
                for (const Joc& j : dupa) AERO_CHECK(j.cheie.find(L"another") == std::wstring::npos);
            }
    // after a whole search nothing is asked: a folder that is added wakes up no other disk
    std::vector<Joc> neintrebate = alteChei;
    const unsigned intrebari = fs::IntrebariReale();
    Improspateaza(neintrebate, intreaga, acum);
    AERO_CHECK(fs::IntrebariReale() == intrebari && neintrebate[0].cheie == alteChei[0].cheie);
    // unless the search before it was stopped before it could do this: the keys are still those from the last time
    acum.cheiVechi = true;
    Improspateaza(neintrebate, intreaga, acum);
    for (const Joc& j : neintrebate) AERO_CHECK(j.cheie.find(L"another") == std::wstring::npos);
    acum.cheiVechi = false;
    // a drive that is not plugged in: its games stay after Stop, with their folder; after a limit only what is still there does
    wchar_t litera = L'Z';
    while (litera > L'C' && (GetLogicalDrives() >> (litera - L'A') & 1)) --litera;
    constexpr int kFaraDisc = 24;
    const int rulate = Rulate();
    if (litera == L'C') {
        Sarite(kFaraDisc, "every drive letter is taken on this PC");
    } else {
        std::vector<Joc> scos(2);
        for (std::size_t i = 0; i < scos.size(); ++i) {
            scos[i].nume = L"Unplugged " + std::to_wstring(i);
            scos[i].exe = std::wstring(1, litera) + L":\\Games\\Old " + std::to_wstring(i) + L"\\Old.exe";
            scos[i].cheie = L"\\\\?\\volume{another}\\games\\old " + std::to_wstring(i) + L"\\old.exe";
        }
        acum.dosare = {std::wstring(1, litera) + L":\\Games"};
        AERO_CHECK(Dupa({}, scos, true, oprit, acum).size() == 2 && Dupa({}, scos, true, limitat, acum).empty());
        // it is asked once if it is there, not once for each game, and then nothing about the games: it could be a server, and each answer takes seconds
        for (const StatScanare& s : {limitat, oprit}) {
            std::vector<Joc> aici = scos;
            const unsigned inainteDe = fs::IntrebariReale();
            Improspateaza(aici, s, acum);
            AERO_CHECK(fs::IntrebariReale() == inainteDe + 1);
        }
        // it did not answer, and the rest was searched to its end: its games stay, nobody has seen that they are gone. Those of a place that was searched, or whose folder is not
        // in the library any more, do not
        StatScanare tace;
        tace.tacute = tace.nevazute = {std::wstring(1, static_cast<wchar_t>(towlower(litera))) + L":\\"};
        std::vector<Joc> cuAltul = scos;
        cuAltul.push_back(alMeu[0]);
        for (const bool cuDiscuri : {true, false}) {
            const std::vector<Joc> dupa = Dupa(tot, cuAltul, cuDiscuri, tace, acum);
            AERO_CHECK(dupa.size() == tot.size() + 2 && ToateIn(scos, dupa) && !Gaseste(dupa, L"Kept"));
            OptiuniScanare fara = acum;
            fara.dosare.clear();
            AERO_CHECK(Dupa(tot, cuAltul, cuDiscuri, tace, fara).size() == tot.size());
        }
        // the search that has already waited for it, for three of its folders: once, and never again, neither for them nor for its games
        const std::wstring lipsa = std::wstring(1, litera) + L":\\";
        OptiuniScanare q;
        q.dosare = {lipsa + L"Games", lipsa + L"More"};
        q.excluse = {lipsa + L"Old"};
        q.discuri = {lipsa};
        StatScanare sq;
        const unsigned inainteDe = fs::IntrebariReale();
        AERO_CHECK(Scaneaza(q, &sq).empty() && sq.tacute.size() == 1 && sq.dosare == 0);
        AERO_CHECK(fs::IntrebariReale() == inainteDe + 1);
        sq.oprita = sq.opritaDeUtilizator = true;
        std::vector<Joc> dupaOprire = scos;
        Improspateaza(dupaOprire, sq, q);
        AERO_CHECK(fs::IntrebariReale() == inainteDe + 1 && dupaOprire.size() == 2);
        // the folder limit was reached on another drive: the games of the place that is silent stay all the same
        StatScanare siLimita = tace;
        siLimita.limite = limitat.limite;
        siLimita.oprita = limitat.oprita;
        AERO_CHECK(ToateIn(scos, Dupa(tot, scos, true, siLimita, acum)));
        // a drive that is gone for good, of which the library has only a folder that was once removed from it: it was asked for that one, and its games go
        for (Joc& j : scos) j.sursa = Sursa::Disc;
        OptiuniScanare plecat;
        plecat.dosare = {a};
        plecat.excluse = {lipsa + L"Old"};
        StatScanare sp;
        const std::vector<Joc> gasite = Scaneaza(plecat, &sp);
        AERO_CHECK(sp.tacute.size() == 1 && Dupa(gasite, scos, true, sp, plecat).size() == gasite.size());
        // Steam's own program is on the place that is silent: its games on the other drives can still be started through it, as before
        std::vector<Joc> dinSteam(1);
        dinSteam[0].nume = L"From Steam";
        dinSteam[0].exe = b + L"\\Steam\\game.exe";
        dinSteam[0].sursa = Sursa::Disc;
        dinSteam[0].magazin = magazine::Magazin::Steam;
        std::vector<Joc> stiut = dinSteam;
        stiut[0].clientAici = true;
        for (const StatScanare& s : {tace, intreaga}) {  // after a whole search that has looked everywhere, it is gone
            const std::vector<Joc> dupa = Dupa(dinSteam, stiut, true, s, acum);
            AERO_CHECK(dupa.size() == 1 && dupa[0].clientAici == !s.tacute.empty());
        }
        if (Rulate() - rulate != kFaraDisc) AERO_CHECK(Rulate() - rulate == kFaraDisc);
    }
    // a place that refuses is not a place that is silent: a share may let somebody into one of its folders only
    {
        const std::wstring inchisa = rad + L"\\refuses", exe = inchisa + L"\\game.exe";
        AERO_CHECK(Gol(exe) && fs::Raspunde(exe) && !fs::Raspunde(inchisa + L"\\nothing.exe"));
        ACL nimeni{};
        SECURITY_DESCRIPTOR refuza{}, lasa{};
        AERO_CHECK(InitializeAcl(&nimeni, sizeof nimeni, ACL_REVISION) && InitializeSecurityDescriptor(&refuza, SECURITY_DESCRIPTOR_REVISION) &&
                   SetSecurityDescriptorDacl(&refuza, TRUE, &nimeni, FALSE) && InitializeSecurityDescriptor(&lasa, SECURITY_DESCRIPTOR_REVISION) &&
                   SetSecurityDescriptorDacl(&lasa, TRUE, nullptr, FALSE));
        for (const std::wstring& x : {exe, inchisa}) AERO_CHECK(SetFileSecurityW(x.c_str(), DACL_SECURITY_INFORMATION, &refuza));
        const bool refuzat = GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_ACCESS_DENIED;
        const bool raspunde = fs::Raspunde(exe);
        for (const std::wstring& x : {inchisa, exe}) AERO_CHECK(SetFileSecurityW(x.c_str(), DACL_SECURITY_INFORMATION, &lasa));
        AERO_CHECK(refuzat && raspunde);
    }
    // the launcher closes: no more questions
    std::atomic<bool> seInchide{true};
    std::vector<Joc> neatinse = alteChei;
    OptiuniScanare inchis;
    inchis.opreste = &seInchide;
    Improspateaza(neatinse, oprit, inchis);
    AERO_CHECK(neatinse.size() == alteChei.size() && neatinse[0].cheie == alteChei[0].cheie);

    // what the status line says: a drive, or the person's folder, whose own advice is another
    using aero::i18n::Text;
    const auto Oricat = [](const std::wstring&) { return true; };
    const auto Disc = [](const wchar_t* unde) { return aero::i18n::F(Text::LibraryScanLimit, {{L"drives", unde}}); };
    const auto Dosar = [](const wchar_t* unde) { return aero::i18n::F(Text::LibraryScanLimitFolder, {{L"folder", unde}}); };
    AERO_CHECK(MesajLimita({}, Oricat).empty() && MesajLimita({L"C:\\"}, Oricat) == Disc(L"C:\\"));
    AERO_CHECK(MesajLimita({L"C:\\", L"D:\\Games"}, Oricat) == Disc(L"C:\\, Games"));
    AERO_CHECK(MesajLimita({L"C:\\", L"D:\\", L"E:\\", L"F:\\"}, Oricat) == Disc(L"C:\\, D:\\, …"));
    AERO_CHECK(MesajLimita({L"D:\\Games\\My old games"}, Oricat) == Dosar(L"My old games"));
    AERO_CHECK(MesajLimita({L"D:\\Games", L"E:\\Old"}, Oricat) == Dosar(L"Games, Old"));  // both, not only the first
    // shortened letter by letter until it fits, a drive never; what cannot fit comes back as short as it gets
    const std::size_t loc = Dosar(L"A very…, Another…").size();
    const auto Incape = [&](const std::wstring& m) { return m.size() <= loc; };
    AERO_CHECK(MesajLimita({L"D:\\A very long name", L"E:\\Another long name"}, Incape) == Dosar(L"A very…, Anothe…"));
    AERO_CHECK(MesajLimita({L"C:\\", L"D:\\Games"}, [](const std::wstring&) { return false; }) == Disc(L"C:\\, G…"));
    AERO_CHECK(MesajLimita({L"D:\\ab\xD83C\xDFAE games"}, [&](const std::wstring& m) { return m.size() <= Dosar(L"abc…").size(); }) == Dosar(L"ab…"));

    // the button's flag, and the launcher closing at the same time: closing wins, there is no list to show any more
    std::atomic<bool> stop{true}, inchide{false};
    o.opresteOmul = &stop;
    o.opreste = &inchide;
    AERO_CHECK(Scaneaza(o, &st).empty() && st.oprita && st.opritaDeUtilizator);
    inchide = true;
    AERO_CHECK(Scaneaza(o, &st).empty() && st.oprita && !st.opritaDeUtilizator);

    // it asks first which folder each place is, and one of them may be a server that is gone. Stop, or the launcher closes: the others are not asked
    OptiuniScanare multe;
    multe.dosare = {a, a + L"\\Alpha", a + L"\\Omega"};
    multe.excluse = {a + L"\\Deep", rad + L"\\nobody"};
    multe.discuri = {L"", b};
    const auto Intrebate = [&] {  // the first one is about the drive they are all on
        const unsigned n = fs::IntrebariReale();
        AERO_CHECK(Scaneaza(multe, &st).empty() && st.oprita && st.neintrebate && st.dosare == 0);
        return fs::IntrebariReale() - n;
    };
    multe.opreste = &inchide;
    AERO_CHECK(Intrebate() == 0 && !st.opritaDeUtilizator);
    inchide = false;
    multe.opresteOmul = &stop;
    AERO_CHECK(Intrebate() == 0 && st.opritaDeUtilizator);
    stop = false;
    for (const std::size_t n : {std::size_t{2}, std::size_t{5}, std::size_t{6}}) {
        multe.opresteDupaIntrebari = n;
        AERO_CHECK(Intrebate() == n + 1 && st.opritaDeUtilizator);
    }
    // the list that was shown stays: what the folders really are is not known, so what is written decides. A folder that was removed still takes its games
    const StatScanare devreme = st;
    acum.dosare = {a};
    acum.excluse.clear();
    for (const bool cuDiscuri : {true, false}) {
        AERO_CHECK(Dupa({}, alteChei, cuDiscuri, devreme, acum).size() == tot.size());
        OptiuniScanare fara;
        fara.excluse = {a};
        const std::vector<Joc> dupa = Dupa({}, alteChei, cuDiscuri, devreme, fara);
        AERO_CHECK(dupa.size() == 1 && Gaseste(dupa, L"Disk Game"));
    }
    std::vector<Joc> laFel = alteChei;
    const unsigned inainteDe = fs::IntrebariReale();
    Improspateaza(laFel, devreme, acum);  // nothing was found, so nothing can be there twice: no question for it
    AERO_CHECK(fs::IntrebariReale() == inainteDe && laFel[0].cheie == alteChei[0].cheie);
    multe.opresteDupaIntrebari = std::string::npos;
    AERO_CHECK(!Scaneaza(multe, &st).empty() && !st.oprita && !st.neintrebate);

    // the whole search as the window starts it: the drives are asked first, and Stop between two of them is the end of all of it
    CititorFals c;
    c.discuri = {{a.c_str(), DRIVE_FIXED, true, BusTypeUsb}, {b.c_str(), DRIVE_FIXED, true, BusTypeSata}, {L"Q:\\", DRIVE_FIXED, true, BusTypeSata}};
    OptiuniScanare q;
    q.discuri = {a, b};
    q.opresteOmul = &stop;
    std::vector<Joc> g = Cauta(c, Litere(c), q, &st);
    AERO_CHECK(g.size() == 1 && Gaseste(g, L"Disk Game") && st.discuri.size() == 1 && !st.oprita);  // not the USB one
    AERO_CHECK(!Cauta(c, {}, q, &st).empty() && st.discuri.size() == 2);                            // as they are: a test's folders
    c.apasa = &stop;
    c.intrebate = 0;
    for (CititorFals::Disc& x : c.discuri) x.volum = 0;
    AERO_CHECK(Cauta(c, Litere(c), q, &st).empty() && st.neintrebate && st.opritaDeUtilizator);
    AERO_CHECK(c.discuri[0].volum == 1 && c.discuri[1].volum == 1 && c.discuri[2].volum == 0 && st.nevazute.empty());  // one that was not asked is not one that does not answer

    // a drive of the PC does not answer today (it is locked): nobody has seen that its games are gone, and they stay. Those of a drive that was walked do not
    CititorFals incuiat;
    incuiat.discuri = {{b.c_str(), DRIVE_FIXED, true, BusTypeSata}, {L"Q:\\", DRIVE_FIXED, false, BusTypeSata}, {L"R:\\", DRIVE_CDROM, false, BusTypeAtapi}};
    q = {};
    q.discuri = {b, L"Q:\\"};
    std::vector<Joc> dinainte(3);
    const std::wstring unde[] = {L"Q:\\Games\\Locked\\locked.exe", b + L"\\Gone\\gone.exe", L"R:\\Disc\\disc.exe"};
    for (std::size_t i = 0; i < dinainte.size(); ++i) {
        dinainte[i].exe = unde[i];
        dinainte[i].dosar = unde[i].substr(0, unde[i].find_last_of(L'\\'));
        dinainte[i].nume = i == 0 ? L"Locked" : i == 1 ? L"Gone" : L"Disc";
        dinainte[i].sursa = Sursa::Disc;
    }
    g = Cauta(incuiat, Litere(incuiat), q, &st);
    AERO_CHECK(g.size() == 1 && (st.nevazute == std::set<std::wstring>{L"q:\\"}) && st.tacute == st.nevazute);
    g = DupaScanare(g, dinainte, true, st, q);
    AERO_CHECK(g.size() == 2 && Gaseste(g, L"Disk Game") && Gaseste(g, L"Locked"));
    // Steam's own program was where the last search saw it, and is not there now, though its drive answers: it is gone, whatever other drive is silent. On the silent one, or on a drive
    // that is not here today, nobody has seen that
    std::vector<Joc> alSteam(1);
    alSteam[0].nume = L"From Steam";
    alSteam[0].exe = b + L"\\Steam\\game.exe";
    alSteam[0].sursa = Sursa::Disc;
    alSteam[0].magazin = magazine::Magazin::Steam;
    std::vector<Joc> stiute = alSteam;
    stiute[0].clientAici = true;
    stiute.push_back(stiute[0]);
    stiute[1].nume = L"On the locked one";
    stiute[1].exe = L"Q:\\Games\\Steam\\game.exe";
    for (const auto& [client, plecat] : {std::pair{b + L"\\Steam\\steam.exe", true}, std::pair{std::wstring(L"Q:\\Steam\\steam.exe"), false}, std::pair{std::wstring(), false}}) {
        q.clientSteam = client;
        (void)Cauta(incuiat, Litere(incuiat), q, &st);
        g = DupaScanare(alSteam, stiute, true, st, q);
        AERO_CHECK(g.size() == 2 && g[0].clientAici == !plecat && g[1].clientAici == !plecat);
    }
}

// What is inside a game that was found is not another game (a second exe for another DirectX, a map editor with its own data). But an exe that lies in
// the folder where somebody keeps games hides none of them: a game that is not in the list is worse than one too many
void TestInauntru(const std::wstring& rad) {
    const auto Pune = [](const std::wstring& dosar, const std::wstring& exe, bool semn = true) {
        AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", dosar + L"\\" + exe + L".exe") && (!semn || Gol(dosar + L"\\main.pak")));
    };
    using V = std::vector<std::wstring>;
    // the same folder walked as a drive, added by the person, and both
    const auto Vad = [](const std::wstring& disc, const std::wstring& dosar) {
        std::vector<V> r;
        for (int cum = 1; cum <= 3; ++cum) {
            OptiuniScanare o;
            if (cum & 1) o.discuri = {disc};
            if (cum & 2) o.dosare = {dosar};
            V nume;
            for (const Joc& j : Scaneaza(o)) nume.push_back(j.nume);
            r.push_back(nume);
        }
        return r;
    };
    const auto Peste_tot = [](const V& v) { return std::vector<V>{v, v, v}; };
    const std::wstring d = rad + L"\\inside", g = d + L"\\Games";
    Pune(g + L"\\Big Quest\\bin\\x64", L"quest");
    Pune(g + L"\\Big Quest\\bin\\x64_dx12", L"quest");
    Pune(g + L"\\Own\\addons", L"editor of maps");  // read before its "bin"
    Pune(g + L"\\Own\\bin", L"Own");
    Pune(g + L"\\Own\\extra", L"viewer");
    Pune(g + L"\\Own\\Own Launcher", L"Own Launcher");
    Pune(g + L"\\Own2", L"Own2");  // a neighbour whose name only begins the same
    Pune(g + L"\\Plain", L"Plain");
    Pune(g + L"\\Plain\\extra", L"viewer");
    AERO_CHECK(Vad(d, g) == Peste_tot({L"Big Quest", L"Own", L"Own2", L"Plain"}));

    // three games, and an exe that lies beside them
    const std::wstring c = rad + L"\\stray", jocuri = c + L"\\Jocuri";
    Pune(jocuri + L"\\Alfa", L"Alfa");
    Pune(jocuri + L"\\Beta\\bin\\x64", L"beta-win64");
    Pune(jocuri + L"\\Gama", L"Gama");
    Pune(jocuri, L"lost", false);
    const V trei{L"Alfa", L"Beta", L"Gama"}, patru{L"Alfa", L"Beta", L"Gama", L"lost"};
    AERO_CHECK((Vad(c, jocuri) == std::vector<V>{trei, patru, patru}));
    // with a game's file beside it too: it is a game now, with its own name, and still hides none
    Pune(jocuri, L"lost");
    AERO_CHECK(Vad(c, jocuri) == Peste_tot(patru));
    // a game that was unpacked right there, without a folder of its own; and one whose folder is called "Game"
    const std::wstring c2 = rad + L"\\stray2";
    Pune(c2 + L"\\Jocuri\\Alfa", L"Alfa");
    Pune(c2 + L"\\Jocuri\\bin", L"old");
    Pune(c2 + L"\\Jocuri\\Zeta", L"Zeta");
    Pune(c2 + L"\\Altele\\Eta", L"start");
    Pune(c2 + L"\\Altele\\Game", L"start");
    Pune(c2 + L"\\Altele\\Theta", L"start");
    Pune(c2 + L"\\Rar\\bin", L"old");  // the only other game keeps its exe in a "bin" too
    Pune(c2 + L"\\Rar\\Beta\\bin", L"Beta");
    OptiuniScanare o;
    o.discuri = {c2};
    V nume;
    for (const Joc& j : Scaneaza(o)) nume.push_back(j.nume);
    AERO_CHECK((nume == V{L"Alfa", L"Altele", L"Beta", L"Eta", L"old", L"old", L"Theta", L"Zeta"}));

    // a game with no folder to take its name from (right in "E:\"; here the folder is written with its separator): its exe gives it
    o = {};
    o.dosare = {rad + L"\\root\\"};
    Pune(rad + L"\\root", L"Old_Game");
    std::vector<Joc> j = Scaneaza(o), citite;
    AERO_CHECK(j.size() == 1 && j[0].nume == L"Old Game");
    // and a row that cannot be read does not take the whole list with it
    j.push_back(j[0]);
    j[0].nume.clear();
    j.push_back(j[1]);
    j[2].exe.clear();
    AERO_CHECK(DinJson(InJson(j), citite) && citite.size() == 1 && citite[0].nume == L"Old Game");
    // an exe whose name is only a sign: the whole name of the file is what is left
    o.dosare = {rad + L"\\root2\\"};
    Pune(rad + L"\\root2", L"_");
    const std::vector<Joc> semn = Scaneaza(o);
    AERO_CHECK(semn.size() == 1 && semn[0].nume == L"_.exe");
    // a kind or a source that this launcher does not know (a newer one wrote the file): only that row is left out
    for (const std::string camp : {"\"kind\": \"", "\"source\": \""}) {
        std::string t = InJson(std::vector<Joc>(3, j[1]));
        const std::size_t p = t.find(camp, t.find(camp) + 1);  // of the one in the middle
        AERO_CHECK(p != std::string::npos);
        if (p != std::string::npos) t.insert(p + camp.size(), "new_");
        AERO_CHECK(DinJson(t, citite) && citite.size() == 2);
    }
}

// The table of the rule (Scaner::Uita): how games lie on a disk, and the rows the list has for them. A change of the rule must pass all of it, and a new
// case is a new line here, not an exception there. Each is walked as a drive, added by the person, and both
void TestAsezari(const std::wstring& rad) {
    struct Asezare {
        const char* ce;
        std::vector<std::wstring> fisiere;  // ".exe" = a program ('+' = a big one, '#' = as big as a game's own, '*' = one with a product's name in it); anything else = an empty file
        std::vector<std::wstring> randuri;  // the name, '|', the end of its exe's path
        std::vector<std::wstring> inPlus;   // shown only in a folder the person added: a program right in it needs no signs of a game
    };
    using V = std::vector<std::wstring>;
    const auto Cu = [](V a, const V& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    const V trei{L"Jocuri\\Half-Moon 2\\hm2.exe", L"Jocuri\\Half-Moon 2\\steam_api.dll", L"Jocuri\\Night-Raid 1.6\\hl.exe", L"Jocuri\\Night-Raid 1.6\\steam_api.dll",
                 L"Jocuri\\Cost of Gold 2\\CoG2SP_s.exe", L"Jocuri\\Cost of Gold 2\\binkw32.dll"};
    const V cele3{L"Half-Moon 2|hm2.exe", L"Night-Raid 1.6|hl.exe", L"Cost of Gold 2|CoG2SP_s.exe"};
    const V bin{L"Jocuri\\bin\\old.exe", L"Jocuri\\bin\\main.pak"}, alfa{L"Jocuri\\Alfa\\Alfa.exe", L"Jocuri\\Alfa\\main.pak"};
    const auto Unreal = [](const std::wstring& nume, const std::wstring& proiect, const std::wstring& langa) {
        const std::wstring d = L"Jocuri\\" + nume + L"\\", p = d + proiect + L"\\";
        V r{d + proiect + L".exe", d + L"Engine\\Binaries\\ThirdParty\\PhysX3\\Win64\\VS2015\\PhysX3_x64.dll", d + L"Engine\\Extras\\Redist\\en-us\\UE4PrereqSetup_x64.exe",
            L"+" + p + L"Binaries\\Win64\\" + proiect + L"-Win64-Shipping.exe", p + L"Content\\Paks\\" + proiect + L"-WindowsNoEditor.pak"};
        if (!langa.empty()) r.push_back(p + L"Binaries\\Win64\\" + langa);
        return r;
    };
    const V steam{L"Steam\\steam.exe", L"Steam\\GameOverlayUI.exe", L"Steam\\streaming_client.exe", L"Steam\\bin\\x64launcher.exe", L"Steam\\steamapps\\common\\Portic 2\\portic2.exe",
                  L"Steam\\steamapps\\common\\Portic 2\\main.pak", L"Steam\\steamapps\\common\\Zebu Deluxe\\Zebu.exe", L"Steam\\steamapps\\common\\Zebu Deluxe\\main.pak"};
    const V dinSteam{L"Portic 2|portic2.exe", L"Zebu Deluxe|Zebu.exe"};
    const std::vector<Asezare> tabel{
        {"1 three games, a stray exe", Cu(trei, {L"Jocuri\\unpack.exe"}), cele3, {L"unpack|Jocuri\\unpack.exe"}},
        {"2 the same, a game's dll beside the stray exe", Cu(trei, {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll"}), Cu(cele3, {L"unpack|Jocuri\\unpack.exe"}), {}},
        {"3 three games, and a bin unpacked right there", Cu(trei, bin), Cu(cele3, {L"old|Jocuri\\bin\\old.exe"}), {}},
        {"4 the same, and one called as its folder", Cu(Cu(trei, bin), alfa), Cu(cele3, {L"old|Jocuri\\bin\\old.exe", L"Alfa|Alfa.exe"}), {}},
        {"5 Unreal, a game's dll beside its real exe", Unreal(L"Night Hunt", L"HuntGame", L"bink2w64.dll"), {L"Night Hunt|HuntGame.exe"}, {}},
        {"6 Unreal, no such dll", Unreal(L"Night Hunt", L"HuntGame", L""), {L"Night Hunt|HuntGame.exe"}, {}},
        {"7 two Unreal games and a plain one",
         Cu(Cu(Unreal(L"Night Hunt", L"HuntGame", L"EOSSDK-Win64-Shipping.dll"), Unreal(L"Star Farm", L"StarFarm", L"steam_api64.dll")), {L"Jocuri\\Zebu\\Zebu.exe", L"Jocuri\\Zebu\\main.pak"}),
         {L"Night Hunt|HuntGame.exe", L"Star Farm|StarFarm.exe", L"Zebu|Zebu.exe"}, {}},
        {"8 a store, SDL2.dll beside its exe", Cu(steam, {L"Steam\\SDL2.dll", L"Steam\\bin\\SDL2.dll"}), dinSteam, {}},
        {"9 the same store, without it", steam, dinSteam, {}},
        {"10 another store, a .pak beside its exe",
         {L"GOG Galaxy\\GalaxyClient.exe", L"GOG Galaxy\\resources.pak", L"GOG Galaxy\\GOG Galaxy Notifications Renderer.exe", L"GOG Galaxy\\Games\\Cupcake\\Cupcake.exe",
          L"GOG Galaxy\\Games\\Cupcake\\main.pak", L"GOG Galaxy\\Games\\Zebu Deluxe\\Zebu.exe", L"GOG Galaxy\\Games\\Zebu Deluxe\\main.pak"},
         {L"Cupcake|Cupcake.exe", L"Zebu Deluxe|Zebu.exe"}, {}},
        {"11 a game and two expansions: one called as its folder, one with a product's name of its own",
         {L"Jocuri\\Cartographer 4\\Cartographer4.exe", L"Jocuri\\Cartographer 4\\binkw32.dll", L"Jocuri\\Cartographer 4\\Wardrobe\\Car4Wardrobe.exe",
          L"Jocuri\\Cartographer 4\\Wardrobe\\binkw32.dll", L"*Jocuri\\Cartographer 4\\Beyond the Stove\\Car4BeyondStove.exe", L"Jocuri\\Cartographer 4\\Beyond the Stove\\binkw32.dll"},
         {L"Cartographer 4|Cartographer4.exe", L"Wardrobe|Car4Wardrobe.exe", L"Beyond the Stove|Car4BeyondStove.exe"}, {}},
        {"12 expansions that say nothing",
         {L"Jocuri\\Swimmers\\bin\\swimmershok.exe", L"Jocuri\\Swimmers\\bin\\binkw32.dll", L"Jocuri\\Swimmers\\extra1\\bin\\swimmershok.exe", L"Jocuri\\Swimmers\\extra1\\bin\\binkw32.dll",
          L"Jocuri\\Swimmers\\extra2\\bin\\swimmershok.exe", L"Jocuri\\Swimmers\\extra2\\bin\\binkw32.dll"},
         {L"Swimmers|Swimmers\\bin\\swimmershok.exe"}, {}},
        {"13 the exe two and three folders down",
         {L"Jocuri\\The Whistle 3\\bin\\x64\\whistle3.exe", L"Jocuri\\The Whistle 3\\bin\\x64\\galaxy64.dll", L"Jocuri\\The Whistle 3\\bin\\x64_dx12\\whistle3.exe",
          L"Jocuri\\The Whistle 3\\bin\\x64_dx12\\galaxy64.dll", L"Jocuri\\The Saws 4\\Game\\Bin\\TS4_x64.exe", L"Jocuri\\The Saws 4\\Game\\Bin\\bink2w64.dll",
          L"Jocuri\\Night-Raid Global Arena\\game\\bin\\win64\\nr2.exe", L"Jocuri\\Night-Raid Global Arena\\game\\bin\\win64\\steam_api64.dll"},
         {L"The Whistle 3|bin\\x64\\whistle3.exe", L"The Saws 4|TS4_x64.exe", L"Night-Raid Global Arena|nr2.exe"}, {}},
        {"14 a bin unpacked right there, a neighbour with a bigger exe", Cu(Cu(alfa, bin), {L"+Jocuri\\Gama\\Gama.exe", L"Jocuri\\Gama\\main.pak"}),
         {L"Alfa|Alfa.exe", L"Gama|Gama.exe", L"old|Jocuri\\bin\\old.exe"}, {}},
        {"15 games two folders down, a stray exe with a game's dll above them",
         {L"Jocuri\\Noi\\Alfa\\Alfa.exe", L"Jocuri\\Noi\\Alfa\\main.pak", L"Jocuri\\Vechi\\Beta\\Beta.exe", L"Jocuri\\Vechi\\Beta\\main.pak", L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll"},
         {L"Alfa|Alfa.exe", L"Beta|Beta.exe", L"unpack|Jocuri\\unpack.exe"}, {}},
        {"16 the exe called as the game lies in a subfolder that is not",
         {L"Jocuri\\Quest\\app64\\Quest.exe", L"Jocuri\\Quest\\app64\\main.pak", L"Jocuri\\Quest\\bin\\second.exe", L"Jocuri\\Quest\\bin\\main.pak"}, {L"Quest|Quest.exe"}, {}},
        {"17 three games in one folder, each with System",
         {L"Jocuri\\Cavern Anthology\\CavernGold\\System\\Cavern.exe", L"Jocuri\\Cavern Anthology\\CavernGold\\System\\Galaxy.dll",
          L"Jocuri\\Cavern Anthology\\CavernTournament\\System\\CavernTournament.exe", L"Jocuri\\Cavern Anthology\\CavernTournament\\System\\Galaxy.dll",
          L"Jocuri\\Cavern Anthology\\CT2009\\System\\CT2009.exe", L"Jocuri\\Cavern Anthology\\CT2009\\System\\binkw32.dll"},
         {L"CavernGold|Cavern.exe", L"CavernTournament|CavernTournament.exe", L"CT2009|CT2009.exe"}, {}},
        {"18 a launcher above the game",
         {L"Jocuri\\Wandering Wells\\launcher.exe", L"Jocuri\\Wandering Wells\\resources.pak", L"Jocuri\\Wandering Wells\\Wandering Wells Game\\Wandering Wells.exe",
          L"Jocuri\\Wandering Wells\\Wandering Wells Game\\main.pak"},
         {L"Wandering Wells|Wandering Wells Game\\Wandering Wells.exe"}, {}},
        {"19 the same game for two DirectX versions",
         {L"Jocuri\\Big Quest\\bin\\x64\\quest.exe", L"Jocuri\\Big Quest\\bin\\x64\\main.pak", L"Jocuri\\Big Quest\\bin\\x64_dx12\\quest.exe", L"Jocuri\\Big Quest\\bin\\x64_dx12\\main.pak"},
         {L"Big Quest|bin\\x64\\quest.exe"}, {}},
        {"20 programs of the same game, beside its bin",
         {L"Jocuri\\Own\\bin\\Own.exe", L"Jocuri\\Own\\bin\\main.pak", L"Jocuri\\Own\\addons\\a.exe", L"Jocuri\\Own\\addons\\main.pak", L"Jocuri\\Own\\extra\\b.exe", L"Jocuri\\Own\\extra\\main.pak"},
         {L"Own|bin\\Own.exe"}, {}},
        {"a stray exe with a game's dll, two games that are not called as their folders",
         {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Half-Moon 2\\hm2.exe", L"Jocuri\\Half-Moon 2\\steam_api.dll", L"Jocuri\\Cost of Gold 2\\CoG2SP_s.exe",
          L"Jocuri\\Cost of Gold 2\\binkw32.dll"},
         {L"unpack|Jocuri\\unpack.exe", L"Half-Moon 2|hm2.exe", L"Cost of Gold 2|CoG2SP_s.exe"}, {}},
        {"the same exe, one game: its exe's name is a part of its folder's",
         {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Zebu Deluxe\\Zebu.exe", L"Jocuri\\Zebu Deluxe\\main.pak"}, {L"unpack|Jocuri\\unpack.exe", L"Zebu Deluxe|Zebu.exe"}, {}},
        {"the same exe, one game: its folder's name is a part of its exe's, two folders down",
         {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Beta\\bin\\x64\\beta-win64.exe", L"Jocuri\\Beta\\bin\\x64\\main.pak"},
         {L"unpack|Jocuri\\unpack.exe", L"Beta|beta-win64.exe"}, {}},
        {"the exe in its bin, the game's files above it", {L"Jocuri\\Old Quest\\main.pak", L"Jocuri\\Old Quest\\bin\\oldquest.exe"}, {L"Old Quest|bin\\oldquest.exe"}, {}},
        {"an editor and a launcher beside the game, one called as its folder, one with a product's name of its own",
         {L"Jocuri\\Quest\\Quest.exe", L"Jocuri\\Quest\\main.pak", L"Jocuri\\Quest\\Quest Editor\\quest.exe", L"Jocuri\\Quest\\Quest Editor\\main.pak",
          L"*Jocuri\\Quest\\start\\launcher.exe", L"Jocuri\\Quest\\start\\main.pak"},
         {L"Quest|Quest\\Quest.exe"}, {}},
        {"a launcher above two games",
         {L"Jocuri\\launcher.exe", L"Jocuri\\main.pak", L"Jocuri\\Alfa\\Alfa.exe", L"Jocuri\\Alfa\\main.pak", L"Jocuri\\Beta\\Beta.exe", L"Jocuri\\Beta\\main.pak"},
         {L"Alfa|Alfa.exe", L"Beta|Beta.exe"}, {L"launcher|Jocuri\\launcher.exe"}},
        {"what the person's folder gave still counts when the drive is walked",
         {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Alfa\\Alfa.exe", L"Jocuri\\Alfa\\main.pak", L"Jocuri\\Beta\\Beta.exe", L"Jocuri\\Beta\\main.pak",
          L"Jocuri\\Misc\\misc.exe", L"Jocuri\\Misc\\data\\jocuri.exe"},
         {L"unpack|Jocuri\\unpack.exe", L"Alfa|Alfa.exe", L"Beta|Beta.exe"}, {L"Misc|misc.exe"}},
        {"a stray exe with a game's dll, one game with its exe in bin\\win_x64",
         {L"Jocuri\\unpack.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Road Trip\\bin\\win_x64\\roadtrip.exe", L"Jocuri\\Road Trip\\bin\\win_x64\\fmod.dll"},
         {L"unpack|Jocuri\\unpack.exe", L"Road Trip|roadtrip.exe"}, {}},
        {"a second program deep in the bin of one of the game's folders, called as that folder",
         {L"Jocuri\\Night-Raid Global Arena\\game\\bin\\win64\\nr2.exe", L"Jocuri\\Night-Raid Global Arena\\game\\bin\\win64\\steam_api64.dll",
          L"Jocuri\\Night-Raid Global Arena\\game\\bin\\win64\\vconsole2.exe", L"Jocuri\\Night-Raid Global Arena\\game\\nrga\\pak01_dir.vpk",
          L"Jocuri\\Night-Raid Global Arena\\game\\nrga\\bin\\legacy\\nrga_legacy_app.exe", L"Jocuri\\Night-Raid Global Arena\\game\\nrga\\bin\\win64\\client.dll"},
         {L"Night-Raid Global Arena|nr2.exe"}, {}},
        {"a bin with a folder of another name in it",
         {L"Jocuri\\Long Haul Simulator 2\\bin\\win_x64\\longhauls2.exe", L"Jocuri\\Long Haul Simulator 2\\bin\\win_x64\\steam_api64.dll"},
         {L"Long Haul Simulator 2|win_x64\\longhauls2.exe"}, {}},
        {"a protector's exe above the game's own",
         {L"Jocuri\\Cavedivers 2\\start_protected_game.exe", L"+Jocuri\\Cavedivers 2\\bin\\cavedivers2.exe", L"Jocuri\\Cavedivers 2\\bin\\crs-handler.exe",
          L"Jocuri\\Cavedivers 2\\bin\\steam_api64.dll", L"Jocuri\\Cavedivers 2\\EasyAntiCheat\\gguninst.exe", L"Jocuri\\Cavedivers 2\\EasyAntiCheat\\installer.exe"},
         {L"Cavedivers 2|bin\\cavedivers2.exe"}, {}},
        {"Unreal, its project not called as the game",
         {L"Jocuri\\The Quiet Trials\\start_protected_game.exe", L"Jocuri\\The Quiet Trials\\TQTClient.exe", L"Jocuri\\The Quiet Trials\\Engine\\Binaries\\Win64\\CrashReportClient.exe",
          L"Jocuri\\The Quiet Trials\\QPP\\Binaries\\Win64\\TQTClient-Win64-Shipping.exe", L"Jocuri\\The Quiet Trials\\QPP\\Binaries\\Win64\\EOSSDK-Win64-Shipping.dll",
          L"Jocuri\\The Quiet Trials\\QPP\\Content\\Paks\\QPP-WindowsClient.pak"},
         {L"The Quiet Trials|Trials\\start_protected_game.exe"}, {}},
        // Each with its whole path from the root of the drive, as the stores and the installers lay them
        {"Steam in Program Files, the exe two folders below the game's",
         {L"Program Files (x86)\\Steam\\steam.exe", L"Program Files (x86)\\Steam\\steamapps\\common\\Road Trip\\bin\\win_x64\\roadtrip.exe",
          L"Program Files (x86)\\Steam\\steamapps\\common\\Road Trip\\bin\\win_x64\\steam_api64.dll"},
         {L"Road Trip|bin\\win_x64\\roadtrip.exe"}, {}},
        {"the same, three folders below it",
         {L"Program Files (x86)\\Steam\\steam.exe", L"Program Files (x86)\\Steam\\steamapps\\common\\Road Trip\\game\\bin\\win64\\roadtrip.exe",
          L"Program Files (x86)\\Steam\\steamapps\\common\\Road Trip\\game\\bin\\win64\\steam_api64.dll"},
         {L"Road Trip|game\\bin\\win64\\roadtrip.exe"}, {}},
        {"Steam moved one folder deeper",
         {L"Programe\\Magazine\\Steam\\steam.exe", L"Programe\\Magazine\\Steam\\steamapps\\common\\Road Trip\\game\\bin\\win64\\roadtrip.exe",
          L"Programe\\Magazine\\Steam\\steamapps\\common\\Road Trip\\game\\bin\\win64\\steam_api64.dll"},
         {L"Road Trip|game\\bin\\win64\\roadtrip.exe"}, {}},
        {"a program made with Chromium",
         {L"Program Files\\Agent\\agent.exe", L"Program Files\\Agent\\chrome_100_percent.pak", L"Program Files\\Agent\\chrome_200_percent.pak", L"Program Files\\Agent\\resources.pak",
          L"Program Files\\Agent\\locales\\en-US.pak"},
         {}, {L"Agent|agent.exe"}},
        {"a program made with an older Chromium",
         {L"Program Files\\Agent\\agent.exe", L"Program Files\\Agent\\cef.pak", L"Program Files\\Agent\\cef_100_percent.pak", L"Program Files\\Agent\\cef_200_percent.pak",
          L"Program Files\\Agent\\cef_extensions.pak", L"Program Files\\Agent\\devtools_resources.pak"},
         {}, {L"Agent|agent.exe"}},
        {"a program made with Chromium, called a launcher", {L"Program Files\\Agent\\Agent Launcher.exe", L"Program Files\\Agent\\resources.pak"}, {}, {L"Agent|Agent Launcher.exe"}},
        {"a game made with NW.js",
         {L"Jocuri\\Poveste\\nw.exe", L"Jocuri\\Poveste\\nw_100_percent.pak", L"Jocuri\\Poveste\\resources.pak", L"Jocuri\\Poveste\\package.json"}, {L"Poveste|nw.exe"}, {}},
        {"a game of Steam made with Chromium",
         {L"Program Files (x86)\\Steam\\steam.exe", L"Program Files (x86)\\Steam\\steamapps\\common\\Poveste\\start.exe",
          L"Program Files (x86)\\Steam\\steamapps\\common\\Poveste\\resources.pak"},
         {L"Poveste|start.exe"}, {}},
        {"a program with an Engine of its own", {L"Program Files\\Unealta\\unealta.exe", L"Program Files\\Unealta\\Engine\\1.7.3\\x.txt"}, {}, {L"Unealta|unealta.exe"}},
        {"the Unreal Engine itself",
         {L"Program Files\\Epic Games\\UE_5.9\\Engine\\Source\\x.txt", L"Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\UnrealGame-Win64-Shipping.exe",
          L"Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\ShaderWorker.exe", L"Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\steam_api64.dll",
          L"Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\ThirdParty\\x.txt", L"Program Files\\Epic Games\\UE_5.9\\Engine\\Extras\\x.txt"},
         {}, {}},
        {"a program beside the Unreal Engine",
         {L"Jocuri\\Motor\\start.exe", L"Jocuri\\Motor\\Engine\\Source\\x.txt", L"Jocuri\\Motor\\Engine\\Binaries\\Win64\\steam_api64.dll"}, {}, {L"Motor|start.exe"}},
        {"the Unreal Engine right on a drive, a game beside it",
         {L"Jocuri\\Alfa\\Alfa.exe", L"Jocuri\\Alfa\\main.pak", L"Engine\\Source\\x.txt", L"Engine\\Binaries\\Win64\\ShaderWorker.exe", L"Engine\\Binaries\\Win64\\steam_api64.dll"},
         {L"Alfa|Alfa.exe"}, {}},
        {"the empty game of the Unreal Engine, without the engine",
         {L"Jocuri\\Mostra\\Binaries\\Win64\\UE4Game-Win64-Shipping.exe", L"Jocuri\\Mostra\\Binaries\\Win64\\steam_api64.dll"}, {}, {}},
        {"a game made with Unreal, from its store",
         {L"Program Files\\Epic Games\\Star Farm\\start.exe", L"Program Files\\Epic Games\\Star Farm\\Engine\\Binaries\\ThirdParty\\x.txt"}, {L"Star Farm|start.exe"}, {}},
        {"a program with one library that games use too, in two files", {L"Program Files\\Lumini\\LM_Support.exe", L"Program Files\\Lumini\\bass.dll", L"Program Files\\Lumini\\basswasapi.dll"},
         {}, {L"Lumini|LM_Support.exe"}},
        {"the same, three files of one family, in its x64",
         {L"Program Files\\Microsoft X\\x64\\Proxy.exe", L"Program Files\\Microsoft X\\x64\\XInput1_1.dll", L"Program Files\\Microsoft X\\x64\\XInput1_2.dll",
          L"Program Files\\Microsoft X\\x64\\XInput1_3.dll"},
         {}, {L"Microsoft X|x64\\Proxy.exe"}},
        {"the same in the other Program Files", {L"Program Files (x86)\\Panou\\cp_x64.exe", L"Program Files (x86)\\Panou\\D3DX9_43.dll"}, {}, {L"Panou|cp_x64.exe"}},
        {"a game with one such library, called as its folder", {L"Program Files\\Zebu Deluxe\\Zebu.exe", L"Program Files\\Zebu Deluxe\\bass.dll"}, {L"Zebu Deluxe|Zebu.exe"}, {}},
        {"a game with two such libraries", {L"Program Files\\Old Quest\\start.exe", L"Program Files\\Old Quest\\bass.dll", L"Program Files\\Old Quest\\D3DX9_43.dll"},
         {L"Old Quest|start.exe"}, {}},
        {"the same, one of them in its bin", {L"Program Files\\Old Quest\\bin\\start.exe", L"Program Files\\Old Quest\\bin\\bass.dll", L"Program Files\\Old Quest\\D3DX9_43.dll"},
         {L"Old Quest|bin\\start.exe"}, {}},
        {"a game of Steam with one such library",
         {L"Program Files (x86)\\Steam\\steam.exe", L"Program Files (x86)\\Steam\\steamapps\\common\\Old Quest\\start.exe",
          L"Program Files (x86)\\Steam\\steamapps\\common\\Old Quest\\bass.dll"},
         {L"Old Quest|start.exe"}, {}},
        {"a game of Windows 7's own folder, with one such library",
         {L"Program Files\\Microsoft Games\\Carti\\start.exe", L"Program Files\\Microsoft Games\\Carti\\D3DX9_43.dll"}, {L"Carti|start.exe"}, {}},
        {"a game of GOG made with Chromium",
         {L"Program Files (x86)\\GOG Galaxy\\Games\\Noapte\\nightgame.exe", L"Program Files (x86)\\GOG Galaxy\\Games\\Noapte\\chrome_100_percent.pak",
          L"Program Files (x86)\\GOG Galaxy\\Games\\Noapte\\resources.pak", L"Program Files (x86)\\GOG Galaxy\\Games\\Noapte\\goggame-1000000001.info"},
         {L"Noapte|nightgame.exe"}, {}},
        {"a game of Epic made with Chromium",
         {L"Program Files\\Epic Games\\Noapte\\nightgame.exe", L"Program Files\\Epic Games\\Noapte\\resources.pak", L"Program Files\\Epic Games\\Noapte\\.egstore\\x.manifest"},
         {L"Noapte|nightgame.exe"}, {}},
        // Epic's services: the store's own folder lies beside their programs in three places, and none is a game
        {"Epic's services, right in their folder",
         {L"Program Files (x86)\\Epic Games\\Epic Online Services\\EpicOnlineServicesUserHelper.exe", L"Program Files (x86)\\Epic Games\\Epic Online Services\\EpicOnlineServicesUIHelper.exe",
          L"Program Files (x86)\\Epic Games\\Epic Online Services\\EpicOnlineServicesInstallHelper.exe", L"Program Files (x86)\\Epic Games\\Epic Online Services\\.egstore\\x.manifest"},
         {}, {}},
        {"their overlay",
         {L"Program Files (x86)\\Epic Games\\Epic Online Services\\managedArtifacts\\98bc04bc\\EOSOverlayRenderer-Win64-Shipping.exe",  // the code is longer there
          L"Program Files (x86)\\Epic Games\\Epic Online Services\\managedArtifacts\\98bc04bc\\EOSOverlayRenderer-Win32-Shipping.exe",
          L"Program Files (x86)\\Epic Games\\Epic Online Services\\managedArtifacts\\98bc04bc\\.egstore\\x.manifest"},
         {}, {}},
        {"another part of them, whose programs nobody knows",
         {L"Program Files (x86)\\Epic Games\\Epic Online Services\\managedArtifacts\\4a0e9aa6\\artifact.exe",
          L"Program Files (x86)\\Epic Games\\Epic Online Services\\managedArtifacts\\4a0e9aa6\\.egstore\\x.manifest"},
         {}, {}},
        {"a game of Epic, its exe below the store's folder",
         {L"Program Files\\Epic Games\\Star Farm\\.egstore\\x.manifest", L"Program Files\\Epic Games\\Star Farm\\Binaries\\Win64\\StarFarm.exe",
          L"Program Files\\Epic Games\\Star Farm\\Binaries\\Win64\\EOSSDK-Win64-Shipping.dll"},
         {L"Star Farm|Binaries\\Win64\\StarFarm.exe"}, {}},
        {"the Unreal Engine as Epic lays it",
         {L"Program Files\\Epic Games\\UE_5.8\\.egstore\\x.manifest", L"Program Files\\Epic Games\\UE_5.8\\Engine\\Source\\x.txt",
          L"Program Files\\Epic Games\\UE_5.8\\Engine\\Binaries\\Win64\\UnrealEditor.exe", L"Program Files\\Epic Games\\UE_5.8\\Engine\\Binaries\\Win64\\steam_api64.dll"},
         {}, {}},
        {"a program made with a much older Chromium",
         {L"Program Files\\Agent\\agent.exe", L"Program Files\\Agent\\content_shell.pak", L"Program Files\\Agent\\pdf_viewer_resources.pak",
          L"Program Files\\Agent\\blink_image_resources_200_percent.pak", L"Program Files\\Agent\\content_resources_200_percent.pak",
          L"Program Files\\Agent\\ui_resources_200_percent.pak", L"Program Files\\Agent\\views_resources_200_percent.pak"},
         {}, {L"Agent|agent.exe"}},
        {"Steam's folder written in the old way",
         {L"Program Files (x86)\\Steam\\steam.exe", L"Program Files (x86)\\Steam\\SteamApps\\common\\Road Trip\\game\\bin\\win64\\roadtrip.exe",
          L"Program Files (x86)\\Steam\\SteamApps\\common\\Road Trip\\game\\bin\\win64\\steam_api64.dll"},
         {L"Road Trip|game\\bin\\win64\\roadtrip.exe"}, {}},
        {"Unreal, its Engine with only Content in it", {L"Jocuri\\Star Farm\\start.exe", L"Jocuri\\Star Farm\\Engine\\Content\\x.txt"}, {L"Star Farm|start.exe"}, {}},
        {"Unreal, its Engine with only Extras in it", {L"Jocuri\\Star Farm\\start.exe", L"Jocuri\\Star Farm\\Engine\\Extras\\x.txt"}, {L"Star Farm|start.exe"}, {}},
        {"a launcher with Chromium and another program beside it, above a game",
         {L"Jocuri\\Tower Quest\\launcher.exe", L"Jocuri\\Tower Quest\\notes.exe", L"Jocuri\\Tower Quest\\resources.pak", L"Jocuri\\Tower Quest\\Tower Quest Game\\tq.exe",
          L"Jocuri\\Tower Quest\\Tower Quest Game\\main.pak"},
         {L"Tower Quest Game|tq.exe"}, {}},
        {"two games in a folder of Program Files, each with one such library",
         {L"Program Files\\RPG\\Quest\\start.exe", L"Program Files\\RPG\\Quest\\bass.dll", L"Program Files\\RPG\\Rogue\\play.exe", L"Program Files\\RPG\\Rogue\\SDL2.dll"},
         {}, {L"Quest|start.exe", L"Rogue|play.exe"}},
        {"a game with one such library, not in Program Files", {L"Jocuri\\Vechi\\start.exe", L"Jocuri\\Vechi\\D3DX9_43.dll"}, {L"Vechi|start.exe"}, {}},
        {"a tool's word is the end of the game's own name", {L"Jocuri\\Old Contest\\contest.exe", L"+Jocuri\\Old Contest\\player.exe", L"Jocuri\\Old Contest\\main.pak"}, {L"Old Contest|contest.exe"}, {}},
        {"editions of one game side by side, and one alone",
         {L"Jocuri\\Old Quest\\clasic\\oq.exe", L"Jocuri\\Old Quest\\clasic\\main.pak", L"Jocuri\\Old Quest\\remastered_2023\\oq.exe", L"Jocuri\\Old Quest\\remastered_2023\\main.pak", L"Jocuri\\Old Farm\\Classic\\game.exe",
          L"Jocuri\\Old Farm\\Classic\\main.pak"},
         {L"Old Quest clasic|clasic\\oq.exe", L"Old Quest remastered 2023|remastered_2023\\oq.exe", L"Old Farm Classic|Classic\\game.exe"}, {}},
        {"an edition's word in a place for games is the game's name, and so is one that has more in it",
         {L"Jocuri\\Classic\\Classic.exe", L"Jocuri\\Classic\\main.pak", L"Jocuri\\Old Quest\\Mina Classic\\mc.exe", L"Jocuri\\Old Quest\\Mina Classic\\main.pak", L"Jocuri\\Old Quest\\Original Sin\\os.exe",
          L"Jocuri\\Old Quest\\Original Sin\\main.pak"},
         {L"Classic|Classic.exe", L"Mina Classic|mc.exe", L"Original Sin|os.exe"}, {}},
        {"a game that is called as an edition, in a folder of its kind; and words that say an edition only with that word",
         {L"Jocuri\\RPG\\Vanilla\\vanilla.exe", L"Jocuri\\RPG\\Vanilla\\main.pak", L"Jocuri\\RPG\\Quest\\quest.exe", L"Jocuri\\RPG\\Quest\\main.pak", L"Jocuri\\Old Quest\\Gold Edition\\oq.exe",
          L"Jocuri\\Old Quest\\Gold Edition\\main.pak", L"Jocuri\\Old Farm\\Gold\\of.exe", L"Jocuri\\Old Farm\\Gold\\main.pak"},
         {L"Vanilla|vanilla.exe", L"Quest|quest.exe", L"Old Quest Gold Edition|oq.exe", L"Gold|of.exe"}, {}},
    };
    // the names of Epic's services alone, wherever their files are
    for (const wchar_t* x : {L"EOSOverlayRenderer-Win64-Shipping.exe", L"EpicOnlineServices.exe", L"EpicOnlineServicesHost.exe"}) AERO_CHECK(ClasificaNume(x) == TipExe::Utilitar);
    AERO_CHECK(DosarExclus(L"Epic Online Services") && !DosarExclus(L"Epic Games") && !DosarExclus(L"managedArtifacts"));
    // a place is not a game's name, however it is written, nor is "bin"; what lies in a place is
    for (const wchar_t* x : {L"E:", L"E:\\", L"\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\", L"\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}", L"\\\\server\\share\\",
                             L"\\\\server\\share", L"E:\\bin", L"E:\\Games\\Quest\\Win64"})
        AERO_CHECK(NumeDinDosar(x).empty());
    AERO_CHECK(NumeDinDosar(L"E:\\Quest") == L"Quest" && NumeDinDosar(L"\\\\server\\share\\Quest") == L"Quest" && NumeDinDosar(L"E:\\Games\\Quest") == L"Quest");
    // the program with a product's name in it: ours, but not the launcher, whose list of the installers' marks makes it look like one
    const std::wstring cuNume = DosarExe() + L"\\app\\AeroUpdater.exe";
    AERO_CHECK(!NumeDinVersiune(cuNume).empty() && !AreMarcajInstalator(cuNume));
    int nr = 0;
    // `toate`: the rows when it is walked as a drive, when `pus` is added by the person, and both
    const auto Vezi = [&](const char* ce, const V& fisiere, const std::wstring& pus, const std::vector<V>& toate, bool oprire) {
        const std::wstring d = rad + L"\\table\\" + std::to_wstring(++nr);
        std::string e;
        for (const std::wstring& f : fisiere) {
            const std::wstring c = d + L"\\" + (f[0] == L'+' || f[0] == L'*' || f[0] == L'#' ? f.substr(1) : f);
            if (f[0] == L'*') AERO_CHECK(fs::CreeazaDosare(c.substr(0, c.find_last_of(L'\\')), &e) && CopyFileW(cuNume.c_str(), c.c_str(), TRUE));
            else if (c.size() > 4 && c.compare(c.size() - 4, 4, L".exe") == 0) {
                AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", c, std::string(f[0] == L'+' ? 4u << 20 : 0, '\0')));
                if (f[0] != L'#') continue;
                // as big as a big game's: its size alone says a lot (ScorPrincipal). Nothing is written in it
                const HANDLE h = CreateFileW(c.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                LARGE_INTEGER marime;
                marime.QuadPart = 70ll << 20;
                AERO_CHECK(h != INVALID_HANDLE_VALUE && SetFilePointerEx(h, marime, nullptr, FILE_BEGIN) && SetEndOfFile(h));
                if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            }
            else AERO_CHECK(Gol(c));
        }
        std::vector<Joc> dinDisc, dinDosar;
        StatScanare alDosarului;
        for (int cum = 1; cum <= 3; ++cum) {
            OptiuniScanare o;
            if (cum & 1) o.discuri = {d};
            if (cum & 2) o.dosare = {d + L"\\" + pus};
            const V& vrut = toate[static_cast<std::size_t>(cum) - 1];
            StatScanare st;
            const std::vector<Joc> g = Scaneaza(o, &st);
            if (cum == 1) dinDisc = g;
            if (cum == 2) dinDosar = g, alDosarului = st;
            if (cum == 3) {  // the drive was walked, and then the folder is added: the same list as when both are searched together
                OptiuniScanare doar = o;
                doar.discuri.clear();
                const std::vector<Joc> peRand = DupaScanare(dinDosar, dinDisc, false, alDosarului, doar);
                const bool laFel = peRand.size() == g.size() && ToateIn(peRand, g);
                AERO_CHECK(laFel);
                if (!laFel) std::printf("  %s, the folder added after the drive was walked:\n", ce);
                for (std::size_t i = 0; !laFel && i < peRand.size(); ++i) std::printf("    \"%ls\" %ls\n", peRand[i].nume.c_str(), peRand[i].exe.c_str() + d.size() + 1);
            }
            // stopped at any folder: only rows of the whole list, a place that was read in part is not judged
            for (std::size_t n = 1; oprire && n < st.dosare && cum < 3; ++n) {
                OptiuniScanare q = o;
                q.opresteDupa = n;
                AERO_CHECK(ToateIn(Scaneaza(q), g));
            }
            bool ok = g.size() == vrut.size();
            for (const std::wstring& r : vrut) {
                const std::wstring n = r.substr(0, r.find(L'|')), exe = r.substr(r.find(L'|') + 1);
                ok = ok && std::any_of(g.begin(), g.end(), [&](const Joc& j) {
                    return j.nume == n && j.exe.size() > exe.size() && j.exe.compare(j.exe.size() - exe.size(), exe.size(), exe) == 0;
                });
            }
            AERO_CHECK(ok);
            if (cum == 1) {  // no layout gives one game two rows
                const V duble = Dubluri(g);
                AERO_CHECK(duble.empty());
                for (const std::wstring& x : duble) std::printf("  %s: two rows for one game: %ls\n", ce, x.c_str());
            }
            // "Play" starts each of them, in the folder of its exe
            for (const Joc& j : g) {
                const Pornire p = CePorneste(j, fs::Raspunde);
                AERO_CHECK(p.fisier == j.exe && p.dosar == j.exe.substr(0, j.exe.find_last_of(L'\\')));
            }
            if (ok) continue;
            std::printf("  %s, %s:\n", ce, cum == 1 ? "a drive" : cum == 2 ? "a folder" : "both");
            for (const Joc& j : g) std::printf("    \"%ls\" %ls\n", j.nume.c_str(), j.exe.c_str() + d.size() + 1);
        }
    };
    for (const Asezare& a : tabel) {
        const V cuPlus = Cu(a.randuri, a.inPlus);
        Vezi(a.ce, a.fisiere, a.fisiere[0].substr(0, a.fisiere[0].find(L'\\')), {a.randuri, cuPlus, cuPlus}, true);
    }

    // each of the libraries that other programs use too, alone; and two of them that are close to one another, but are two
    const std::wstring lumini = L"Program Files\\Lumini\\";
    for (const wchar_t* x : {L"bass.dll", L"bass_fx.dll", L"d3dx9_43.dll", L"d3dx10_43.dll", L"d3dx11_43.dll", L"xinput1_3.dll", L"x3daudio1_7.dll", L"openal32.dll", L"sdl.dll", L"sdl2.dll"})
        Vezi("one library", {lumini + L"LM_Support.exe", lumini + x}, L"Program Files", {{}, {L"Lumini|LM_Support.exe"}, {L"Lumini|LM_Support.exe"}}, false);
    for (const auto& [a, b] : std::vector<std::pair<const wchar_t*, const wchar_t*>>{{L"d3dx9_43.dll", L"d3dx10_43.dll"}, {L"d3dx10_43.dll", L"d3dx11_43.dll"}, {L"sdl2.dll", L"openal32.dll"}})
        Vezi("two libraries", {lumini + L"LM_Support.exe", lumini + a, lumini + b}, L"Program Files",
             {{L"Lumini|LM_Support.exe"}, {L"Lumini|LM_Support.exe"}, {L"Lumini|LM_Support.exe"}}, false);

    // A whole PC: 15 games, from Steam, from another store and from none, and 12 programs that look like games. Only the games are found
    const std::wstring g = L"Jocuri\\", s = L"Programe\\Steam\\steamapps\\common\\", pf = L"Program Files\\", pf86 = L"Program Files (x86)\\";
    V pc{g + L"Asediul\\cetatea.exe", g + L"Asediul\\a.forge", g + L"Umbre\\ashadow.exe", g + L"Umbre\\a.forge", g + L"Frontiera Albastra\\fa.exe", g + L"Frontiera Albastra\\bink2w64.dll",
         g + L"Tara Uitata 4\\Tara4.exe", g + L"Tara Uitata 4\\Engine\\Binaries\\ThirdParty\\x.txt", g + L"Tara Uitata 4\\TaraGame\\Binaries\\Win64\\Tara4-Win64-Shipping.exe",
         g + L"Nisipul Rosu\\bin64\\NisipulRosu.exe", g + L"Nisipul Rosu\\bin64\\main.pak", g + L"Plaja 5\\bin\\Plaja5.exe", g + L"Plaja 5\\bin\\main.pak", g + L"Orizont 6\\orizont6.exe",
         g + L"Orizont 6\\steam_api64.dll", g + L"Ecoul O Poveste\\Ecoul.exe", g + L"Ecoul O Poveste\\main.pak", g + L"rachete\\Binaries\\Win64\\Rachete.exe",
         g + L"rachete\\Binaries\\Win64\\bink2w64.dll", g + L"rachete\\Engine\\Config\\x.txt", g + L"Zona 2\\Zona2.exe", g + L"Zona 2\\Engine\\Extras\\x.txt", g + L"Contrabanda\\stele.exe",
         g + L"Contrabanda\\a.forge", L"Programe\\Steam\\steam.exe", s + L"Lovitura Globala\\game\\bin\\win64\\lv2.exe", s + L"Lovitura Globala\\game\\bin\\win64\\steam_api64.dll",
         s + L"Camioane 2\\bin\\win_x64\\camioane2.exe", s + L"Camioane 2\\bin\\win_x64\\steam_api64.dll", s + L"Scafandrii 2\\start_protected_game.exe", s + L"Scafandrii 2\\bin\\scafandrii2.exe",
         s + L"Scafandrii 2\\bin\\steam_api64.dll", s + L"Procesele\\start_protected_game.exe", s + L"Procesele\\Engine\\Binaries\\ThirdParty\\x.txt",
         pf86 + L"Firma\\Dispozitiv\\framework.exe", pf86 + L"Firma\\Dispozitiv\\chrome_100_percent.pak", pf + L"Placa\\Aplicatia\\CEF\\Aplicatia Placii.exe",
         pf + L"Placa\\Aplicatia\\CEF\\resources.pak", pf + L"Hub\\hub.exe", pf + L"Hub\\chrome_200_percent.pak", pf + L"Hub\\resources.pak", pf86 + L"Disc\\Disc Magician\\DiscMagician.exe",
         pf86 + L"Disc\\Disc Magician\\resources.pak", pf + L"Unealta\\unealta.exe", pf + L"Unealta\\Engine\\1.7.3\\x.txt", pf86 + L"Firma\\Lumini\\LM_Support.exe",
         pf86 + L"Firma\\Lumini\\bass.dll", pf86 + L"Firma\\Lumini\\basswasapi.dll", pf + L"Firma\\Lumini x64\\LM_Support.exe", pf + L"Firma\\Lumini x64\\bass.dll",
         pf + L"Casti\\CPL\\6533_x64.exe", pf + L"Casti\\CPL\\D3DX9_43.dll", pf + L"Microsoft X\\x64\\Proxy.exe", pf + L"Microsoft X\\x64\\XInput1_1.dll",
         pf + L"Microsoft X\\x64\\XInput1_2.dll", pf + L"Microsoft X\\x64\\XInput1_3.dll"};
    for (const std::wstring& v : {std::wstring(L"UE_4.27"), std::wstring(L"UE_5.8"), std::wstring(L"UE_5.9")})
        for (const wchar_t* f : {L"\\.egstore\\x.manifest", L"\\Engine\\Source\\x.txt", L"\\Engine\\Extras\\x.txt", L"\\Engine\\Binaries\\Win64\\steam_api64.dll",
                                 L"\\Engine\\Binaries\\Win64\\UE4Game-Win64-Shipping.exe", L"\\Engine\\Binaries\\Win64\\UnrealGame-Win64-Shipping.exe"})
            pc.push_back(g + v + f);
    const V dinJocuri{L"Asediul|cetatea.exe", L"Umbre|ashadow.exe", L"Frontiera Albastra|fa.exe", L"Tara Uitata 4|Tara4.exe", L"Nisipul Rosu|NisipulRosu.exe", L"Plaja 5|Plaja5.exe",
                      L"Orizont 6|orizont6.exe", L"Ecoul O Poveste|Ecoul.exe", L"rachete|Rachete.exe", L"Zona 2|Zona2.exe", L"Contrabanda|stele.exe"};
    const V toateCele15 = Cu(dinJocuri, {L"Lovitura Globala|lv2.exe", L"Camioane 2|camioane2.exe", L"Scafandrii 2|scafandrii2.exe", L"Procesele|start_protected_game.exe"});
    AERO_CHECK(toateCele15.size() == 15);
    Vezi("a whole PC", pc, L"Jocuri", {toateCele15, dinJocuri, toateCele15}, true);

    // More of them, each walk with its own rows, which are what the list has today. `stiut`: "" = these are the rows it should have, "known" = known not to be all
    // right yet. A row that gets better is changed here; one that gets worse is a bug
    struct Alta {
        const char* stiut;
        bool oprire;  // false = known: stopped on the way, it shows a row that the whole list has not
        const char* ce;
        std::wstring pus;                  // the folder somebody would add
        V fisiere, disc, dosar, amandoua;  // `amandoua` empty = as `dosar`
    };
    const std::vector<Alta> altele{
#include "Asezari.inc"
    };
    for (const Alta& a : altele) Vezi(a.ce, a.fisiere, a.pus, {a.disc, a.dosar, a.amandoua.empty() ? a.dosar : a.amandoua}, a.oprire);

    // what "Play" gives to Windows: an exe in its own folder, whatever the game's folder is, also right on a drive; in the one above it only when fsgame.ltx is there and
    // not beside the exe, and never higher; a shortcut as it is, in no folder of ours
    struct Caz {
        const char* ce;
        Sursa sursa;
        std::wstring exe;
        V ltx;  // the folders with fsgame.ltx in them
        std::wstring dosar;
    };
    const std::wstring q = L"E:\\Games\\Old Quest", lnk = L"C:\\Users\\Somebody\\Desktop\\Games\\Quest.lnk";
    for (const Caz& c : std::vector<Caz>{
             {"an exe deep in the game's folder", Sursa::Disc, q + L"\\bin\\x64\\quest.exe", {}, q + L"\\bin\\x64"},
             {"fsgame.ltx above the exe", Sursa::Disc, q + L"\\bin\\quest.exe", {q}, q},
             {"the same, the exe's folder called in another way", Sursa::Dosar, q + L"\\bin_x64\\quest.exe", {q}, q},
             {"fsgame.ltx beside the exe and above it", Sursa::Disc, q + L"\\bin\\quest.exe", {q, q + L"\\bin"}, q + L"\\bin"},
             {"fsgame.ltx nowhere", Sursa::Disc, q + L"\\bin\\quest.exe", {}, q + L"\\bin"},
             {"fsgame.ltx two folders above", Sursa::Disc, q + L"\\bin\\x64\\quest.exe", {q}, q + L"\\bin\\x64"},
             {"right on a drive", Sursa::Dosar, L"E:\\quest.exe", {}, L"E:\\"},
             {"one folder below a drive, fsgame.ltx right on it", Sursa::Dosar, L"E:\\bin\\quest.exe", {L"E:"}, L"E:\\"},
             {"an exe of Desktop\\Games", Sursa::Desktop, L"C:\\Users\\Somebody\\Desktop\\Games\\Zebu\\Zebu.exe", {}, L"C:\\Users\\Somebody\\Desktop\\Games\\Zebu"},
             {"a shortcut", Sursa::Scurtatura, q + L"\\bin\\quest.exe", {q}, L""}}) {
        Joc j;
        j.sursa = c.sursa;
        j.exe = c.exe;
        j.dosar = L"E:\\Games";
        if (c.sursa == Sursa::Scurtatura) j.gasitPrin = lnk;
        const DWORD inainte = GetThreadErrorMode();
        DWORD mod = SEM_FAILCRITICALERRORS;  // a drive with no disc in it must answer without a window about it
        const auto Exista = [&](const std::wstring& f) {
            mod &= GetThreadErrorMode();
            return std::any_of(c.ltx.begin(), c.ltx.end(), [&](const std::wstring& d) { return d + L"\\fsgame.ltx" == f; });
        };
        Pornire p;
        const HWND fereastra = GetDesktopWindow();  // never used: only given back
        const SHELLEXECUTEINFOW si = DePornit(j, fereastra, Exista, p);
        AERO_CHECK(si.cbSize == sizeof si && si.hwnd == fereastra && si.lpVerb && std::wstring(si.lpVerb) == L"open" && si.nShow == SW_SHOWNORMAL &&
                   si.fMask == (SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI) && !si.lpParameters && mod == SEM_FAILCRITICALERRORS && GetThreadErrorMode() == inainte);
        const bool ok = si.lpFile && (c.sursa == Sursa::Scurtatura ? lnk : c.exe) == si.lpFile && (c.dosar.empty() ? si.lpDirectory == nullptr : si.lpDirectory && c.dosar == si.lpDirectory);
        AERO_CHECK(ok);
        if (!ok) std::printf("  %s: \"%ls\" in \"%ls\"\n", c.ce, si.lpFile ? si.lpFile : L"", si.lpDirectory ? si.lpDirectory : L"(none)");
    }
    // the same for a game found on the disk, with the disk itself asked
    const std::wstring xray = rad + L"\\xray\\Old Quest";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", xray + L"\\bin\\oldquest.exe") && Gol(xray + L"\\bin\\main.pak") && Gol(xray + L"\\fsgame.ltx"));
    OptiuniScanare o;
    o.dosare = {rad + L"\\xray"};
    const std::vector<Joc> unul = Scaneaza(o);
    AERO_CHECK(unul.size() == 1 && CePorneste(unul[0], fs::Raspunde).fisier == xray + L"\\bin\\oldquest.exe" && CePorneste(unul[0], fs::Raspunde).dosar == xray);
}

// What Steam writes about its games: the texts, then folders with them on a drive. The names are invented
void TestSteam(const std::wstring& rad) {
    using namespace magazine;
    const auto Manifest = [](const std::string& nume, const std::string& dosar) {
        return "\"AppState\"\n{\n\t\"appid\"\t\t\"1\"\n\t\"name\"\t\t\"" + nume + "\"\n\t\"StateFlags\"\t\t\"4\"\n\t\"installdir\"\t\t\"" + dosar +
               "\"\n\t\"InstalledDepots\"\n\t{\n\t\t\"11\"\n\t\t{\n\t\t\t\"manifest\"\t\t\"5\"\n\t\t}\n\t}\n}";
    };
    JocSteam j;
    const std::string acf = Manifest("Star Drift 2", "Star Drift Global");
    AERO_CHECK(JocDinManifest(acf, j) && j.nume == L"Star Drift 2" && j.dosar == L"Star Drift Global");
    AERO_CHECK(JocDinManifest("\xEF\xBB\xBF// a comment\r\n" + acf + "\r\n", j) && JocDinManifest("AppState { NAME Drift [$WIN32] InstallDir Drift }", j) && j.nume == L"Drift");
    AERO_CHECK(JocDinManifest(Manifest("\\\"Quote\\\" \xC8\x99i \xE2\x84\xA2", "A\\\\B"), j) && j.nume == L"\"Quote\" \x0219i \x2122" && j.dosar == L"A\\B");
    std::size_t bune = 0;  // cut anywhere it is damaged, and nothing of it is used
    for (std::size_t n = 0; n < acf.size(); ++n) bune += JocDinManifest(acf.substr(0, n), j);
    AERO_CHECK(bune == 0);
    for (const std::string& t : {acf + "}", std::string("{}"), std::string("\"AppState\" \"x\""), std::string("\"AppState\" { \"name\" \"x\" }"), acf + std::string(kMaxFisier, ' '),
                                 Manifest("x", std::string("a\0b", 3))})
        AERO_CHECK(!JocDinManifest(t, j));
    std::string adanc;
    for (int i = 0; i < 40; ++i) adanc += "a {";
    AERO_CHECK(!JocDinManifest(adanc + std::string(40, '}'), j) && !JocDinManifest(std::string(200000, 'a'), j));
    for (const char* rau : {"", " ", "a\\nb", "a\x7F", "\xE2\x80\xAE" "exe.game", "\xFF"}) AERO_CHECK(!JocDinManifest(Manifest(rau, "x"), j));
    AERO_CHECK(!JocDinManifest(Manifest(std::string(201, 'n'), "x"), j) && JocDinManifest(Manifest(std::string(200, 'n'), "x"), j));
    for (const char* rau : {"", ".", "..", "..\\\\x", "a\\\\..\\\\b", "a/../b", "C:\\\\x", "C:x", "\\\\\\\\server\\\\x", "\\\\x", "x\\\\", "x.", "x ", "x:y", "x*", "nul\\nx"})
        AERO_CHECK(!JocDinManifest(Manifest("x", rau), j));
    using V = std::vector<std::wstring>;
    AERO_CHECK(BiblioteciSteam("\"libraryfolders\"{\"contentstatsid\" \"7\" \"0\"{\"path\" \"C:\\\\Steam\" \"apps\"{\"1\" \"2\"}} \"1\"{\"path\" \"d:/Lib/\"} \"2\"{\"label\" \"\"}}") == (V{L"C:\\Steam", L"d:\\Lib"}));
    AERO_CHECK(BiblioteciSteam("\"LibraryFolders\"{\"TimeNextStatsReport\" \"1\" \"1\" \"E:\\\\Games\" \"2\" \"\\\\\\\\server\\\\x\" \"3\" \"E:\\\\..\\\\x\" \"4\" \"x\"}") == V{L"E:\\Games"});
    AERO_CHECK(BiblioteciSteam("\"libraryfolders\"{\"0\"{\"path\" \"C:\\\\Steam\"}").empty() && CaleLocala(L"c:/program files (x86)/steam") == L"c:\\program files (x86)\\steam" && CaleLocala(L"D:\\") == L"D:\\");

    struct F {
        std::wstring cale;
        std::string text;
    };
    struct Caz {
        const char* ce;
        std::vector<F> fisiere;
        std::wstring pus;  // the folder the person adds
        V disc, dosar;     // the rows: when it is walked as a drive, and when `pus` is added
        std::wstring steam = L"", scos = L"";
    };
    const std::wstring c = L"Lib\\steamapps\\common\\", a = L"Lib\\steamapps\\appmanifest_";
    const auto Lista = [](const V& unde) {
        std::string s = "\"libraryfolders\"\n{\n";
        for (std::size_t i = 0; i < unde.size(); ++i) {
            std::string p;
            for (const char x : json::Utf8(unde[i])) p += x == '\\' ? "\\\\" : std::string(1, x);
            s += "\t\"" + std::to_string(i) + "\"\n\t{\n\t\t\"path\"\t\t\"" + p + "\"\n\t}\n";
        }
        return s + "}\n";
    };
    const std::wstring adanca = L"1\\2\\3\\4\\5\\6\\7\\Lib";
    int nr = 0;
    const auto Disc = [&](int n) { return rad + L"\\steam\\" + std::to_wstring(n); };
    const std::wstring alta = rad + L"\\steam\\another drive\\Lib";  // its games are not looked for: that drive is not one of those that are walked
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", alta + L"\\steamapps\\common\\Far\\far.exe") && Gol(alta + L"\\steamapps\\common\\Far\\main.pak"));
    const std::vector<Caz> cazuri{
        {"Steam has another name than the folder", {{c + L"Star Drift Global\\game\\bin\\win64\\sd2.exe"}, {c + L"Star Drift Global\\game\\bin\\win64\\steam_api64.dll"}, {a + L"1.acf", acf}}, L"Lib",
         {L"Star Drift 2|sd2.exe"}, {L"Star Drift 2|sd2.exe"}},
        {"a game without signs of one", {{c + L"Old Tale\\start.exe"}, {c + L"Other\\start.exe"}, {a + L"1.acf", Manifest("Old Tale: The Return", "old tale")}}, L"Lib\\steamapps\\common\\Old Tale",
         {L"Old Tale: The Return|start.exe"}, {L"Old Tale: The Return|start.exe"}},
        {"a damaged file, one that is not about a folder of its own, one of another game",
         {{c + L"Alfa\\alfa.exe"}, {c + L"Alfa\\main.pak"}, {L"Jocuri\\Beta\\beta.exe"}, {L"Jocuri\\Beta\\main.pak"}, {a + L"1.acf", acf.substr(0, 60)}, {a + L"2.acf", Manifest("Gama", "..\\\\..\\\\..\\\\Jocuri\\\\Beta")},
          {a + L"3.acf", Manifest("Delta", "Delta")}, {L"Lib\\steamapps\\downloading\\3\\delta.exe"}, {L"Lib\\steamapps\\downloading\\3\\main.pak"}}, L"Lib", {L"Alfa|alfa.exe", L"Beta|beta.exe"}, {L"Alfa|alfa.exe"}},
        {"two games in one folder, one called as it", {{c + L"Half Moon 2\\hm2.exe"}, {c + L"Half Moon 2\\main.pak"}, {a + L"1.acf", Manifest("Half Moon 2: Episode One", "Half Moon 2")},
          {a + L"2.acf", Manifest("Half-Moon 2", "Half Moon 2")}}, L"Lib", {L"Half-Moon 2|hm2.exe"}, {L"Half-Moon 2|hm2.exe"}},
        {"two games in one folder, none called as it", {{c + L"Moon\\m.exe"}, {c + L"Moon\\main.pak"}, {a + L"1.acf", Manifest("One", "Moon")}, {a + L"2.acf", Manifest("Two", "Moon")}}, L"Lib",
         {L"Moon|m.exe"}, {L"Moon|m.exe"}},
        {"a game in a folder that is skipped anywhere else", {{c + L"Support\\hero.exe"}, {c + L"Support\\main.pak"}, {a + L"1.acf", Manifest("Tech Support Hero", "Support")}}, L"Lib",
         {L"Tech Support Hero|hero.exe"}, {L"Tech Support Hero|hero.exe"}},
        {"a launcher with Chromium above the only game", {{L"Lib\\launcher.exe"}, {L"Lib\\resources.pak"}, {c + L"Star Drift Global\\sd2.exe"}, {c + L"Star Drift Global\\main.pak"}, {a + L"1.acf", acf}},
         L"Lib", {L"Star Drift 2|sd2.exe"}, {L"Star Drift 2|sd2.exe"}},
        // (the number of this one is in its list, Disc(8))
        {"a library deeper than the walk goes, one in the list twice, one on another drive",
         {{L"Steam\\steam.exe"}, {L"Steam\\config\\libraryfolders.vdf", Lista({Disc(8) + L"\\Steam", Disc(8) + L"\\" + adanca, Disc(8) + L"\\" + adanca, alta})}, {adanca + L"\\steamapps\\common\\Star Drift Global\\sd2.exe"},
          {adanca + L"\\steamapps\\common\\Star Drift Global\\main.pak"}, {adanca + L"\\steamapps\\appmanifest_1.acf", acf}, {L"Steam\\steamapps\\common\\Alfa\\alfa.exe"},
          {L"Steam\\steamapps\\common\\Alfa\\main.pak"}}, L"Steam", {L"Alfa|alfa.exe", L"Star Drift 2|sd2.exe"}, {L"Alfa|alfa.exe"}},
        {"Steam itself deeper than the walk goes: Windows says where it is", {{adanca + L"\\steam.exe"}, {adanca + L"\\steamapps\\common\\Star Drift Global\\sd2.exe"},
          {adanca + L"\\steamapps\\common\\Star Drift Global\\main.pak"}, {adanca + L"\\steamapps\\appmanifest_1.acf", acf}}, L"1\\2", {L"Star Drift 2|sd2.exe"}, {}, adanca},
        {"the same, removed from the library", {{adanca + L"\\steam.exe"}, {adanca + L"\\steamapps\\common\\Star Drift Global\\sd2.exe"}, {adanca + L"\\steamapps\\common\\Star Drift Global\\main.pak"},
          {adanca + L"\\steamapps\\appmanifest_1.acf", acf}}, L"1\\2", {}, {}, adanca, L"1\\2\\3"},
        {"a program called as the game, without signs of one, and another with some below it: the first is started",
         {{c + L"Star Drift Global\\stardrift2.exe"}, {c + L"Star Drift Global\\tour\\view.exe"}, {c + L"Star Drift Global\\tour\\bass.dll"}, {a + L"1.acf", acf}}, L"Lib",
         {L"Star Drift 2|stardrift2.exe"}, {L"Star Drift 2|stardrift2.exe"}},
        {"a program that only has the game's name in its own, above the game", {{c + L"Star Drift Global\\Star Drift 2 Trainer.exe"}, {c + L"Star Drift Global\\main\\sd2.exe"},
          {c + L"Star Drift Global\\main\\bass.dll"}, {a + L"1.acf", acf}}, L"Lib", {L"Star Drift 2|sd2.exe"}, {L"Star Drift 2|sd2.exe"}},
        {"a game in a folder called \"Retail\"", {{c + L"Retail\\q.exe"}, {c + L"Retail\\main.pak"}, {a + L"1.acf", Manifest("Retail Tycoon", "Retail")}}, L"Lib", {L"Retail Tycoon|q.exe"},
         {L"Retail Tycoon|q.exe"}},
        {"a folder that more games share, one of them installed: what is started is the game the folder is called as", {{c + L"Half-Life\\hl.exe"}, {c + L"Half-Life\\steam_api.dll"},
          {a + L"1.acf", Manifest("Night-Raid", "Half-Life")}}, L"Lib", {L"Half-Life|hl.exe"}, {L"Half-Life|hl.exe"}},
        {"two games below one folder of Steam's, neither of them the folder itself: each keeps its name",
         {{c + L"Star Drift Global\\Unu\\Unu.exe"}, {c + L"Star Drift Global\\Unu\\main.pak"}, {c + L"Star Drift Global\\Doi\\Doi.exe"}, {c + L"Star Drift Global\\Doi\\main.pak"}, {a + L"1.acf", acf}}, L"Lib",
         {L"Doi|Doi.exe", L"Unu|Unu.exe"}, {L"Doi|Doi.exe", L"Unu|Unu.exe"}},
    };
    for (const Caz& x : cazuri) {
        const std::wstring d = Disc(++nr);
        std::string e;
        for (const F& f : x.fisiere) {
            const std::wstring f2 = d + L"\\" + f.cale;
            if (f2.compare(f2.size() - 4, 4, L".exe") == 0) AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", f2));
            else if (f.text.empty()) AERO_CHECK(Gol(f2));
            else AERO_CHECK(fs::CreeazaDosare(f2.substr(0, f2.find_last_of(L'\\')), &e) && fs::ScrieFisier(f2, f.text.data(), f.text.size(), &e));
        }
        for (const bool disc : {true, false}) {
            OptiuniScanare o;
            if (disc) o.discuri = {d};
            else o.dosare = {d + L"\\" + x.pus};
            if (!x.steam.empty()) o.steam = d + L"/" + x.steam;
            if (!x.scos.empty()) o.excluse = {d + L"\\" + x.scos};
            StatScanare st;
            const std::vector<Joc> g = Scaneaza(o, &st);
            V am;
            for (const Joc& k : g) am.push_back(k.nume + L"|" + k.exe.substr(k.exe.find_last_of(L'\\') + 1));
            AERO_CHECK(am == (disc ? x.disc : x.dosar));
            if (am != (disc ? x.disc : x.dosar)) {
                std::printf("  Steam, %s, %s:\n", x.ce, disc ? "a drive" : "a folder");
                for (const std::wstring& r : am) std::printf("    %ls\n", r.c_str());
            }
            for (std::size_t n = 1; n < st.dosare; ++n) {
                OptiuniScanare q = o;
                q.opresteDupa = n;
                AERO_CHECK(ToateIn(Scaneaza(q), g));
            }
        }
    }
}

// GOG's file beside each of its games: the text, then folders on a drive, and what "Play" gives to Windows. The names are invented
void TestGog(const std::wstring& rad) {
    using namespace magazine;
    const auto Info = [](const std::string& nume, const std::string& taskuri, const std::string& id = "1", const std::string& al = "1") {
        return "{\"gameId\":\"" + id + "\",\"rootGameId\":\"" + al + "\",\"name\":\"" + nume + "\",\"playTasks\":[" + taskuri + "],\"version\":1}";
    };
    const std::string dosbox = R"({"category":"game","isPrimary":true,"type":"FileTask","name":"x","path":"DOSBOX\\DOSBox.exe","arguments":"-conf \"..\\quest.conf\" -c exit","workingDir":"DOSBOX"})",
                      adresa = R"({"category":"document","type":"URLTask","link":"http://example.com/","isPrimary":true})", manual = R"({"category":"document","type":"FileTask","path":"manual.exe"})",
                      joc = R"({"category":"game","type":"FileTask","path":"bin/quest.exe"})";
    JocMagazin j;
    AERO_CHECK(JocDinGog(Info("Old Quest", adresa + "," + manual + "," + joc + "," + dosbox), j) && j.nume == L"Old Quest" && j.exe == L"DOSBOX\\DOSBox.exe" &&
               j.argumente == L"-conf \"..\\quest.conf\" -c exit" && j.pornire == L"DOSBOX" && !j.extensie);
    AERO_CHECK(JocDinGog(Info("Old Quest", manual + "," + joc), j) && j.exe == L"bin\\quest.exe" && j.argumente.empty() && j.pornire.empty());
    for (const auto& [scris, inseamna] : std::vector<std::pair<std::string, std::wstring>>{{"DOSBOX\\\\", L"DOSBOX"}, {".\\\\DOSBOX", L"DOSBOX"}, {"./DOSBOX/", L"DOSBOX"}, {".", L"."}, {"./", L"."}, {"", L""}})
        AERO_CHECK(JocDinGog(Info("x", R"({"type":"FileTask","isPrimary":true,"path":".\\DOSBOX\\x.exe","workingDir":")" + scris + "\"}"), j) && j.exe == L"DOSBOX\\x.exe" && j.pornire == inseamna);
    AERO_CHECK(JocDinGog(Info("Old Quest", adresa), j) && j.exe.empty() && JocDinGog(R"({"name":"Old Quest"})", j) && j.exe.empty() && !j.extensie);
    AERO_CHECK(JocDinGog(Info("Map Pack", dosbox, "2", "1"), j) && j.extensie && JocDinGog(Info("x", "", "1", ""), j) && !j.extensie);
    for (const std::string& t : {std::string(), std::string("[]"), std::string("{\"name\":1}"), Info("a\\nb", dosbox), Info("", dosbox), Info("x", dosbox) + "x", Info("x", dosbox) + std::string(kMaxFisier, ' ')})
        AERO_CHECK(!JocDinGog(t, j));
    // one part of it that is not usable: the name is still good, and nothing is started by this file
    for (const char* rau : {R"("path":"..\\x.exe")", R"("path":"C:\\Windows\\x.exe")", R"("path":"\\\\server\\x.exe")", R"("path":"x.bat")", R"("path":"x.exe","workingDir":"..")", R"("path":"x.exe","workingDir":"C:\\")",
                            R"("path":"x.exe","arguments":"a\nb")", R"("path":"")", R"("arguments":"x")"})
        AERO_CHECK(JocDinGog(Info("x", std::string("{\"type\":\"FileTask\",\"isPrimary\":true,") + rau + "}"), j) && j.nume == L"x" && j.exe.empty() && j.argumente.empty() && j.pornire.empty());
    AERO_CHECK(JocDinGog(Info("x", R"({"type":"FileTask","isPrimary":true,"path":"x.exe","arguments":")" + std::string(1001, 'a') + "\"}"), j) && j.exe.empty());

    using V = std::vector<std::wstring>;
    struct Caz {
        const char* ce;
        std::vector<std::pair<std::wstring, std::string>> fisiere;  // the text: "" = an empty file; "dos" = a program for DOS
        std::wstring pus;
        V disc, dosar;  // "name|exe|its arguments|the folder it is started in, below the game's"
    };
    const std::wstring q = L"GOG Games\\Old Quest\\", box = L"|DOSBox.exe|-conf \"..\\quest.conf\" -c exit|DOSBOX";
    const std::string info = Info("Old Quest: Gold", dosbox);
    const std::vector<std::pair<std::wstring, std::string>> vechi{{q + L"DOSBOX\\DOSBox.exe", ""}, {q + L"DOSBOX\\SDL.dll", ""}, {q + L"DOSBOX\\SDL_net.dll", ""}, {q + L"QUEST.EXE", "dos"},
                                                                  {q + L"INSTALL\\QSETUP2.EXE", "dos"}, {q + L"Quest Launcher.exe", ""}, {q + L"MAPS\\MAPS.EXE", "dos"}, {q + L"MAPS\\MAPS.WAD", ""},
                                                                  {q + L"goggame-1.info", info}};
    const auto Cu = [](std::vector<std::pair<std::wstring, std::string>> a, const std::vector<std::pair<std::wstring, std::string>>& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    const V unul{L"Old Quest: Gold" + box};
    BOOL wow = FALSE;
    const std::wstring aluiQuest = sizeof(void*) == 8 || (IsWow64Process(GetCurrentProcess(), &wow) && wow) ? L"questw.exe" : L"QUEST.EXE";
    const std::vector<Caz> cazuri{
        {"a game for DOS: one row, with what its DOSBox needs", vechi, L"GOG Games\\Old Quest", unul, unul},
        {"with an extension", Cu(vechi, {{q + L"goggame-2.info", Info("Old Quest: Maps", dosbox, "2", "1")}}), L"GOG Games", unul, unul},
        {"two games unpacked in one folder: the file is not believed",
         {{L"GOG Games\\A\\a.exe", ""}, {L"GOG Games\\A\\main.pak", ""}, {L"GOG Games\\A\\goggame-1.info", Info("One", R"({"type":"FileTask","isPrimary":true,"path":"a.exe"})")},
          {L"GOG Games\\A\\goggame-3.info", Info("Three", R"({"type":"FileTask","isPrimary":true,"path":"a.exe"})", "3", "3")}}, L"GOG Games", {L"A|a.exe||"}, {L"A|a.exe||"}},
        {"the editor beside the program it says is no other game",
         {{L"GOG Games\\S\\Content\\System\\aed.exe", ""}, {L"GOG Games\\S\\Content\\System\\squad.exe", ""}, {L"GOG Games\\S\\Content\\System\\binkw32.dll", ""},
          {L"GOG Games\\S\\goggame-1.info", Info("Squad", R"({"type":"FileTask","isPrimary":true,"path":"Content\\System\\squad.exe"})")}}, L"GOG Games", {L"Squad|squad.exe||"}, {L"Squad|squad.exe||"}},
        {"it says that the uninstaller starts the game",
         {{L"GOG Games\\B\\b.exe", ""}, {L"GOG Games\\B\\main.pak", ""}, {L"GOG Games\\B\\unins000.exe", ""}, {L"GOG Games\\B\\goggame-1.info", Info("Bee", R"({"type":"FileTask","isPrimary":true,"path":"unins000.exe"})")}},
         L"GOG Games", {L"Bee|b.exe||"}, {L"Bee|b.exe||"}},
        {"the exe it says is not there: only the name is taken", {{L"GOG Games\\B\\b.exe", ""}, {L"GOG Games\\B\\goggame-1.info", Info("Bee", dosbox)}}, L"GOG Games", {L"Bee|b.exe||"}, {L"Bee|b.exe||"}},
        {"a file left from a game that is gone gives no name to the only one below it",
         {{L"Jocuri\\Alfa\\Alfa.exe", ""}, {L"Jocuri\\Alfa\\main.pak", ""}, {L"Jocuri\\goggame-1.info", info}}, L"Jocuri", {L"Alfa|Alfa.exe||"}, {L"Alfa|Alfa.exe||"}},
        {"the folder to start in is not there: the exe's own", {{L"GOG Games\\C\\bin\\quest.exe", ""},
          {L"GOG Games\\C\\goggame-1.info", Info("Sea", R"({"type":"FileTask","isPrimary":true,"path":"bin\\quest.exe","workingDir":"data"})")}}, L"GOG Games", {L"Sea|quest.exe||"}, {L"Sea|quest.exe||"}},
        {"the folder to start in is another than the exe's", {{L"GOG Games\\C\\bin\\quest.exe", ""}, {L"GOG Games\\C\\data\\a.txt", ""},
          {L"GOG Games\\C\\goggame-1.info", Info("Sea", R"({"type":"FileTask","isPrimary":true,"path":"bin\\quest.exe","workingDir":"data"})")}}, L"GOG Games", {L"Sea|quest.exe||data"}, {L"Sea|quest.exe||data"}},
        {"it is started in the game's own folder", {{L"GOG Games\\C\\bin\\quest.exe", ""},
          {L"GOG Games\\C\\goggame-1.info", Info("Sea", R"({"type":"FileTask","isPrimary":true,"path":"bin\\quest.exe","workingDir":"."})")}}, L"GOG Games", {L"Sea|quest.exe||."}, {L"Sea|quest.exe||."}},
        {"a game unpacked right among the others takes neither a DOS game nor a tool that have folders of their own",
         {{L"Jocuri\\quest.exe", ""}, {L"Jocuri\\goggame-1.info", Info("Old Quest", R"({"type":"FileTask","isPrimary":true,"path":"quest.exe"})")}, {L"Jocuri\\Doba\\DOBA.EXE", "dos"},
          {L"Jocuri\\Doba\\DOBA.WAD", ""}, {L"Jocuri\\Map Editor\\editor.exe", ""}, {L"Jocuri\\Map Editor\\d3dx9_43.dll", ""}}, L"Jocuri",
         {L"Doba|DOBA.EXE||", L"Map Editor|editor.exe||", L"Old Quest|quest.exe||"}, {L"Doba|DOBA.EXE||", L"Map Editor|editor.exe||", L"Old Quest|quest.exe||"}},
        {"the same, right among the downloads; and nothing there is this game's own, \"Windows.old\" either",
         {{L"Downloads\\quest.exe", ""}, {L"Downloads\\goggame-1.info", Info("Old Quest", R"({"type":"FileTask","isPrimary":true,"path":"quest.exe"})")}, {L"Downloads\\Doba\\DOBA.EXE", "dos"},
          {L"Downloads\\Doba\\DOBA.WAD", ""}, {L"Downloads\\Map Editor\\editor.exe", ""}, {L"Downloads\\Map Editor\\d3dx9_43.dll", ""}, {L"Downloads\\Windows.old\\Alfa\\Alfa.exe", ""}, {L"Downloads\\Windows.old\\Alfa\\main.pak", ""}}, L"Altundeva",
         {L"Doba|DOBA.EXE||", L"Map Editor|editor.exe||", L"Old Quest|quest.exe||"}, {}},
        // a Windows of 64 bits starts no DOS program: the game's other one is the row's
        {"a DOS program, and beside it the same game's for Windows", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\questw.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|" + aluiQuest + L"||"}, {L"Quest|" + aluiQuest + L"||"}},
        {"the same, with something before its name, and a tool there too", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\glquest.exe", ""}, {L"Jocuri\\Quest\\mapview.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri",
         {L"Quest|" + (aluiQuest == L"questw.exe" ? std::wstring(L"glquest.exe") : aluiQuest) + L"||"}, {L"Quest|" + (aluiQuest == L"questw.exe" ? std::wstring(L"glquest.exe") : aluiQuest) + L"||"}},
        {"the DOS program is not called as the folder: the names say nothing, and what starts is the row's",
         {{L"Jocuri\\Half Moon 2\\START.EXE", "dos"}, {L"Jocuri\\Half Moon 2\\hm2w.exe", ""}, {L"Jocuri\\Half Moon 2\\main.pak", ""}}, L"Jocuri", {L"Half Moon 2|hm2w.exe||"}, {L"Half Moon 2|hm2w.exe||"}},
        // ... but a tool that starts there is not the game for that, nor is what other programs run in
        {"a DOS program, and beside it only its editor and its trainer for Windows",
         {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\editor.exe", ""}, {L"Jocuri\\Quest\\trainer.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"a DOS program, and a DOSBox in its folder", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\DOSBox.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        // ... whatever they are called: no list has all of their names
        {"a DOS program, and a DOSBox under another name", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\dosbox-x.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"a DOS program, and a tool that nobody has heard of", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\mapview.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"the same one folder below", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\Tools\\mapview.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"a DOS program, and its editor, called as the game and a little more", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\quested.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"the same game's for Windows, called as the folder, whose name goes on as an editor's would", {{L"Jocuri\\Hunted\\HUNT.EXE", "dos"}, {L"Jocuri\\Hunted\\win\\huntedw.exe", ""}, {L"Jocuri\\Hunted\\main.pak", ""}}, L"Jocuri",
         {L"Hunted|" + std::wstring(aluiQuest == L"questw.exe" ? L"huntedw.exe" : L"HUNT.EXE") + L"||"}, {L"Hunted|" + std::wstring(aluiQuest == L"questw.exe" ? L"huntedw.exe" : L"HUNT.EXE") + L"||"}},
        {"the same, an edition of it", {{L"Jocuri\\Quest\\QUEST.EXE", "dos"}, {L"Jocuri\\Quest\\questedition.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri",
         {L"Quest|" + (aluiQuest == L"questw.exe" ? std::wstring(L"questedition.exe") : aluiQuest) + L"||"}, {L"Quest|" + (aluiQuest == L"questw.exe" ? std::wstring(L"questedition.exe") : aluiQuest) + L"||"}},
        // the DOS program's name only begins as the folder's: eight letters were all it could have
        {"a DOS program with a short name, and a tool", {{L"Jocuri\\Winter Saga 3D\\WINTER3D.EXE", "dos"}, {L"Jocuri\\Winter Saga 3D\\mapview.exe", ""}, {L"Jocuri\\Winter Saga 3D\\main.pak", ""}}, L"Jocuri", {L"Winter Saga 3D|WINTER3D.EXE||"},
         {L"Winter Saga 3D|WINTER3D.EXE||"}},
        {"a game for Windows whose program has a name of its own, and beside it an editor for DOS that is called as the game", {{L"Jocuri\\Quest\\main.exe", ""}, {L"Jocuri\\Quest\\QUESTED.EXE", "dos"}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri",
         {L"Quest|" + std::wstring(aluiQuest == L"questw.exe" ? L"main.exe" : L"QUESTED.EXE") + L"||"}, {L"Quest|" + std::wstring(aluiQuest == L"questw.exe" ? L"main.exe" : L"QUESTED.EXE") + L"||"}},
        {"a DOS program with a short name, and what people play it with on Windows", {{L"Jocuri\\Winter Saga 3D\\WINTER3D.EXE", "dos"}, {L"Jocuri\\Winter Saga 3D\\ewinter32.exe", ""}, {L"Jocuri\\Winter Saga 3D\\main.pak", ""}}, L"Jocuri",
         {L"Winter Saga 3D|" + std::wstring(aluiQuest == L"questw.exe" ? L"ewinter32.exe" : L"WINTER3D.EXE") + L"||"}, {L"Winter Saga 3D|" + std::wstring(aluiQuest == L"questw.exe" ? L"ewinter32.exe" : L"WINTER3D.EXE") + L"||"}},
        {"a name of two signs, and a tool", {{L"Jocuri\\Q2\\Q2.EXE", "dos"}, {L"Jocuri\\Q2\\mapview.exe", ""}, {L"Jocuri\\Q2\\main.pak", ""}}, L"Jocuri", {L"Q2|Q2.EXE||"}, {L"Q2|Q2.EXE||"}},
        {"a program for Windows of 16 bits, and a tool", {{L"Jocuri\\Quest\\QUEST.EXE", "win16"}, {L"Jocuri\\Quest\\mapview.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|QUEST.EXE||"}, {L"Quest|QUEST.EXE||"}},
        {"a program for ARM64, and a tool", {{L"Jocuri\\Quest\\quest.exe", "arm64"}, {L"Jocuri\\Quest\\mapview.exe", ""}, {L"Jocuri\\Quest\\main.pak", ""}}, L"Jocuri", {L"Quest|quest.exe||"}, {L"Quest|quest.exe||"}},
        // the names say nothing: any other program will do, but not one that only writes to a black window
        {"a DOS program with a name of its own, and a tool for the command prompt", {{L"Jocuri\\Half Moon 2\\HM2.EXE", "dos"}, {L"Jocuri\\Half Moon 2\\oggdec.exe", "console"}, {L"Jocuri\\Half Moon 2\\main.pak", ""}}, L"Jocuri",
         {L"Half Moon 2|HM2.EXE||"}, {L"Half Moon 2|HM2.EXE||"}},
        {"a DOS program, and the same game's for Windows, both with the folder's name cut short", {{L"Jocuri\\Winter Saga 3D\\WINTER.EXE", "dos"}, {L"Jocuri\\Winter Saga 3D\\wint95.exe", ""}, {L"Jocuri\\Winter Saga 3D\\main.pak", ""}}, L"Jocuri",
         {L"Winter Saga 3D|" + std::wstring(aluiQuest == L"questw.exe" ? L"wint95.exe" : L"WINTER.EXE") + L"||"}, {L"Winter Saga 3D|" + std::wstring(aluiQuest == L"questw.exe" ? L"wint95.exe" : L"WINTER.EXE") + L"||"}},
        {"the same, and both have a name that the folder's does not begin with", {{L"Jocuri\\Old Winter 2\\WINTER2.EXE", "dos"}, {L"Jocuri\\Old Winter 2\\winter95.exe", ""}, {L"Jocuri\\Old Winter 2\\main.pak", ""}}, L"Jocuri",
         {L"Old Winter 2|" + std::wstring(aluiQuest == L"questw.exe" ? L"winter95.exe" : L"WINTER2.EXE") + L"||"}, {L"Old Winter 2|" + std::wstring(aluiQuest == L"questw.exe" ? L"winter95.exe" : L"WINTER2.EXE") + L"||"}},
        {"a game for the command prompt, for this Windows and for another one: that it writes to a black window says nothing", {{L"Jocuri\\Half Moon 2\\hm2_arm64.exe", "arm64 console"}, {L"Jocuri\\Half Moon 2\\hm2_x64.exe", "console"},
          {L"Jocuri\\Half Moon 2\\main.pak", ""}}, L"Jocuri", {L"Half Moon 2|" + std::wstring(aluiQuest == L"questw.exe" ? L"hm2_x64.exe" : L"hm2_arm64.exe") + L"||"},
         {L"Half Moon 2|" + std::wstring(aluiQuest == L"questw.exe" ? L"hm2_x64.exe" : L"hm2_arm64.exe") + L"||"}},
        {"a DOS program, and a tool that only begins with the same four letters", {{L"Jocuri\\Windmill\\WINDMILL.EXE", "dos"}, {L"Jocuri\\Windmill\\windiff.exe", ""}, {L"Jocuri\\Windmill\\main.pak", ""}}, L"Jocuri",
         {L"Windmill|WINDMILL.EXE||"}, {L"Windmill|WINDMILL.EXE||"}},
        {"a file left among other games hides none of them",
         {{L"Jocuri\\Alfa\\Alfa.exe", ""}, {L"Jocuri\\Alfa\\main.pak", ""}, {L"Jocuri\\Half Moon 2\\hm2.exe", ""}, {L"Jocuri\\Half Moon 2\\steam_api.dll", ""}, {L"Jocuri\\DOSBOX\\DOSBox.exe", ""},
          {L"Jocuri\\DOSBOX\\SDL.dll", ""}, {L"Jocuri\\goggame-1.info", info}}, L"Jocuri", {L"Alfa|Alfa.exe||", L"Half Moon 2|hm2.exe||", unul[0]}, {L"Alfa|Alfa.exe||", L"Half Moon 2|hm2.exe||", unul[0]}},
    };
    int nr = 0;
    for (const Caz& x : cazuri) {
        const std::wstring d = rad + L"\\gog\\" + std::to_wstring(++nr);
        std::string e;
        for (const auto& [cale, text] : x.fisiere) {
            const std::wstring f = d + L"\\" + cale;
            if (text == "dos" || text == "win16" || text == "arm64" || text == "console")
                AERO_CHECK(Copiaza(text == "dos" ? L"mz_dos.bin" : text == "win16" ? L"ne_windows.bin" : text == "arm64" ? L"pe_arm64.bin" : L"pe32p_x64_consola.bin", f));
            else if (text == "arm64 console") {  // there is no such sample: made of the other one, and a big one
                std::vector<std::uint8_t> b;
                AERO_CHECK(Copiaza(L"pe_arm64.bin", f, std::string(4u << 20, '\0')) && fs::CitesteFisier(f, b, 16u << 20, &e) && b.size() > 0x40);
                const std::size_t subsistem = b.size() > 0x40 ? (b[0x3C] | b[0x3D] << 8) + 4u + 20 + 68 : b.size();
                if (subsistem < b.size()) b[subsistem] = IMAGE_SUBSYSTEM_WINDOWS_CUI;
                AERO_CHECK(fs::ScrieFisier(f, b.data(), b.size(), &e) && pe::SondeazaFisier(f).subsistem == IMAGE_SUBSYSTEM_WINDOWS_CUI && pe::SondeazaFisier(f).tip == pe::Tip::Arm64);
            }
            else if (f.compare(f.size() - 4, 4, L".exe") == 0) AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", f));
            else if (text.empty()) AERO_CHECK(Gol(f));
            else AERO_CHECK(fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &e) && fs::ScrieFisier(f, text.data(), text.size(), &e));
        }
        for (const bool disc : {true, false}) {
            OptiuniScanare o;
            (disc ? o.discuri : o.dosare) = {disc ? d : d + L"\\" + x.pus};
            StatScanare st;
            const std::vector<Joc> g = Scaneaza(o, &st);
            std::vector<Joc> citite;
            AERO_CHECK(DinJson(InJson(g), citite) && citite.size() == g.size());
            V am;
            for (std::size_t i = 0; i < g.size() && i < citite.size(); ++i) {
                const Joc& k = citite[i];  // as it is after the launcher is started again
                am.push_back(k.nume + L"|" + k.exe.substr(k.exe.find_last_of(L'\\') + 1) + L"|" + k.argumente + L"|" + (k.pornire.empty() ? L"" : k.pornire == k.dosar ? L"." : k.pornire.substr(k.dosar.size() + 1)));
                Pornire p;
                const SHELLEXECUTEINFOW si = DePornit(k, nullptr, fs::Raspunde, p);
                AERO_CHECK(si.lpFile && k.exe == si.lpFile && (k.argumente.empty() ? !si.lpParameters : si.lpParameters && k.argumente == si.lpParameters));
                AERO_CHECK(si.lpDirectory && (k.pornire.empty() ? k.exe.substr(0, k.exe.find_last_of(L'\\')) : k.pornire) == si.lpDirectory);
            }
            AERO_CHECK(am == (disc ? x.disc : x.dosar));
            if (am != (disc ? x.disc : x.dosar)) {
                std::printf("  GOG, %s, %s:\n", x.ce, disc ? "a drive" : "a folder");
                for (const std::wstring& r : am) std::printf("    %ls\n", r.c_str());
            }
            for (std::size_t n = 1; n < st.dosare; ++n) {
                OptiuniScanare u = o;
                u.opresteDupa = n;
                AERO_CHECK(ToateIn(Scaneaza(u), g));
            }
        }
    }
    // (that it does not lead out of the game's folder through a link in it: TestJonctiune)

    // a DOS game whose name begins as a tool's word would, wherever that name is in the folder's, and a tool beside it: the row is always the game's
    for (const std::wstring nume : {L"Bedlam", L"Cfgon", L"Conflict", L"Eden", L"Edge", L"Maple", L"Quest", L"Servant", L"Srvon", L"Utilon", L"Viewpoint"})
        for (const std::wstring& dosar : {nume, nume + L" Saga", L"Old " + nume, L"Big " + nume + L" Two"}) {
            const std::wstring d = rad + L"\\gog\\" + std::to_wstring(++nr), unde = d + L"\\Jocuri\\" + dosar + L"\\";
            std::wstring exe = nume.substr(0, 8) + L".EXE";
            CharUpperBuffW(exe.data(), static_cast<DWORD>(exe.size()));
            AERO_CHECK(Copiaza(L"mz_dos.bin", unde + exe) && Copiaza(L"pe32_x86_gui.bin", unde + L"mapview.exe") && Gol(unde + L"main.pak"));
            OptiuniScanare o;
            o.discuri = {d};
            const std::vector<Joc> g = Scaneaza(o);
            const bool bun = g.size() == 1 && g[0].exe == unde + exe && g[0].nume == dosar;
            AERO_CHECK(bun);
            if (!bun) std::printf("  \"%ls\\%ls\": %ls\n", dosar.c_str(), exe.c_str(), g.empty() ? L"nothing" : g[0].exe.c_str() + unde.size());
        }
    // ... and a tool that is called as those letters alone, with what a program for Windows has after its name
    for (const std::wstring nume : {L"Conflict", L"Servant", L"Utilon", L"Viewpoint", L"Demonworld", L"Playground", L"Startide", L"Readon", L"Helpline", L"Menuet", L"Instinct"})
        for (const std::wstring& coada : {L"32", L"95", L"w"}) {
            const std::size_t cat = nume == L"Startide" ? 5 : 4;
            const std::wstring d = rad + L"\\gog\\" + std::to_wstring(++nr), unde = d + L"\\Jocuri\\" + nume + L"\\", exe = nume.substr(0, 8) + L".EXE";
            AERO_CHECK(Copiaza(L"mz_dos.bin", unde + exe) && Copiaza(L"pe32_x86_gui.bin", unde + nume.substr(0, cat) + coada + L".exe") && Gol(unde + L"main.pak"));
            OptiuniScanare o;
            o.discuri = {d};
            const std::vector<Joc> g = Scaneaza(o);
            const bool bun = g.size() == 1 && g[0].exe == unde + exe && g[0].nume == nume;
            AERO_CHECK(bun);
            if (!bun) std::printf("  \"%ls\" beside its \"%ls\" tool: %ls\n", nume.c_str(), coada.c_str(), g.empty() ? L"nothing" : g[0].exe.c_str() + unde.size());
        }
}

// The name of a packed game, wherever it lies: the layouts are made here and not written by hand. The place (folders that are nobody's own), what is between it and the game (nothing, a
// version, "Build", the game's own folder), the folder the game was packed into (or none), which other game lies in the place, and what the game is made with. It is always one row, the
// other game has its own, and neither is called as a folder that says nothing about it
void TestNumeleInOriceLoc(const std::wstring& rad) {
    struct Caz {
        std::wstring loc, mijloc, cutie, exe;
        int vecin;  // 0 = none, 1 = one that is called as its folder, 2 = one that is not, 3 = three, and an old one without signs of a game: "Jocuri" is then a shelf
        int motor;  // 0 = Unreal, 1 = another one, 2 = nothing beside the program says that it is a game
    };
    std::vector<Caz> cazuri;
    for (const wchar_t* loc : {L"", L"Jocuri", L"Downloads", L"Users\\Somebody\\Desktop", L"Users\\Somebody"})
        for (const std::wstring mijloc : {L"", L"v1.0", L"426_x64", L"v1.0-win64", L"Build", L"Old Farm", L"Old Farm\\beta 3"})
            for (const std::wstring cutie : {L"", L"Windows", L"WindowsNoEditor", L"WindowsClient", L"Windows\\Windows", L"windows-x64", L"Content", L"pc", L"Release"})
                for (int motor = 0; motor <= 2; ++motor)
                    for (int vecin = 0; vecin <= 2; ++vecin) {
                        const bool inLoc = mijloc.empty() && cutie.empty();  // right in the place
                        if (inLoc && !*loc) continue;                        // a program right on a drive is no game
                        if (vecin == 2 && motor == 0 && !inLoc) continue;    // (enough of them)
                        if (motor == 2 && (vecin || !*loc)) continue;        // those are found only in the person's own folder, and beside nothing else
                        cazuri.push_back({loc, mijloc, cutie, L"OldFarm.exe", vecin, motor});
                        if (motor == 1 && vecin < 2 && mijloc.find(L"Old Farm") == 0) cazuri.push_back({loc, mijloc, cutie, L"game.exe", vecin, motor});  // only there something says what it is
                    }
    for (const wchar_t* loc : {L"Jocuri", L"Downloads"})
        for (const std::wstring mijloc : {L"", L"v1.0", L"Build", L"Old Farm", L"Old Farm\\beta 3"})
            for (const std::wstring cutie : {L"", L"Windows", L"windows-x64", L"pc", L"Release"})
                for (int motor = 0; motor <= 1; ++motor) cazuri.push_back({loc, mijloc, cutie, L"OldFarm.exe", 3, motor});
    // a few programs for all of them, by links: thousands of copies would be as many files for an antivirus to read, and a file has 1,023 names at most
    std::vector<std::wstring> mostre;
    for (int i = 0; i < 6; ++i) {
        mostre.push_back(rad + L"\\anywhere\\sample" + std::to_wstring(i) + L".exe");
        AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", mostre.back()));
    }
    const auto Pune = [&](const std::wstring& f, std::size_t nr) {
        std::string e;
        return fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &e) && (CreateHardLinkW(f.c_str(), mostre[nr % mostre.size()].c_str(), nullptr) || Copiaza(L"pe32_x86_gui.bin", f));
    };
    using Iesit = std::vector<std::pair<bool, std::string>>;  // was it as it must be, and what came out
    const auto Proba = [&](const Caz& c, std::size_t nr) {
        const std::wstring d = rad + L"\\anywhere\\" + std::to_wstring(nr), aici = c.loc.empty() ? d : d + L"\\" + c.loc;
        std::wstring joc = aici;
        for (const std::wstring& x : {c.mijloc, c.cutie})
            if (!x.empty()) joc += L"\\" + x;
        bool facut = Pune(joc + L"\\" + c.exe, nr);
        if (c.motor < 2) facut = Gol(joc + (c.motor == 0 ? L"\\Engine\\Extras\\x.txt" : L"\\main.pak")) && facut;
        struct Vecin {
            std::wstring nume, exe, semn;
        };
        std::vector<Vecin> vecini;
        if (c.vecin == 1) vecini = {{L"Xeno", L"Xeno.exe", L"main.pak"}};
        if (c.vecin == 2) vecini = {{L"Half Moon 2", L"hm2.exe", L"steam_api.dll"}};
        if (c.vecin == 3) {
            vecini = {{L"Alfa", L"Alfa.exe", L"main.pak"}, {L"Beta", L"Beta.exe", L"main.pak"}, {L"Zeta", L"Zeta.exe", L"main.pak"}, {L"Vechi", L"vechi.exe", L""}};
            facut = Gol(aici + L"\\film.mp4") && Gol(aici + L"\\Old Farm.torrent") && facut;  // what people leave beside their games
            if (c.motor == 0) facut = Pune(joc + L"\\OldFarm\\Binaries\\Win64\\OldFarm-Win64-Shipping.exe", nr) && (nr % 2 || Gol(joc + L"\\OldFarm\\Binaries\\Win64\\steam_api64.dll")) && facut;
        }
        for (const Vecin& x : vecini) facut = Pune(aici + L"\\" + x.nume + L"\\" + x.exe, nr) && (x.semn.empty() || Gol(aici + L"\\" + x.nume + L"\\" + x.semn)) && facut;
        Iesit r{{facut, "  anywhere: a file could not be written\n"}};
        for (const bool disc : {true, false}) {
            OptiuniScanare o;
            if (disc ? c.motor == 2 || std::count(joc.begin() + static_cast<std::ptrdiff_t>(d.size()), joc.end(), L'\\') > o.adancimeDisc  // a drive is not walked as deep as that
                     : c.loc.empty())
                continue;
            (disc ? o.discuri : o.dosare) = {disc ? d : aici};
            const std::vector<Joc> g = Scaneaza(o);
            // Right in the place, the exe's name stays as it is written, and the place is all the folder it has. "windows-x64" is a "bin", a part of what is above it: the same. The others are
            // the game's folder, or something below its own is: never the place where everybody's things are
            const bool alLocului = joc == aici, bin = c.cutie == L"windows-x64";
            // an old game without signs is found on a shelf and in the person's own folder, not among the downloads of a drive
            const auto SeVede = [&](const Vecin& x) { return !x.semn.empty() || !disc || c.loc == L"Jocuri"; };
            const bool bun = g.size() == 1u + static_cast<std::size_t>(std::count_if(vecini.begin(), vecini.end(), SeVede)) && std::any_of(g.begin(), g.end(), [&](const Joc& j) {
                return j.exe == joc + L"\\" + c.exe && (j.nume == L"Old Farm" || ((bin || alLocului) && j.nume == L"OldFarm")) && (bin || alLocului || j.dosar.size() > aici.size());
            }) && std::all_of(vecini.begin(), vecini.end(), [&](const Vecin& x) {
                return !SeVede(x) || std::any_of(g.begin(), g.end(), [&](const Joc& j) { return j.exe == aici + L"\\" + x.nume + L"\\" + x.exe && j.nume == x.nume; });
            });
            std::string ce;
            if (!bun) {
                ce = "  anywhere, " + json::Utf8((joc + L"\\" + c.exe).substr(d.size() + 1)) + (c.motor == 0 ? ", Unreal" : c.motor == 1 ? ", another engine" : ", no signs") + (vecini.empty() ? "" : ", " + json::Utf8(vecini[0].nume) + " too") +
                     (disc ? ", a drive:\n" : ", a folder:\n");
                for (const Joc& j : g) ce += "    \"" + json::Utf8(j.nume) + "\" " + json::Utf8(j.exe.substr(d.size() + 1)) + "\n";
            }
            r.emplace_back(bun, ce);
        }
        return r;
    };
    // most of the time goes on waiting for the files: four at once
    std::vector<Iesit> iesite(cazuri.size());
    std::atomic<std::size_t> urmatorul{0};
    std::vector<std::thread> fire;
    for (int i = 0; i < 4; ++i)
        fire.emplace_back([&] {
            for (std::size_t k; (k = urmatorul++) < cazuri.size();) iesite[k] = Proba(cazuri[k], k + 1);
        });
    for (std::thread& f : fire) f.join();
    int gresite = 0;
    for (const Iesit& r : iesite)
        for (const auto& [bun, ce] : r) {
            AERO_CHECK(bun);
            if (!bun && ++gresite <= 40) std::printf("%s", ce.c_str());
        }
}

// On a shelf no game goes missing, however its folder, its exe and the shelf itself are called: the layouts are made here too. What is surely no game (its own name says so) is in the table of
// layouts. A row too many is seen by the person; a game that is not there is not
void TestRaftulNuPierde(const std::wstring& rad) {
    using V = std::vector<std::wstring>;
    struct Bucata {
        V fisiere, jocuri;  // below the shelf ('+' = a bigger program); the exes that must have a row each
    };
    // a name for each game, or one would be a neighbour of another
    V nume;
    for (const wchar_t* a : {L"Bra", L"Cor", L"Dul", L"Fen", L"Gri", L"Hol", L"Jar", L"Kel", L"Lum", L"Mor", L"Nar", L"Pol", L"Rus", L"Sil", L"Tor", L"Vel", L"Zan",
                             L"Bli", L"Cru", L"Dro", L"Fla", L"Gly", L"Hyl", L"Jor", L"Kni", L"Lor", L"Myr", L"Nev", L"Pry", L"Ryl", L"Sve", L"Tuv", L"Vor", L"Zyr"})
        for (const wchar_t* b : {L"dan", L"mek", L"lith", L"ova", L"rin", L"tus", L"gar", L"bel", L"nor", L"zim", L"fug", L"wex", L"pod", L"heb", L"jik", L"quo", L"sag", L"tyl", L"usk", L"vyn", L"yam", L"ork", L"elt",
                                 L"imf", L"ugo", L"alp", L"eth", L"obi", L"ixa", L"urn"}) nume.push_back(std::wstring(a) + b);
    std::size_t al = 0;
    const auto Alt = [&] { return nume.at(al++); };
    std::vector<Bucata> bucati;
    const auto Joc1 = [&](const std::wstring& exe) { bucati.push_back({{exe}, {exe}}); };
    // right on the shelf, its exe called in many ways
    for (const wchar_t* exe : {L"", L"start", L"Launcher", L"game", L"run", L"menu", L"01"}) {
        const std::wstring n = Alt();
        Joc1(n + L"\\" + (*exe ? exe : n.c_str()) + L".exe");
    }
    // its folder has a tool's word in its name: right on the shelf, and in a folder for its kind, with another game beside it
    for (const std::wstring cum : {L"Rocket Launcher %", L"% Launcher", L"Toolbox %", L"Server Room %", L"Config %", L"% Trainer", L"% Patch", L"Kit %", L"Driver %", L"Soft %", L"Tools of %", L"Program %", L"Crack %",
                                   L"%", L"% Tool", L"% Server", L"% Editor", L"% Tools", L"% Config", L"% Settings", L"% Benchmark", L"% Mods", L"% Update", L"% Drivers", L"% + Map Editor", L"% + Tools", L"% & Level Editor",
                                   L"% cu config", L"% + Settings", L"% + Benchmark", L"% + Launcher", L"% + Server", L"% + Trainer", L"% (patch 1.2)", L"% NoCD", L"Kits of %", L"Drivers of %", L"Programe %", L"Unelte %",
                                   L"Kituri %", L"Map of %", L"World of %", L"Level %"})
        for (const bool chiar : {true, false}) {
            if (chiar && (cum == L"% Server" || cum == L"% + Server" || cum == L"% Update")) continue;  // an exe that is called so itself is no game's, wherever it lies
            const auto Dosarul = [&] {
                std::wstring d = cum;
                return d.replace(d.find(L'%'), 1, Alt());
            };
            std::wstring d = Dosarul();
            Joc1(d + L"\\" + (chiar ? d : L"start") + L".exe");
            for (const wchar_t* exe : {L"", L"Launcher", L"x1", L"toolman"}) {
                if (chiar == (*exe != 0)) continue;
                const std::wstring gen = Alt() + L"\\", alt = Alt();
                d = Dosarul();
                const std::wstring a = gen + d + L"\\" + (*exe ? exe : d.c_str()) + L".exe", b = gen + alt + L"\\" + alt + L".exe";
                bucati.push_back({{a, b}, {a, b}});
            }
        }
    // the game installed below its own kit, in a folder of any name; its exe as the kit's folder, or longer
    for (const std::wstring cum : {L"Game", L"Joc", L"Jeu", L"Spiel", L"Juego", L"App", L"bin", L"% Deluxe", L"%", L"v1.2", L"Instalat", L"Portable", L"Full", L"Files", L"Data", L"1", L"Main", L"Win", L"Casino CD", L"% (patch 1.2)", L"% + Bonus", L"Joc + patch", L"Instalat (patch 1.2)",
                                   L"Instalat manual", L"Joc cu traducere", L"Bonus\\% 1", L"Patch % 1.2"})
        for (const wchar_t* coada : {L"", L"Game"}) {
            const std::wstring n = Alt();
            std::wstring d = cum;
            if (const std::size_t p = d.find(L'%'); p != std::wstring::npos) d.replace(p, 1, n);
            const std::wstring exe = n + L"\\" + d + L"\\" + n + coada + L".exe";
            bucati.push_back({{n + L"\\setup.exe", n + L"\\data1.doi", exe}, {exe}});
        }
    // an old game, and the next one, that has signs of a game, in its folder
    for (const wchar_t* coada : {L" 2", L" II", L" 2 (PC)", L" 3 Live", L" 2 Data", L" 2 Win", L" Gold", L" 2 Main", L" 2009"}) {
        const std::wstring n = Alt(), jos = n + L"\\" + n + coada;
        bucati.push_back({{n + L"\\" + n + L".exe", jos + L"\\x2.exe", jos + L"\\main.pak"}, {n + L"\\" + n + L".exe", jos + L"\\x2.exe"}});
    }
    for (const wchar_t* coada : {L"", L" + NoCD", L" (patch 1.2)"}) {  // two in one folder, called after both
        const std::wstring a = Alt(), b = Alt(), doua = a + L" + " + b + coada;
        bucati.push_back({{doua + L"\\" + b + L".exe", doua + L"\\" + a + L"\\" + a + L".exe", doua + L"\\" + a + L"\\main.pak"}, {doua + L"\\" + b + L".exe", doua + L"\\" + a + L"\\" + a + L".exe"}});
    }
    {  // the kit's folder says that it is one, the game's what was done to it; two that are both "game.exe"
        const std::wstring a = Alt(), kit = a + L" (2CD)\\", instalat = kit + a + L" patch 1.2\\" + a + L".exe", c = Alt();
        bucati.push_back({{kit + L"setup.exe", kit + L"data1.doi", instalat}, {instalat}});
        const std::wstring sus = c + L"\\game.exe", jos = c + L"\\" + Alt() + L" 3\\game.exe";
        bucati.push_back({{L"+" + sus, c + L"\\harti.dat", jos, jos.substr(0, jos.find_last_of(L'\\')) + L"\\main.pak"}, {sus, jos}});
    }
    // a second place with games, on the shelf
    for (const wchar_t* loc : {L"Programe si jocuri", L"Kituri & Jocuri", L"Unelte_Games", L"Programe si jocurile mele", L"Programe copii", L"Programe educative", L"Programe_jocuri2010",
                               L"Programe vechi", L"Programe PC", L"Programe noi", L"Jocuri si programe", L"Old Programs", L"Kituri instalate", L"Unelte + jocuri", L"My tools and games", L"Drivers Club"}) {
        const std::wstring a = Alt(), b = Alt(), l = std::wstring(loc) + L"\\";  // exactly so: one more word would make another name of it
        bucati.push_back({{l + a + L"\\" + a + L".exe", l + b + L"\\" + b + L".exe"}, {l + a + L"\\" + a + L".exe", l + b + L"\\" + b + L".exe"}});
    }
    // programs by links, as above
    const std::wstring mic = rad + L"\\shelf\\small.exe", mare = rad + L"\\shelf\\big.exe";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", mic) && Copiaza(L"pe32_x86_gui.bin", mare, std::string(4u << 20, '\0')));
    const auto Pune = [&](const std::wstring& f, bool eMare) {
        std::string e;
        if (f.compare(f.size() - 4, 4, L".exe") != 0) return Gol(f);
        return fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &e) && (CreateHardLinkW(f.c_str(), (eMare ? mare : mic).c_str(), nullptr) || Copiaza(L"pe32_x86_gui.bin", f));
    };
    const V rafturi{L"Raft", L"Programe si jocuri", L"Programe & Jocuri", L"Unelte_si_jocuri", L"Kituri si jocuri", L"Old Games", L"Herramientas y juegos", L"Outils et jeux", L"Tools and Games", L"Jocuri vechi", L"Programe-Games"};
    constexpr std::size_t kPeRaft = 10;
    for (std::size_t r = 0; r * kPeRaft < bucati.size(); ++r) {
        const std::wstring d = rad + L"\\shelf\\" + std::to_wstring(r + 1), raft = d + L"\\" + rafturi[r % rafturi.size()] + L"\\";
        bool facut = true;
        for (std::size_t i = 1; i <= kPeRaft + 1; ++i) {  // more of them show signs than do not: it is a shelf whatever else lies on it
            const std::wstring s = raft + L"Semn " + std::to_wstring(i);
            facut = Pune(s + L"\\s.exe", false) && Gol(s + L"\\main.pak") && facut;
        }
        const std::size_t pana = std::min(bucati.size(), (r + 1) * kPeRaft);
        for (std::size_t k = r * kPeRaft; k < pana; ++k)
            for (const std::wstring& f : bucati[k].fisiere) facut = Pune(raft + (f[0] == L'+' ? f.substr(1) : f), f[0] == L'+') && facut;
        AERO_CHECK(facut);
        OptiuniScanare o;
        o.discuri = {d};
        const std::vector<Joc> g = Scaneaza(o);
        for (std::size_t k = r * kPeRaft; k < pana; ++k)
            for (const std::wstring& f : bucati[k].jocuri) {
                const bool este = std::any_of(g.begin(), g.end(), [&](const Joc& j) { return j.exe == raft + f; });
                AERO_CHECK(este);
                if (!este) std::printf("  a game went missing: %ls\n", (raft + f).c_str() + d.size() + 1);
            }
        AERO_CHECK(Dubluri(g).empty());
        for (const std::wstring& x : Dubluri(g)) std::printf("  on a shelf, two rows for one game: %ls\n", x.c_str());
    }
}

// Where the stores' programs are, from one search to the next: a search that did not come to them (Stop, a drive that does not answer) forgets nothing; one that saw them gone does
void TestTineMinteClientii() {
    StatScanare inainte, acum;
    inainte.clientSteam = L"D:\\Steam\\steam.exe";
    inainte.clientEpic = L"D:\\Epic\\EpicGamesLauncher.exe";
    TineMinteClientii(acum, inainte);
    AERO_CHECK(acum.clientSteam == inainte.clientSteam && acum.clientEpic == inainte.clientEpic);
    acum = {};
    acum.steamPlecat = true;
    acum.clientEpic = L"E:\\Epic\\EpicGamesLauncher.exe";
    TineMinteClientii(acum, inainte);
    AERO_CHECK(acum.clientSteam.empty() && acum.clientEpic == L"E:\\Epic\\EpicGamesLauncher.exe");
    acum = {};
    acum.epicPlecat = true;
    TineMinteClientii(acum, inainte);
    AERO_CHECK(acum.clientSteam == inainte.clientSteam && acum.clientEpic.empty());
}

// How a shortcut of the person's writes a game's name, when the folder says only "oldfarm". Never which game it is, never one more row
void TestScriereaNumelui(const std::wstring& rad) {
    using F = std::vector<std::pair<std::wstring, std::string>>;
    const std::string epic = "[InternetShortcut]\r\nURL=com.epicgames.launcher://apps/a%3Ab%3Ac?action=launch&silent=true\r\nIconIndex=0\r\n", steam = "[InternetShortcut]\r\nIDList=\r\nurl = STEAM://rungameid/41\r\n",
                      pagina = "[InternetShortcut]\r\nURL=https://example.com/steam://rungameid/41\r\n", altundeva = "[Other]\r\nURL=steam://rungameid/41\r\n[InternetShortcut]\r\nURL=https://example.com/\r\n", lnk = "x";
    std::string utf16 = "\xFF\xFE";
    for (const char c : steam) utf16 += std::string(1, c) + std::string(1, '\0');
    AERO_CHECK(magazine::UrlDeMagazin(epic) && magazine::UrlDeMagazin(steam) && magazine::UrlDeMagazin(utf16) && magazine::UrlDeMagazin("\xEF\xBB\xBF" + epic));
    for (const std::string& rau : {std::string(), pagina, altundeva, std::string("URL=steam://rungameid/41"), std::string("[InternetShortcut]\nURL=steam://rungameid/"), std::string("[InternetShortcut]\nURL"),
                                   std::string("[InternetShortcut]\nBASEURL=steam://rungameid/41"), std::string("[InternetShortcut]\nURL=steam://store/41"), std::string("\xFF\xFE[", 3)})
        AERO_CHECK(!magazine::UrlDeMagazin(rau));
    struct Caz {
        const char* ce;
        std::wstring exe;  // the game's, with the folder it has its name from
        F desktop, start;
        std::wstring nume;
    };
    const std::wstring ferma = L"Jocuri\\oldfarm\\of.exe", acf = L"Lib\\steamapps\\common\\oldfarm\\of.exe";
    const std::vector<Caz> cazuri{
        {"Epic's address", ferma, {{L"Old Farm.url", epic}}, {}, L"Old Farm"},
        {"Steam's address", ferma, {{L"Old Farm.url", steam}}, {}, L"Old Farm"},
        {"only a shortcut", ferma, {{L"Old Farm.lnk", lnk}}, {}, L"Old Farm"},
        {"in Start, in a folder of its own", ferma, {}, {{L"Studio\\Old Farm\\Old Farm.lnk", lnk}}, L"Old Farm"},
        {"another game", L"Jocuri\\oldfarm2\\of.exe", {{L"Old Farm.url", epic}}, {}, L"oldfarm2"},
        {"a web page", ferma, {{L"Old Farm.url", pagina}}, {}, L"oldfarm"},
        {"the folder says it well", L"Jocuri\\Old Farm\\of.exe", {{L"OLD-FARM.url", epic}}, {}, L"Old Farm"},
        {"the shortcut says it no better", L"Jocuri\\Oldfarm\\of.exe", {{L"OLDFARM.lnk", lnk}, {L"oldfarm.lnk", lnk}}, {}, L"Oldfarm"},
        {"a capital and no space", L"Jocuri\\OldFarm\\of.exe", {{L"Old Farm.lnk", lnk}}, {}, L"Old Farm"},
        {"the Desktop's comes first", ferma, {{L"OLD Farm.lnk", lnk}}, {{L"Old Farm.lnk", lnk}}, L"OLD Farm"},
        {"two on the Desktop: the first in the alphabet", ferma, {{L"Old Farm!.lnk", lnk}, {L"Old Farm.lnk", lnk}}, {}, L"Old Farm"},
        {"the Desktop has only a web page", ferma, {{L"Old Farm!.url", pagina}}, {{L"Old Farm.lnk", lnk}}, L"Old Farm"},
        {"the name is from a folder above the exe's", L"Jocuri\\oldfarm\\bin\\win64\\of.exe", {{L"Old Farm.lnk", lnk}}, {}, L"Old Farm"},
        {"what Steam calls it stays", acf, {{L"Old Farm.lnk", lnk}}, {}, L"oldfarm"},
    };
    int nr = 0;
    for (const Caz& x : cazuri) {
        const std::wstring d = rad + L"\\written\\" + std::to_wstring(++nr), exe = d + L"\\d\\" + x.exe;
        std::string er;
        bool facut = Copiaza(L"pe32_x86_gui.bin", exe) && Gol(exe.substr(0, exe.find_last_of(L'\\')) + L"\\main.pak");
        const auto Pune = [&](const std::wstring& f, const std::string& t) { facut = facut && fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &er) && fs::ScrieFisier(f, t.data(), t.size(), &er); };
        for (const auto& [f, t] : x.desktop) Pune(d + L"\\desktop\\" + f, t);
        for (const auto& [f, t] : x.start) Pune(d + L"\\start\\" + f, t);
        if (x.exe == acf) Pune(d + L"\\d\\Lib\\steamapps\\appmanifest_1.acf", "\"AppState\" { \"appid\" \"1\" \"name\" \"oldfarm\" \"installdir\" \"oldfarm\" }");
        AERO_CHECK(facut);
        for (const bool disc : {true, false}) {
            OptiuniScanare o;
            (disc ? o.discuri : o.dosare) = {d + (disc ? L"\\d" : x.exe == acf ? L"\\d\\Lib\\steamapps\\common" : L"\\d\\Jocuri")};
            const std::vector<Joc> fara = Scaneaza(o);
            o.scurtaturiDesktop = {L"", d + L"\\gone", d + L"\\desktop"};
            o.scurtaturiStart = {d + L"\\start"};
            const std::vector<Joc> cu = Scaneaza(o);
            const bool bun = fara.size() == 1 && cu.size() == 1 && cu[0].nume == x.nume && cu[0].exe == exe && cu[0].cheie == fara[0].cheie && cu[0].dosar == fara[0].dosar && cu[0].argumente.empty() && cu[0].idMagazin == fara[0].idMagazin;
            AERO_CHECK(bun);
            if (!bun) std::printf("  written, %s, %s: %zu rows, \"%ls\"\n", x.ce, disc ? "a drive" : "a folder", cu.size(), cu.empty() ? L"" : cu[0].nume.c_str());
        }
    }
    // Stop is heard here too: the name is the folder's then, and in the list that was shown it stays as it was written better. A Desktop full of folders does not hide the other one
    const std::wstring d = rad + L"\\written\\stop";
    bool facut = Copiaza(L"pe32_x86_gui.bin", d + L"\\d\\Jocuri\\oldfarm\\of.exe") && Gol(d + L"\\d\\Jocuri\\oldfarm\\main.pak") && Gol(d + L"\\d\\Zeta\\x\\y\\z.txt") && Gol(d + L"\\desktop\\a\\b\\Old Farm.lnk");
    for (int i = 0; i <= 2000; ++i) facut = CreateDirectoryW((d + (i ? L"\\full\\" + std::to_wstring(i) : L"\\full")).c_str(), nullptr) && facut;
    OptiuniScanare o;
    o.discuri = {d + L"\\d"};
    o.scurtaturiDesktop = {d + L"\\full", d + L"\\desktop"};
    StatScanare st;
    const std::vector<Joc> tot = Scaneaza(o, &st);
    AERO_CHECK(facut && tot.size() == 1 && tot[0].nume == L"Old Farm");
    int oprite = 0;
    for (std::size_t n = 1; n < st.dosare; ++n) {
        OptiuniScanare u = o;
        u.opresteDupa = n;
        StatScanare su;
        const std::vector<Joc> g = Scaneaza(u, &su);
        oprite += g.size() == 1 && g[0].nume == L"oldfarm";
        const std::vector<Joc> dupa = DupaScanare(g, tot, true, su, u);
        AERO_CHECK(su.opritaDeUtilizator && dupa.size() == 1 && dupa[0].nume == L"Old Farm");
    }
    AERO_CHECK(oprite > 0);
    // Stop came after the shortcut was read: what it says now is better than what was in the list
    StatScanare tarziu;
    tarziu.oprita = tarziu.opritaDeUtilizator = true;
    std::vector<Joc> dinainte = tot;
    for (Joc& j : dinainte) j.nume = L"oldfarm";
    const std::vector<Joc> acum = DupaScanare(tot, dinainte, true, tarziu, o);
    AERO_CHECK(acum.size() == 1 && acum[0].nume == L"Old Farm");
    // a file as large as one of these may be, of nothing but ends of lines: read once, not once for each line
    const ULONGLONG t0 = GetTickCount64();
    AERO_CHECK(!magazine::UrlDeMagazin("[InternetShortcut]\n" + std::string(magazine::kMaxFisier - 100, '\n')) && GetTickCount64() - t0 < 3000);
}

// What the other stores write: the texts, then for each of them the folder of a game with a good file, with a damaged one and with none, and what "Play" gives to Windows. The
// names are invented
void TestMagazine(const std::wstring& rad) {
    using namespace magazine;
    using V = std::vector<std::wstring>;
    const auto Item = [](const std::string& nume, const std::string& dosar, const std::string& exe, const std::string& rest = R"(,"bIsIncompleteInstall":false,"AppCategories":["public","games","applications"])") {
        return R"({"FormatVersion":0,"LaunchCommand":"","LaunchExecutable":")" + exe + R"(","bIsApplication":true,"DisplayName":")" + nume + R"(","InstallLocation":")" + dosar + "\"" + rest + "}";
    };
    const std::string jocuri = R"(,"AppCategories":["public","games"])";
    JocEpic i;
    AERO_CHECK(JocDinItem(Item("Star Farm", "D:\\\\Epic Games\\\\StarFarm", "Bin/Win64/StarFarm.exe"), i) && i.nume == L"Star Farm" && i.dosar == L"D:\\Epic Games\\StarFarm" && i.exe == L"Bin\\Win64\\StarFarm.exe" &&
               i.argumente.empty() && i.pornire.empty() && !i.extensie);
    AERO_CHECK(JocDinItem(Item("Star Farm", "D:/Epic Games/StarFarm/", "s.exe", jocuri), i) && i.dosar == L"D:\\Epic Games\\StarFarm" && i.exe == L"s.exe");
    // half of it is not here yet; the engine, a plugin of it, a program of the store's
    for (const char* rau : {R"(,"bIsIncompleteInstall":true,"AppCategories":["games"])", R"(,"AppCategories":["engines"])", R"(,"AppCategories":["games","plugins/engine"])", R"(,"AppCategories":["games","plugins"])", R"(,"AppCategories":"games")", ""})
        AERO_CHECK(!JocDinItem(Item("x", "D:\\\\x", "x.exe", rau), i));
    AERO_CHECK(!JocDinItem(R"({"DisplayName":"x","InstallLocation":"D:\\x","LaunchExecutable":"x.exe","AppCategories":["games"]})", i) &&
               !JocDinItem(R"({"bIsApplication":false,"DisplayName":"x","InstallLocation":"D:\\x","LaunchExecutable":"x.exe","AppCategories":["games"]})", i));
    // an extension of another game; one that is started by itself is a game
    AERO_CHECK(JocDinItem(Item("x", "D:\\\\x", "", jocuri + R"(,"AppName":"b","MainGameAppName":"a")"), i) && i.extensie && JocDinItem(Item("x", "D:\\\\x", "", R"(,"AppCategories":["games","addons"])"), i) && i.extensie);
    AERO_CHECK(JocDinItem(Item("x", "D:\\\\x", "x.exe", jocuri + R"(,"AppName":"a","MainGameAppName":"a")"), i) && !i.extensie && JocDinItem(Item("x", "D:\\\\x", "x.exe", jocuri + R"(,"AppName":"a","MainGameAppName":"")"), i) &&
               !i.extensie && JocDinItem(Item("x", "D:\\\\x", "x.exe", R"(,"AppCategories":["games","addons","addons/launchable"])"), i) && !i.extensie);
    for (const char* rau : {"", "..\\\\x", "\\\\\\\\server\\\\x", "x", "D:x", "D:\\\\..\\\\x"}) AERO_CHECK(!JocDinItem(Item("x", rau, "x.exe"), i));
    for (const char* rau : {"", "a\\nb", "\xE2\x80\xAE" "exe"}) AERO_CHECK(!JocDinItem(Item(rau, "D:\\\\x", "x.exe"), i));
    for (const char* rau : {"", "..\\\\x.exe", "C:\\\\x.exe", "x.bat", ".exe"}) AERO_CHECK(JocDinItem(Item("x", "D:\\\\x", rau), i) && i.exe.empty());
    AERO_CHECK(JocDinItem(R"({"bIsApplication":true,"DisplayName":"x","InstallLocation":"D:\\x","LaunchExecutable":"x.exe","LaunchCommand":"-a \"b c\"","AppCategories":["games"]})", i) && i.argumente == L"-a \"b c\"");
    AERO_CHECK(JocDinItem(R"({"bIsApplication":true,"DisplayName":"x","InstallLocation":"D:\\x","LaunchExecutable":"x.exe","LaunchCommand":"a\nb","AppCategories":["games"]})", i) && i.exe.empty() && i.argumente.empty());
    const std::string bun = Item("Star Farm", "D:\\\\x", "x.exe");
    std::size_t bune = 0;
    for (std::size_t n = 0; n < bun.size(); ++n) bune += JocDinItem(bun.substr(0, n), i);
    AERO_CHECK(bune == 0 && !JocDinItem(bun + std::string(kMaxFisier, ' '), i) && !JocDinItem("[]", i));

    // Amazon's: each argument is one, also with a space in it
    JocMagazin j;
    const std::string combustibil = R"({"SchemaVersion":"2","PostInstall":[{"Command":"setup.exe"}],"Main":{"Command":"bin\\q.exe","Args":["-w","a b",""],"WorkingSubdirOverride":"data"}})";
    AERO_CHECK(JocDinFuel(combustibil, j) && j.nume.empty() && j.exe == L"bin\\q.exe" && j.argumente == L"-w \"a b\" \"\"" && j.pornire == L"data");
    AERO_CHECK(JocDinFuel(R"({"Main":{"Command":"q.exe"}})", j) && j.exe == L"q.exe" && j.argumente.empty() && j.pornire.empty() && JocDinFuel(R"({"Main":{"Command":"q.exe","Args":null,"WorkingSubdirOverride":""}})", j));
    for (const char* rau : {"", "[]", "{}", R"({"Main":[]})", R"({"Main":{"Args":[]}})", R"({"Main":{"Command":"..\\q.exe"}})", R"({"Main":{"Command":"q.bat"}})", R"({"Main":{"Command":"q.exe","Args":"-w"}})",
                            R"({"Main":{"Command":"q.exe","Args":[1]}})", R"({"Main":{"Command":"q.exe","Args":["a\nb"]}})", R"({"Main":{"Command":"q.exe","WorkingSubdirOverride":".."}})"})
        AERO_CHECK(!JocDinFuel(rau, j) && j.exe.empty() && j.argumente.empty());
    // there and back: Windows reads the same arguments that the file has
    const std::vector<std::string> date{"-name=\\\"a b\\\"", "a\\\\\\\"b", "c d\\\\", "\\\"", "", "\\\\\\\\server\\\\x y", "e\\\\", "-w"};
    std::string cuDate;
    for (const std::string& a : date) cuDate += (cuDate.empty() ? "\"" : ",\"") + a + "\"";
    AERO_CHECK(JocDinFuel("{\"Main\":{\"Command\":\"q.exe\",\"Args\":[" + cuDate + "]}}", j));
    int cate = 0;
    LPWSTR* const inapoi = CommandLineToArgvW((L"q.exe " + j.argumente).c_str(), &cate);
    V primite;
    for (int n = 1; inapoi && n < cate; ++n) primite.push_back(inapoi[n]);
    LocalFree(inapoi);
    AERO_CHECK(primite == (V{L"-name=\"a b\"", L"a\\\"b", L"c d\\", L"\"", L"", L"\\\\server\\x y", L"e\\", L"-w"}));

    // XML: what is read, and what makes the whole of it damaged
    Xml arb;
    AERO_CHECK(CitesteXml("\xEF\xBB\xBF<?xml version='1.0' encoding='utf-8'?>\r\n<!-- a > b -->\n<A x='1' y=\"&lt;&#x41;&#66;&quot;\"> t &amp; <!-- - --><b/><![CDATA[<c>&amp;]]> \n<b k = '2'>u&#8482;&#x1F3AE;</b ></A>\n<!---->", arb));
    AERO_CHECK(arb.nume == "A" && arb.Atribut("x") == "1" && arb.Atribut("y") == "<AB\"" && arb.Atribut("z").empty() && arb.text == "t & <c>&amp;" && arb.copii.size() == 2 && arb.Copil("b") == &arb.copii[0] && !arb.Copil("B") &&
               arb.copii[1].Atribut("k") == "2" && arb.copii[1].text == "u\xE2\x84\xA2\xF0\x9F\x8E\xAE");
    const std::string xml = "<?xml version='1.0'?><!-- c --><a x='&amp;'><b>&lt;</b><![CDATA[t]]></a>";
    bune = 0;
    for (std::size_t n = 0; n < xml.size(); ++n) bune += CitesteXml(xml.substr(0, n), arb);
    AERO_CHECK(bune == 0 && CitesteXml(xml, arb) && !CitesteXml(xml + "x", arb) && !CitesteXml(xml + "<a/>", arb) && !CitesteXml(xml + std::string(kMaxFisier, ' '), arb));
    for (const char* rau : {"", "x", "<a>", "<a></b>", "<a></A>", "<a x=1/>", "<a x/>", "<a x='<'/>", "<a>&nbsp;</a>", "<a>&#0;</a>", "<a>&#xD800;</a>", "<a>&#x110000;</a>", "<a>&#;</a>", "<a>&#x;</a>", "<a>&#12a;</a>", "<a>& </a>", "< a/>",
                            "<!DOCTYPE a [<!ENTITY b 'c'>]><a>&b;</a>", "<!DOCTYPE a><a/>"})
        AERO_CHECK(!CitesteXml(rau, arb));
    std::string adanc;
    for (int n = 0; n < 40; ++n) adanc += "<a>";
    for (int n = 0; n < 40; ++n) adanc += "</a>";
    AERO_CHECK(!CitesteXml(adanc, arb) && !CitesteXml(std::string("<a>\0</a>", 8), arb));

    // EA's: the first program that is no trial and that this Windows runs; what is in the brackets is the registry's name for the game's folder, and it is not asked
    const auto Pornire1 = [](const std::string& cale, const std::string& rest = "") { return "<launcher uid=\"1-1\"><name locale=\"en_US\">x</name><filePath>" + cale + "</filePath>" + rest + "</launcher>"; };
    const auto Ea = [](const std::string& porniri, const std::string& titluri = "<gameTitles><gameTitle locale=\"de_DE\">Alte Stadt</gameTitle><gameTitle locale=\"en_US\">Old Town&#8482;</gameTitle></gameTitles>") {
        return "<?xml version='1.0' encoding='utf-8'?>\n<DiPManifest version=\"4.0\">" + titluri + "<runtime>" + porniri + "</runtime></DiPManifest>";
    };
    const std::string reg = "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Studio\\Old Town\\Install Dir]";
    AERO_CHECK(JocDinEa(Ea(Pornire1(reg + "bin\\town.exe", "<parameters>-a 1</parameters><trial>0</trial>")), true, j) && j.nume == L"Old Town\x2122" && j.exe == L"bin\\town.exe" && j.argumente == L"-a 1");
    AERO_CHECK(JocDinEa(Ea(Pornire1(reg + "\\town.exe")), true, j) && j.exe == L"town.exe" && JocDinEa(Ea(Pornire1("town.exe")), true, j) && j.exe == L"town.exe");
    const std::string doua = Pornire1(reg + "trial.exe", "<trial>1</trial>") + Pornire1(reg + "town64.exe", "<requires64BitOS>1</requires64BitOS>") + Pornire1(reg + "town.exe");
    AERO_CHECK(JocDinEa(Ea(doua), true, j) && j.exe == L"town64.exe" && JocDinEa(Ea(doua), false, j) && j.exe == L"town.exe");
    for (const std::string& rau : {reg + "..\\x.exe", reg, std::string("[HKEY_LOCAL_MACHINE\\x.exe"), std::string("C:\\x.exe"), reg + "x.bat", std::string()}) AERO_CHECK(JocDinEa(Ea(Pornire1(rau)), true, j) && j.exe.empty() && !j.nume.empty());
    AERO_CHECK(JocDinEa(Ea("", "<metadata><localeInfo locale=\"fr_FR\"><title>Vieille Ville</title></localeInfo><localeInfo locale=\"en_US\"><title>Old Town</title></localeInfo></metadata>"), true, j) && j.nume == L"Old Town" && j.exe.empty());
    AERO_CHECK(JocDinEa(Ea("", "<gameTitles><gameTitle locale=\"de_DE\"></gameTitle><gameTitle locale=\"fr_FR\">Vieille Ville</gameTitle></gameTitles>"), true, j) && j.nume == L"Vieille Ville");
    AERO_CHECK(JocDinEa("<game/>", true, j) && j.nume.empty() && !JocDinEa("x", true, j));
    // arguments in another encoding cannot be read: the exe is not started without them, and the next one may do
    AERO_CHECK(JocDinEa(Ea(Pornire1("town.exe", "<parameters>-n \xE9</parameters>")), true, j) && j.exe.empty() && !j.nume.empty());
    AERO_CHECK(JocDinEa(Ea(Pornire1("town.exe", "<parameters>-n \xE9</parameters>") + Pornire1("b.exe", "<parameters></parameters>")), true, j) && j.exe == L"b.exe" && j.argumente.empty());

    // the Xbox app's
    const auto Xb = [](const std::string& exe, const std::string& nume) {
        return "<?xml version=\"1.0\" encoding=\"utf-8\"?><Game configVersion=\"1\"><Identity Name=\"S.Mill\" Publisher=\"CN=1\" Version=\"1.0.0.0\"/><ExecutableList>" + exe + "</ExecutableList><ShellVisuals DefaultDisplayName=\"" + nume + "\"/></Game>";
    };
    AERO_CHECK(JocDinXbox(Xb("<Executable Name=\"dev.exe\" IsDevOnly=\"true\"/><Executable Name=\"x.exe\" TargetDeviceFamily=\"Scarlett\"/><Executable Name=\"Bin/mill.exe\" Id=\"Game\" TargetDeviceFamily=\"PC\"/>", "The &amp; Mill"), j) &&
               j.nume == L"The & Mill" && j.exe == L"Bin\\mill.exe");
    AERO_CHECK(JocDinXbox(Xb("<Executable Name=\"mill.exe\"/>", "ms-resource:Name"), j) && j.nume.empty() && j.exe == L"mill.exe" && JocDinXbox("<Game/>", j) && j.exe.empty() && !JocDinXbox("<Package/>", j) && !JocDinXbox("", j));

    struct Caz {
        const char* ce;
        std::vector<std::pair<std::wstring, std::string>> fisiere;  // the text: "" = an empty file, and "<d>" in it is the folder that is walked, as JSON has it. ".exe" = a program ('+' = a big one, '=' = a 64-bit one:
                                                                     // then the badge of the first row is its)
        std::wstring pus;
        V randuri;  // "name|exe|its arguments|the folder it is started in, below the game's"
    };
    const std::wstring lista = L"ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests\\", e = L"Epic Games\\Star Farm\\";
    const std::vector<std::pair<std::wstring, std::string>> ferma{{L"+" + e + L"Star Farm.exe", ""}, {e + L"Client\\sf_protected.exe", ""}, {e + L".egstore\\x.manifest", ""}, {e + L"EOSSDK-Win64-Shipping.dll", ""}};
    const auto Cu = [](std::vector<std::pair<std::wstring, std::string>> a, const std::vector<std::pair<std::wstring, std::string>>& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    const auto AlFermei = [&](const std::string& nume, const std::string& exe, const std::string& rest = R"(,"bIsIncompleteInstall":false,"AppCategories":["public","games","applications"],"AppName":"a","MainGameAppName":"a")") {
        return Item(nume, "<d>\\\\Epic Games\\\\Star Farm", exe, rest);
    };
    const V dupaRegula{L"Star Farm|Star Farm.exe||"};
    const std::string protejat = "Client/sf_protected.exe";
    // the same game from each of the others: its folder is "Mill", the biggest program in it is not the one that starts it
    const std::wstring m = L"Magazin\\Mill\\";
    const std::vector<std::pair<std::wstring, std::string>> moara{{L"+" + m + L"mill.exe", ""}, {m + L"bin\\start.exe", ""}, {m + L"data\\a.txt", ""}};
    const std::wstring xb = L"XboxGames\\The Mill\\Content\\";
    const V dinDosar{L"Mill|mill.exe||"}, nimic{};
    const std::string bunEa = Ea(Pornire1(reg + "bin\\start.exe"));
    // Epic's launcher of 2026: one list, a line at each change, and the names in its catalog
    const std::wstring v2 = L"AppData\\Local\\com.epicgames.eglv2\\", jsonl = v2 + L"installations.jsonl", catalog = v2 + L"cache\\prod\\catalog-cache.json";
    const std::string antet = "{\"version\":1,\"writtenAt\":\"2026-12-26T08:00:00Z\",\"entries\":1}\n", intreg = R"(,"complete":true,"platform":"Windows","artifactId":"Mill")", laMoara = "<d>\\\\Magazin\\\\Mill";
    const auto Linie = [](const std::string& id, const std::string& dir, const std::string& exe, const std::string& rest) {
        return R"({"installationId":")" + id + R"(","namespace":"ns","itemId":"it","dir":")" + dir + R"(","launchExecutable":")" + exe + "\"" + rest + "}\n";
    };
    const auto Titlu = [](const std::string& nume, const std::string& categorii = R"([{"path":"games"},{"path":"applications"}])") {
        return R"({"schemaVersion":1,"locale":"en","items":{"x":{"cachedAt":1},"it":{"cachedAt":1,"expiresAt":2,"item":{"id":"it","title":")" + nume + R"(","description":"A mill","categories":)" + categorii + "}}}}";
    };
    const std::string bunV2 = antet + Linie("1", laMoara, "bin/start.exe", intreg);
    const auto CuV2 = [&](const std::string& lista2) { return Cu(moara, {{jsonl, lista2}, {catalog, Titlu("The Old Mill")}}); };
    const V dinV2{L"The Old Mill|start.exe||"};
    const std::vector<Caz> cazuri{
        {"Epic's new list, and its catalog", CuV2(bunV2), L"Magazin\\Mill", dinV2},
        {"the same, with arguments", CuV2(antet + Linie("1", laMoara, "bin/start.exe", intreg + R"(,"launchCommand":"-epic 1")")), L"Magazin\\Mill", {L"The Old Mill|start.exe|-epic 1|"}},
        {"the last line of a game is the one that counts", CuV2(antet + Linie("1", laMoara, "mill.exe", intreg) + Linie("1", laMoara, "bin/start.exe", intreg)), L"Magazin\\Mill", dinV2},
        {"half of a line at the end", CuV2(bunV2 + Linie("1", laMoara, "mill.exe", intreg).substr(0, 60)), L"Magazin\\Mill", dinV2},
        {"it is to be updated, and may be played", CuV2(antet + Linie("1", laMoara, "bin/start.exe", R"(,"complete":false,"platform":"Windows","artifactId":"Mill")")), L"Magazin\\Mill", dinV2},
        {"it has not come yet", CuV2(antet + Linie("1", laMoara, "bin/gone.exe", R"(,"complete":false,"platform":"Windows","artifactId":"Mill")")), L"Altundeva", nimic},
        {"it was removed", CuV2(bunV2 + "{\"installationId\":\"1\",\"deleted\":true,\"writtenAt\":\"x\"}\n"), L"Altundeva", nimic},
        {"it was removed, and its line still says where it was", CuV2(bunV2 + Linie("1", laMoara, "bin/start.exe", intreg + R"(,"deleted":true)")), L"Altundeva", nimic},
        {"only an extension", CuV2(antet + Linie("2", laMoara, "bin/start.exe", intreg + R"(,"parentInstallationId":"1")")), L"Altundeva", nimic},
        {"an extension beside its game", CuV2(bunV2 + Linie("2", laMoara, "", intreg + R"(,"parentInstallationId":"1")")), L"Magazin\\Mill", dinV2},
        {"the Unreal Engine", CuV2(antet + Linie("1", laMoara, "bin/start.exe", R"(,"complete":true,"platform":"Windows","artifactId":"UE_5.7")")), L"Altundeva", nimic},
        {"what is made for the engine", CuV2(antet + Linie("1", laMoara, "bin/start.exe", intreg + R"(,"isFab":true)")), L"Altundeva", nimic},
        {"for another system", CuV2(antet + Linie("1", laMoara, "bin/start.exe", R"(,"complete":true,"platform":"Mac","artifactId":"Mill")")), L"Altundeva", nimic},
        {"an exe that is not in the folder", CuV2(antet + Linie("1", laMoara, "../Mill/bin/start.exe", intreg)), L"Altundeva", nimic},
        {"a program and no game", Cu(moara, {{jsonl, bunV2}, {catalog, Titlu("The Old Mill", R"([{"path":"software"}])")}}), L"Altundeva", nimic},
        {"another form of the list", CuV2("{\"version\":2}\n" + Linie("1", laMoara, "bin/start.exe", intreg)), L"Altundeva", nimic},
        {"a list without its first line", CuV2(Linie("1", laMoara, "bin/start.exe", intreg)), L"Altundeva", nimic},
        {"an empty list", CuV2(""), L"Altundeva", nimic},
        {"no catalog: the folder's name", Cu(moara, {{jsonl, bunV2}}), L"Magazin\\Mill", {L"Mill|start.exe||"}},
        {"a damaged catalog", Cu(moara, {{jsonl, bunV2}, {catalog, Titlu("The Old Mill").substr(0, 70)}}), L"Magazin\\Mill", {L"Mill|start.exe||"}},
        {"the lists of both launchers: the new one's", Cu(CuV2(bunV2), {{lista + L"1.item", Item("Mill of Old", laMoara, "mill.exe")}}), L"Magazin\\Mill", dinV2},
        {"both, and the program of the new one's is not there: the old one's", Cu(CuV2(antet + Linie("1", laMoara, "bin/gone.exe", intreg)), {{lista + L"1.item", Item("Mill of Old", laMoara, "mill.exe")}}), L"Magazin\\Mill",
         {L"Mill of Old|mill.exe||"}},
        {"both, and no catalog: the name is in the old one's", Cu(moara, {{jsonl, bunV2}, {lista + L"1.item", Item("Mill of Old", laMoara, "mill.exe", jocuri + R"(,"CatalogNamespace":"ns","CatalogItemId":"it","AppName":"Mill")")}}),
         L"Magazin\\Mill", {L"Mill of Old|start.exe||"}},
        {"both, and the old one's is about another game", Cu(moara, {{jsonl, bunV2}, {lista + L"1.item", Item("Another", laMoara, "mill.exe", jocuri + R"(,"CatalogNamespace":"ns","CatalogItemId":"it","AppName":"Other")")}}),
         L"Magazin\\Mill", {L"Mill|start.exe||"}},
        {"a game of Steam's in Epic's list is Steam's", {{L"Lib\\steamapps\\common\\Mill\\mill.exe", ""}, {L"Lib\\steamapps\\common\\Mill\\bin\\start.exe", ""},
          {L"Lib\\steamapps\\appmanifest_1.acf", "\"AppState\" { \"appid\" \"1\" \"name\" \"The Mill\" \"installdir\" \"Mill\" }"}, {catalog, Titlu("The Old Mill")},
          {jsonl, antet + Linie("1", "<d>\\\\Lib\\\\steamapps\\\\common\\\\Mill", "bin/start.exe", intreg)}}, L"Lib", {L"The Mill|mill.exe||"}},
        {"Epic, a good file: its name, and the exe it starts", Cu(ferma, {{lista + L"1.item", AlFermei("Star Farm: Harvest", protejat)}}), L"Epic Games", {L"Star Farm: Harvest|sf_protected.exe||"}},
        {"Epic, a damaged file", Cu(ferma, {{lista + L"1.item", AlFermei("Star Farm: Harvest", protejat).substr(0, 90)}}), L"Epic Games", dupaRegula},
        {"Epic, no file", ferma, L"Epic Games", dupaRegula},
        {"Epic, the exe it says is not there: it may be left from a game that is gone", Cu(ferma, {{lista + L"1.item", AlFermei("Another Farm", "gone.exe")}}), L"Epic Games", dupaRegula},
        {"Epic, it says that the uninstaller starts the game", Cu(ferma, {{e + L"unins000.exe", ""}, {lista + L"1.item", AlFermei("Another Farm", "unins000.exe")}}), L"Epic Games", dupaRegula},
        {"Epic, half of the game is not here yet", Cu(ferma, {{lista + L"1.item", AlFermei("Star Farm: Harvest", protejat, R"(,"bIsIncompleteInstall":true,"AppCategories":["games"])")}}), L"Epic Games", dupaRegula},
        {"Epic, with an extension in the same folder", Cu(ferma, {{lista + L"1.item", AlFermei("Star Farm: Harvest", protejat)}, {lista + L"2.item", AlFermei("Star Farm: Hats", "", R"(,"AppCategories":["games"],"AppName":"b","MainGameAppName":"a")")}}),
         L"Epic Games\\Star Farm", {L"Star Farm: Harvest|sf_protected.exe||"}},
        {"Epic, two games in one folder: neither is believed", Cu(ferma, {{lista + L"1.item", AlFermei("One", protejat)}, {lista + L"2.item", AlFermei("Two", "Star Farm.exe")}}), L"Epic Games", dupaRegula},
        {"Epic, a game without signs of one", {{L"Altele\\Moara\\m.exe", ""}, {lista + L"1.item", Item("The Mill", "<d>\\\\Altele\\\\Moara", "m.exe")}}, L"Altele", {L"The Mill|m.exe||"}},
        {"Epic, with arguments", {{L"Altele\\Moara\\m.exe", ""}, {L"Altele\\Moara\\main.pak", ""}, {lista + L"1.item", R"({"bIsApplication":true,"DisplayName":"The Mill","InstallLocation":"<d>\\Altele\\Moara","LaunchExecutable":"m.exe","LaunchCommand":"-epic 1","AppCategories":["games"]})"}},
         L"Altele", {L"The Mill|m.exe|-epic 1|"}},
        {"Epic, a file that speaks of the whole drive", {{L"Jocuri\\Moara\\m.exe", ""}, {L"Jocuri\\Moara\\main.pak", ""}, {lista + L"1.item", Item("The Drive", "<d>", "Jocuri\\\\Moara\\\\m.exe")}}, L"Jocuri", {L"Moara|m.exe||"}},
        {"Epic, another game in the folder of this one keeps its row", Cu(ferma, {{e + L"Moara\\Moara.exe", ""}, {e + L"Moara\\main.pak", ""}, {lista + L"1.item", AlFermei("Star Farm: Harvest", protejat)}}), L"Epic Games",
         {L"Moara|Moara.exe||", L"Star Farm: Harvest|sf_protected.exe||"}},
        // nothing else there says that it is a game: with a damaged file its folder still does, by the file's name; without the file it is not in the list
        {"Amazon, a good file", Cu(moara, {{m + L"fuel.json", combustibil.substr(0, combustibil.find("\"bin")) + R"("bin\\start.exe","Args":["-w"],"WorkingSubdirOverride":"data"}})"}}), L"Magazin\\Mill", {L"Mill|start.exe|-w|data"}},
        {"Amazon, a damaged file", Cu(moara, {{m + L"fuel.json", "{"}}), L"Magazin\\Mill", dinDosar},
        {"Amazon, no file", moara, L"Altundeva", nimic},
        {"Amazon, right among the downloads: the same", {{L"Downloads\\OldFarm.exe", ""}, {L"Downloads\\fuel.json", R"({"Main":{"Command":"OldFarm.exe"}})"}}, L"Downloads", {L"Old Farm|OldFarm.exe||"}},
        {"Amazon, in \"Content\" right on the Desktop: only its exe says what it is", {{L"Desktop\\Content\\OldFarm.exe", ""}, {L"Desktop\\Content\\fuel.json", R"({"Main":{"Command":"OldFarm.exe"}})"}}, L"Desktop",
         {L"Old Farm|OldFarm.exe||"}},
        {"EA, a good file", Cu(moara, {{m + L"__Installer\\installerdata.xml", bunEa}}), L"Magazin\\Mill", {L"Old Town\x2122|start.exe||"}},
        {"EA, a damaged file", Cu(moara, {{m + L"__Installer\\installerdata.xml", bunEa.substr(0, 200)}}), L"Magazin\\Mill", dinDosar},
        {"EA, no file", Cu(moara, {{m + L"__Installer\\x.txt", ""}}), L"Altundeva", nimic},
        {"EA, the exe it says is not there: only the name is taken", Cu(moara, {{m + L"__Installer\\installerdata.xml", Ea(Pornire1(reg + "gone.exe"))}}), L"Magazin\\Mill", {L"Old Town\x2122|mill.exe||"}},
        {"itch, its receipt", Cu(moara, {{m + L".itch\\receipt.json.gz", ""}}), L"Magazin\\Mill", dinDosar},
        {"itch, the receipt of before", Cu(moara, {{m + L".itch\\receipt.json", "damaged"}}), L"Magazin\\Mill", dinDosar},
        {"itch, no receipt", Cu(moara, {{m + L".itch\\x.txt", ""}}), L"Altundeva", nimic},
        {"itch, the exe a folder deeper, and nothing beside it", {{L"D2\\quest\\quest-win\\quest.exe", ""}, {L"D2\\quest\\quest-win\\harti.exe", ""}, {L"D2\\quest\\.itch\\receipt.json.gz", ""}}, L"D2", {L"quest|quest.exe||"}},
        {"itch, the exe in a folder called as the system's", {{L"D2\\quest\\Windows\\quest.exe", ""}, {L"D2\\quest\\.itch\\receipt.json.gz", ""}}, L"D2", {L"quest|quest.exe||"}},
        {"the same, in one that is skipped anywhere else", {{L"D2\\quest\\Boot\\quest.exe", ""}, {L"D2\\quest\\.itch\\receipt.json.gz", ""}}, L"D2", {L"quest|quest.exe||"}},
        {"Epic, the same, without its list", {{L"D2\\quest\\Client\\q1.exe", ""}, {L"D2\\quest\\.egstore\\x.manifest", ""}}, L"D2", {L"quest|q1.exe||"}},
        // known: itch has tools too, and what kind a thing is lies in the receipt, which is packed. Such a one is in the list
        {"itch and Epic, a game that is itself called as a folder that is skipped anywhere else", {{L"D2\\Support\\quest.exe", ""}, {L"D2\\Support\\.itch\\receipt.json.gz", ""}, {L"D2\\Recovery\\r1.exe", ""},
          {L"D2\\Recovery\\.egstore\\x.manifest", ""}, {L"D2\\Epic Online Services\\service.exe", ""}, {L"D2\\Epic Online Services\\.egstore\\x.manifest", ""}}, L"D2",
         {L"Recovery|r1.exe||", L"Support|quest.exe||"}},
        {"EA, its file writes a folder in other letters than the disk: still one row", {{L"Magazin\\Old Town\\Harbour\\harta.exe", ""}, {L"Magazin\\Old Town\\Harbour\\quest.exe", ""}, {L"Magazin\\Old Town\\Harbour\\main.pak", ""},
          {L"Magazin\\Old Town\\__Installer\\installerdata.xml", Ea(Pornire1(reg + "harbour\\quest.exe"))}}, L"Magazin", {L"Old Town\x2122|quest.exe||"}},
        {"itch, a tool", {{L"D2\\harta-mea\\harta-mea.exe", ""}, {L"D2\\harta-mea\\.itch\\receipt.json.gz", ""}}, L"D2", {L"harta-mea|harta-mea.exe||"}},
        {"Battle.net, its file beside the data", Cu(moara, {{m + L".build.info", ""}}), L"Magazin\\Mill", dinDosar},
        {"Battle.net, the file and no data", {{m + L"mill.exe", ""}, {m + L".build.info", ""}}, L"Altundeva", nimic},
        {"Battle.net, the data and no file", moara, L"Altundeva", nimic},
        {"the Xbox app, a good file: its helper starts the game", {{L"=" + xb + L"mill.exe", ""}, {xb + L"gamelaunchhelper.exe", ""}, {xb + L"MicrosoftGame.config", Xb("<Executable Name=\"mill.exe\"/>", "The Old Mill")}}, L"XboxGames",
         {L"The Old Mill|gamelaunchhelper.exe||"}},
        // a copy from another store may have the same file: without the Xbox app's helper beside it, it is only a sign
        {"the Xbox app's file and no helper", {{L"+" + xb + L"other.exe", ""}, {xb + L"mill.exe", ""}, {xb + L"MicrosoftGame.config", Xb("<Executable Name=\"mill.exe\"/>", "Another Mill")}}, L"XboxGames", {L"The Mill|other.exe||"}},
        {"the same beside the exe of another store's copy: one row", {{L"+Altele\\Quest\\Quest.exe", ""}, {L"Altele\\Quest\\steam_api64.dll", ""}, {L"Altele\\Quest\\game\\QuestGame.exe", ""},
          {L"Altele\\Quest\\game\\MicrosoftGame.config", Xb("<Executable Name=\"QuestGame.exe\"/>", "Quest: The Game")}}, L"Altele", {L"Quest|Quest.exe||"}},
        {"the Xbox app, the game's exe cannot be read", {{xb + L"mill.dat", ""}, {xb + L"gamelaunchhelper.exe", ""}, {xb + L"MicrosoftGame.config", Xb("<Executable Name=\"mill.exe\"/>", "ms-resource:x")}}, L"XboxGames",
         {L"The Mill|gamelaunchhelper.exe||"}},
        {"the Xbox app, a damaged file", {{xb + L"mill.exe", ""}, {xb + L"gamelaunchhelper.exe", ""}, {xb + L"MicrosoftGame.config", "<Game"}}, L"XboxGames", {L"The Mill|mill.exe||"}},
        {"the Xbox app, no file", {{xb + L"mill.exe", ""}, {xb + L"gamelaunchhelper.exe", ""}}, L"Altundeva", nimic},
        {"a game of EA that came from Steam: Steam's name, and the exe that EA's file says",
         {{L"Lib\\steamapps\\common\\Mill\\mill.exe", ""}, {L"Lib\\steamapps\\common\\Mill\\bin\\start.exe", ""}, {L"Lib\\steamapps\\common\\Mill\\__Installer\\installerdata.xml", bunEa},
          {L"Lib\\steamapps\\appmanifest_1.acf", "\"AppState\" { \"appid\" \"1\" \"name\" \"The Mill\" \"installdir\" \"Mill\" }"}}, L"Lib", {L"The Mill|start.exe||"}},
        {"a game of EA that came from Epic: Epic says what starts it", Cu(ferma, {{lista + L"1.item", AlFermei("Star Farm: Harvest", protejat)}, {e + L"__Installer\\installerdata.xml", Ea(Pornire1(reg + "Star Farm.exe"))}}), L"Epic Games",
         {L"Star Farm: Harvest|sf_protected.exe||"}},
        // the store names a launcher in one folder of the game's, and the game lies in another: one game, unless that folder has a name of its own
        {"the launcher that EA's file says, the game in a folder that says nothing", {{L"Magazin\\Old Town\\Launcher\\start.exe", ""}, {L"+Magazin\\Old Town\\Client\\quest.exe", ""}, {L"Magazin\\Old Town\\Client\\main.pak", ""},
          {L"Magazin\\Old Town\\__Installer\\installerdata.xml", Ea(Pornire1(reg + "Launcher\\start.exe"))}}, L"Magazin", {L"Old Town\x2122|start.exe||"}},
        {"the same, the game two such folders deep", {{L"Magazin\\Old Town\\Launcher\\start.exe", ""}, {L"+Magazin\\Old Town\\Game\\Bin\\quest.exe", ""}, {L"Magazin\\Old Town\\Game\\Bin\\main.pak", ""},
          {L"Magazin\\Old Town\\__Installer\\installerdata.xml", Ea(Pornire1(reg + "Launcher\\start.exe"))}}, L"Magazin", {L"Old Town\x2122|start.exe||"}},
        {"the same, in a folder with a name of its own: a second game", {{L"Magazin\\Old Town\\Launcher\\start.exe", ""}, {L"+Magazin\\Old Town\\Harbour\\quest.exe", ""}, {L"Magazin\\Old Town\\Harbour\\main.pak", ""},
          {L"Magazin\\Old Town\\__Installer\\installerdata.xml", Ea(Pornire1(reg + "Launcher\\start.exe"))}}, L"Magazin", {L"Harbour|quest.exe||", L"Old Town\x2122|start.exe||"}},
        // programs that keep other stores' games, not in Program Files
        {"Playnite", {{L"Unelte mari\\Playnite\\Playnite.DesktopApp.exe", ""}, {L"Unelte mari\\Playnite\\Playnite.FullscreenApp.exe", ""}, {L"Unelte mari\\Playnite\\Toolbox.exe", ""}, {L"Unelte mari\\Playnite\\SDL2.dll", ""},
          {L"Unelte mari\\Playnite\\SDL2_mixer.dll", ""}}, L"Unelte mari", {}},
        {"LaunchBox, with a game in its own folder for them", {{L"LaunchBox\\LaunchBox.exe", ""}, {L"LaunchBox\\BigBox.exe", ""}, {L"LaunchBox\\bass.dll", ""}, {L"LaunchBox\\Core\\LaunchBox.exe", ""}, {L"LaunchBox\\Core\\BigBox.exe", ""},
          {L"LaunchBox\\Core\\SDL2.dll", ""}, {L"LaunchBox\\Games\\Moara\\Moara.exe", ""}, {L"LaunchBox\\Games\\Moara\\main.pak", ""}}, L"LaunchBox", {L"Moara|Moara.exe||"}},
    };
    int nr = 0;
    for (const Caz& x : cazuri) {
        const std::wstring d = rad + L"\\stores\\" + std::to_wstring(++nr);
        std::string er, dJson;
        for (const char c : json::Utf8(d)) dJson += c == '\\' ? "\\\\" : std::string(1, c);
        bool pe64 = false;
        for (const auto& [cale, text] : x.fisiere) {
            const std::wstring f = d + L"\\" + (cale[0] == L'+' || cale[0] == L'=' ? cale.substr(1) : cale);
            pe64 = pe64 || cale[0] == L'=';
            std::string t = text;
            for (std::size_t p = t.find("<d>"); p != std::string::npos; p = t.find("<d>")) t.replace(p, 3, dJson);
            if (f.compare(f.size() - 4, 4, L".exe") == 0) AERO_CHECK(Copiaza(cale[0] == L'=' ? L"pe32p_x64_consola.bin" : L"pe32_x86_gui.bin", f, std::string(cale[0] == L'+' ? 4u << 20 : 0, '\0')));
            else if (t.empty()) AERO_CHECK(Gol(f));
            else AERO_CHECK(fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &er) && fs::ScrieFisier(f, t.data(), t.size(), &er));
        }
        for (const bool disc : {true, false}) {
            OptiuniScanare o;
            (disc ? o.discuri : o.dosare) = {disc ? d : d + L"\\" + x.pus};
            o.epic = d + L"\\ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests";
            o.epicNou = d + L"\\AppData\\Local\\com.epicgames.eglv2";
            StatScanare st;
            const std::vector<Joc> g = Scaneaza(o, &st);
            std::vector<Joc> citite;
            AERO_CHECK(DinJson(InJson(g), citite) && citite.size() == g.size() && Dubluri(g).empty() && Unelte(g).empty());
            AERO_CHECK(g.empty() || (g[0].tip == pe::Tip::Biti64) == pe64);
            V am;
            for (const Joc& k : citite) {  // as it is after the launcher is started again
                am.push_back(k.nume + L"|" + k.exe.substr(k.exe.find_last_of(L'\\') + 1) + L"|" + k.argumente + L"|" + (k.pornire.empty() ? L"" : k.pornire == k.dosar ? L"." : k.pornire.substr(k.dosar.size() + 1)));
                Pornire p;
                const SHELLEXECUTEINFOW si = DePornit(k, nullptr, fs::Raspunde, p);
                AERO_CHECK(si.lpFile && k.exe == si.lpFile && (k.argumente.empty() ? !si.lpParameters : si.lpParameters && k.argumente == si.lpParameters));
            }
            AERO_CHECK(am == x.randuri);
            if (am != x.randuri) {
                std::printf("  stores, %s, %s:\n", x.ce, disc ? "a drive" : "a folder");
                for (const std::wstring& r : am) std::printf("    %ls\n", r.c_str());
            }
            for (std::size_t n = 1; n < st.dosare; ++n) {
                OptiuniScanare u = o;
                u.opresteDupa = n;
                AERO_CHECK(ToateIn(Scaneaza(u), g));
            }
        }
    }

    // Epic's new list: its number for the game, the size that is not read any more, and what a broken line in the middle costs (only itself)
    CatalogEpic alCui;
    DinCatalogEpic(Titlu(" The Old Mill "), alCui);
    AERO_CHECK(alCui.size() == 1 && alCui["it"].nume == L"The Old Mill" && alCui["it"].joc);
    for (const std::string& rau : {std::string(), std::string("[]"), std::string("{\"items\":[1]}"), std::string("{\"items\":{\"a\":1,\"b\":{\"item\":\"x\"}}}")}) {
        CatalogEpic gol;
        DinCatalogEpic(rau, gol);
        AERO_CHECK(gol.empty());
    }
    const std::string rand1 = Linie("1", "D:\\\\Mill", "bin/start.exe", intreg), rand2 = Linie("2", "D:/Quest/", "q.exe", R"(,"platform":"Windows","artifactId":"a b")");
    std::vector<JocEpic> noi = JocuriEpicNou(antet + rand1 + "{\"installationId\"\r\n\r\n[]\n{\"x\":1}\n" + rand2, alCui);
    AERO_CHECK(noi.size() == 2 && noi[0].id == "ns:it:Mill" && noi[0].dosar == L"D:\\Mill" && noi[0].exe == L"bin\\start.exe" && noi[0].nume == L"The Old Mill" && noi[1].id.empty() && noi[1].dosar == L"D:\\Quest");
    AERO_CHECK(JocuriEpicNou(antet + rand1 + std::string(1000, '\n'), {}).size() == 1 && JocuriEpicNou(antet + rand1 + std::string(kMaxListaEpic, ' '), {}).empty());
    for (const char* rau : {"C:Mill", "\\\\\\\\server\\\\Mill", "..\\\\Mill", ""}) AERO_CHECK(JocuriEpicNou(antet + Linie("1", rau, "a.exe", intreg), {}).empty());

    // the address a store starts its game by: only from an id that is exactly one, because Windows opens it
    AERO_CHECK(AdresaPornire(Magazin::Steam, "620") == L"steam://rungameid/620");
    AERO_CHECK(AdresaPornire(Magazin::Epic, "a.b:0-1_2:Quest") == L"com.epicgames.launcher://apps/a.b%3A0-1_2%3AQuest?action=launch&silent=true");
    for (const char* rau : {"", "62a", "-1", "6 2", "620/", "620&x=1", "620\"", "123456789012345678901", "a:b:c"}) AERO_CHECK(AdresaPornire(Magazin::Steam, rau).empty());
    for (const char* rau : {"", "a", "a:b", "a:b:", ":b:c", "a::c", "a:b:c:d", "a:b:c d", "a:b:c/..", "a:b:c?x", "a:b:c%20", "a:b:c&d", "a:b:\xC8\x99", "620"}) AERO_CHECK(AdresaPornire(Magazin::Epic, rau).empty());
    AERO_CHECK(AdresaPornire(Magazin::Epic, "a:b:" + std::string(101, 'c')).empty() && !AdresaPornire(Magazin::Epic, "a:b:" + std::string(100, 'c')).empty());
    for (const Magazin s : {Magazin::Niciunul, Magazin::Gog, Magazin::Ea, Magazin::Amazon, Magazin::Itch, Magazin::BattleNet, Magazin::Xbox}) AERO_CHECK(AdresaPornire(s, "620").empty() && AdresaPornire(s, "a:b:c").empty());
    AERO_CHECK(JocDinItem(Item("x", "D:\\\\x", "x.exe", jocuri + R"(,"CatalogNamespace":"ns","CatalogItemId":"it","AppName":"Quest")"), i) && i.id == "ns:it:Quest");
    AERO_CHECK(JocDinItem(Item("x", "D:\\\\x", "x.exe", jocuri + R"(,"CatalogNamespace":"n s","CatalogItemId":"it","AppName":"Quest")"), i) && i.id.empty() && JocDinItem(Item("x", "D:\\\\x", "x.exe", jocuri), i) && i.id.empty());
    // chosen, remembered, and what "Play" opens then. A list that somebody has changed by hand gives no other address
    std::vector<Joc> alese(4), dupa;
    const std::vector<std::pair<Magazin, std::string>> id{{Magazin::Steam, "620"}, {Magazin::Epic, "a:b:c"}, {Magazin::Steam, ""}, {Magazin::Gog, "7"}};
    for (std::size_t n = 0; n < alese.size(); ++n) {
        alese[n].nume = L"Quest";
        alese[n].exe = L"E:\\Quest\\quest.exe";
        alese[n].dosar = L"E:\\Quest";
        alese[n].magazin = id[n].first;
        alese[n].idMagazin = id[n].second;
        AERO_CHECK(CheieMagazin(alese[n]).empty());  // the store's own program is not on this PC
        alese[n].clientAici = true;
    }
    AERO_CHECK(CheieMagazin(alese[0]) == "steam:620" && CheieMagazin(alese[1]) == "epic:a:b:c" && CheieMagazin(alese[2]).empty() && CheieMagazin(alese[3]).empty());
    AlegePornirea(alese, {"steam:620", "epic:a:b", "steam:", "gog:7", ""});
    AERO_CHECK(alese[0].prinMagazin && !alese[1].prinMagazin && !alese[2].prinMagazin && !alese[3].prinMagazin);
    AERO_CHECK(DinJson(InJson(alese), dupa) && dupa.size() == 4 && dupa[0].idMagazin == "620" && dupa[1].idMagazin == "a:b:c" && dupa[3].idMagazin.empty() && !dupa[0].prinMagazin);  // the choice is in the settings
    std::string stricat = InJson(alese);
    stricat.replace(stricat.find("620"), 3, "62&");
    AERO_CHECK(DinJson(stricat, dupa) && dupa.size() == 4 && dupa[0].idMagazin.empty() && CheieMagazin(dupa[0]).empty());
    const auto Nimic = [](const std::wstring&) { return false; };
    const Pornire prin = CePorneste(alese[0], Nimic), direct = CePorneste(alese[1], Nimic);
    AERO_CHECK(prin.fisier == L"steam://rungameid/620" && prin.dosar.empty() && prin.argumente.empty() && direct.fisier == alese[1].exe && direct.dosar == L"E:\\Quest");
    alese[2].prinMagazin = true;  // no address: the game itself is started
    AERO_CHECK(CePorneste(alese[2], Nimic).fisier == alese[2].exe);
    AlegePornirea(alese, {});
    AERO_CHECK(!alese[0].prinMagazin && CePorneste(alese[0], Nimic).fisier == alese[0].exe);

    // the store's name is shown only where two rows are called the same, whatever the letters and the signs, and only when it is known
    for (const Magazin s : {Magazin::Steam, Magazin::Gog, Magazin::Epic, Magazin::Ea, Magazin::Amazon, Magazin::Itch, Magazin::BattleNet, Magazin::Xbox})
        AERO_CHECK(DinCod(Cod(s)) == s && !std::wstring(Nume(s)).empty());
    AERO_CHECK(DinCod("") == Magazin::Niciunul && DinCod("Steam") == Magazin::Niciunul && std::string(Cod(Magazin::Niciunul)).empty() && std::wstring(Nume(Magazin::Niciunul)).empty());
    std::vector<Joc> lista2;
    for (const auto& [nume, magazin] : std::vector<std::pair<const wchar_t*, Magazin>>{{L"Old Quest", Magazin::Steam}, {L"OLD QUEST\x2122", Magazin::Epic}, {L"Old Quest", Magazin::Niciunul}, {L"Old Quest 2", Magazin::Gog}, {L"!!", Magazin::Gog}, {L"??", Magazin::Steam}}) {
        Joc k;
        k.nume = nume;
        k.magazin = magazin;
        k.cuMagazin = magazin == Magazin::Gog;  // what it was before says nothing
        lista2.push_back(k);
    }
    ArataMagazinele(lista2);
    AERO_CHECK(lista2[0].cuMagazin && lista2[1].cuMagazin && !lista2[2].cuMagazin && !lista2[3].cuMagazin && !lista2[4].cuMagazin && !lista2[5].cuMagazin);
    lista2.pop_back();
    lista2.erase(lista2.begin() + 1, lista2.begin() + 3);  // the other copies are gone
    ArataMagazinele(lista2);
    AERO_CHECK(std::none_of(lista2.begin(), lista2.end(), [](const Joc& k) { return k.cuMagazin; }));
    // which store a game is from: by what lies in its folder, also after the launcher is started again
    struct Semnul {
        std::wstring dosar;
        V semne;
        Magazin al;
    };
    std::string er;
    nr = 0;
    for (const Semnul& s : std::vector<Semnul>{{L"Mill", {L"main.pak"}, Magazin::Niciunul},
                                               {L"Mill", {L".egstore\\x.manifest"}, Magazin::Epic},
                                               {L"Mill", {L"goggame-1.info"}, Magazin::Gog},
                                               {L"Mill", {L"fuel.json"}, Magazin::Amazon},
                                               {L"Mill", {L"MicrosoftGame.config"}, Magazin::Niciunul},
                                               {L"Mill", {L"MicrosoftGame.config", L"gamelaunchhelper.exe"}, Magazin::Xbox},
                                               {L"Mill\\win", {L"main.pak", L"..\\.itch\\receipt.json"}, Magazin::Itch},  // its folder is a deeper one
                                               {L"Games\\Mill", {L"main.pak", L"..\\.itch\\receipt.json"}, Magazin::Niciunul},
                                               {L"Downloads\\Mill", {L"main.pak", L"..\\.itch\\receipt.json"}, Magazin::Niciunul},
                                               {L"Mill\\win", {L"main.pak", L"..\\goggame-1.info"}, Magazin::Niciunul},
                                               {L"Mill", {L".itch\\receipt.json.gz"}, Magazin::Itch},
                                               {L"Mill", {L".itch\\receipt.json"}, Magazin::Itch},
                                               {L"Mill", {L".itch\\x.txt", L"main.pak"}, Magazin::Niciunul},
                                               {L"Mill", {L".build.info", L"Data\\x"}, Magazin::BattleNet},
                                               {L"Mill", {L".build.info", L"main.pak"}, Magazin::Niciunul},
                                               {L"Mill", {L"__Installer\\installerdata.xml"}, Magazin::Ea},
                                               {L"Mill", {L"__Installer\\x.txt", L"main.pak"}, Magazin::Niciunul},
                                               {L"Mill", {L"__Installer\\installerdata.xml", L".egstore\\x.manifest"}, Magazin::Epic},
                                               {L"Lib\\steamapps\\common\\Mill", {L"__Installer\\installerdata.xml"}, Magazin::Steam},
                                               {L"Lib\\steamapps\\common\\Mill", {L"main.pak"}, Magazin::Steam}}) {
        const std::wstring d = rad + L"\\stores\\from" + std::to_wstring(++nr), unde = d + L"\\" + s.dosar + L"\\";
        bool facut = Copiaza(L"pe32_x86_gui.bin", unde + L"mill.exe");
        for (const std::wstring& f : s.semne) facut = facut && Gol(unde + f);
        OptiuniScanare o;
        o.discuri = {d};
        std::vector<Joc> citite;
        AERO_CHECK(facut && DinJson(InJson(Scaneaza(o)), citite) && citite.size() == 1 && citite[0].magazin == s.al);
        if (citite.size() == 1 && citite[0].magazin != s.al) std::printf("  a game with %ls: from \"%s\"\n", s.semne[0].c_str(), Cod(citite[0].magazin));
    }
    // Steam's number and Epic's names for the game, from their files to the row; of a folder that two of Steam's games share, none
    const auto CuFisier = [&](const std::wstring& f, const std::string& t) { return fs::CreeazaDosare(f.substr(0, f.find_last_of(L'\\')), &er) && fs::ScrieFisier(f, t.data(), t.size(), &er); };
    const std::wstring nrs = rad + L"\\stores\\ids", comun = nrs + L"\\d\\Lib\\steamapps\\";
    std::string dj;
    for (const char c : json::Utf8(nrs + L"\\d")) dj += c == '\\' ? "\\\\" : std::string(1, c);
    const auto Acf = [](const char* nr2, const char* nume, const char* dosar) { return std::string("\"AppState\" { \"appid\" \"") + nr2 + "\" \"name\" \"" + nume + "\" \"installdir\" \"" + dosar + "\" }"; };
    bool toate = Copiaza(L"pe32_x86_gui.bin", nrs + L"\\d\\Mill\\mill.exe") && Copiaza(L"pe32_x86_gui.bin", comun + L"common\\Quest\\quest.exe") && Copiaza(L"pe32_x86_gui.bin", comun + L"common\\Moon\\m.exe");
    toate = toate && CuFisier(comun + L"appmanifest_1.acf", Acf("41", "The Quest", "Quest")) && CuFisier(comun + L"appmanifest_2.acf", Acf("42", "One", "Moon")) && CuFisier(comun + L"appmanifest_3.acf", Acf("43", "Two", "Moon"));
    toate = toate && CuFisier(nrs + L"\\items\\1.item", Item("The Mill", dj + "\\\\Mill", "mill.exe", jocuri + R"(,"CatalogNamespace":"ns","CatalogItemId":"it","AppName":"Mill")"));
    OptiuniScanare oi;
    oi.discuri = {nrs + L"\\d"};
    oi.epic = nrs + L"\\items";
    const std::vector<Joc> cuNr = Scaneaza(oi);
    const Joc *const moaraDinLista = Gaseste(cuNr, L"The Mill"), *const quest = Gaseste(cuNr, L"The Quest"), *const luna = Gaseste(cuNr, L"Moon");
    AERO_CHECK(toate && cuNr.size() == 3 && moaraDinLista && moaraDinLista->idMagazin == "ns:it:Mill" && quest && quest->idMagazin == "41" && luna && luna->idMagazin.empty() && luna->magazin == Magazin::Steam);
    // Neither store's program is here, so nothing can be started through it. Then both are, where they are installed: seen by the walk itself
    const auto Aici = [](const std::vector<Joc>& v) { return std::count_if(v.begin(), v.end(), [](const Joc& k) { return k.clientAici; }); };
    AERO_CHECK(Aici(cuNr) == 0);
    const std::wstring steamExe = nrs + L"\\d\\Lib\\steam.exe", epicExe = nrs + L"\\d\\Program Files (x86)\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", epicExe));
    StatScanare sc1, sc2;
    std::vector<Joc> cuClienti = Scaneaza(oi, &sc1);
    AERO_CHECK(cuClienti.size() == 3 && Aici(cuClienti) == 1 && Gaseste(cuClienti, L"The Mill")->clientAici && sc1.clientEpic == epicExe && sc1.clientSteam.empty());
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", steamExe) && Gol(nrs + L"\\d\\Lib\\steamclient.dll"));
    cuClienti = Scaneaza(oi, &sc1);
    AERO_CHECK(cuClienti.size() == 3 && Aici(cuClienti) == 3 && sc1.clientSteam == steamExe);
    std::vector<Joc> dinLista;
    AERO_CHECK(DinJson(InJson(cuClienti), dinLista) && Aici(dinLista) == 3 && CheieMagazin(*Gaseste(dinLista, L"The Quest")) == "steam:41");
    // only a game's folder is searched: the programs are where the last search saw them, or where Windows says that Steam is, and only while they are there
    OptiuniScanare doarDosar;
    doarDosar.dosare = {comun + L"common\\Quest"};
    AERO_CHECK(Aici(Scaneaza(doarDosar)) == 0);
    doarDosar.clientSteam = steamExe;
    AERO_CHECK(Aici(Scaneaza(doarDosar, &sc2)) == 1 && sc2.clientSteam == steamExe);
    doarDosar.clientSteam = nrs + L"\\gone\\steam.exe";
    AERO_CHECK(Aici(Scaneaza(doarDosar, &sc2)) == 0 && sc2.clientSteam.empty());
    doarDosar.steam = nrs + L"\\d\\Lib";
    AERO_CHECK(Aici(Scaneaza(doarDosar)) == 1);
    // Epic's new launcher is installed for one user, in a folder that no walk goes into: it is looked for where it is
    OptiuniScanare cuNou;
    cuNou.dosare = {nrs + L"\\d\\Mill"};
    cuNou.epicNou = nrs + L"\\v2";
    cuNou.programEpicNou = nrs + L"\\user\\EpicGamesLauncher.exe";
    AERO_CHECK(CuFisier(nrs + L"\\v2\\installations.jsonl", antet + Linie("1", dj + "\\\\Mill", "mill.exe", intreg)));
    std::vector<Joc> alUserului = Scaneaza(cuNou, &sc2);
    AERO_CHECK(alUserului.size() == 1 && alUserului[0].idMagazin == "ns:it:Mill" && alUserului[0].magazin == Magazin::Epic && !alUserului[0].clientAici && sc2.clientEpic.empty());
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", cuNou.programEpicNou));
    alUserului = Scaneaza(cuNou, &sc2);
    AERO_CHECK(alUserului.size() == 1 && alUserului[0].clientAici && CheieMagazin(alUserului[0]) == "epic:ns:it:Mill" && sc2.clientEpic == cuNou.programEpicNou);
    // a search that was stopped before it came to the store's program: what was known of it stays
    StatScanare oprit;
    oprit.oprita = oprit.opritaDeUtilizator = true;
    AERO_CHECK(Aici(DupaScanare(cuNr, cuClienti, true, oprit, oi)) == 3 && Aici(DupaScanare(cuNr, cuClienti, true, StatScanare(), oi)) == 0 && Aici(DupaScanare(cuNr, cuNr, true, oprit, oi)) == 0);
    // nor does a whole search that was only to look in the person's folders say that the program is gone
    AERO_CHECK(Aici(DupaScanare(cuNr, cuClienti, false, StatScanare(), oi)) == 3 && Aici(DupaScanare(cuNr, cuNr, false, StatScanare(), oi)) == 0);
    // A search that did not reach its end: the row of before, with the program that the rule had chosen, does not stay beside the one that the store's file names now. Another
    // game's stays, and so does one in the same folder when no store has spoken
    std::vector<Joc> dinainte(2);
    dinainte[0].nume = L"Mill";
    dinainte[0].exe = nrs + L"\\d\\Mill\\other.exe";
    dinainte[0].dosar = nrs + L"\\D\\Mill\\";
    dinainte[1].nume = L"Mill 2";
    dinainte[1].exe = nrs + L"\\d\\Mill 2\\mill2.exe";
    dinainte[1].dosar = nrs + L"\\d\\Mill 2";
    dinainte[0].sursa = dinainte[1].sursa = Sursa::Disc;
    StatScanare limita;
    limita.limite = {nrs + L"\\d"};
    std::vector<Joc> acum = cuNr;
    AERO_CHECK(DupaScanare(acum, dinainte, true, limita, oi).size() == 4 && InlocuitDeMagazin(acum, dinainte[0].exe) && !InlocuitDeMagazin(acum, dinainte[1].exe) && !InlocuitDeMagazin(acum, quest->exe));
    for (Joc& k : acum) k.spusDeMagazin = false;
    AERO_CHECK(DupaScanare(acum, dinainte, true, limita, oi).size() == 5 && !InlocuitDeMagazin(acum, dinainte[0].exe));
    // a store's file right in a place for games speaks of its own game only
    std::vector<Joc> inGames(1);
    inGames[0].exe = L"D:\\Games\\mill.exe";
    inGames[0].dosar = L"D:\\Games";
    inGames[0].spusDeMagazin = true;
    AERO_CHECK(!InlocuitDeMagazin(inGames, L"D:\\Games\\Alfa\\Alfa.exe"));
    inGames[0].dosar = L"D:\\Games\\Alfa";
    AERO_CHECK(InlocuitDeMagazin(inGames, L"D:\\Games\\Alfa\\Alfa.exe"));
    // a shortcut to a game has the store of the folder it leads into
    AERO_CHECK(fs::CreeazaDosare(nrs + L"\\desk", &er) && Scurtatura(nrs + L"\\desk\\My Quest.lnk", comun + L"common\\Quest\\quest.exe"));
    oi.desktopGames = true;
    oi.desktopGamesCale = nrs + L"\\desk";
    const std::vector<Joc> cuLnk = Scaneaza(oi);
    AERO_CHECK(cuLnk.size() == 3 && Gaseste(cuLnk, L"My Quest") && Gaseste(cuLnk, L"My Quest")->idMagazin == "41");
    // one to its editor has none: Steam would start the game
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", comun + L"common\\Quest\\QuestEditor.exe") && Scurtatura(nrs + L"\\desk\\Maps.lnk", comun + L"common\\Quest\\QuestEditor.exe"));
    const std::vector<Joc> cuHarti = Scaneaza(oi);
    AERO_CHECK(cuHarti.size() == 4 && Gaseste(cuHarti, L"Maps") && CheieMagazin(*Gaseste(cuHarti, L"Maps")).empty() && CheieMagazin(*Gaseste(cuHarti, L"My Quest")) == "steam:41");
    const std::wstring sc = rad + L"\\stores\\shortcut";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", sc + L"\\d\\Epic Games\\Mill\\mill.exe") && Copiaza(L"pe32_x86_gui.bin", sc + L"\\d\\Epic Games\\Mill\\start.exe") && Gol(sc + L"\\d\\Epic Games\\Mill\\.egstore\\x.manifest") &&
               fs::CreeazaDosare(sc + L"\\desk", &er) && Scurtatura(sc + L"\\desk\\My Mill.lnk", sc + L"\\d\\Epic Games\\Mill\\start.exe"));
    OptiuniScanare os;
    os.desktopGames = true;
    os.desktopGamesCale = sc + L"\\desk";
    os.discuri = {sc + L"\\d"};
    const std::vector<Joc> alui = Scaneaza(os);
    AERO_CHECK(alui.size() == 1 && alui[0].sursa == Sursa::Scurtatura && alui[0].magazin == Magazin::Epic);
}

// Lists of shortcuts as people have them, each on a drive of its own: how many are found, to be looked at, missed. A row is one game, so what shares it is never
// counted as found
void TestListe(const std::wstring& rad) {
    struct Lista {
        const char* ce;
        std::vector<std::wstring> fisiere;
        std::vector<std::pair<std::wstring, std::wstring>> spre;  // what each shortcut leads to, and with what arguments ("@..." = no arguments, started in that folder)
        std::size_t randuri, gasite, deVazut, lipsesc;
    };
    const std::wstring dosbox = L"Program Files (x86)\\DOSBox-0.74-3\\", J = L"Jocuri\\";
    std::vector<Lista> liste{
        {"five games in one DOSBox", {dosbox + L"DOSBox.exe", dosbox + L"SDL.dll", dosbox + L"SDL_net.dll", L"Dos\\A\\A.EXE", L"Dos\\B\\B.EXE"},
         {{dosbox + L"DOSBox.exe", L"-conf a"}, {dosbox + L"DOSBox.exe", L"-conf b"}, {dosbox + L"DOSBox.exe", L"-conf c"}, {dosbox + L"DOSBox.exe", L"-conf d"}, {dosbox + L"DOSBox.exe", L"-conf e"}}, 1, 1, 4, 0},
        {"three games in one ScummVM", {J + L"ScummVM\\scummvm.exe", J + L"ScummVM\\SDL2.dll", J + L"Vechi\\a\\A.000"},
         {{J + L"ScummVM\\scummvm.exe", L"a"}, {J + L"ScummVM\\scummvm.exe", L"b"}, {J + L"ScummVM\\scummvm.exe", L"c"}}, 1, 1, 2, 0},
        {"one exe, four games by its arguments", {J + L"Quest\\quest.exe", J + L"Quest\\mss32.dll", J + L"Quest\\a\\a.wad"},
         {{J + L"Quest\\quest.exe", L""}, {J + L"Quest\\quest.exe", L"-game a"}, {J + L"Quest\\quest.exe", L"-game b"}, {J + L"Quest\\quest.exe", L"-game c"}}, 1, 1, 3, 0},
        {"two games in one Bin", {J + L"Quest HD\\Bin\\QuestHD.exe", J + L"Quest HD\\Bin\\QuestHD_2.exe", J + L"Quest HD\\Bin\\binkw32.dll"},
         {{J + L"Quest HD\\Bin\\QuestHD.exe", L""}, {J + L"Quest HD\\Bin\\QuestHD_2.exe", L""}}, 1, 1, 1, 0},
        {"DOSBox above the games, a .bat in each",
         {L"Dos\\DOSBox.exe", L"Dos\\SDL.dll", L"Dos\\SDL_net.dll", L"Dos\\A\\A.EXE", L"Dos\\A\\joc.bat", L"Dos\\B\\B.EXE", L"Dos\\B\\joc.bat", L"Dos\\C\\C.EXE", L"Dos\\C\\joc.bat"},
         {{L"Dos\\A\\joc.bat", L""}, {L"Dos\\B\\joc.bat", L""}, {L"Dos\\C\\joc.bat", L""}}, 1, 0, 3, 0},
        {"a folder for a kind, a helper beside three games without signs",
         {J + L"Strategie\\dxw.exe", J + L"Strategie\\ddraw.dll", J + L"Strategie\\A\\unu.exe", J + L"Strategie\\B\\doi.exe", J + L"Strategie\\C\\trei.exe"},
         {{J + L"Strategie\\A\\unu.exe", L""}, {J + L"Strategie\\B\\doi.exe", L""}, {J + L"Strategie\\C\\trei.exe", L""}}, 1, 0, 3, 0},
        {"a folder for a year, one game in \"Game\", two without signs", {J + L"1998\\Game\\quest.exe", J + L"1998\\Game\\main.pak", J + L"1998\\B\\doi.exe", J + L"1998\\C\\trei.exe"},
         {{J + L"1998\\Game\\quest.exe", L""}, {J + L"1998\\B\\doi.exe", L""}, {J + L"1998\\C\\trei.exe", L""}}, 1, 1, 2, 0},
        {"a collection with a menu",
         {J + L"Colectie\\Colectie.exe", J + L"Colectie\\bass.dll", J + L"Colectie\\A\\start1.exe", J + L"Colectie\\A\\main.pak", J + L"Colectie\\B\\start2.exe", J + L"Colectie\\B\\main.pak",
          J + L"Colectie\\C\\start3.exe", J + L"Colectie\\C\\main.pak"},
         {{J + L"Colectie\\A\\start1.exe", L""}, {J + L"Colectie\\B\\start2.exe", L""}, {J + L"Colectie\\C\\start3.exe", L""}}, 1, 0, 3, 0},
        {"a game in \"Game\", others beside it: the shortcut leads to its other exe",
         {J + L"Alfa\\Alfa.exe", J + L"Alfa\\main.pak", J + L"Beta\\Beta.exe", J + L"Beta\\main.pak", J + L"Game\\quest.exe", J + L"Game\\main.pak", J + L"Game\\quest_dx11.exe"},
         {{J + L"Alfa\\Alfa.exe", L""}, {J + L"Beta\\Beta.exe", L""}, {J + L"Game\\quest_dx11.exe", L""}}, 3, 3, 0, 0},
        {"a launcher right in the game's folder, its exe in \"bin\"", {J + L"Civ\\Launcher.exe", J + L"Civ\\bin\\Civ.exe", J + L"Civ\\bin\\binkw32.dll"}, {{J + L"Civ\\Launcher.exe", L""}}, 1, 1, 0, 0},
        {"a game in \"Game\\bin\", others beside it: the shortcut leads to its launcher, in \"Game\"",
         {J + L"Alfa\\Alfa.exe", J + L"Alfa\\main.pak", J + L"Beta\\Beta.exe", J + L"Beta\\main.pak", J + L"Game\\bin\\quest.exe", J + L"Game\\bin\\main.pak", J + L"Game\\quest_launcher.exe"},
         {{J + L"Alfa\\Alfa.exe", L""}, {J + L"Beta\\Beta.exe", L""}, {J + L"Game\\quest_launcher.exe", L""}}, 3, 3, 0, 0},
        {"five games in one DOSBox, each started in its own folder",
         {dosbox + L"DOSBox.exe", dosbox + L"SDL.dll", dosbox + L"SDL_net.dll", L"Dos\\A\\A.EXE", L"Dos\\B\\B.EXE", L"Dos\\C\\C.EXE", L"Dos\\D\\D.EXE", L"Dos\\E\\E.EXE"},
         {{dosbox + L"DOSBox.exe", L"@Dos\\A"}, {dosbox + L"DOSBox.exe", L"@Dos\\B"}, {dosbox + L"DOSBox.exe", L"@Dos\\C"}, {dosbox + L"DOSBox.exe", L"@Dos\\D"}, {dosbox + L"DOSBox.exe", L"@Dos\\E"}}, 1, 1, 4, 0},
        {"a game inside a game",
         {J + L"Alfa\\Alfa.exe", J + L"Alfa\\main.pak", J + L"Alfa\\mp\\AlfaMP.exe", J + L"Alfa\\Addon\\Gama\\Gama.exe", J + L"Alfa\\Addon\\Gama\\main.pak"},
         {{J + L"Alfa\\Alfa.exe", L""}, {J + L"Alfa\\mp\\AlfaMP.exe", L""}, {J + L"Alfa\\Addon\\Gama\\Gama.exe", L""}}, 2, 2, 1, 0}};
    const auto Fa = [](const std::wstring& disc, const std::vector<std::wstring>& fisiere) {
        bool facut = true;
        for (const std::wstring& fis : fisiere) {
            const std::wstring c = disc + L"\\" + fis, coada = fis.size() > 4 ? fis.substr(fis.size() - 4) : L"";
            facut = facut && (coada == L".exe" || coada == L".EXE" ? Copiaza(L"pe32_x86_gui.bin", c) : Gol(c));
        }
        return facut;
    };
    // four PCs with 300 shortcuts: 250 games that are found, in folders for years, on a drive that is made once for all of them; and 50 of one kind on another
    const std::size_t mici = liste.size();
    const std::wstring comun = rad + L"\\liste\\comun";
    std::vector<std::wstring> aleLui;
    std::vector<DinLista> spreComun;
    for (int i = 0; i < 250; ++i) {
        const std::wstring joc = J + std::to_wstring(1995 + i % 15) + L"\\Quest " + std::to_wstring(i) + (i % 3 ? L"\\" : L"\\bin\\"), exe = joc + (i % 3 ? L"start.exe" : L"play.exe");
        aleLui.push_back(exe);
        aleLui.push_back(joc + (i % 3 ? L"main.pak" : L"binkw32.dll"));
        spreComun.push_back({L"Q" + std::to_wstring(i), comun + L"\\" + exe, L""});
    }
    AERO_CHECK(Fa(comun, aleLui));
    for (int fel = 0; fel < 4; ++fel) {
        Lista x{fel == 0 ? "300, 50 of them in one DOSBox" : fel == 3 ? "300, 50 of them in one DOSBox, each started in its own folder" : fel == 1 ? "300, 50 of them a .bat below DOSBox" : "300, 50 of them small games, ten in a folder", {}, {}, 0, 0, 0, 0};
        for (int i = 0; i < 50; ++i) {
            const std::wstring nr = std::to_wstring(i), zece = J + L"Mici " + std::to_wstring(i / 10) + L"\\";
            if (fel == 2) {
                x.fisiere.push_back(zece + L"mic" + nr + L".exe");
                if (i % 10 == 0) x.fisiere.push_back(zece + L"bass.dll");
                x.spre.push_back({zece + L"mic" + nr + L".exe", L""});
            } else {
                x.fisiere.push_back(L"Dos\\J" + nr + (fel != 1 ? L"\\JOC.EXE" : L"\\joc.bat"));
                if (fel != 1) x.spre.push_back({dosbox + L"DOSBox.exe", (fel == 0 ? L"-conf " : L"@Dos\\J") + nr});
                else x.spre.push_back({L"Dos\\J" + nr + L"\\joc.bat", L""});
            }
        }
        const std::wstring unde = fel != 1 ? dosbox : L"Dos\\";
        if (fel != 2)
            for (const wchar_t* fis : {L"DOSBox.exe", L"SDL.dll", L"SDL_net.dll"}) x.fisiere.push_back(unde + fis);
        x.randuri = fel == 2 ? 255 : 251;
        x.gasite = fel == 2 ? 255 : fel == 1 ? 250 : 251;
        x.deVazut = 300 - x.gasite;
        liste.push_back(std::move(x));
    }
    for (std::size_t i = 0; i < liste.size(); ++i) {
        const Lista& x = liste[i];
        const std::wstring disc = rad + L"\\liste\\" + std::to_wstring(i);
        AERO_CHECK(Fa(disc, x.fisiere));
        std::vector<DinLista> scurtaturi;
        OptiuniScanare o;
        o.discuri = {disc};
        if (i >= mici) {
            scurtaturi = spreComun;
            o.discuri.push_back(comun);
        }
        for (const auto& [unde, arg] : x.spre) {
            const bool loc = !arg.empty() && arg[0] == L'@';
            scurtaturi.push_back({L"S" + std::to_wstring(scurtaturi.size()), disc + L"\\" + unde, loc ? L"" : arg, FelLista::Scurtatura, loc ? disc + L"\\" + arg.substr(1) : L""});
        }
        const std::vector<Joc> randuri = Scaneaza(o);
        const Potrivire z = Potriveste(scurtaturi, randuri, o.discuri);
        const bool bine = randuri.size() == x.randuri && z.gasite == x.gasite && z.deVazut.size() == x.deVazut && z.ratate.size() == x.lipsesc && z.nesocotite.empty() && z.Trece() &&
                          z.DeCitit() == (x.deVazut > 0);
        AERO_CHECK(bine);
        if (!bine) std::printf("  %s: rows %zu, found %zu, to look at %zu, missed %zu, left out %zu\n", x.ce, randuri.size(), z.gasite, z.deVazut.size(), z.ratate.size(), z.nesocotite.size());
    }
}

// The person's shortcuts against what the drives alone gave: what was missed is seen, also when a program left beside the games has their folder as its own
void TestPotrivire(const std::wstring& rad) {
    const std::wstring d = rad + L"\\match\\d", lista = rad + L"\\match\\list", alt = rad + L"\\match\\other", g = d + L"\\Jocuri";
    bool ok = Copiaza(L"pe32_x86_gui.bin", g + L"\\Alfa\\Alfa.exe") && Gol(g + L"\\Alfa\\main.pak") && Copiaza(L"pe32_x86_gui.bin", g + L"\\Alfa\\mp\\AlfaMP.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", g + L"\\Beta\\bin\\beta.exe") && Gol(g + L"\\Beta\\bin\\main.pak") && Copiaza(L"pe32_x86_gui.bin", g + L"\\Alfa\\unins000.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", g + L"\\Vechi\\vechi.exe") && Copiaza(L"pe32_x86_gui.bin", g + L"\\Singur\\Singur.exe") && Gol(g + L"\\Singur\\main.pak");
    ok &= Copiaza(L"pe32_x86_gui.bin", g + L"\\unpack.exe") && Gol(g + L"\\steam_api.dll") && Copiaza(L"pe32_x86_gui.bin", alt + L"\\Afara\\Afara.exe");
    for (const wchar_t* x : {L"\\Utile 1\\u1.exe", L"\\Utile 2\\u2.exe", L"\\Utile 3\\u3.exe"}) ok &= Copiaza(L"pe32_x86_gui.bin", g + x);  // with these it is no shelf, so "Vechi" is missed
    std::wstring mare = g + L"\\Beta\\bin\\beta.exe";
    CharUpperBuffW(mare.data(), static_cast<DWORD>(mare.size()));  // the same file, written in another way
    ok &= Scurtatura(lista + L"\\Alfa.lnk", g + L"\\Alfa\\Alfa.exe") && Scurtatura(lista + L"\\Alfa online.lnk", g + L"\\Alfa\\mp\\AlfaMP.exe") && Scurtatura(lista + L"\\Beta.LNK", mare);
    ok &= Scurtatura(lista + L"\\Sub\\More\\Vechi.lnk", g + L"\\Vechi\\vechi.exe") && Scurtatura(lista + L"\\Gone.lnk", g + L"\\Gone\\gone.exe");
    ok &= Scurtatura(lista + L"\\Afara.lnk", alt + L"\\Afara\\Afara.exe") && Scurtatura(lista + L"\\Scoate.lnk", g + L"\\Alfa\\unins000.exe");
    ok &= Scurtatura(lista + L"\\Dosar.lnk", g + L"\\Alfa") && Gol(lista + L"\\Magazin.URL") && Gol(lista + L"\\note.txt");
    ok &= Scurtatura(lista + L"\\Sub\\Alfa again.lnk", g + L"\\Alfa\\Alfa.exe") && Scurtatura(lista + L"\\Codes.lnk", g + L"\\Alfa\\main.pak");
    // three that lie right in the list and may each start a game
    ok &= Copiaza(L"pe32_x86_gui.bin", lista + L"\\Direct.exe") && Gol(lista + L"\\Vechi.bat") && Gol(lista + L"\\Dos.pif");
    AERO_CHECK(ok);

    OptiuniScanare o;
    o.discuri = {d};
    std::vector<Joc> j = Scaneaza(o);
    AERO_CHECK(j.size() == 4 && Gaseste(j, L"Alfa") && Gaseste(j, L"Beta") && Gaseste(j, L"Singur") && Gaseste(j, L"unpack"));
    std::vector<DinLista> l;
    Scurtaturi(lista, l);
    AERO_CHECK(l.size() == 14);
    const auto Sunt = [](const std::vector<std::wstring>& v, const std::vector<std::wstring>& nume) {
        return v.size() == nume.size() && std::all_of(nume.begin(), nume.end(), [&](const std::wstring& n) {
            return std::any_of(v.begin(), v.end(), [&](const std::wstring& x) { return x.rfind(n + L" -> ", 0) == 0; });
        });
    };
    using N = Nesocotit;
    using V = std::vector<std::wstring>;
    const auto Fel = [](const Potrivire& x, N fel) {
        std::vector<std::wstring> v;
        for (const auto& [de, rand] : x.nesocotite)
            if (de == fel) v.push_back(rand);
        return v;
    };
    const Potrivire p = Potriveste(l, j, o.discuri);
    AERO_CHECK(p.gasite == 2 && p.Comparate() == 4 && p.ratate == V{L"Vechi -> " + g + L"\\Vechi\\vechi.exe"} && Sunt(p.deVazut, {L"Alfa online"}) && Sunt(p.inPlus, {L"Singur", L"unpack"}));
    AERO_CHECK(p.nesocotite.size() == 10 && Sunt(Fel(p, N::FaraTinta), {L"Gone"}) && Sunt(Fel(p, N::AltDisc), {L"Afara"}) && Sunt(Fel(p, N::Program), {L"Scoate"}) && Sunt(Fel(p, N::Dosar), {L"Dosar"}));
    AERO_CHECK(Sunt(Fel(p, N::Adresa), {L"Magazin"}) && Sunt(Fel(p, N::Document), {L"Codes"}) && Sunt(Fel(p, N::InLista), {L"Direct", L"Vechi", L"Dos"}) && Fel(p, N::Dublura).size() == 1);
    AERO_CHECK(!p.Trece() && p.DeCitit());
    // a found row is one game. Fifty in one DOSBox: the first is found, a person looks at the rest; the same shortcut twice is one
    std::vector<DinLista> dos;
    for (int i = 0; i < 50; ++i) dos.push_back({L"Old " + std::to_wstring(i), g + L"\\Beta\\bin\\beta.exe", L"-conf " + std::to_wstring(i) + L".conf"});
    dos.push_back(dos.back());
    const Potrivire m = Potriveste(dos, j, o.discuri);
    AERO_CHECK(m.gasite == 1 && m.deVazut.size() == 49 && m.ratate.empty() && m.Comparate() == 50 && m.Trece() && m.DeCitit() && Fel(m, N::Dublura).size() == 1);
    AERO_CHECK(!m.deVazut.empty() && m.deVazut[0].find(L"-conf ") != std::wstring::npos && m.deVazut[0].find(L"(Beta)") != std::wstring::npos);
    // a program in another part of the game's folder is not sure, also when it is the only one that leads there
    const Potrivire alta = Potriveste({{L"MP", g + L"\\Alfa\\mp\\AlfaMP.exe", L""}}, j, o.discuri);
    AERO_CHECK(alta.gasite == 0 && Sunt(alta.deVazut, {L"MP"}));
    // a program beside the row's exe is that game, when no other shortcut leads to it; the row's own exe comes first, wherever it stands in the list
    ok = Copiaza(L"pe32_x86_gui.bin", g + L"\\Alfa\\AlfaSP.exe");
    AERO_CHECK(ok);
    // a game that is called as a tool, in a folder of its name: its shortcut is a game's
    std::vector<Joc> robot(1);
    robot[0].nume = L"Repair Bot";
    robot[0].dosar = g + L"\\Repair Bot";
    robot[0].exe = robot[0].dosar + L"\\RepairBot.exe";
    ok = Copiaza(L"pe32_x86_gui.bin", robot[0].exe);
    AERO_CHECK(ok && Potriveste({{L"Repair Bot", robot[0].exe, L""}}, robot, o.discuri).gasite == 1);
    const Potrivire b = Potriveste({{L"SP", g + L"\\Alfa\\AlfaSP.exe", L""}}, j, o.discuri);
    AERO_CHECK(b.gasite == 1 && b.deVazut.empty());
    const Potrivire b2 = Potriveste({{L"SP", g + L"\\Alfa\\AlfaSP.exe", L""}, {L"Alfa", g + L"\\Alfa\\Alfa.exe", L""}}, j, o.discuri);
    AERO_CHECK(b2.gasite == 1 && Sunt(b2.deVazut, {L"SP"}));
    // the row with that very exe is its row, also when another one has a closer folder
    std::vector<Joc> doua(2);
    doua[0].nume = L"Online";
    doua[0].exe = g + L"\\Alfa\\mp\\AlfaMP.exe";
    doua[0].dosar = g;
    doua[1] = *Gaseste(j, L"Alfa");
    AERO_CHECK(Sunt(Potriveste({{L"MP", doua[0].exe, L""}}, doua, o.discuri).inPlus, {L"Alfa"}));
    // one game below it is enough: the folder of a program left there is a place with games. But a game called as its folder keeps it
    const std::vector<Joc> putine{*Gaseste(j, L"unpack"), *Gaseste(j, L"Alfa")};
    const std::vector<DinLista> vechi{{L"Vechi", g + L"\\Vechi\\vechi.exe", L""}};
    AERO_CHECK(Sunt(Potriveste(vechi, putine, o.discuri).ratate, {L"Vechi"}));
    Joc mama;
    mama.nume = L"Jocuri";
    mama.exe = g + L"\\Jocuri.exe";
    mama.dosar = g;
    AERO_CHECK(Potriveste(vechi, {mama, *Gaseste(j, L"Alfa")}, o.discuri).ratate.empty());
    mama.exe = g + L"\\Jocuri2.exe";  // the longer name may be either of the two
    AERO_CHECK(Potriveste(vechi, {mama, *Gaseste(j, L"Alfa")}, o.discuri).ratate.empty());
    mama.exe = g + L"\\Joc.exe";
    AERO_CHECK(Potriveste(vechi, {mama, *Gaseste(j, L"Alfa")}, o.discuri).ratate.empty());
    // a place with games, and a game in "Game\bin" that has its name from it: the launcher right in "Game" is that game's, a program in another folder is not
    mama.exe = g + L"\\Game\\bin\\quest.exe";
    ok = Copiaza(L"pe32_x86_gui.bin", mama.exe) && Copiaza(L"pe32_x86_gui.bin", g + L"\\Game\\start.exe");
    AERO_CHECK(ok);
    const Potrivire game = Potriveste({{L"Quest", g + L"\\Game\\start.exe", L""}, {L"Vechi", g + L"\\Vechi\\vechi.exe", L""}}, {mama, *Gaseste(j, L"Alfa")}, o.discuri);
    AERO_CHECK(game.gasite == 1 && game.deVazut.empty() && Sunt(game.ratate, {L"Vechi"}));
    // the menu of a collection is found when two games below it are: said on its own, and not among the missed. One below it is not enough, nor is a menu that lies in "Jocuri"
    ok = Copiaza(L"pe32_x86_gui.bin", alt + L"\\Pack\\menu.exe") && Copiaza(L"pe32_x86_gui.bin", alt + L"\\Jocuri\\menu.exe");
    AERO_CHECK(ok);
    std::vector<Joc> pachet(2);
    for (std::size_t i = 0; i < 2; ++i) {
        pachet[i].nume = i ? L"Doi" : L"Unu";
        pachet[i].dosar = alt + L"\\Pack\\" + pachet[i].nume;
        pachet[i].exe = pachet[i].dosar + L"\\joc.exe";
    }
    const std::vector<DinLista> meniu{{L"Menu", alt + L"\\Pack\\menu.exe", L""}};
    const Potrivire col = Potriveste(meniu, pachet, {alt}), unulJos = Potriveste(meniu, {pachet[0]}, {alt});
    AERO_CHECK(col.gasite == 1 && Sunt(col.colectii, {L"Menu"}) && col.ratate.empty() && col.Comparate() == 1 && col.Trece());
    AERO_CHECK(unulJos.gasite == 0 && unulJos.colectii.empty() && Sunt(unulJos.ratate, {L"Menu"}));
    // one menu for a folder: a second program there is a game that was missed
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", alt + L"\\Pack\\mic.exe"));
    const Potrivire cuMic = Potriveste({meniu[0], {L"Mic", alt + L"\\Pack\\mic.exe", L""}}, pachet, {alt});
    AERO_CHECK(cuMic.gasite == 1 && Sunt(cuMic.colectii, {L"Menu"}) && Sunt(cuMic.ratate, {L"Mic"}));
    for (Joc& x : pachet) {
        x.dosar = alt + L"\\Jocuri\\" + x.nume;
        x.exe = x.dosar + L"\\joc.exe";
    }
    AERO_CHECK(Sunt(Potriveste({{L"Menu", alt + L"\\Jocuri\\menu.exe", L""}}, pachet, {alt}).ratate, {L"Menu"}));
    // Windows Installer's own shortcut leads to a file of its, not to the game
    AERO_CHECK(Fel(Potriveste({{L"Msi", L"C:\\Windows\\Installer\\{01234567-89AB-CDEF-0123-456789ABCDEF}\\game.exe", L""}}, j, o.discuri), N::Instalator).size() == 1);
    // the path in a shortcut may have variables
    SetEnvironmentVariableW(L"AERO_PROBA", g.c_str());
    AERO_CHECK(Scurtatura(rad + L"\\match\\var\\Alfa.lnk", L"%AERO_PROBA%\\Alfa\\Alfa.exe"));
    std::vector<DinLista> var;
    Scurtaturi(rad + L"\\match\\var", var);
    AERO_CHECK(var.size() == 1 && Potriveste(var, j, o.discuri).gasite == 1);
    // one program that starts many games, as real shortcuts: by the arguments, or by the folder each starts in. Each is a shortcut of its own; the folder of the
    // exe, written or not, with a slash after it or not, is the same one
    const std::wstring multe = rad + L"\\match\\many", dosbox = g + L"\\Beta\\bin\\beta.exe";
    ok = Gol(g + L"\\D1\\dosbox.conf") && Gol(g + L"\\D2\\dosbox.conf");
    ok &= Scurtatura(multe + L"\\a.lnk", dosbox, L"-conf 1") && Scurtatura(multe + L"\\b.lnk", dosbox, L"-conf 2") && Scurtatura(multe + L"\\c.lnk", dosbox, L"", L"%AERO_PROBA%\\D1");
    ok &= Scurtatura(multe + L"\\d.lnk", dosbox, L"", g + L"\\D2") && Scurtatura(multe + L"\\e.lnk", dosbox) && Scurtatura(multe + L"\\f.lnk", dosbox, L"", g + L"\\Beta\\bin\\");
    ok &= Scurtatura(multe + L"\\g.lnk", dosbox, L"", g + L"\\d2\\");
    AERO_CHECK(ok);
    std::vector<DinLista> m2;
    Scurtaturi(multe, m2);
    const Potrivire multi = Potriveste(m2, j, o.discuri);
    AERO_CHECK(m2.size() == 7 && multi.gasite == 1 && multi.deVazut.size() == 4 && multi.ratate.empty() && Sunt(Fel(multi, N::Dublura), {L"f", L"g"}));
    AERO_CHECK(std::count_if(multi.deVazut.begin(), multi.deVazut.end(), [&](const std::wstring& x) { return x.find(L" | " + g + L"\\D") != std::wstring::npos; }) == 2);
    // a folder to start in that is not there says nothing: the same shortcut once more
    AERO_CHECK(Fel(Potriveste({{L"a", dosbox, L""}, {L"b", dosbox, L"", FelLista::Scurtatura, g + L"\\nu e"}}, j, o.discuri), N::Dublura).size() == 1);
    SetEnvironmentVariableW(L"AERO_PROBA", nullptr);
    // a row somebody only has to look at is not one that nobody asked for
    AERO_CHECK(Sunt(alta.inPlus, {L"Beta", L"Singur", L"unpack"}));
    // what can start a game is not a document; a program that lies in the list is left out with its path
    std::vector<DinLista> feluri;
    ok = true;
    for (const wchar_t* e : {L".com", L".bat", L".cmd", L".pif", L".scr", L".jar", L".vbs"}) {
        ok &= Gol(g + L"\\Alfa\\joc" + e);
        feluri.push_back({e, g + L"\\Alfa\\joc" + e, L""});
    }
    ok &= Copiaza(L"pe32_x86_gui.bin", g + L"\\Alfa\\Installer\\quest.exe");
    AERO_CHECK(ok && Fel(Potriveste(feluri, j, o.discuri), N::Document).empty() && Potriveste(feluri, j, o.discuri).Comparate() == feluri.size());
    V inLista = Fel(p, N::InLista);
    std::sort(inLista.begin(), inLista.end());
    AERO_CHECK((inLista == V{L"Direct -> " + lista + L"\\Direct.exe", L"Dos -> " + lista + L"\\Dos.pif", L"Vechi -> " + lista + L"\\Vechi.bat"}));
    // a folder of the game's own that is called "Installer" is not Windows Installer
    AERO_CHECK(Fel(Potriveste({{L"I", g + L"\\Alfa\\Installer\\quest.exe", L""}}, j, o.discuri), N::Instalator).empty());
    TestListe(rad);
    // a game taken out of what was found is missed
    j.erase(std::remove_if(j.begin(), j.end(), [](const Joc& x) { return x.nume == L"Alfa"; }), j.end());
    const Potrivire q = Potriveste(l, j, o.discuri);
    AERO_CHECK(q.gasite == 1 && Sunt(q.ratate, {L"Alfa", L"Alfa online", L"Vechi"}) && q.deVazut.empty());
    // the only game found lies right on the drive: the drive is not its folder
    Joc r;
    r.nume = L"Radacina";
    r.exe = d.substr(0, 3) + L"radacina.exe";
    r.dosar = d.substr(0, 2);
    const Potrivire sus = Potriveste(l, {r}, o.discuri);
    AERO_CHECK(sus.gasite == 0 && sus.deVazut.empty() && sus.ratate.size() == 4);
    // at most one in a hundred
    Potrivire t;
    t.ratate = {L"x"};
    t.gasite = 99;
    AERO_CHECK(t.Trece() && !t.DeCitit());
    t.gasite = 98;
    t.nesocotite.assign(50, {N::Adresa, L"x"});  // what is not compared does not make the list longer
    AERO_CHECK(!t.Trece());
    t.nesocotite.clear();
    t.ratate.clear();
    t.deVazut = {L"x"};
    AERO_CHECK(t.Trece() && t.DeCitit() && t.DeRaspuns() == 1);  // also when nothing came into the list without being asked for
    t.gasite = 99;
    AERO_CHECK(!t.DeCitit() && t.DeRaspuns() == 0);
    // a program that came into the list has no shortcut: no "no", but a person answers, and then also the row that is not sure
    t.inPlus = {L"unpack"};
    AERO_CHECK(t.Trece() && !t.DeCitit() && t.DeRaspuns() == 2 && p.Necomparate() == 9 && p.DeRaspuns() == 12);
    // what could not be compared: up to one in a hundred of all the shortcuts it is only a number; the same shortcut once more is not one of them
    Potrivire u;
    u.gasite = 297;
    u.nesocotite.assign(3, {N::Instalator, L"x"});
    u.nesocotite.insert(u.nesocotite.end(), 50, {N::Dublura, L"x"});
    AERO_CHECK(u.Trece() && !u.DeCitit() && u.Necomparate() == 3 && u.DeRaspuns() == 0);
    u.gasite = 296;
    u.nesocotite.push_back({N::InLista, L"x"});
    AERO_CHECK(u.Trece() && u.DeCitit() && u.Necomparate() == 4 && u.DeRaspuns() == 4);
}

// One game, one row: what the person's shortcuts in Desktop\Games win over, and what they must not hide
void TestScurtaturi(const std::wstring& rad) {
    using V = std::vector<std::wstring>;
    struct Lnk {
        std::wstring nume, tinta;
        std::wstring arg = L"-x \"a b\" & %PATH%", din = L"";  // the folder it starts in, below the drive; "" = the test's own
    };
    const std::wstring dosbox = L"J\\DOSBox\\DOSBox.exe";
    struct Caz {
        const char* ce;
        V fisiere;             // as in TestAsezari
        std::vector<Lnk> lnk;  // the target is below the drive; "!" = Windows Installer's icon of that name, and the shortcut starts in that folder
        V randuri;             // "S" (the shortcut's) or "D" (the drive's), the name, '|', the end of the exe's path
        pe::Tip tip = pe::Tip::Biti32;  // of the first shortcut's row
    };
    const V colectie{L"J\\Super Pack\\Bundle.exe", L"J\\Super Pack\\Unu\\unu.exe", L"J\\Super Pack\\Unu\\main.pak", L"J\\Super Pack\\Doi\\doi.exe", L"J\\Super Pack\\Doi\\main.pak"};
    const V loc{L"+Jocuri\\clepsidra.exe", L"Jocuri\\hearts.exe", L"Jocuri\\steam_api.dll", L"Jocuri\\Zebu\\Zebu.exe", L"Jocuri\\Zebu\\ZebuSP.exe", L"Jocuri\\Zebu\\main.pak", L"Jocuri\\Alfa\\Alfa.exe", L"Jocuri\\Alfa\\main.pak"};
    const std::wstring iconita = L"C:\\Windows\\Installer\\{01234567-89AB-CDEF-0123-456789ABCDEF}\\";
    int nr = 0;
    for (const Caz& c : std::vector<Caz>{
             {"a launcher that the person starts, beside the game", {L"J\\Minuni\\LAUNCHER_x64.exe", L"+J\\Minuni\\Minuni4.exe", L"J\\Minuni\\main.pak"}, {{L"Minuni 4", L"J\\Minuni\\LAUNCHER_x64.exe"}}, {L"SMinuni 4|LAUNCHER_x64.exe"}},
             {"two shortcuts into one folder, to two programs", {L"J\\War Chest\\war.exe", L"J\\War Chest\\spear.exe", L"+J\\War Chest\\War Chest.exe", L"J\\War Chest\\main.pak"},
              {{L"War", L"J\\War Chest\\war.exe"}, {L"War Spear", L"J\\War Chest\\spear.exe"}}, {L"SWar|war.exe", L"SWar Spear|spear.exe"}},
             {"the program the walk chose has a shortcut too", {L"J\\Quest\\Quest.exe", L"J\\Quest\\questmp.exe", L"J\\Quest\\main.pak"}, {{L"Quest online", L"J\\Quest\\questmp.exe"}, {L"My Quest", L"J\\Quest\\Quest.exe"}},
              {L"SQuest online|questmp.exe", L"SMy Quest|Quest.exe"}},
             {"deep in the game's folder", {L"+J\\Quest\\System\\Quest.exe", L"J\\Quest\\System\\questmp.exe", L"J\\Quest\\System\\main.pak"}, {{L"Quest online", L"J\\Quest\\System\\questmp.exe"}}, {L"SQuest online|questmp.exe"}},
             {"the launcher above, the game in \"Game\"", {L"J\\Eroi\\Launcher.exe", L"+J\\Eroi\\Game\\EroiPC.exe", L"J\\Eroi\\Game\\main.pak"}, {{L"Eroi", L"J\\Eroi\\Launcher.exe"}}, {L"SEroi|Launcher.exe"}},
             {"the launcher above, the game in \"src\\System\"", {L"J\\Lista\\Lista_Launcher.exe", L"J\\Lista\\src\\SYSTEM\\Lista_DX11.exe", L"J\\Lista\\src\\SYSTEM\\binkw32.dll"}, {{L"Lista Neagra", L"J\\Lista\\Lista_Launcher.exe"}},
              {L"SLista Neagra|Lista_Launcher.exe"}},
             {"the same, and what the person starts is not called a launcher", {L"J\\Lista\\start.exe", L"J\\Lista\\src\\SYSTEM\\Lista_DX11.exe", L"J\\Lista\\src\\SYSTEM\\binkw32.dll"}, {{L"Lista Neagra", L"J\\Lista\\start.exe"}},
              {L"SLista Neagra|start.exe"}},
             {"another part of a game that is called as its folder, and has another game in it", {L"+J\\Quest\\Quest.exe", L"J\\Quest\\main.pak", L"J\\Quest\\net\\mp.exe", L"J\\Quest\\Extra\\Extra.exe", L"J\\Quest\\Extra\\main.pak"},
              {{L"Quest online", L"J\\Quest\\net\\mp.exe"}}, {L"SQuest online|mp.exe", L"DExtra|Extra.exe"}},
             {"a launcher left in \"Games\" is not that of the only game there", {L"Jocuri\\My Launcher.exe", L"Jocuri\\Zebu\\Zebu.exe", L"Jocuri\\Zebu\\main.pak"}, {{L"Al meu", L"Jocuri\\My Launcher.exe"}},
              {L"SAl meu|My Launcher.exe", L"DZebu|Zebu.exe"}},
             {"the menu of a collection", colectie, {{L"Super", L"J\\Super Pack\\Bundle.exe"}}, {L"SSuper|Bundle.exe", L"DUnu|unu.exe", L"DDoi|doi.exe"}},
             {"the menu, and one of its games", colectie, {{L"Super", L"J\\Super Pack\\Bundle.exe"}, {L"Primul", L"J\\Super Pack\\Unu\\unu.exe"}}, {L"SSuper|Bundle.exe", L"SPrimul|unu.exe", L"DDoi|doi.exe"}},
             {"above one game, and nothing says that it is a collection", {L"J\\Pachet\\Meniu.exe", L"J\\Pachet\\Ferma 4\\ferma4.exe", L"J\\Pachet\\Ferma 4\\main.pak"}, {{L"Pachet", L"J\\Pachet\\Meniu.exe"}}, {L"SPachet|Meniu.exe"}},
             {"a game with two others in it: its folder has signs of a game", {L"J\\Imperiu\\ImpLauncher.exe", L"J\\Imperiu\\binkw32.dll", L"J\\Imperiu\\Cuceriri\\Cuceriri.exe", L"J\\Imperiu\\Cuceriri\\main.pak", L"J\\Imperiu\\Lumi\\Lumi.exe", L"J\\Imperiu\\Lumi\\main.pak"},
              {{L"Imperiu", L"J\\Imperiu\\ImpLauncher.exe"}}, {L"SImperiu|ImpLauncher.exe"}},
             {"\"Play\" goes when the rest is the game's name", {L"J\\Quest\\Quest.exe", L"J\\Quest\\main.pak", L"J\\Playground\\Playground.exe", L"J\\Playground\\main.pak", L"J\\Alt\\alt.exe", L"J\\Alt\\main.pak"},
              {{L"Play Quest", L"J\\Quest\\Quest.exe"}, {L"Play Ground", L"J\\Playground\\Playground.exe"}, {L"Play me", L"J\\Alt\\alt.exe"}},
              {L"SQuest|Quest.exe", L"SPlay Ground|Playground.exe", L"SPlay me|alt.exe"}},
             {"a program left in \"Games\" is not the game in a folder there", loc, {{L"Zebu mea", L"Jocuri\\Zebu\\ZebuSP.exe"}}, {L"SZebu mea|ZebuSP.exe", L"Dclepsidra|clepsidra.exe", L"DAlfa|Alfa.exe"}},
             {"nor is it the other program left there", loc, {{L"Inimi", L"Jocuri\\hearts.exe"}}, {L"SInimi|hearts.exe", L"Dclepsidra|clepsidra.exe", L"DZebu|Zebu.exe", L"DAlfa|Alfa.exe"}},
             {"a program that lies among old games, with one below it", {L"J\\Jocuri vechi\\sah.exe", L"J\\Jocuri vechi\\Alfa\\Alfa.exe", L"J\\Jocuri vechi\\Alfa\\main.pak"}, {{L"Sah", L"J\\Jocuri vechi\\sah.exe"}},
              {L"SSah|sah.exe", L"DAlfa|Alfa.exe"}},
             {"the same, with \"start\" only as a part of its name", {L"J\\Jocuri vechi\\startrek.exe", L"J\\Jocuri vechi\\Alfa\\Alfa.exe", L"J\\Jocuri vechi\\Alfa\\main.pak"}, {{L"Drum", L"J\\Jocuri vechi\\startrek.exe"}},
              {L"SDrum|startrek.exe", L"DAlfa|Alfa.exe"}},
             {"and written with a capital letter", {L"J\\Jocuri vechi\\StarTrek.exe", L"J\\Jocuri vechi\\Alfa\\Alfa.exe", L"J\\Jocuri vechi\\Alfa\\main.pak"}, {{L"Drum", L"J\\Jocuri vechi\\StarTrek.exe"}},
              {L"SDrum|StarTrek.exe", L"DAlfa|Alfa.exe"}},
             {"and all in capital letters, as old games are", {L"J\\Jocuri vechi\\STARTREK.exe", L"J\\Jocuri vechi\\Alfa\\Alfa.exe", L"J\\Jocuri vechi\\Alfa\\main.pak"}, {{L"Drum", L"J\\Jocuri vechi\\STARTREK.exe"}},
              {L"SDrum|STARTREK.exe", L"DAlfa|Alfa.exe"}},
             {"the one below has another name than its folder, and the folder a name of its own", {L"J\\Jocuri vechi\\sah.exe", L"J\\Jocuri vechi\\Razboiul Rece 2\\rr2.exe", L"J\\Jocuri vechi\\Razboiul Rece 2\\steam_api.dll"},
              {{L"Sah", L"J\\Jocuri vechi\\sah.exe"}}, {L"SSah|sah.exe", L"DRazboiul Rece 2|rr2.exe"}},
             {"a program that starts the one below, by its name", {L"J\\Pachetul\\StartAlfa.exe", L"J\\Pachetul\\Alfa\\Alfa.exe", L"J\\Pachetul\\Alfa\\main.pak"}, {{L"Alfa", L"J\\Pachetul\\StartAlfa.exe"}},
              {L"SAlfa|StartAlfa.exe"}},
             {"the same in small letters", {L"J\\Pachetul\\startgame.exe", L"J\\Pachetul\\Alfa\\Alfa.exe", L"J\\Pachetul\\Alfa\\main.pak"}, {{L"Alfa", L"J\\Pachetul\\startgame.exe"}}, {L"SAlfa|startgame.exe"}},
             {"above one game, whose exe is not called as its folder: that is the shortcut's", {L"J\\Pachet Ferma\\joaca.exe", L"J\\Pachet Ferma\\My Games\\12\\FermaVesela4.exe", L"J\\Pachet Ferma\\My Games\\12\\main.pak"},
              {{L"Ferma", L"J\\Pachet Ferma\\joaca.exe"}}, {L"SFerma|joaca.exe"}},
             {"the same with a library beside it, and two below", {L"J\\Jocuri vechi\\sah.exe", L"J\\Jocuri vechi\\bass.dll", L"J\\Jocuri vechi\\Alfa\\Alfa.exe", L"J\\Jocuri vechi\\Alfa\\main.pak",
              L"J\\Jocuri vechi\\Beta\\Beta.exe", L"J\\Jocuri vechi\\Beta\\main.pak"}, {{L"Sah", L"J\\Jocuri vechi\\sah.exe"}}, {L"SSah|sah.exe", L"DAlfa|Alfa.exe", L"DBeta|Beta.exe"}},
             {"DOSBox, with the games in its folder", {L"J\\DOSBox\\DOSBox.exe", L"J\\DOSBox\\SDL.dll", L"J\\DOSBox\\Games\\Iadul\\iadul.exe", L"J\\DOSBox\\Games\\Iadul\\IADUL.WAD",
              L"J\\DOSBox\\Games\\Erezia\\erezia.exe", L"J\\DOSBox\\Games\\Erezia\\EREZIA.WAD"}, {{L"DOSBox", L"J\\DOSBox\\DOSBox.exe"}}, {L"SDOSBox|DOSBox.exe", L"DIadul|iadul.exe", L"DErezia|erezia.exe"}},
             {"the menu of a collection, called as a disc's", {L"J\\Pachetul\\autorun.exe", L"J\\Pachetul\\Alfa\\Alfa.exe", L"J\\Pachetul\\Alfa\\main.pak", L"J\\Pachetul\\Beta\\Beta.exe", L"J\\Pachetul\\Beta\\main.pak"},
              {{L"Pachetul", L"J\\Pachetul\\autorun.exe"}}, {L"SPachetul|autorun.exe", L"DAlfa|Alfa.exe", L"DBeta|Beta.exe"}},
             {"two programs of one folder with signs of a game, two games below it that are called as their own folders", {L"+J\\Raft\\big.exe", L"J\\Raft\\mic.exe", L"J\\Raft\\steam_api.dll", L"J\\Raft\\Unu\\unu.exe", L"J\\Raft\\Unu\\main.pak", L"J\\Raft\\Doi\\doi.exe", L"J\\Raft\\Doi\\main.pak"},
              {{L"Mic", L"J\\Raft\\mic.exe"}}, {L"SMic|mic.exe", L"DUnu|unu.exe", L"DDoi|doi.exe"}},
             {"a game with two parts below it that have other names than their folders", {L"J\\Imperiu\\Imperiu.exe", L"J\\Imperiu\\binkw32.dll", L"J\\Imperiu\\Cuceriri\\c1.exe", L"J\\Imperiu\\Cuceriri\\main.pak",
              L"J\\Imperiu\\Lumi\\Lumi.exe", L"J\\Imperiu\\Lumi\\main.pak"}, {{L"Imperiu", L"J\\Imperiu\\Imperiu.exe"}}, {L"SImperiu|Imperiu.exe"}},
             {"the same with three games below it: a shelf, and nothing on it is another's", {L"+J\\Raft\\big.exe", L"J\\Raft\\mic.exe", L"J\\Raft\\steam_api.dll", L"J\\Raft\\Unu\\unu.exe", L"J\\Raft\\Unu\\main.pak", L"J\\Raft\\Doi\\doi.exe", L"J\\Raft\\Doi\\main.pak",
              L"J\\Raft\\Trei\\trei.exe", L"J\\Raft\\Trei\\main.pak"}, {{L"Mic", L"J\\Raft\\mic.exe"}}, {L"SMic|mic.exe", L"Dbig|big.exe", L"DUnu|unu.exe", L"DDoi|doi.exe", L"DTrei|trei.exe"}},
             {"a menu that is called so, above two games", {L"J\\Colectia\\meniu.exe", L"J\\Colectia\\Unu\\unu.exe", L"J\\Colectia\\Unu\\main.pak", L"J\\Colectia\\Doi\\doi.exe", L"J\\Colectia\\Doi\\main.pak"},
              {{L"Meniu", L"J\\Colectia\\meniu.exe"}}, {L"SMeniu|meniu.exe", L"DUnu|unu.exe", L"DDoi|doi.exe"}},
             {"a menu right on a shelf, with a library beside it: no game there is a part of it", {L"J\\Raft\\meniu.exe", L"J\\Raft\\steam_api.dll", L"J\\Raft\\Unu\\unu.exe", L"J\\Raft\\Unu\\main.pak",
              L"J\\Raft\\Doi\\doi.exe", L"J\\Raft\\Doi\\main.pak", L"J\\Raft\\Trei\\trei.exe", L"J\\Raft\\Trei\\main.pak"}, {{L"Meniu", L"J\\Raft\\meniu.exe"}},
              {L"SMeniu|meniu.exe", L"DUnu|unu.exe", L"DDoi|doi.exe", L"DTrei|trei.exe"}},
             {"one of the games below it", {L"+J\\Raft\\big.exe", L"J\\Raft\\steam_api.dll", L"J\\Raft\\Unu\\unu.exe", L"J\\Raft\\Unu\\unump.exe", L"J\\Raft\\Unu\\main.pak", L"J\\Raft\\Doi\\doi.exe", L"J\\Raft\\Doi\\main.pak"},
              {{L"Unu online", L"J\\Raft\\Unu\\unump.exe"}}, {L"SUnu online|unump.exe", L"Dbig|big.exe", L"DDoi|doi.exe"}},
             {"installers and uninstallers are no games, whoever leads to them; a tool that the person put there stays, and hides nothing",
              {L"J\\Zebu\\Zebu.exe", L"J\\Zebu\\main.pak", L"J\\Zebu\\unins000.exe", L"J\\Zebu\\Zebu_uninst.exe", L"J\\Zebu\\ZebuConfig.exe", L"J\\Zebu\\setup.exe", L"J\\Zebu\\vcredist_x86.exe"},
              {{L"Setari", L"J\\Zebu\\ZebuConfig.exe"}, {L"Scoate", L"J\\Zebu\\unins000.exe"}, {L"Scoate Zebu", L"J\\Zebu\\Zebu_uninst.exe"}, {L"Kit", L"J\\Zebu\\setup.exe"}, {L"Runtime", L"J\\Zebu\\vcredist_x86.exe"}},
              {L"SSetari|ZebuConfig.exe", L"DZebu|Zebu.exe"}},
             {"a game in Java: the shortcut leads to Java, the game is in its arguments", {L"Programe\\Java\\bin\\javaw.exe", L"J\\Cub\\Cub.jar"}, {{L"Cubul", L"Programe\\Java\\bin\\javaw.exe"}}, {L"SCubul|javaw.exe"}},
             {"a game whose program is called as a tool", {L"J\\Galactic\\GalacticUpdate.exe", L"J\\Galactic\\main.pak"}, {{L"Galactic", L"J\\Galactic\\GalacticUpdate.exe"}}, {L"SGalactic|GalacticUpdate.exe"}},
             {"the game's editor, by a name that a game may have too", {L"+J\\Quest\\Quest.exe", L"J\\Quest\\main.pak", L"J\\Quest\\QuestEditor.exe"}, {{L"Harti", L"J\\Quest\\QuestEditor.exe"}},
              {L"SHarti|QuestEditor.exe", L"DQuest|Quest.exe"}},
             {"a tool above the game, and nothing else there", {L"J\\Quest\\Config.exe", L"J\\Quest\\Data1\\quest.exe", L"J\\Quest\\Data1\\main.pak"}, {{L"Setari", L"J\\Quest\\Config.exe"}}, {L"SSetari|Config.exe", L"DData1|quest.exe"}},
             {"a store's client, with signs of a game in its folder and its games below", {L"J\\Steam\\steam.exe", L"J\\Steam\\steamclient.dll", L"J\\Steam\\fmod.dll", L"J\\Steam\\steamapps\\common\\Alfa\\Alfa.exe", L"J\\Steam\\steamapps\\common\\Alfa\\main.pak",
              L"J\\Steam\\steamapps\\common\\Beta\\Beta.exe", L"J\\Steam\\steamapps\\common\\Beta\\main.pak"}, {{L"Al treilea", L"J\\Steam\\steam.exe"}}, {L"SAl treilea|steam.exe", L"DAlfa|Alfa.exe", L"DBeta|Beta.exe"}},
             {"a .bat beside the game", {L"J\\Vechi\\porneste.bat", L"J\\Vechi\\vechi.exe", L"J\\Vechi\\main.pak"}, {{L"Vechi (Offline)", L"J\\Vechi\\porneste.bat"}}, {L"SVechi (Offline)|porneste.bat"}},
             {"a .CMD above the only game", {L"J\\Vechi\\RUN.CMD", L"J\\Vechi\\Vechiul\\vechi.exe", L"J\\Vechi\\Vechiul\\main.pak"}, {{L"Vechi", L"J\\Vechi\\RUN.CMD"}}, {L"SVechi|RUN.CMD"}},
             {"a .com with a program in it", {L"=J\\Dos\\joc.com"}, {{L"Dos", L"J\\Dos\\joc.com"}}, {L"SDos|joc.com"}},
             {"an old .com, alone", {L"J\\Dos\\joc.com"}, {{L"Dos", L"J\\Dos\\joc.com"}}, {L"SDos|joc.com"}, pe::Tip::MsDos},
             {"a .bat beside a game that nothing says is one", {L"J\\Mut\\run.bat", L"J\\Mut\\mut.exe", L"J\\Mut\\setup.exe"}, {{L"Mutul", L"J\\Mut\\run.bat"}}, {L"SMutul|run.bat"}},
             {"a .bat beside a DOS game, with a DOSBox there", {L"*J\\Quest\\QUEST.EXE", L"J\\Quest\\DOSBox.exe", L"J\\Quest\\joc.bat", L"J\\Quest\\main.pak"}, {{L"Quest", L"J\\Quest\\joc.bat"}}, {L"SQuest|joc.bat"}, pe::Tip::MsDos},
             {"the same with a tool", {L"*J\\Quest\\QUEST.EXE", L"J\\Quest\\mapview.exe", L"J\\Quest\\joc.bat", L"J\\Quest\\main.pak"}, {{L"Quest", L"J\\Quest\\joc.bat"}}, {L"SQuest|joc.bat"}, pe::Tip::MsDos},
             {"a .bat with no program at all", {L"J\\Dos\\joc.bat"}, {{L"Dos", L"J\\Dos\\joc.bat"}}, {L"SDos|joc.bat"}, pe::Tip::NuEExe},
             {"a text is no game", {L"J\\Dos\\citeste.txt"}, {{L"Dos", L"J\\Dos\\citeste.txt"}}, {}},
             {"Windows Installer's shortcut", {L"J\\Porci\\Porci.exe", L"J\\Porci\\main.pak"}, {{L"Porcii", L"!J\\Porci\\Porci.exe"}}, {L"SPorcii|Porci\\Porci.exe"}},
             {"the same, and there is no program of that name", {L"J\\Porci\\Porci.exe", L"J\\Porci\\main.pak"}, {{L"Porcii", L"!J\\Porci\\nu e.exe"}}, {L"DPorci|Porci.exe"}},
             {"the same, and that file is no program", {L"J\\Porci\\Porci.exe", L"J\\Porci\\main.pak", L"-J\\Porci\\icon.exe"}, {{L"Porcii", L"!J\\Porci\\icon.exe"}}, {L"DPorci|Porci.exe"}},
             // one program, more games: what the shortcut gives it says which
             {"two games in one DOSBox, by their arguments", {dosbox, L"J\\DOSBox\\SDL.dll"}, {{L"Iadul", dosbox, L"-conf iadul.conf"}, {L"Erezia", dosbox, L"-conf erezia.conf"}}, {L"SIadul|DOSBox.exe", L"SErezia|DOSBox.exe"}},
             {"the same with the DOSBox itself beside them", {dosbox, L"J\\DOSBox\\SDL.dll"}, {{L"Iadul", dosbox, L"-conf iadul.conf"}, {L"DOSBox", dosbox, L""}}, {L"SIadul|DOSBox.exe", L"SDOSBox|DOSBox.exe"}},
             {"two games in Java", {L"Programe\\Java\\bin\\javaw.exe"}, {{L"Cubul", L"Programe\\Java\\bin\\javaw.exe", L"-jar cub.jar"}, {L"Sfera", L"Programe\\Java\\bin\\javaw.exe", L"-jar sfera.jar"}}, {L"SCubul|javaw.exe", L"SSfera|javaw.exe"}},
             {"two games of a store, started by its client", {L"J\\Steam\\steam.exe", L"J\\Steam\\steamclient.dll"}, {{L"Unu", L"J\\Steam\\steam.exe", L"-applaunch 1"}, {L"Doi", L"J\\Steam\\steam.exe", L"-applaunch 2"}}, {L"SUnu|steam.exe", L"SDoi|steam.exe"}},
             {"by the folder they start in", {dosbox, L"J\\DOSBox\\SDL.dll", L"J\\Iadul\\dosbox.conf", L"J\\Erezia\\dosbox.conf"}, {{L"Iadul", dosbox, L"", L"J\\Iadul"}, {L"Erezia", dosbox, L"", L"J\\Erezia"}},
              {L"SIadul|DOSBox.exe", L"SErezia|DOSBox.exe"}},
             {"the same shortcut twice: the letters, the spaces, the program's own folder and one that is not there say nothing", {dosbox, L"J\\DOSBox\\SDL.dll"},
              {{L"A", dosbox, L"-conf x.conf", L"J\\DOSBox"}, {L"B", dosbox, L" -CONF X.conf  ", L"J\\DOSBox\\"}, {L"C", dosbox, L"-conf x.conf", L"J\\Nu e"}}, {L"SA|DOSBox.exe"}},
             {"\"Crack\" beside a game's program, and a game called so", {L"J\\Quest\\Quest.exe", L"J\\Quest\\main.pak", L"J\\Quest\\Cracks\\EMU\\emu.exe", L"J\\Quest\\Cracks\\EMU\\steam_api.dll", L"J\\Crack\\crack.exe", L"J\\Crack\\main.pak"}, {},
              {L"DQuest|Quest.exe", L"DCrack|crack.exe"}}}) {
        const std::wstring b = rad + L"\\short\\" + std::to_wstring(++nr), d = b + L"\\d", desk = b + L"\\desk";
        std::string e;
        bool ok = fs::CreeazaDosare(desk, &e);
        for (const std::wstring& f : c.fisiere) {
            const std::wstring cale = d + L"\\" + (std::wstring(L"+=-*").find(f[0]) != std::wstring::npos ? f.substr(1) : f);  // '=' = a program under another extension, '-' = no program, '*' = one for DOS
            ok &= f[0] == L'*' ? Copiaza(L"mz_dos.bin", cale) : f[0] == L'=' || (f[0] != L'-' && cale.compare(cale.size() - 4, 4, L".exe") == 0) ? Copiaza(L"pe32_x86_gui.bin", cale, std::string(f[0] == L'+' ? 4u << 20 : 0, '\0')) : Gol(cale);
        }
        bool vechi = false;
        for (const Lnk& l : c.lnk) {
            const std::wstring cale = d + L"\\" + (l.tinta[0] == L'!' ? l.tinta.substr(1) : l.tinta);
            const std::size_t p = cale.find_last_of(L'\\');
            const bool facuta = l.tinta[0] == L'!' ? Scurtatura(desk + L"\\" + l.nume + L".lnk", iconita + cale.substr(p + 1), L"", cale.substr(0, p) + L"\\")
                                                   : Scurtatura(desk + L"\\" + l.nume + L".lnk", cale, l.arg.c_str(), l.din.empty() ? b : d + L"\\" + l.din);
            // a 64-bit Windows refuses it; a 32-bit one says yes, and what it writes is a .pif
            const std::wstring lnk = desk + L"\\" + l.nume + L".lnk";
            vechi = cale.compare(cale.size() - 4, 4, L".com") == 0 && GetFileAttributesW(lnk.c_str()) == INVALID_FILE_ATTRIBUTES;
            if (vechi && facuta) AERO_CHECK(GetFileAttributesW((desk + L"\\" + l.nume + L".pif").c_str()) != INVALID_FILE_ATTRIBUTES);
            ok &= facuta || vechi;
        }
        AERO_CHECK(ok);
        if (vechi) {
            Sarite(1, "this Windows makes no shortcut to a .com: its row in the list could not be seen");
            continue;
        }
        OptiuniScanare o;
        o.desktopGames = true;
        o.desktopGamesCale = desk;
        o.discuri = {d};
        StatScanare st;
        const std::vector<Joc> g = Scaneaza(o, &st);
        AERO_CHECK(Dubluri(g).empty());
        for (std::size_t n = 1; n < st.dosare; ++n) {  // stopped at any folder: no row that the whole list has not
            OptiuniScanare q = o;
            q.opresteDupa = n;
            AERO_CHECK(ToateIn(Scaneaza(q), g));
        }
        ok = g.size() == c.randuri.size();
        for (const std::wstring& r : c.randuri) {
            const std::wstring n = r.substr(1, r.find(L'|') - 1), exe = L"\\" + r.substr(r.find(L'|') + 1);
            ok = ok && std::any_of(g.begin(), g.end(), [&](const Joc& j) {
                return j.sursa == (r[0] == L'S' ? Sursa::Scurtatura : Sursa::Disc) && j.nume == n && j.exe.size() > exe.size() && j.exe.compare(j.exe.size() - exe.size(), exe.size(), exe) == 0;
            });
        }
        AERO_CHECK(ok);
        if (!ok) {
            std::printf("  %s:\n", c.ce);
            for (const Joc& j : g) std::printf("    %s \"%ls\" %ls\n", Cod(j.sursa), j.nume.c_str(), j.exe.c_str() + d.size() + 1);
        }
        for (const Joc& j : g)
            if (j.sursa == Sursa::Scurtatura) {
                // "Play" gives Windows the shortcut itself, as a double click does: its arguments and its folder are in it, and none of them is put together here
                const Pornire p = CePorneste(j, fs::Raspunde);
                AERO_CHECK(p.fisier == j.gasitPrin && p.fisier.rfind(desk + L"\\", 0) == 0 && p.dosar.empty() && p.argumente.empty());
                if (j.gasitPrin == desk + L"\\" + c.lnk[0].nume + L".lnk") AERO_CHECK(j.tip == c.tip);
            }
    }

    // two games in one DOSBox after a search that was stopped: each stays once, the ones that were not reached too, and the program itself comes from no walk beside them
    {
        const std::wstring b = rad + L"\\short\\doua", exe = b + L"\\d\\DOSBox\\DOSBox.exe";
        std::string e;
        AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", exe) && Gol(b + L"\\d\\DOSBox\\SDL.dll") && fs::CreeazaDosare(b + L"\\desk", &e) && Scurtatura(b + L"\\desk\\Unu.lnk", exe, L"-conf 1") && Scurtatura(b + L"\\desk\\Doi.lnk", exe, L"-conf 2"));
        OptiuniScanare o;
        o.desktopGames = true;
        o.desktopGamesCale = b + L"\\desk";
        o.discuri = {b + L"\\d"};
        StatScanare st;
        std::vector<Joc> tot = Scaneaza(o, &st), dinFisier;
        AERO_CHECK(tot.size() == 2 && tot[0].cheie != tot[1].cheie && DinJson(InJson(tot), dinFisier) && dinFisier.size() == 2 && dinFisier[0].cheie == tot[0].cheie && dinFisier[1].cheie == tot[1].cheie);
        st.oprita = st.opritaDeUtilizator = true;
        Improspateaza(dinFisier, st, o);
        AERO_CHECK(DupaScanare(tot, dinFisier, true, st, o).size() == 2 && DupaScanare({tot[0]}, dinFisier, true, st, o).size() == 2 && DupaScanare({}, dinFisier, true, st, o).size() == 2);
        Joc umblat;
        umblat.nume = L"DOSBox";
        umblat.exe = exe;
        umblat.dosar = b + L"\\d\\DOSBox";
        umblat.sursa = Sursa::Disc;
        umblat.cheie = tot[0].cheie.substr(0, tot[0].cheie.find(L'\n'));
        // the same shortcut, with what the version before knew of it: only its program
        std::vector<Joc> vechi = dinFisier;
        for (Joc& j : vechi) j.cheie = umblat.cheie;
        AERO_CHECK(DupaScanare(tot, vechi, true, st, o).size() == 2);
        AERO_CHECK(DupaScanare(tot, {umblat}, true, st, o).size() == 2 && DupaScanare({umblat}, dinFisier, true, st, o).size() == 1 && DupaScanare({}, {umblat, umblat}, true, st, o).size() == 1);
    }

    // in the person's own folder each program right in it is a row: a .bat there is none of them, and hides none
    const std::wstring liber = rad + L"\\short\\liber";
    std::string er;
    bool ok = true;
    AERO_CHECK(fs::CreeazaDosare(liber + L"\\desk", &er) && Copiaza(L"pe32_x86_gui.bin", liber + L"\\d\\unu.exe") && Copiaza(L"pe32_x86_gui.bin", liber + L"\\d\\doi.exe") && Gol(liber + L"\\d\\run.bat") &&
               Scurtatura(liber + L"\\desk\\Run.lnk", liber + L"\\d\\run.bat"));
    OptiuniScanare al;
    al.desktopGames = true;
    al.desktopGamesCale = liber + L"\\desk";
    al.dosare = {liber + L"\\d"};
    const std::vector<Joc> trei = Scaneaza(al);
    AERO_CHECK(trei.size() == 3 && Gaseste(trei, L"Run") && Gaseste(trei, L"unu") && Gaseste(trei, L"doi"));

    // the selftest reads a shortcut as the library does. Windows Installer's: no folder to start in, one on a server, one that is not whole
    const std::wstring lnk = rad + L"\\short\\1\\desk\\Minuni 4.lnk", msi = rad + L"\\short\\msi.lnk";
    AERO_CHECK(TintaScurtaturii(lnk) == rad + L"\\short\\1\\d\\J\\Minuni\\LAUNCHER_x64.exe" && TintaScurtaturii(rad + L"\\nothing.lnk").empty());
    AERO_CHECK(Scurtatura(msi, iconita + L"Minuni4.exe", L"", rad + L"\\short\\1\\d\\J\\Minuni") && TintaScurtaturii(msi) == rad + L"\\short\\1\\d\\J\\Minuni\\Minuni4.exe");
    for (const wchar_t* din : {L"", L"\\\\server\\share\\Quest", L"Quest", L"D:Quest"})
        AERO_CHECK(Scurtatura(msi, iconita + L"Minuni4.exe", L"", din) && TintaScurtaturii(msi) == iconita + L"Minuni4.exe" && TintaDeInstalator(TintaScurtaturii(msi)));
    AERO_CHECK(TintaDeInstalator(L"C:\\Windows\\Installer\\{0}\\x.exe") && !TintaDeInstalator(L"D:\\Quest\\Installer\\x.exe"));

    // what must never be in the list is seen in a list made by hand, whatever the search does
    const std::wstring m = rad + L"\\short\\1\\d\\J\\Minuni\\";
    const auto Rand = [&](const wchar_t* nume, const std::wstring& exe, const std::wstring& dosar, Sursa sursa, pe::Tip tip = pe::Tip::Biti32) {
        Joc j;
        j.nume = nume;
        j.exe = exe;
        j.dosar = dosar;
        j.sursa = sursa;
        j.tip = tip;
        return j;
    };
    const Joc lans = Rand(L"Minuni 4", m + L"LAUNCHER_x64.exe", m.substr(0, m.size() - 1), Sursa::Scurtatura), joc = Rand(L"Minuni", m + L"Minuni4.exe", m.substr(0, m.size() - 1), Sursa::Disc),
              alta = Rand(L"Minuni online", m + L"mp.exe", m.substr(0, m.size() - 1), Sursa::Scurtatura);
    AERO_CHECK(Dubluri({lans, joc}).size() == 1 && Dubluri({joc, lans, alta}).size() == 1 && Dubluri({lans, alta}).empty() && Dubluri({joc}).empty() && Dubluri({joc, joc}).size() == 1);
    // the same folder, written in another way; the exe in a folder of the game; two programs in "Games"
    AERO_CHECK(Dubluri({Rand(L"a", L"E:\\Quest\\bin\\a.exe", L"E:\\QUEST\\", Sursa::Disc), Rand(L"b", L"E:\\Quest\\b.exe", L"e:\\quest", Sursa::Dosar)}).size() == 1);
    AERO_CHECK(Dubluri({Rand(L"a", L"E:\\Quest\\bin\\a.exe", L"E:\\Quest", Sursa::Disc), Rand(L"b", L"E:\\Quest\\bin\\b.exe", L"E:\\Quest\\bin", Sursa::Scurtatura)}).size() == 1);
    AERO_CHECK(Dubluri({Rand(L"a", L"E:\\Games\\a.exe", L"E:\\Games", Sursa::Disc), Rand(L"b", L"E:\\Games\\b.exe", L"E:\\Games", Sursa::Scurtatura)}).empty());
    AERO_CHECK(Unelte({lans, joc}).empty() && Unelte({Rand(L"a", m + L"main.pak", m, Sursa::Disc)}).size() == 1 && Unelte({Rand(L"a", m + L"Minuni4.exe", m, Sursa::Disc, pe::Tip::NuEExe)}).size() == 1);
    for (const Sursa s : {Sursa::Disc, Sursa::Scurtatura, Sursa::Dosar, Sursa::Desktop}) {
        for (const wchar_t* x : {L"unins000.exe", L"Minuni_uninst.exe", L"setup.exe", L"vcredist_x86.exe"}) AERO_CHECK(Unelte({Rand(L"a", m + x, m, s)}).size() == 1);
        // a tool, or a store's client: only when a search found it
        const std::size_t cate = s == Sursa::Disc || s == Sursa::Dosar;
        for (const wchar_t* x : {L"MinuniConfig.exe", L"hltv.exe", L"javaw.exe", L"galaxyclient.exe"}) AERO_CHECK(Unelte({Rand(L"a", m + x, m, s)}).size() == cate);
    }
    AERO_CHECK(Dubluri({joc, Rand(L"Harti", m + L"MinuniEditor.exe", m, Sursa::Scurtatura)}).empty() && Dubluri({joc, Rand(L"Harti", m + L"MinuniEditor.exe", m, Sursa::Dosar)}).size() == 1);
    AERO_CHECK(Unelte({Rand(L"a", L"E:\\Quest\\run.bat", L"E:\\Quest", Sursa::Scurtatura, pe::Tip::NuEExe)}).empty() && Unelte({Rand(L"a", L"E:\\Quest\\run.bat", L"E:\\Quest", Sursa::Disc)}).size() == 1);
    ok = Copiaza(L"pe32_x86_gui.bin", m + L"kit.exe", std::string(4096, '\0') + "Inno Setup Setup Data (5.5.7)");
    AERO_CHECK(ok && Unelte({Rand(L"a", m + L"kit.exe", m, Sursa::Disc)}).size() == 1 && Unelte({Rand(L"a", m + L"kit.exe", m, Sursa::Scurtatura)}).empty());
    // the search has asked the names already: what a program says about itself is another question. Ours that installs says so; what a store's own file names is believed
    const auto NumeleFisierului = [](const std::wstring& c) { return c.substr(c.find_last_of(L'\\') + 1); };
    const std::wstring q = rad + L"\\short\\spune\\";
    std::vector<std::uint8_t> kit;
    ok = fs::CitesteFisier(DosarExe() + L"\\AeroSetup.exe", kit, 64u << 20, &er) && !kit.empty();
    for (const wchar_t* x : {L"Quest\\quest.exe", L"Setup Tycoon\\st.exe", L"Gog\\gog.exe"})
        ok = ok && fs::CreeazaDosare((q + x).substr(0, (q + x).find_last_of(L'\\')), &er) && fs::ScrieFisier(q + x, kit.data(), kit.size(), &er);
    AERO_CHECK(ok && Gol(q + L"Gog\\goggame-1.info"));
    AERO_CHECK(Unelte({Rand(L"a", q + L"Quest\\quest.exe", q + L"Quest", Sursa::Disc)}).size() == 1 && Unelte({Rand(L"a", q + L"Quest\\quest.exe", q + L"Quest", Sursa::Scurtatura)}).empty());
    // what a store's file names starts the game, whatever it is called; only an uninstaller never does
    for (const auto& [nume, crezut] : std::vector<std::pair<const wchar_t*, bool>>{{L"javaw.exe", true}, {L"QuestUpdater.exe", true}, {L"unins000.exe", false}}) {
        AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", q + L"Java\\" + nume));
        Joc alMagazin = Rand(L"a", q + L"Java\\" + nume, q + L"Java", Sursa::Disc);
        AERO_CHECK(Unelte({alMagazin}).size() == 1);
        alMagazin.spusDeMagazin = true;
        AERO_CHECK(Unelte({alMagazin}).empty() == crezut);
    }
    // the small exe of a packed Unreal game, with a tool's word in its name: "Engine" and the project's folder beside it say whose it is
    const std::wstring luna = q + L"Moon Repair\\WindowsNoEditor\\";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", luna + L"MoonRepair.exe") && Unelte({Rand(L"a", luna + L"MoonRepair.exe", q + L"Moon Repair", Sursa::Disc)}).size() == 1);
    AERO_CHECK(Gol(luna + L"Engine\\x.txt") && Gol(luna + L"MoonRepair\\x.txt") && Unelte({Rand(L"a", luna + L"MoonRepair.exe", q + L"Moon Repair", Sursa::Disc)}).size() == 1);  // (any folder may be called so)
    AERO_CHECK(Gol(luna + L"MoonRepair\\Content\\x.txt") && Unelte({Rand(L"a", luna + L"MoonRepair.exe", q + L"Moon Repair", Sursa::Disc)}).empty());
    AERO_CHECK(Unelte({Rand(L"a", q + L"Setup Tycoon\\st.exe", q + L"Setup Tycoon", Sursa::Disc)}).empty() && Unelte({Rand(L"a", q + L"Gog\\gog.exe", q + L"Gog", Sursa::Disc)}).size() == 1);
    // the program that GOG's file names is believed, and only that one: the file alone, beside another program, says nothing about it
    const std::string alGog = R"({"gameId":"1","rootGameId":"1","name":"Gog","playTasks":[{"type":"FileTask","isPrimary":true,"path":"gog.exe"}]})";
    AERO_CHECK(fs::ScrieFisier(q + L"Gog\\goggame-1.info", alGog.data(), alGog.size(), &er));
    OptiuniScanare cuGog;
    cuGog.dosare = {q + L"Gog"};
    const std::vector<Joc> alMagazinului = Scaneaza(cuGog);
    AERO_CHECK(alMagazinului.size() == 1 && alMagazinului[0].spusDeMagazin && Unelte(alMagazinului).empty());
    // "Patch" is what the game's own exe says when a patch has replaced it: it stays. The same program that says "Uninstall" does not
    const auto CuFisa = [&](const std::wstring& exe, const std::wstring& coada) {  // ten letters in place of the last ten of "Aero Game Launcher Setup"
        const std::wstring veche = L"cher Setup";
        std::vector<std::uint8_t> b = kit;
        const auto *a = reinterpret_cast<const std::uint8_t*>(veche.data()), *n = reinterpret_cast<const std::uint8_t*>(coada.data());
        const auto p = std::search(b.begin(), b.end(), a, a + 20);
        if (coada.size() != 10 || p == b.end()) return false;
        std::copy(n, n + 20, p);
        return fs::CreeazaDosare(exe.substr(0, exe.find_last_of(L'\\')), &er) && fs::ScrieFisier(exe, b.data(), b.size(), &er);
    };
    // the engine's name, left there by whoever made the game with it, is not the game's: the next field is asked (here it is still the setup's product)
    const auto CuDescrierea = [&](const std::wstring& exe, std::wstring noua) {
        const std::wstring veche = L"Aero Game Launcher Setup";
        noua.resize(veche.size(), L' ');
        std::vector<std::uint8_t> b = kit;
        const auto *a = reinterpret_cast<const std::uint8_t*>(veche.data()), *n = reinterpret_cast<const std::uint8_t*>(noua.data());
        const auto p = std::search(b.begin(), b.end(), a, a + 2 * veche.size());
        if (p == b.end()) return false;
        std::copy(n, n + 2 * noua.size(), p);
        return fs::CreeazaDosare(exe.substr(0, exe.find_last_of(L'\\')), &er) && fs::ScrieFisier(exe, b.data(), b.size(), &er);
    };
    for (const auto& [scris, iese] : std::vector<std::pair<const wchar_t*, const wchar_t*>>{{L"Old Farm", L"Old Farm"}, {L"Godot Engine", L"Aero Game Launcher"}, {L"nwjs", L"Aero Game Launcher"}, {L"BootstrapPackagedGame", L"Aero Game Launcher"}})
        AERO_CHECK(CuDescrierea(q + L"Motor\\m.exe", scris) && NumeDinVersiune(q + L"Motor\\m.exe") == iese);
    AERO_CHECK(CuFisa(q + L"Cursa\\nfs.exe", L"cher Patch") && NumeDinVersiune(q + L"Cursa\\nfs.exe") == L"Aero Game Launcher Patch");
    AERO_CHECK(Unelte({Rand(L"a", q + L"Cursa\\nfs.exe", q + L"Cursa", Sursa::Disc)}).empty());
    AERO_CHECK(CuFisa(q + L"Rest\\r.exe", L" Uninstall") && Unelte({Rand(L"a", q + L"Rest\\r.exe", q + L"Rest", Sursa::Disc)}).size() == 1);
    // on a shelf the search asks it too: an installer that no name and no mark gives away has no row, the old game beside it has, and so has one with "Patch". Two products in one
    // folder are two games, whatever the lower one's folder is called
    const std::wstring raft = q + L"raft\\Raft\\";
    // "Game" below a starter that says something else of itself: one game, whatever the two say
    ok = CuFisa(raft + L"Orasul\\orasul.exe", L"cher Quest") && CuFisa(raft + L"Orasul\\Game\\o.exe", L"cher Epoca") && Gol(raft + L"Orasul\\Game\\main.pak");
    ok = ok && CuFisa(raft + L"Kit\\k.exe", L"cher Setup") && CuFisa(raft + L"Vechi\\kit2.exe", L"cher Setup") && Copiaza(L"pe32_x86_gui.bin", raft + L"Vechi\\v.exe") && CuFisa(raft + L"Cursa\\nfs.exe", L"cher Patch") &&
         CuFisa(raft + L"Quest\\quest.exe", L"cher Quest") && CuFisa(raft + L"Quest\\ep1\\e.exe", L"cher Epoca") && Gol(raft + L"Quest\\ep1\\main.pak");
    // the next part of a game, in its folder: what the one says of itself has the other's name in it, and more
    ok = ok && CuFisa(raft + L"Povestea\\povestea.exe", L"cher      ") && CuFisa(raft + L"Povestea\\Partea a doua\\p2.exe", L"cher Epoca") && Gol(raft + L"Povestea\\Partea a doua\\main.pak");
    // ... and one game that only says what it draws with: one row
    int alCatelea = 0;
    for (const wchar_t* jos : {L"Old Quest Multiplayer", L"Old Quest (DirectX 10)", L"Old Quest DX10", L"Old Quest x64"}) {
        const std::wstring a = L"Acelasi" + std::wstring(1, static_cast<wchar_t>(L'A' + alCatelea++)), d = raft + a + L"\\";
        ok = ok && CuDescrierea(d + a + L".exe", L"Old Quest") && CuDescrierea(d + L"Zona\\z.exe", jos) && Gol(d + L"Zona\\main.pak");
    }
    for (const wchar_t* x : {L"Alfa", L"Beta", L"Gama", L"Delta"}) ok = ok && Copiaza(L"pe32_x86_gui.bin", raft + x + L"\\" + x + L".exe") && Gol(raft + x + L"\\main.pak");
    AERO_CHECK(ok);
    OptiuniScanare pe;
    pe.discuri = {q + L"raft"};
    const std::vector<Joc> pus = Scaneaza(pe);
    ok = pus.size() == 15 && Gaseste(pus, L"AcelasiA") && Gaseste(pus, L"AcelasiB") && Gaseste(pus, L"AcelasiC") && Gaseste(pus, L"AcelasiD") && Gaseste(pus, L"Povestea") && Gaseste(pus, L"Partea a doua") && Dubluri(pus).empty() && Gaseste(pus, L"Orasul") && !Gaseste(pus, L"Kit") && Gaseste(pus, L"Vechi") && NumeleFisierului(Gaseste(pus, L"Vechi")->exe) == L"v.exe" && Gaseste(pus, L"Cursa") && Gaseste(pus, L"Quest") && Gaseste(pus, L"ep1");
    AERO_CHECK(ok);
    if (!ok)
        for (const Joc& x : pus) std::printf("  on the shelf: \"%ls\" %ls\n", x.nume.c_str(), x.exe.c_str() + raft.size());
    // a tool's word that is the game's name, with the exe in "bin"; two programs right in a folder that the person added
    AERO_CHECK(EDeJoc(L"E:\\Gopher Cleanup\\bin\\GopherCleanup.exe") && !EDeJoc(L"E:\\Gopher\\bin\\GopherCleanup.exe") && !EDeJoc(L"E:\\bin\\cleanup.exe"));
    AERO_CHECK(Dubluri({Rand(L"a", L"E:\\Mele\\a.exe", L"E:\\Mele", Sursa::Dosar), Rand(L"b", L"E:\\Mele\\b.exe", L"E:\\Mele", Sursa::Dosar)}).empty() &&
               Dubluri({Rand(L"a", L"E:\\Mele\\a.exe", L"E:\\Mele", Sursa::Dosar), Rand(L"b", L"E:\\Mele\\bin\\b.exe", L"E:\\Mele", Sursa::Dosar)}).size() == 1);
    // what a person without shortcuts gets: another program than the shortcut's. A shortcut belongs to the row with the closest folder
    const auto Spre = [](const wchar_t* nume, const std::wstring& tinta) {
        DinLista x;
        x.nume = nume;
        x.tinta = tinta;
        return x;
    };
    const std::vector<Joc> doua{joc, Rand(L"Jos", m + L"jos\\jos.exe", m + L"jos", Sursa::Disc)};
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", m + L"jos\\alt.exe"));
    AERO_CHECK(AltProgram({Spre(L"a", m + L"LAUNCHER_x64.exe")}, doua) == V{L"Minuni -> " + m + L"Minuni4.exe | LAUNCHER_x64.exe"});
    AERO_CHECK(AltProgram({Spre(L"a", m + L"jos\\alt.exe"), Spre(L"b", m + L"LAUNCHER_x64.exe"), Spre(L"c", m + L"Minuni4.exe")}, doua) == V{L"Jos -> " + m + L"jos\\jos.exe | alt.exe"});
    AERO_CHECK(AltProgram({Spre(L"a", m + L"jos\\alt.exe"), Spre(L"b", m + L"Minuni4.exe")}, {doua[1], doua[0]}) == V{L"Jos -> " + m + L"jos\\jos.exe | alt.exe"});
    AERO_CHECK(AltProgram({}, doua).empty() && AltProgram({Spre(L"a", m + L"nu e.exe"), Spre(L"b", L"E:\\x.exe")}, doua).empty());
    // a list written before: an uninstaller is not in it any more
    std::vector<Joc> vechi(2), citite;
    vechi[0].nume = L"Quest";
    vechi[0].exe = L"D:\\Quest\\quest.exe";
    vechi[1].nume = L"Old Quest";
    vechi[1].exe = L"D:\\Old Quest\\Old Quest_uninst.exe";
    AERO_CHECK(DinJson(InJson(vechi), citite) && citite.size() == 1 && citite[0].nume == L"Quest");
}

// "Remove" means removed: the search of the drives skips the folder, until the person adds it again. A folder added inside it wins
void TestExcluse(const std::wstring& rad) {
    const std::wstring disc = rad + L"\\excl", mare = disc + L"\\Big", inauntru = mare + L"\\In";
    bool ok = Copiaza(L"pe32_x86_gui.bin", mare + L"\\One\\One.exe") && Gol(mare + L"\\One\\main.pak");
    ok &= Copiaza(L"pe32_x86_gui.bin", inauntru + L"\\Two\\Two.exe") && Gol(inauntru + L"\\Two\\main.pak");
    ok &= Copiaza(L"pe32_x86_gui.bin", disc + L"\\Bigger\\Bigger.exe") && Gol(disc + L"\\Bigger\\main.pak");  // the same beginning, another folder
    AERO_CHECK(ok);
    const auto Nume = [](const std::vector<Joc>& v) {
        std::vector<std::wstring> r;
        for (const Joc& j : v) r.push_back(j.nume);
        return r;
    };
    using V = std::vector<std::wstring>;
    OptiuniScanare o;
    o.discuri = {disc};
    const std::vector<Joc> tot = Scaneaza(o);
    AERO_CHECK((Nume(tot) == V{L"Bigger", L"One", L"Two"}));
    std::wstring altfel = mare;
    CharUpperBuffW(altfel.data(), static_cast<DWORD>(altfel.size()));
    o.excluse = {altfel};
    AERO_CHECK((Nume(Scaneaza(o)) == V{L"Bigger"}));
    AERO_CHECK((Nume(Dupa({}, tot, false, {}, o)) == V{L"Bigger"}));  // and what the drives had already given goes too
    o.dosare = {inauntru};
    const std::vector<Joc> cuDosar = Scaneaza(o);
    AERO_CHECK((Nume(cuDosar) == V{L"Bigger", L"Two"}) && Gaseste(cuDosar, L"Two") && Gaseste(cuDosar, L"Two")->sursa == Sursa::Dosar);

    // removed inside an added one: its own search does not bring it back either
    o = {};
    o.dosare = {mare};
    o.excluse = {inauntru};
    AERO_CHECK((Nume(Scaneaza(o)) == V{L"One"}));
    o.excluse = {mare + L"\\One"};  // the exe right in the removed one
    AERO_CHECK((Nume(Scaneaza(o)) == V{L"Two"}));
    // a game deeper in the added folder than its own search goes, inside a removed one: the drive's walk still reaches it
    const std::wstring adanc = inauntru + L"\\1\\2\\3\\Low";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", adanc + L"\\4\\Deep\\Low.exe") && Gol(adanc + L"\\4\\Deep\\main.pak"));
    o.discuri = {disc};
    o.dosare = {inauntru};
    o.excluse = {mare};
    o.adancimeDisc = 9;
    AERO_CHECK((Nume(Scaneaza(o)) == V{L"Bigger", L"Deep", L"Two"}));
    // only a subfolder of a game is removed, the one with the better exe: the game stays, with its other exe, from a drive and from a folder
    const std::wstring delta = disc + L"\\Delta";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", delta + L"\\other.exe") && Copiaza(L"pe32p_x64_consola.bin", delta + L"\\bin\\Delta.exe") && Gol(delta + L"\\main.pak"));
    for (const bool prinDosar : {false, true}) {
        OptiuniScanare q;
        (prinDosar ? q.dosare : q.discuri) = {disc};
        const std::vector<Joc> intreg = Scaneaza(q);
        AERO_CHECK(Gaseste(intreg, L"Delta") && Gaseste(intreg, L"Delta")->exe == delta + L"\\bin\\Delta.exe");
        q.excluse = {delta + L"\\bin"};
        const std::vector<Joc> dupa = Scaneaza(q);
        AERO_CHECK(Gaseste(dupa, L"Delta") && Gaseste(dupa, L"Delta")->exe == delta + L"\\other.exe" && dupa.size() == intreg.size());
    }

    // a removed folder that is itself a game stays removed, with a folder of the library somewhere inside it: neither the walk that goes through it
    // nor the name of the folder above "bin" brings its exe back
    const std::wstring joc = disc + L"\\Whole", mods = joc + L"\\mods", bin = joc + L"\\bin";
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", joc + L"\\Whole.exe") && Gol(joc + L"\\main.pak") && Copiaza(L"pe32_x86_gui.bin", mods + L"\\Mod\\Mod.exe"));
    AERO_CHECK(Copiaza(L"pe32_x86_gui.bin", bin + L"\\second.exe") && Gol(bin + L"\\main.pak"));
    for (const std::wstring& pus : {mods, bin}) {
        OptiuniScanare q;
        q.discuri = {disc};
        AERO_CHECK(Gaseste(Scaneaza(q), L"Whole"));
        q.excluse = {joc};
        q.dosare = {pus};
        for (const Joc& j : Scaneaza(q)) AERO_CHECK(j.exe != joc + L"\\Whole.exe");
    }

    // the closest folder decides
    OptiuniScanare x;
    x.excluse = {L"D:\\Games"};
    AERO_CHECK(EsteExclus(L"d:\\games", x) && EsteExclus(L"D:\\Games\\A\\a.exe", x) && !EsteExclus(L"D:\\Games2\\a.exe", x) && !EsteExclus(L"D:\\", x));
    x.dosare = {L"D:\\Games\\Mine"};
    AERO_CHECK(!EsteExclus(L"D:\\Games\\Mine\\a.exe", x) && EsteExclus(L"D:\\Games\\Other\\a.exe", x));
    x.excluse.push_back(L"D:\\Games\\Mine\\Not this");
    AERO_CHECK(EsteExclus(L"D:\\Games\\Mine\\Not this\\a.exe", x) && !EsteExclus(L"D:\\Games\\Mine\\a.exe", x));
    x.excluse = {L"D:\\Games"};
    x.dosare = {L"D:\\GAMES"};  // the same folder on both lists: the person has it in the library
    AERO_CHECK(!EsteExclus(L"D:\\Games\\A\\a.exe", x) && !EsteExclus(L"D:\\Games", x));
    x = {};
    x.excluse = {L"E:\\"};
    AERO_CHECK(EsteExclus(L"E:\\", x) && EsteExclus(L"E:\\Games\\a.exe", x) && !EsteExclus(L"D:\\Games\\a.exe", x) && !EsteExclus(L"D:\\x", {}));

    // the settings: removed goes onto the list, added again comes off it; both lists survive the file
    Setari s;
    AERO_CHECK(AdaugaDosar(s, mare) && !AdaugaDosar(s, altfel) && s.dosare.size() == 1 && s.excluse.empty());
    AERO_CHECK(InJson(s).find("excluded") == std::string::npos);
    AERO_CHECK(!EliminaDosar(s, 1) && EliminaDosar(s, 0) && s.dosare.empty() && s.excluse == V{mare});
    std::vector<std::string> av;
    AERO_CHECK(DinJson(InJson(s), &av).excluse == V{mare} && av.empty());
    // a second one does not push the first off the list
    AERO_CHECK(AdaugaDosar(s, inauntru) && EliminaDosar(s, 0) && (s.excluse == V{mare, inauntru}));
    AERO_CHECK((DinJson(InJson(s), &av).excluse == V{mare, inauntru}) && av.empty() && AdaugaDosar(s, inauntru) && EliminaDosar(s, 0) && s.excluse.size() == 2);
    AERO_CHECK(AdaugaDosar(s, altfel) && s.excluse == V{inauntru} && s.dosare == V{altfel});
    AERO_CHECK(DinJson(R"({"excluded": "D:\\x"})", &av).excluse.empty() && av.size() == 1);
}

// a folder added while the drives are walked is searched at once, then the drives again; Stop ends everything
void TestOrdineaCautarilor() {
    using O = OrdineCautari;
    StatScanare gata, oprita;
    oprita.oprita = oprita.opritaDeUtilizator = true;
    O o;
    AERO_CHECK(o.Gata(true, gata) == O::Urmeaza::Nimic);
    // added while the drives are walked: interrupted without a word, the folders, then the drives, then nothing
    AERO_CHECK(o.CerutInTimp(true) && o.Intrerupta());
    AERO_CHECK(o.Gata(true, oprita) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Discuri && o.Gata(true, gata) == O::Urmeaza::Nimic);
    // another one added while the folders are searched: they once more, and the drives still come
    AERO_CHECK(o.CerutInTimp(true) && o.Gata(true, oprita) == O::Urmeaza::Dosare && !o.CerutInTimp(false));
    AERO_CHECK(o.Gata(false, gata) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Discuri && o.Gata(true, gata) == O::Urmeaza::Nimic);
    // the drives had just reached their end: not walked again
    AERO_CHECK(o.CerutInTimp(true) && o.Gata(true, gata) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Nimic);
    // Stop, then a folder added before the search ends: said, the folder searched, the drives not
    o.Oprit(true);
    AERO_CHECK(!o.CerutInTimp(true) && !o.Intrerupta() && o.Gata(true, oprita) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Nimic);
    // a folder added, then Stop: the person's Stop, so it is said, and the drives do not come back
    AERO_CHECK(o.CerutInTimp(true));
    o.Oprit(true);
    AERO_CHECK(!o.Intrerupta() && o.Gata(true, oprita) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Nimic);
    // Stop pressed just after the search ended (its button is drawn until the next frame): the next walk of the drives can still be interrupted
    o.Oprit(false);
    AERO_CHECK(o.CerutInTimp(true) && o.Intrerupta() && o.Gata(true, oprita) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Discuri &&
               o.Gata(true, gata) == O::Urmeaza::Nimic);
    // a removed folder is added again: it first, then the drives, also when only folders were being searched; Stop still ends everything
    o.SiDiscuri();
    AERO_CHECK(o.Gata(false, gata) == O::Urmeaza::Discuri && o.Gata(true, gata) == O::Urmeaza::Nimic);
    AERO_CHECK(!o.CerutInTimp(false));
    o.SiDiscuri();
    AERO_CHECK(o.Gata(false, gata) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Discuri && o.Gata(true, gata) == O::Urmeaza::Nimic);
    o.Oprit(true);
    o.SiDiscuri();
    AERO_CHECK(o.Gata(false, oprita) == O::Urmeaza::Nimic);
    // only folders are searched: nothing to interrupt
    AERO_CHECK(!o.CerutInTimp(false) && !o.Intrerupta() && o.Gata(false, gata) == O::Urmeaza::Dosare && o.Gata(false, gata) == O::Urmeaza::Nimic);
}

// Many programs in one place, and none is left out without a word: right in the person's own folder, and old games without signs of one in a folder of a shelf
void TestMulte(const std::wstring& rad) {
    const auto Nr = [](int i) { return std::to_wstring(1000 + i).substr(1); };
    bool ok = true;
    for (int i = 0; i < 250; ++i) ok &= Copiaza(L"pe32_x86_gui.bin", rad + L"\\many\\Mine\\quest" + Nr(i) + L".exe");
    for (const wchar_t* x : {L"Alfa", L"Beta", L"Gama"}) ok &= Copiaza(L"pe32_x86_gui.bin", rad + L"\\many\\disk\\Jocuri\\" + x + L"\\" + x + L".exe") && Gol(rad + L"\\many\\disk\\Jocuri\\" + x + L"\\main.pak");
    for (int i = 0; i < 120; ++i)
        for (const std::wstring& x : {L"farm" + Nr(i), std::wstring(L"harta")}) ok &= Copiaza(L"pe32_x86_gui.bin", rad + L"\\many\\disk\\Jocuri\\Vechi\\Farm " + Nr(i) + L"\\" + x + L".exe");
    AERO_CHECK(ok);
    OptiuniScanare mele, disc;
    mele.dosare = {rad + L"\\many\\Mine"};
    disc.discuri = {rad + L"\\many\\disk"};
    const std::size_t aleMele = Scaneaza(mele).size(), aleDiscului = Scaneaza(disc).size();
    if (aleMele != 250 || aleDiscului != 123) std::printf("  of 250 programs in the person's folder: %zu; of 123 games on the drive: %zu\n", aleMele, aleDiscului);
    AERO_CHECK(aleMele == 250 && aleDiscului == 123);
    // a folder with no path ("--library" with one that Windows does not take): the folder that the launcher was started from is not searched in its place
    wchar_t inainte[MAX_PATH] = {};
    AERO_CHECK(GetCurrentDirectoryW(MAX_PATH, inainte) != 0 && SetCurrentDirectoryW((rad + L"\\many\\Mine").c_str()));
    OptiuniScanare fara;
    fara.dosare = {L""};
    const std::size_t aleNimanui = Scaneaza(fara).size();
    AERO_CHECK(SetCurrentDirectoryW(inainte) && aleNimanui == 0);
}

void TestScanare() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring rad = DosarExe() + L"\\teste_app_tmp\\scan";
    Sterge(rad);
    fs::PermiteDosar(DosarExe() + L"\\teste_app_tmp");
    const std::wstring lib = rad + L"\\lib", desk = rad + L"\\desk";
    bool ok = true;
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Zebu\\Zebu.exe") && Gol(lib + L"\\Zebu\\main.pak");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Zebu\\unins000.exe") && Copiaza(L"pe32_x86_gui.bin", lib + L"\\Zebu\\ZebuConfig.exe");
    ok &= Copiaza(L"mz_dos.bin", lib + L"\\Old Dos Game\\GAME.EXE");
    ok &= Copiaza(L"net_anycpu.bin", lib + L"\\Net Game\\NetGame.exe");
    ok &= Copiaza(L"ne_windows.bin", lib + L"\\Sixteen\\WIN16.EXE");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Redist only\\vcredist_x86.exe");
    ok &= Copiaza(L"pe32p_x64_consola.bin", lib + L"\\Big Game\\Binaries\\Win64\\BigGame.exe") && Gol(lib + L"\\Big Game\\Binaries\\Win64\\steam_api64.dll");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Big Game\\_CommonRedist\\Game.exe");
    ok &= Gol(lib + L"\\Tool Folder\\readme.txt");
    ok &= Copiaza(L"un_octet.bin", lib + L"\\Broken\\game.exe");
    ok &= Copiaza(L"pe_dll.bin", lib + L"\\Only Dll\\thing.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\single.exe") && Copiaza(L"pe32_x86_gui.bin", lib + L"\\setup.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Jocuri ăîș\\Joc Ăla.exe");
    ok &= Copiaza(L"pe32_x86_gui.bin", lib + L"\\Fake\\Fake.exe", std::string(4096, '\0') + "Inno Setup Setup Data (5.5.7)");
    ok &= Scurtatura(desk + L"\\Zebu Deluxe.lnk", lib + L"\\Zebu\\Zebu.exe");
    ok &= Scurtatura(desk + L"\\Gone.lnk", lib + L"\\Gone\\Gone.exe");
    ok &= Copiaza(L"pe32p_x64_consola.bin", desk + L"\\Direct.exe");
    // put right in the person's list: a game that is called as a tool stays, what installs or uninstalls one does not
    ok &= Copiaza(L"pe32_x86_gui.bin", desk + L"\\ZebuServer.exe") && Copiaza(L"pe32_x86_gui.bin", desk + L"\\setup.exe") && Copiaza(L"pe32_x86_gui.bin", desk + L"\\unins000.exe");
    ok &= Scurtatura(desk + L"\\Sub\\Other.lnk", lib + L"\\Net Game\\NetGame.exe");
    AERO_CHECK(ok);

    AERO_CHECK(AreMarcajInstalator(lib + L"\\Fake\\Fake.exe"));
    AERO_CHECK(!AreMarcajInstalator(lib + L"\\Zebu\\Zebu.exe"));
    AERO_CHECK(NumeDinVersiune(lib + L"\\Zebu\\Zebu.exe").empty());  // the sample has no version resource
    // version.dll comes from the system folder at run time, never imported: the launcher's own version resource
    // (built before the tests run: AeroGame.exe is in app\ next to AeroTests.exe) is read through it
    AERO_CHECK(FunctiiVersiune() != nullptr);
    AERO_CHECK(NumeDinVersiune(DosarExe() + L"\\app\\AeroGame.exe") == L"Aero Game Launcher");

    OptiuniScanare o;
    o.desktopGames = true;
    o.desktopGamesCale = desk;
    o.dosare = {lib};
    StatScanare st;
    const std::vector<Joc> j = Scaneaza(o, &st);
    std::vector<std::wstring> nume;
    for (const Joc& x : j) nume.push_back(x.nume);
    const std::vector<std::wstring> asteptat = {L"Big Game", L"Direct", L"Jocuri ăîș", L"Old Dos Game", L"Other", L"single", L"Sixteen", L"Zebu Deluxe", L"ZebuServer"};
    AERO_CHECK(nume == asteptat);
    if (nume != asteptat) {
        for (const Joc& x : j) std::printf("  found: %ls -> %ls (%s)\n", x.nume.c_str(), x.exe.c_str(), pe::Nume(x.tip));
    }
    AERO_CHECK(st.scurtaturiStricate == 1 && st.stricate.size() == 1 && st.stricate[0].find(L"Gone.lnk") != std::wstring::npos);
    if (const Joc* z = Gaseste(j, L"Zebu Deluxe")) {  // the shortcut wins over the same exe found in the folder
        AERO_CHECK(z->sursa == Sursa::Scurtatura && z->exe == lib + L"\\Zebu\\Zebu.exe" && z->tip == pe::Tip::Biti32 && z->incredere == 100);
        AERO_CHECK(z->dosar == lib + L"\\Zebu");
    }
    if (const Joc* g = Gaseste(j, L"Big Game")) AERO_CHECK(g->exe.find(L"Binaries\\Win64\\BigGame.exe") != std::wstring::npos && g->tip == pe::Tip::Biti64);
    if (const Joc* g = Gaseste(j, L"Old Dos Game")) AERO_CHECK(g->tip == pe::Tip::MsDos && g->sursa == Sursa::Dosar);
    if (const Joc* g = Gaseste(j, L"Sixteen")) AERO_CHECK(g->tip == pe::Tip::Biti16);
    if (const Joc* g = Gaseste(j, L"Other")) AERO_CHECK(g->tip == pe::Tip::NetAnyCpu && g->sursa == Sursa::Scurtatura);
    if (const Joc* g = Gaseste(j, L"Direct")) AERO_CHECK(g->sursa == Sursa::Desktop && g->tip == pe::Tip::Biti64);
    if (const Joc* g = Gaseste(j, L"Jocuri ăîș")) AERO_CHECK(g->exe.find(L"Joc Ăla.exe") != std::wstring::npos);

    // the same folder walked as a disk: only folders with signs of a game
    OptiuniScanare d;
    d.discuri = {lib};
    const std::vector<Joc> dj = Scaneaza(d, nullptr);
    nume.clear();
    for (const Joc& x : dj) nume.push_back(x.nume);
    AERO_CHECK((nume == std::vector<std::wstring>{L"Big Game", L"Zebu"}));
    for (const Joc& x : dj) AERO_CHECK(x.sursa == Sursa::Disc);

    // the cache: written and read back the same; damaged -> refused
    std::vector<Joc> inapoi;
    for (const std::vector<Joc>& v : {j, dj}) {  // the folders' and the drives'
        AERO_CHECK(DinJson(InJson(v), inapoi) && inapoi.size() == v.size());
        bool la_fel = inapoi.size() == v.size();
        for (std::size_t i = 0; la_fel && i < v.size(); ++i)
            la_fel = inapoi[i].nume == v[i].nume && inapoi[i].exe == v[i].exe && inapoi[i].tip == v[i].tip && inapoi[i].sursa == v[i].sursa &&
                     inapoi[i].incredere == v[i].incredere && inapoi[i].gasitPrin == v[i].gasitPrin && inapoi[i].dosar == v[i].dosar;
        AERO_CHECK(la_fel);
    }
    AERO_CHECK(DinJson("{\"v\":1,\"games\":[{\"name\":\"x\"}]}", inapoi) && inapoi.empty());
    AERO_CHECK(!DinJson("[]", inapoi) && !DinJson("{\"v\":1}", inapoi));

    // a limit on folders: the scan stops and says so
    OptiuniScanare mic;
    mic.dosare = {lib};
    mic.maxDosare = 3;
    StatScanare sm;
    Scaneaza(mic, &sm);
    AERO_CHECK(sm.limite == std::vector<std::wstring>{lib} && !sm.oprita);
    // stopped from outside (the launcher closes during a scan): it says so, and finds nothing more
    std::atomic<bool> stop{true};
    OptiuniScanare op;
    op.dosare = {lib};
    op.opreste = &stop;
    StatScanare so;
    AERO_CHECK(Scaneaza(op, &so).empty() && so.oprita && so.limite.empty());
    TestOprire(rad);
    TestInauntru(rad);
    TestAsezari(rad);
    TestNumeleInOriceLoc(rad);
    TestRaftulNuPierde(rad);
    TestTineMinteClientii();
    TestSteam(rad);
    TestGog(rad);
    TestMagazine(rad);
    TestScriereaNumelui(rad);
    TestPotrivire(rad);
    TestScurtaturi(rad);
    TestExcluse(rad);
    TestMulte(rad);

    Sterge(DosarExe() + L"\\teste_app_tmp");
    AERO_CHECK(GetFileAttributesW((DosarExe() + L"\\teste_app_tmp").c_str()) == INVALID_FILE_ATTRIBUTES);
    if (SUCCEEDED(com)) CoUninitialize();
}

// no Windows dialog of the launcher or the installer adds what the person picked to the recent items, and each one keeps the
// options it was given
void TestDialogFisier() {
    constexpr DWORD deAcum = 0x00000002;  // an option GetOptions already had (FOS_OVERWRITEPROMPT)
    for (const DWORD o : {OptiuniDosar(deAcum), OptiuniFisier(deAcum)}) {
        AERO_CHECK((o & FOS_DONTADDTORECENT) != 0);
        AERO_CHECK((o & FOS_FORCEFILESYSTEM) != 0 && (o & FOS_PATHMUSTEXIST) != 0 && (o & deAcum) != 0);
    }
    AERO_CHECK((OptiuniDosar(0) & FOS_PICKFOLDERS) != 0 && (OptiuniDosar(0) & FOS_FILEMUSTEXIST) == 0);
    AERO_CHECK((OptiuniFisier(0) & FOS_FILEMUSTEXIST) != 0 && (OptiuniFisier(0) & FOS_PICKFOLDERS) == 0);
}

bool Egal(const RECT& a, const RECT& b) { return EqualRect(&a, &b) != FALSE; }

// the saved place comes back whole onto a monitor, and the smallest size uses one DPI for the client area and the frame
void TestZona() {
    const RECT lucru{0, 0, 1920, 1040};
    AERO_CHECK(Egal(AduInZona({100, 100, 1200, 800}, lucru), {100, 100, 1200, 800}));     // whole on the monitor: unchanged
    AERO_CHECK(Egal(AduInZona({1400, 100, 2500, 800}, lucru), {820, 100, 1920, 800}));    // half out to the right: moved in
    AERO_CHECK(Egal(AduInZona({-300, -50, 800, 650}, lucru), {0, 0, 1100, 700}));         // out to the left and above
    AERO_CHECK(Egal(AduInZona({-40, -40, 2560, 1400}, lucru), lucru));                    // bigger than the area: cut to it
    const RECT stanga{-1920, 0, 0, 1040};                                                 // a monitor to the left: negative coordinates
    AERO_CHECK(Egal(AduInZona({-1800, 50, -700, 750}, stanga), {-1800, 50, -700, 750}));
    AERO_CHECK(Egal(AduInZona({-500, 50, 600, 750}, stanga), {-1100, 50, 0, 750}));
    AERO_CHECK(Egal(AduInZona({5000, 3000, 6100, 3700}, lucru), {820, 340, 1920, 1040}));  // its monitor is gone: onto the nearest

    // a window snapped to the left half on Windows 10 / 11 is saved 7 pixels outside and must stay where it is; Windows 7 has no such frame
    const RECT lipita{-7, 0, 967, 1047};
    AERO_CHECK(Egal(AduInZona(lipita, ZonaFerestrei(lucru, true, 96)), lipita));
    AERO_CHECK(Egal(AduInZona(lipita, ZonaFerestrei(lucru, false, 96)), {0, 0, 974, 1040}));

    // the smallest size: client area and frame at the same DPI
    for (const UINT dpi : {96u, 144u, 192u}) {
        RECT rama{0, 0, 0, 0};
        using P = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
        if (const auto f = Functie<P>(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi")) f(&rama, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
        else AdjustWindowRectEx(&rama, WS_OVERLAPPEDWINDOW, FALSE, 0);
        const SIZE m = MarimeMinima(800, 540, dpi, {0, 0, 10000, 10000});
        AERO_CHECK(m.cx == static_cast<LONG>(800 * dpi / 96) + rama.right - rama.left);
        AERO_CHECK(m.cy == static_cast<LONG>(540 * dpi / 96) + rama.bottom - rama.top);
    }
    // Windows says nothing of the window itself on Windows 10 1507 and 1511: the monitor it is on is asked, not the main one. Windows 7: one scale for all of them
    AERO_CHECK(DpiDin(144, 192, 96) == 144 && DpiDin(0, 192, 96) == 192 && DpiDin(0, 0, 120) == 120 && DpiDin(0, 0, 0) == 96);
    const SIZE mic = MarimeMinima(800, 540, 192, lucru);  // an area smaller than the smallest size: the area wins
    AERO_CHECK(mic.cx <= 1920 && mic.cy == 1040);

    // saved at one scale, opened at another: the same size for the eyes, never under the smallest, still whole on the monitor
    const RECT mare{0, 0, 3840, 2080};
    const SIZE fara{0, 0};
    AERO_CHECK(Egal(LoculSalvat({100, 100, 1200, 800}, 96, 192, mare, fara), {100, 100, 2300, 1500}));
    AERO_CHECK(Egal(LoculSalvat({100, 100, 2300, 1500}, 192, 96, lucru, fara), {100, 100, 1200, 800}));
    AERO_CHECK(Egal(LoculSalvat({100, 100, 1200, 800}, 0, 192, mare, fara), {100, 100, 1200, 800}));  // from a file that does not say
    AERO_CHECK(Egal(LoculSalvat({100, 100, 1200, 800}, 144, 144, mare, fara), {100, 100, 1200, 800}));
    AERO_CHECK(Egal(LoculSalvat({100, 100, 1200, 800}, 0, 192, mare, {1616, 1119}), {100, 100, 1716, 1219}));
    AERO_CHECK(Egal(LoculSalvat({1000, 500, 2100, 1200}, 96, 192, lucru, {1616, 1040}), {0, 0, 1920, 1040}));

    // a real window, never shown: its normal place is known also while it is maximized or minimized, wherever the taskbar is
    WNDCLASSW cls{};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"AeroTests.Zona";
    RegisterClassW(&cls);
    RECT lucruAici{};
    AERO_CHECK(SystemParametersInfoW(SPI_GETWORKAREA, 0, &lucruAici, 0) != FALSE);
    const RECT cerut{lucruAici.left + 60, lucruAici.top + 40, lucruAici.left + 560, lucruAici.top + 440};
    for (const DWORD stil : {DWORD{0}, DWORD{WS_MAXIMIZE}, DWORD{WS_MINIMIZE}}) {
        const HWND h = CreateWindowExW(WS_EX_NOACTIVATE, cls.lpszClassName, L"", WS_OVERLAPPEDWINDOW | stil, cerut.left, cerut.top, cerut.right - cerut.left,
                                       cerut.bottom - cerut.top, nullptr, nullptr, cls.hInstance, nullptr);
        AERO_CHECK(h != nullptr);
        if (!h) continue;
        RECT loc{};
        bool maximizata = false;
        AERO_CHECK(LoculNormal(h, loc, maximizata) && maximizata == (stil == WS_MAXIMIZE) && (IsIconic(h) != FALSE) == (stil == WS_MINIMIZE));
        if (!Egal(loc, cerut)) std::printf("  the normal place with style %08lx: %ld %ld %ld %ld\n", stil, loc.left, loc.top, loc.right, loc.bottom);
        AERO_CHECK(Egal(loc, cerut));
        if (stil == WS_MAXIMIZE) {  // minimized from there: it comes back maximized
            WINDOWPLACEMENT p{};
            p.length = sizeof p;
            AERO_CHECK(GetWindowPlacement(h, &p) != FALSE);
            p.showCmd = SW_SHOWMINNOACTIVE;
            p.flags = WPF_RESTORETOMAXIMIZED;
            AERO_CHECK(SetWindowPlacement(h, &p) != FALSE && IsIconic(h));
            AERO_CHECK(LoculNormal(h, loc, maximizata) && maximizata && Egal(loc, cerut));
        }
        DestroyWindow(h);
    }
    UnregisterClassW(cls.lpszClassName, cls.hInstance);
}

}  // namespace

void TestApp() {
    TestArgumente();
    TestArgumenteCerinte();
    TestDialogFisier();
    TestZona();
    TestSetari();
    TestModGrafic();
    TestLocuri();
    TestClasificator();
    TestDiscuri();
    TestOrdineaCautarilor();
    TestScanare();
}

}  // namespace aero::test
