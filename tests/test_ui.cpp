// Aero Game Launcher - tests for the interface (src/ui): which mode each video card gets, the site's paragraphs, no clipped
// interface text on any page (both modes, 100/125/150/200%, English and Romanian, the smallest and the usual window, menu open,
// scrolled to the end), the clicks and keys, the version card's links, and samples for the eyes in mostre_ui\ next to the exe.
#include <windows.h>
#include <objbase.h>

#include <cmath>
#include <cstdio>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "Test.h"
#include "app/Legaturi.h"
#include "common/Fs.h"
#include "common/I18n.h"
#include "common/Json.h"
#include "gfx/Png.h"
#include "gfx/Raster.h"
#include "gfx/Text.h"
#include "ui/DialogUpdate.h"
#include "ui/Interfata.h"
#include "update/Changelog.h"

namespace aero::test {
namespace {

using app::ModGrafic;
using gfx::Drept;
using gfx::TipMotor;
using i18n::Limba;
using ui::Ce;
using ui::Interfata;
using ui::Pagina;
using ui::Placa;
using Id = ui::Interfata::Id;

std::wstring DosarExe() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring exe(buf, n);
    return exe.substr(0, exe.find_last_of(L'\\'));
}

void TestPlaci() {
    const Placa hd4850{TipMotor::D3D11, 0xa100, 512ull << 20, false};  // DirectX 10.1
    AERO_CHECK(!ui::ModernPermis(hd4850));
    AERO_CHECK(!ui::EsteModern(ModGrafic::Auto, hd4850));
    AERO_CHECK(!ui::EsteModern(ModGrafic::Modern, hd4850));  // chosen but impossible: Classic is drawn
    const Placa gtx660{TipMotor::D3D11, 0xb000, 2048ull << 20, false};  // exactly the Aero Modern minimum
    AERO_CHECK(ui::ModernRecomandat(gtx660) && ui::EsteModern(ModGrafic::Auto, gtx660));
    AERO_CHECK(!ui::EsteModern(ModGrafic::Classic, gtx660));
    const Placa gtx660b{TipMotor::D3D11, 0xb000, 1990ull << 20, false};  // the same card, as some drivers report it
    AERO_CHECK(ui::ModernRecomandat(gtx660b));
    const Placa mic{TipMotor::D3D11, 0xb000, 1024ull << 20, false};
    AERO_CHECK(ui::ModernPermis(mic) && !ui::ModernRecomandat(mic) && !ui::EsteModern(ModGrafic::Auto, mic));
    AERO_CHECK(ui::EsteModern(ModGrafic::Modern, mic));  // the user may choose it
    const Placa integrata{TipMotor::D3D11, 0xb000, 128ull << 20, false};
    AERO_CHECK(!ui::EsteModern(ModGrafic::Auto, integrata) && ui::EsteModern(ModGrafic::Modern, integrata));
    const Placa basic{TipMotor::D3D11, 0xb000, 0, true};  // Microsoft Basic Render Driver
    AERO_CHECK(ui::ModernPermis(basic) && !ui::ModernRecomandat(basic));
    const Placa d3d9{TipMotor::D3D9, 0, 0, false};
    AERO_CHECK(!ui::ModernPermis(d3d9) && !ui::EsteModern(ModGrafic::Modern, d3d9));
    const Placa sw{TipMotor::Software, 0, 0, true};
    AERO_CHECK(!ui::ModernPermis(sw) && !ui::EsteModern(ModGrafic::Auto, sw));
    const Placa rtx{TipMotor::D3D11, 0xb000, 16ull << 30, false};
    AERO_CHECK(ui::EsteModern(ModGrafic::Auto, rtx));
}

void TestMarkdown() {
    std::wstring s;
    std::vector<gfx::Stil> st;
    std::vector<std::wstring> leg;
    ui::Markdown(L"made by **Nobody**, see [Transparency](#/transparency).", s, st, leg);
    AERO_CHECK(s == L"made by Nobody, see Transparency.");
    AERO_CHECK(st.size() == 2 && leg.size() == 2);
    if (st.size() == 2 && leg.size() == 2) {
        AERO_CHECK(st[0].inceput == 8 && st[0].lungime == 6 && st[0].aldin && !st[0].legatura);
        AERO_CHECK(st[1].inceput == 20 && st[1].lungime == 12 && st[1].legatura && leg[1] == L"#/transparency");
    }
    ui::Markdown(L"a ** b [c", s, st, leg);  // not closed: the text as it is
    AERO_CHECK(s == L"a ** b [c" && st.empty());
}

ui::Date DateTest() {
    ui::Date d;
    d.eticheta = L"V0.9 Build 0 (ALEXANDRIA) Pre-release";
    d.canal = "beta";  // a Pre-release is on the Beta channel
    d.versiuneCompleta = L"0.9.0.0 \u00b7 x64 \u00b7 Release \u00b7 commit 1a2b3c4 \u00b7 2026-12-05 10:00 UTC \u00b7 MSVC 14.44";
    d.windows.stare = os::Stare::Oficial;
    d.windows.nume = L"Windows 11 26H2";
    d.windows.build = 26300;
    d.windows.compat = true;
    d.placa = {TipMotor::D3D11, 0xb000, 12ull << 30, false};
    d.numePlaca = L"NVIDIA GeForce RTX 3070 Ti Laptop GPU";
    d.directx = {12, 0xc200};
    d.directxGata = true;
    const pe::Tip tipuri[] = {pe::Tip::Biti64, pe::Tip::Biti32, pe::Tip::Biti16, pe::Tip::MsDos,
                              pe::Tip::NetAnyCpu, pe::Tip::Net32Preferat, pe::Tip::Arm64, pe::Tip::Altul};
    for (int i = 0; i < 60; ++i) {
        app::Joc j;
        j.nume = i == 0 ? std::wstring(L"Jocuri ăîșțâ ĂÎȘȚÂ") : i == 1 ? std::wstring(180, L'W') : L"Game " + std::to_wstring(i);
        j.exe = L"D:\\Jocuri\\Un dosar cu un nume foarte lung pentru test\\" + j.nume + L"\\Binaries\\Win64\\game.exe";
        j.dosar = L"D:\\Jocuri\\" + j.nume;
        j.tip = tipuri[i % 8];
        d.jocuri.push_back(j);
    }
    // from a store, with the longest name of one: the name is shown, and the game is started through it
    d.magazinePornesc = true;
    d.jocuri[3].magazin = app::magazine::Magazin::Epic;
    d.jocuri[3].idMagazin = "a:b:c";
    d.jocuri[3].cuMagazin = d.jocuri[3].prinMagazin = d.jocuri[3].clientAici = true;
    d.jocuri[5].magazin = app::magazine::Magazin::Amazon;
    d.jocuri[5].cuMagazin = true;
    d.dosare = {L"D:\\Jocuri", L"E:\\Games\\" + std::wstring(150, L'x')};
    d.sha256 = L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    d.potrivire = 2;
    d.mesaj = L"Status: " + std::wstring(300, L'm');
    return d;
}

struct Cadru {
    gfx::Atlas a;
    gfx::ListaDesen l{a};
};

// the biggest update window there is: an early AeroPack's long label, a note, a long changelog with one very long line
ui::Dialog DialogLung() {
    update::Changelog cl;
    cl.eticheta = "V1.0 Build 149 (VALLUM_ANTONINI_SECUNDUM) AeroPack 3 Beta update";
    cl.tip = "beta";
    cl.nota = "A note of the changelog about this version, long enough to need a second line in the update window even when that is as wide as it gets, and a third one in a small one.";
    for (const char* titlu : {"New", "Improved", "Graphics engine", "Squashed bugs"}) {
        update::SectiuneChangelog s;
        s.titlu = titlu;
        for (int i = 0; i < 9; ++i)
            s.randuri.push_back("Library: a line of the changelog that is long enough to wrap at the smallest window size, number " +
                                std::to_string(i));
        cl.sectiuni.push_back(s);
    }
    cl.sectiuni[0].randuri.push_back(std::string(420, 'W'));  // one word wider than the window: it must still not be clipped
    return ui::DialogVerificat(cl.eticheta, cl);
}

// the refusals and results, one per index (the longest messages included)
ui::Dialog DialogEroare(int i) {
    update::RezultatUpdater r;
    switch (i % 9) {
        case 7: return ui::DialogSetariNecitite("cannot open the file (error 32)");
        case 8: return ui::DialogSetariDeteriorate(L"C:\\Users\\" + std::wstring(100, L'W') + L"\\AppData\\Local\\AeroGameLauncher\\settings.json.damaged");
        case 0: r.problema = "journal"; break;
        case 1: r.restaurat = true; r.problema = "failed"; break;
        case 2: r.problema = "busy"; break;
        case 3: r.problema = "rollback_failed"; break;
        case 4: r.problema = "not_installed"; break;
        case 5: return ui::DialogCalePreaLunga({false, false, 259, 154});
        default: return ui::DialogNuPorneste(L"The process cannot access the file because it is being used by another process");
    }
    return ui::DialogDupaUpdate(r, {}, L"V0.9 Build 0 (ALEXANDRIA) Pre-release");
}

// one frame; a full atlas is emptied and the frame built again (what the window does)
void Fa(Interfata& u, gfx::Text& t, Cadru& c, int w, int h, float s) {
    u.Construieste(c.l, w, h, s, 0.0);
    if (t.AtlasPlin()) {
        c.a.Goleste();
        t.ResetAtlasPlin();
        u.Construieste(c.l, w, h, s, 0.0);
    }
}

bool Click(Interfata& u, Id id, int index, ui::Actiune* a = nullptr) {
    Drept r;
    if (!u.GasesteZona(id, index, &r)) return false;
    const float x = r.x + r.w / 2, y = r.y + r.h / 2;
    u.Misca(x, y);
    u.Jos(x, y);
    const ui::Actiune b = u.Sus(x, y);
    if (a) *a = b;
    return true;
}

void SeteazaLimba(gfx::Text& t, Limba l) {
    i18n::Seteaza(l);
    t.SeteazaLimba(l == Limba::Ro ? L"ro-RO" : L"en-US");
}

// ui.no_clipped_text
void TestFaraTextTaiat(gfx::Text& t) {
    const float scari[] = {1.0f, 1.25f, 1.5f, 2.0f};
    const Limba inainte = i18n::Curenta();
    Cadru c;
    int cadre = 0, cuTaieturi = 0;
    for (const Limba lb : i18n::kLimbi) {
        SeteazaLimba(t, lb);
        for (const bool modern : {false, true})
            for (const float s : scari)
                for (int marime = 0; marime < 2; ++marime)
                    for (int p = 0; p < 3; ++p)
                        // 0 as opened, 1 menu open, 2 scrolled to the end, 3 the update window, 4 the same scrolled to its end,
                        // 5 a refusal / a result (a different message per page), 6 a portable copy with no games
                        for (int varianta = 0; varianta < 7; ++varianta) {
                            Interfata u(t);
                            u.date() = DateTest();
                            u.date().modAles = modern ? ModGrafic::Modern : ModGrafic::Classic;
                            // the version card's last online check: recorded (the longest rows) in the even variants, none in the odd
                            if (varianta % 2 == 0) {
                                u.date().areVerificare = true;
                                u.date().verificare.ora = "2026-12-07T16:32:05+02:00";
                                u.date().verificare.rezultat = "no_connection";
                                u.date().verificare.pas = "package:receive";
                                u.date().verificare.cod = 4294967295u;
                                u.date().verificare.http = 503;
                                u.date().verificare.winhttp = "10.0.26300.7171";
                            }
                            // the exe that does not match the official one: its row has a link too
                            if (varianta % 3 == 0) u.date().potrivire = 0;
                            // Windows 7 in the odd variants: the version card gets the KB3140245 help panel (its links too)
                            if (varianta % 2 == 1) u.date().windows.nume = L"Windows 7 SP1";
                            // the 32-bit build on a 64-bit Windows, alone and with the compatibility mode's note (the longest second line)
                            u.date().build64 = varianta % 3 != 0;
                            if (varianta == 3) u.date().windows.compat = false;
                            // games being looked for, on a drive or in a folder with a very long name: Stop beside "Add a folder"
                            if (varianta < 2) {
                                u.date().scaneaza = true;
                                u.date().scanareLocuri = {L"D:\\", u.date().dosare[1]};
                                u.date().scanareUnde = varianta;
                                u.date().scanareDosare = 200000;
                            }
                            if (varianta == 6) {
                                u.date().jocuri.clear();
                                u.date().portabil = true;
                            }
                            u.FaraAnimatii(true);
                            u.ArataPagina(static_cast<Pagina>(p));
                            const int w = static_cast<int>((marime ? 1100 : 800) * s), h = static_cast<int>((marime ? 700 : 540) * s);
                            Fa(u, t, c, w, h, s);
                            if (varianta == 1) Click(u, Id::ButonMod, 0);
                            if (varianta == 2 || varianta == 4) {
                                if (varianta == 4) {
                                    u.ArataDialog(DialogLung());
                                    Fa(u, t, c, w, h, s);  // laid out once: now it knows how tall it is
                                }
                                u.Tasta(VK_END, false);
                                Fa(u, t, c, w, h, s);
                            }
                            if (varianta == 3) u.ArataDialog(DialogLung());
                            if (varianta == 5) u.ArataDialog(DialogEroare(p + 3 * marime + (modern ? 6 : 0)));  // each of them, at every scale
                            t.GolesteTaiate();
                            Fa(u, t, c, w, h, s);
                            ++cadre;
                            if (!t.Taiate().empty()) {
                                ++cuTaieturi;
                                if (cuTaieturi <= 6)
                                    std::printf("  clipped (%s, %s, %d%%, %dx%d, page %d, variant %d): %ls\n", i18n::Cod(lb),
                                                modern ? "modern" : "classic", static_cast<int>(s * 100), w, h, p, varianta,
                                                t.Taiate().front().c_str());
                            }
                        }
    }
    AERO_CHECK(cadre == 2 * 2 * 4 * 2 * 3 * 7);
    AERO_CHECK(cuTaieturi == 0);
    t.GolesteTaiate();
    SeteazaLimba(t, inainte);
}

// the status line's advice about the folder limit is at its end: in the smallest window it is all there, in every language
void TestMesajulLimitei(gfx::Text& t) {
    const Limba inainte = i18n::Curenta();
    const std::wstring lat = L"D:\\JOCURI VECHI MUTATE DE PE CALCULATORUL VECHI", japonez = L"D:\\" + std::wstring(40, L'\x30B2'), w = L"E:\\" + std::wstring(60, L'W');
    using V = std::vector<std::wstring>;
    for (const Limba lb : i18n::kLimbi) {
        SeteazaLimba(t, lb);
        for (const float scara : {1.0f, 1.5f}) {
            Interfata u(t);
            u.date() = DateTest();
            Cadru c;
            Fa(u, t, c, static_cast<int>(800 * scara), static_cast<int>(540 * scara), scara);
            const auto Incape = [&](const std::wstring& m) { return u.IncapeMesaj(m); };
            // the room there is, reckoned here and not by the function that is tested: the window, less the version label, less the three margins
            const auto Lat = [&](const std::wstring& s) { return t.Masoara(s, {11.0f * scara, false}, {}, 1.0e6f).latime; };
            const float loc = 800.0f * scara - Lat(u.date().eticheta) - 36.0f * scara;
            std::wstring plin(40, L'n');
            while (Lat(plin + L"n") < loc - 3.0f) plin += L'n';
            AERO_CHECK(loc > 300.0f && Incape(plin));  // nothing is shortened for no reason
            while (Lat(plin) < loc + 3.0f) plin += L'n';
            AERO_CHECK(!Incape(plin));
            for (const V& limite : {V{L"C:\\", L"D:\\"}, V{L"D:\\Jocuri\\Colecția mea veche de jocuri"}, V{L"C:\\", lat}, V{lat, w}, V{japonez}, V{w, japonez, lat}}) {
                const std::wstring m = app::MesajLimita(limite, Incape);
                if (!Incape(m)) std::printf("  too long for the status line: %s\n", json::Utf8(m).c_str());
                AERO_CHECK(!m.empty() && Incape(m) && Lat(m) <= loc && m.back() == L'.');
            }
            AERO_CHECK(!Incape(std::wstring(200, L'W')));
        }
    }
    SeteazaLimba(t, inainte);
}

// The person chooses the graphics from the menu and from the settings; what can be measured comes from app::kModuriGrafice. The same choices, in the
// same order: a level that is in one place only would be offered and never measured, or measured and never offered
void TestModuri(gfx::Text& t) {
    SeteazaLimba(t, Limba::En);
    const int cate = static_cast<int>(std::size(app::kModuriGrafice));
    for (const Id unde : {Id::OptiuneMeniu, Id::ModOpt}) {
        for (int i = 0; i <= cate; ++i) {
            Interfata u(t);
            u.date() = DateTest();
            u.FaraAnimatii(true);
            Cadru c;
            if (unde == Id::ModOpt) u.ArataPagina(Pagina::Setari);
            Fa(u, t, c, 1100, 1400, 1.0f);
            if (unde == Id::OptiuneMeniu) Click(u, Id::ButonMod, 0);
            Fa(u, t, c, 1100, 1400, 1.0f);
            ui::Actiune a;
            const bool este = Click(u, unde, i, &a);
            if (i == cate) AERO_CHECK(!este);  // one more here than in the list
            else AERO_CHECK(este && a.ce == Ce::ModGrafic && a.mod == app::kModuriGrafice[i].mod);
        }
    }
}

void TestClickuri(gfx::Text& t) {
    SeteazaLimba(t, Limba::En);
    Interfata u(t);
    u.date() = DateTest();
    u.FaraAnimatii(true);
    Cadru c;
    Fa(u, t, c, 1100, 700, 1.0f);
    ui::Actiune a;

    // a tab
    AERO_CHECK(Click(u, Id::Tab, 1, &a) && a.ce == Ce::Pagina && a.pagina == Pagina::Setari && u.PaginaCurenta() == Pagina::Setari);
    Fa(u, t, c, 1100, 700, 1.0f);
    // pressed on one thing, released on another: nothing
    Drept r1, r2;
    AERO_CHECK(u.GasesteZona(Id::Tab, 0, &r1) && u.GasesteZona(Id::Tab, 2, &r2));
    u.Jos(r1.x + 2, r1.y + 2);
    AERO_CHECK(u.Sus(r2.x + 2, r2.y + 2).ce == Ce::Nimic && u.PaginaCurenta() == Pagina::Setari);
    // the settings: language, updates, a folder removed
    AERO_CHECK(Click(u, Id::Limba, 1, &a) && a.ce == Ce::Limba && a.limba == Limba::Ro);
    // each row does what is written on it
    using i18n::Text;
    const std::pair<Text, app::ModUpdate> moduri[] = {{Text::UpdatesAutomatic, app::ModUpdate::Automat}, {Text::UpdatesNotifyOnly, app::ModUpdate::Notifica}, {Text::UpdatesOff, app::ModUpdate::Oprit}};
    AERO_CHECK(std::size(ui::kModuriUpdate) == std::size(moduri) && !u.GasesteZona(Id::UpdOpt, static_cast<int>(std::size(moduri)), nullptr));
    for (int i = 0; i < static_cast<int>(std::size(moduri)); ++i) {
        const auto scris = std::find_if(std::begin(moduri), std::end(moduri), [&](const auto& x) { return x.first == ui::kModuriUpdate[i].text; });
        AERO_CHECK(Click(u, Id::UpdOpt, i, &a) && a.ce == Ce::Updateuri && scris != std::end(moduri) && a.updateuri == scris->second);
    }
    // the third press of a fast series: Windows gives it as a new first one, and it is not one. Later, or elsewhere, it is
    AERO_CHECK(ui::TineDeDublu(120, 500, 2, -2, 4, 4) && !ui::TineDeDublu(500, 500, 0, 0, 4, 4) && !ui::TineDeDublu(120, 500, 3, 0, 4, 4) && !ui::TineDeDublu(120, 500, 0, -3, 4, 4));
    AERO_CHECK(Click(u, Id::StergeDosar, 1, &a) && a.ce == Ce::StergeDosar && a.index == 1);
    AERO_CHECK(Click(u, Id::DinFisier, 0, &a) && a.ce == Ce::UpdateDinFisier);
    AERO_CHECK(Click(u, Id::CautaUpd, 0, &a) && a.ce == Ce::CautaUpdate);
    AERO_CHECK(Click(u, Id::AdaugaDosar, 0, &a) && a.ce == Ce::AdaugaDosar);
    AERO_CHECK(Click(u, Id::ModOpt, 1, &a) && a.ce == Ce::ModGrafic && a.mod == ModGrafic::Classic);

    // the library: Play, the keys, the wheel, a double click
    AERO_CHECK(Click(u, Id::Tab, 0, &a) && u.PaginaCurenta() == Pagina::Biblioteca);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::Joaca, 2, &a) && a.ce == Ce::Joaca && a.index == 2 && u.Selectat() == 2);
    u.Tasta(VK_HOME, false);
    u.Tasta(VK_DOWN, false);
    u.Tasta(VK_DOWN, false);
    u.Tasta(VK_DOWN, false);
    AERO_CHECK(u.Selectat() == 3);
    a = u.Tasta(VK_RETURN, false);
    AERO_CHECK(a.ce == Ce::Joaca && a.index == 3);
    u.Tasta(VK_END, false);
    AERO_CHECK(u.Selectat() == 59);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(u.GasesteZona(Id::Joc, 59, nullptr) && !u.GasesteZona(Id::Joc, 0, nullptr));  // scrolled to the end
    u.Roata(1000.0f);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(u.GasesteZona(Id::Joc, 0, nullptr) && !u.GasesteZona(Id::Joc, 59, nullptr));
    Drept rj;
    AERO_CHECK(u.GasesteZona(Id::Joc, 1, &rj));
    u.Jos(rj.x + 30, rj.y + rj.h / 2);
    AERO_CHECK(u.Sus(rj.x + 30, rj.y + rj.h / 2).ce == Ce::Nimic && u.Selectat() == 1);
    a = u.DubluClick(rj.x + 30, rj.y + rj.h / 2);
    AERO_CHECK(a.ce == Ce::Joaca && a.index == 1 && u.Sus(rj.x + 30, rj.y + rj.h / 2).ce == Ce::Nimic);
    AERO_CHECK(u.GasesteZona(Id::Degetar, 0, nullptr));  // 60 games: a scrollbar
    // no game chosen, or the chosen one is gone after a search: none is chosen, and Enter starts nothing
    u.Selecteaza(-1);
    AERO_CHECK(u.Selectat() == -1 && u.Tasta(VK_RETURN, false).ce == Ce::Nimic);
    u.Tasta(VK_DOWN, false);
    AERO_CHECK(u.Selectat() == 0);
    u.Selecteaza(1000);
    AERO_CHECK(u.Selectat() == 59);

    // the graphics mode menu: Modern allowed on this card
    AERO_CHECK(Click(u, Id::ButonMod, 0) && u.MeniuDeschis());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::OptiuneMeniu, 2, &a) && a.ce == Ce::ModGrafic && a.mod == ModGrafic::Modern && !u.MeniuDeschis());
    // below the minimum: Modern is shown but does nothing; Esc closes the menu
    u.date().placa = {TipMotor::D3D11, 0xa100, 512ull << 20, false};
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::ButonMod, 0) && u.MeniuDeschis());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::OptiuneMeniu, 2, &a) && a.ce == Ce::Nimic && u.MeniuDeschis());
    u.Tasta(VK_ESCAPE, false);
    AERO_CHECK(!u.MeniuDeschis());
    // a click outside closes it and does nothing else
    Fa(u, t, c, 1100, 700, 1.0f);
    Click(u, Id::ButonMod, 0);
    Fa(u, t, c, 1100, 700, 1.0f);
    u.Jos(5, 690);
    a = u.Sus(5, 690);
    AERO_CHECK(a.ce == Ce::Nimic && !u.MeniuDeschis());

    // the version card: the links are the site's and the repository's, nothing else
    u.ArataPagina(Pagina::Fisa);
    Fa(u, t, c, 1100, 700, 1.0f);
    std::vector<std::wstring> url;
    for (int pas = 0; pas < 2; ++pas) {  // the top of the card, then its end
        if (pas == 1) {
            u.Tasta(VK_END, false);
            Fa(u, t, c, 1100, 700, 1.0f);
        }
        else AERO_CHECK(Click(u, Id::CopiazaSha, 0, &a) && a.ce == Ce::CopiazaSha);  // the sum alone, not the whole card
        for (int i = 0; i < 20; ++i)
            if (Click(u, Id::Legatura, i, &a) && a.ce == Ce::Deschide) url.push_back(a.url);
    }
    // (the paragraph links are those of "About the project")
    bool autor = false, poveste = false, cod = false, site = false, licenta = false;
    for (const std::wstring& x : url) {
        licenta |= x == app::LegaturaLicenta();
        AERO_CHECK(x.rfind(L"https://", 0) == 0);
        autor |= x == L"https://aerogamelauncher.pages.dev/en/about/";
        poveste |= x == L"https://aerogamelauncher.pages.dev/en/story/";
        cod |= x == app::LegaturaCod();
        site |= x == L"https://aerogamelauncher.pages.dev";
    }
    AERO_CHECK(autor && poveste && cod && site && licenta);
    for (const std::wstring& x : url)  // Windows 11: no Windows 7 help, so none of Microsoft's pages
        AERO_CHECK(x != app::kArticolKB3140245 && x != app::kCatalogKB3140245);
    AERO_CHECK(Click(u, Id::CopiazaTot, 0, &a) && a.ce == Ce::CopiazaTot);
    const std::wstring fisa = u.TextFisa();
    AERO_CHECK(fisa.find(L"V0.9 Build 0 (ALEXANDRIA) Pre-release") != std::wstring::npos);
    AERO_CHECK(fisa.find(u.date().sha256) != std::wstring::npos && fisa.find(L"\r\nAuthor: Chronarch\r\n") != std::wstring::npos);
    // what the launcher draws with and what the PC has are two rows, and the first one says no level: 11_0 is only the most that it asks for
    AERO_CHECK(fisa.find(L"\r\nThe launcher draws with: Direct3D 11\r\n") != std::wstring::npos && fisa.find(L"\r\nDirectX: DirectX 12 (Feature Level 12_2)\r\n") != std::wstring::npos);
    u.date().directxGata = false;
    AERO_CHECK(u.TextFisa().find(L"\r\nDirectX: computing\u2026\r\n") != std::wstring::npos);
    u.date().directxGata = true;
    u.date().directx = {11, 0xb000};
    AERO_CHECK(u.TextFisa().find(L"\r\nDirectX: DirectX 11 (Feature Level 11_0)\r\n") != std::wstring::npos);
    u.date().directx = {};
    AERO_CHECK(u.TextFisa().find(L"\r\nDirectX: could not be read\r\n") != std::wstring::npos);
    u.date().placa.motor = TipMotor::D3D9;
    AERO_CHECK(u.TextFisa().find(L"\r\nThe launcher draws with: Direct3D 9\r\n") != std::wstring::npos);
    u.date().placa.motor = TipMotor::D3D11;
    u.date().directx = {12, 0xc200};
    AERO_CHECK(fisa.find(L"Windows 11 26H2 \u00b7 build 26300 \u00b7 x64 \u00b7 supported") != std::wstring::npos);
    // the last online check: none yet -> the panel says so, no Delete, nothing in Copy all
    AERO_CHECK(!u.date().areVerificare && !u.GasesteZona(Id::StergeVerificare, 0, nullptr));
    AERO_CHECK(fisa.find(L"Last online update check") == std::wstring::npos);
    // one recorded: its rows, translated keys, Delete (the window deletes the file), and in Copy all under its own title
    u.date().areVerificare = true;
    u.date().verificare.ora = "2026-12-07T16:32:05+02:00";
    u.date().verificare.rezultat = "no_secure_connection";
    u.date().verificare.pas = "feed:set_option";
    u.date().verificare.cod = 87;
    u.date().verificare.windows = "Windows 7 SP1, build 7601";
    u.date().verificare.winhttp = "6.1.7601.24000";
    u.Tasta(VK_HOME, false);
    Fa(u, t, c, 1100, 700, 1.0f);
    u.Tasta(VK_END, false);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::StergeVerificare, 0, &a) && a.ce == Ce::StergeVerificare);
    const std::wstring fv = u.TextFisa();
    AERO_CHECK(fv.find(L"\r\nLast online update check\r\n") != std::wstring::npos);
    AERO_CHECK(fv.find(L"Time: 2026-12-07 16:32:05 (UTC+02:00)\r\n") != std::wstring::npos);
    AERO_CHECK(fv.find(L"Result: No secure connection (TLS 1.2)\r\n") != std::wstring::npos);
    AERO_CHECK(fv.find(L"Stopped at: feed:set_option (87)\r\n") != std::wstring::npos);
    AERO_CHECK(fv.find(L"winhttp.dll: 6.1.7601.24000\r\n") != std::wstring::npos);
    SeteazaLimba(t, Limba::Ro);
    AERO_CHECK(u.TextFisa().find(L"S-a oprit la: feed:set_option (87)\r\n") != std::wstring::npos &&
               u.TextFisa().find(L"Rezultat: F\u0103r\u0103 conexiune sigur\u0103 (TLS 1.2)\r\n") != std::wstring::npos);
    SeteazaLimba(t, Limba::En);
    u.date().verificare.rezultat = "something_new";  // a result this version does not know: shown as written
    u.date().verificare.pas.clear();
    u.date().verificare.cod = 0;
    AERO_CHECK(u.TextFisa().find(L"Result: something_new\r\n") != std::wstring::npos &&
               u.TextFisa().find(L"Stopped at: \u2014\r\n") != std::wstring::npos);
    u.date().areVerificare = false;
    u.date().verificare = {};
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(!u.GasesteZona(Id::StergeVerificare, 0, nullptr));

    // Windows 7 (any of os::Decide's three names): the help panel about KB3140245, whose two links are Microsoft's own pages
    // (we link, we host nothing of Microsoft's); a paragraph's other addresses stay closed (app::LegaturaParagraf)
    const std::wstring numeWindows = u.date().windows.nume;
    for (const wchar_t* nume : {L"Windows 7 SP1", L"Windows 7", L"Windows 7 (pre-release)"}) {
        u.date().windows.nume = nume;
        u.Tasta(VK_HOME, false);
        Fa(u, t, c, 1100, 700, 1.0f);
        url.clear();
        for (int pas = 0; pas < 8; ++pas) {  // page by page, to the end of the card
            for (int i = 0; i < 20; ++i)
                if (Click(u, Id::Legatura, i, &a) && a.ce == Ce::Deschide) url.push_back(a.url);
            u.Tasta(VK_NEXT, false);
            Fa(u, t, c, 1100, 700, 1.0f);
        }
        bool articol = false, catalog = false;
        for (const std::wstring& x : url) {
            articol |= x == app::kArticolKB3140245;
            catalog |= x == app::kCatalogKB3140245;
            AERO_CHECK(x.rfind(std::wstring(app::kSite), 0) == 0 || x.rfind(app::LegaturaCod(), 0) == 0 || x == app::kArticolKB3140245 ||
                       x == app::kCatalogKB3140245);
        }
        AERO_CHECK(articol && catalog);
    }
    u.date().windows.nume = numeWindows;
    u.Tasta(VK_HOME, false);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(app::LegaturaParagraf(L"#/story", "ro") == L"https://aerogamelauncher.pages.dev/ro/story/");
    AERO_CHECK(app::LegaturaParagraf(app::kArticolKB3140245, "en") == app::kArticolKB3140245 &&
               app::LegaturaParagraf(app::kCatalogKB3140245, "en") == app::kCatalogKB3140245);
    for (const wchar_t* x : {L"https://support.microsoft.com/kb/3140245x", L"https://example.com/", L"http://support.microsoft.com/kb/3140245",
                             L"file:///C:/Windows/notepad.exe", L"feedback", L"", L"https://support.microsoft.com/kb/3140245 "})
        AERO_CHECK(app::LegaturaParagraf(x, "en").empty());

    // an empty library: no rows, no scrollbar
    Interfata gol(t);
    gol.FaraAnimatii(true);
    Fa(gol, t, c, 1100, 700, 1.0f);
    AERO_CHECK(!gol.GasesteZona(Id::Joc, 0, nullptr) && !gol.GasesteZona(Id::Degetar, 0, nullptr));
    AERO_CHECK(gol.Tasta(VK_RETURN, false).ce == Ce::Nimic);
}

// A fast pair of clicks, as Windows sends it: down, up, what the window does because of it, a frame, then the second press and its up. The second one counts
// only on what the first was on, and never where it would do something twice
void TestPereche(gfx::Text& t) {
    SeteazaLimba(t, Limba::En);
    struct Pereche {
        ui::Actiune una, dublu, doua;
        Id dedesubt = Id::Nimic;  // what is there by the second press
    };
    Cadru c;
    const auto Face = [&](Interfata& u, Id id, int index, const std::function<void()>& intre) {
        Pereche p;
        Drept r;
        AERO_CHECK(u.GasesteZona(id, index, &r));
        const float x = r.x + r.w / 2, y = r.y + r.h / 2;
        AERO_CHECK(Click(u, id, index, &p.una));
        intre();
        Fa(u, t, c, 1100, 700, 1.0f);
        for (const Id alta : {Id::Joc, Id::StergeDosar, Id::Tab, Id::Joaca, Id::Pista, Id::UpdOpt}) {
            Drept z;
            for (int i = 0; i < 60; ++i)
                if (u.GasesteZona(alta, i, &z) && z.Contine(x, y)) p.dedesubt = alta;
        }
        p.dublu = u.DubluClick(x, y);
        p.doua = u.Sus(x, y);
        return p;
    };
    const auto Noua = [&](Interfata& u, Pagina p) {
        u.date() = DateTest();
        u.FaraAnimatii(true);
        u.ArataPagina(p);
        Fa(u, t, c, 1100, 700, 1.0f);
    };
    const auto Nimic = [](const Pereche& p) { return p.dublu.ce == Ce::Nimic && p.doua.ce == Ce::Nimic; };
    {  // Play: the first press starts the game, the second nothing
        Interfata u(t);
        Noua(u, Pagina::Biblioteca);
        const Pereche p = Face(u, Id::Joaca, 2, [] {});
        AERO_CHECK(p.una.ce == Ce::Joaca && p.una.index == 2 && Nimic(p));
    }
    {  // a search ends while the person clicks, and another game has come above the others: what was drawn when the button went down is not what is in its place now
        Interfata u(t);
        std::vector<app::Joc> alta;
        float x = 0, y = 0;
        const auto Incepe = [&](Id id, int index) {
            Noua(u, Pagina::Biblioteca);
            alta = u.date().jocuri;
            alta.insert(alta.begin(), alta.front());
            alta.front().exe = L"D:\\Another\\another.exe";
            Drept r;
            AERO_CHECK(u.GasesteZona(id, index, &r));
            x = r.x + r.w / 2, y = r.y + r.h / 2;
        };
        const auto Apasa = [&] {
            u.Jos(x, y);
            return u.Sus(x, y);
        };
        Incepe(Id::Joaca, 2);  // the whole click waited in the window's queue: Windows asks for the new frame only after it
        u.PuneJocurile(alta);
        AERO_CHECK(Apasa().ce == Ce::Nimic);
        Fa(u, t, c, 1100, 700, 1.0f);
        const ui::Actiune dupa = Apasa();  // drawn: now it is what the person sees
        AERO_CHECK(dupa.ce == Ce::Joaca && dupa.index == 2);
        Incepe(Id::Joaca, 2);  // pressed before, let go after
        u.Jos(x, y);
        u.PuneJocurile(alta);
        Fa(u, t, c, 1100, 700, 1.0f);
        AERO_CHECK(u.Sus(x, y).ce == Ce::Nimic);
        Incepe(Id::Joc, 2);  // between the two presses of a double click on the row
        Apasa();
        u.PuneJocurile(alta);
        Fa(u, t, c, 1100, 700, 1.0f);
        AERO_CHECK(u.DubluClick(x, y).ce == Ce::Nimic);
        Incepe(Id::Joaca, 2);  // the same games in the same places, as after most searches: the click is not lost
        u.Jos(x, y);
        u.PuneJocurile(std::vector<app::Joc>(u.date().jocuri));
        const ui::Actiune laFel = u.Sus(x, y);
        AERO_CHECK(laFel.ce == Ce::Joaca && laFel.index == 2);
        Incepe(Id::Tab, 1);  // nor is one on anything else
        u.Jos(x, y);
        u.PuneJocurile(alta);
        AERO_CHECK(u.Sus(x, y).ce == Ce::Pagina);
    }
    {  // Remove: the next folder has come into its place, and stays
        Interfata u(t);
        Noua(u, Pagina::Setari);
        u.date().dosare = {L"D:\\One", L"D:\\Two", L"D:\\Three"};
        Fa(u, t, c, 1100, 700, 1.0f);
        const Pereche p = Face(u, Id::StergeDosar, 0, [&] { u.date().dosare.erase(u.date().dosare.begin()); });
        AERO_CHECK(p.una.ce == Ce::StergeDosar && p.una.index == 0 && p.dedesubt == Id::StergeDosar && Nimic(p));
        ui::Actiune a;  // a third, slower one is a new click
        AERO_CHECK(Click(u, Id::StergeDosar, 0, &a) && a.ce == Ce::StergeDosar);
    }
    {  // OK, Not now: the game under the window that has closed is not started
        Interfata u(t);
        Noua(u, Pagina::Biblioteca);
        bool peJoc = false;
        for (const bool lung : {false, true}) {
            u.ArataDialog(lung ? DialogLung() : ui::DialogRefuzat(update::Problema::Deteriorat));
            Fa(u, t, c, 1100, 700, 1.0f);
            const Pereche p = Face(u, Id::DialogInchide, 0, [] {});
            peJoc = peJoc || p.dedesubt == Id::Joc || p.dedesubt == Id::Joaca;
            AERO_CHECK(p.una.ce == Ce::InchideDialog && Nimic(p) && !u.DialogDeschis());
        }
        AERO_CHECK(peJoc);  // else this looked at nothing
    }
    {  // the menu: chosen, closed, and the row that was behind it is left alone. Its button opens it once
        Interfata u(t);
        Noua(u, Pagina::Biblioteca);
        const Pereche deschis = Face(u, Id::ButonMod, 0, [] {});
        AERO_CHECK(Nimic(deschis) && u.MeniuDeschis());
        const Pereche p = Face(u, Id::OptiuneMeniu, 2, [] {});
        AERO_CHECK(p.una.ce == Ce::ModGrafic && p.dedesubt == Id::Joc && Nimic(p) && !u.MeniuDeschis());
    }
    {  // what does no harm twice still answers: a tab, and the scrollbar's track goes on by one more page
        Interfata u(t);
        Noua(u, Pagina::Biblioteca);
        Drept sus, una, doua;
        AERO_CHECK(u.GasesteZona(Id::Degetar, 0, &sus));
        const Pereche p = Face(u, Id::Pista, 0, [&] {
            Fa(u, t, c, 1100, 700, 1.0f);
            AERO_CHECK(u.GasesteZona(Id::Degetar, 0, &una));
        });
        Fa(u, t, c, 1100, 700, 1.0f);
        AERO_CHECK(u.GasesteZona(Id::Degetar, 0, &doua) && una.y > sus.y && (p.dedesubt != Id::Pista || doua.y != una.y));
        const Pereche tab = Face(u, Id::Tab, 1, [] {});
        AERO_CHECK(tab.una.ce == Ce::Pagina && tab.doua.ce == Ce::Pagina && u.PaginaCurenta() == Pagina::Setari);
    }
    {  // a window that comes up by itself is first seen, then answered: counted from the frame that shows it, however old the picture before it was
        Interfata u(t);
        Noua(u, Pagina::Biblioteca);
        const auto La = [&](double timp) { u.Construieste(c.l, 1100, 700, 1.0f, timp); };
        La(10.0);
        AERO_CHECK(!u.DialogNecitit(1000.0));
        u.ArataDialog(ui::DialogRefuzat(update::Problema::Deteriorat));
        AERO_CHECK(u.DialogNecitit(1000.0));  // not drawn yet
        La(1000.0);
        AERO_CHECK(u.DialogNecitit(1000.1) && !u.DialogNecitit(1000.0 + Interfata::kDialogCitit + 0.01));
        La(1000.3);
        AERO_CHECK(u.DialogNecitit(1000.4) && !u.DialogNecitit(1000.7));  // drawn again: still from the first time
        u.InchideDialog();
        AERO_CHECK(!u.DialogNecitit(1000.4));
    }
    // Enter held down on a window's OK: the window closes once, and the game chosen behind it does not start
    Interfata u(t);
    Noua(u, Pagina::Biblioteca);
    u.Selecteaza(3);
    u.ArataDialog(ui::DialogRefuzat(update::Problema::Deteriorat));
    AERO_CHECK(u.Tasta(VK_RETURN, false, true).ce == Ce::Nimic && u.Tasta(VK_ESCAPE, false, true).ce == Ce::Nimic && u.DialogDeschis());
    AERO_CHECK(u.Tasta(VK_RETURN, false).ce == Ce::InchideDialog && !u.DialogDeschis());
    AERO_CHECK(u.Tasta(VK_RETURN, false, true).ce == Ce::Nimic && u.Tasta(VK_RETURN, false).ce == Ce::Joaca);
    AERO_CHECK(u.Tasta(VK_DOWN, false, true).ce == Ce::Nimic && u.Selectat() == 4);  // an arrow held down still walks the list
}

// Aero Classic, the mouse stands still and what is under it changes: one more frame, or the row that has left stays lit
void TestSubMouse(gfx::Text& t) {
    Interfata u(t);
    u.date() = DateTest();
    u.date().modAles = ModGrafic::Classic;
    Cadru c;
    const auto Alt = [&] { return u.Construieste(c.l, 1100, 700, 1.0f, 0.0); };
    Fa(u, t, c, 1100, 700, 1.0f);
    Drept r;
    AERO_CHECK(u.GasesteZona(Id::Joc, 2, &r));
    AERO_CHECK(u.Misca(r.x + 30, r.y + r.h / 2));
    Alt();
    AERO_CHECK(!Alt());  // a still picture
    AERO_CHECK(u.Roata(-1.0f) && Alt() && !Alt());
    AERO_CHECK(u.Tasta(VK_TAB, true).ce == Ce::Pagina && Alt() && !Alt());  // another page
    // Ctrl+Tab goes on, with Shift back, and both go round
    AERO_CHECK(u.PaginaCurenta() == Pagina::Setari && u.Tasta(VK_TAB, true, false, true).pagina == Pagina::Biblioteca);
    AERO_CHECK(u.Tasta(VK_TAB, true, false, true).pagina == Pagina::Fisa && u.Tasta(VK_TAB, true).pagina == Pagina::Biblioteca && u.PaginaCurenta() == Pagina::Biblioteca);
    Alt();
    u.Iese();
    AERO_CHECK(!Alt());
}

// The store on a row: its name only where another row is called the same, and the box that starts the game through it, on Windows 10 and newer
void TestMagazinele(gfx::Text& t) {
    using app::magazine::Magazin;
    const Limba inainte = i18n::Curenta();
    Cadru c;
    const auto Varfuri = [&] {
        std::size_t n = 0;
        for (const gfx::Lot& l : c.l.Loturi()) n += l.varfuri.size();
        return n;
    };
    for (const Limba lb : i18n::kLimbi) {
        SeteazaLimba(t, lb);
        for (const bool modern : {false, true})
            for (const int w : {800, 1100}) {
                Interfata u(t);
                u.date() = DateTest();
                u.date().modAles = modern ? ModGrafic::Modern : ModGrafic::Classic;
                u.FaraAnimatii(true);
                std::vector<app::Joc>& j = u.date().jocuri;
                j[3].prinMagazin = j[3].cuMagazin = false;
                j[2].magazin = Magazin::Steam;
                j[2].idMagazin = "620";
                j[2].exe = L"D:\\a.exe";  // short: all of it is there with the name before it too
                j[4].magazin = Magazin::Gog;
                Fa(u, t, c, w, 700, 1.0f);
                const std::size_t fara = Varfuri();
                j[2].cuMagazin = true;
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(Varfuri() > fara);

                // the box: on the chosen row only, until it is ticked
                const auto Casute = [&] {
                    std::vector<int> r;
                    for (int i = 0; i < 60; ++i)
                        if (u.GasesteZona(Id::PrinMagazin, i, nullptr)) r.push_back(i);
                    return r;
                };
                AERO_CHECK(Casute().empty());
                u.Selecteaza(2);  // Steam itself is not on this PC
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(Casute().empty() && u.Tasta(VK_SPACE, false).ce == Ce::Nimic);
                j[2].clientAici = true;
                for (const int ales : {2, 3, 4, 5, 0}) {
                    u.Selecteaza(ales);
                    Fa(u, t, c, w, 700, 1.0f);
                    AERO_CHECK(Casute() == (ales == 2 || ales == 3 ? std::vector<int>{ales} : std::vector<int>{}));
                    AERO_CHECK(u.Tasta(VK_SPACE, false).ce == (ales == 2 || ales == 3 ? Ce::PrinMagazin : Ce::Nimic));
                }
                AERO_CHECK(u.Tasta(VK_RETURN, false).ce == Ce::Joaca);
                u.Selecteaza(2);
                Fa(u, t, c, w, 700, 1.0f);
                Drept casuta, joaca, rand;
                AERO_CHECK(u.GasesteZona(Id::PrinMagazin, 2, &casuta) && u.GasesteZona(Id::Joaca, 2, &joaca) && u.GasesteZona(Id::Joc, 2, &rand));
                AERO_CHECK(casuta.x > rand.x + rand.w * 0.3f && casuta.Dreapta() <= joaca.x && casuta.y >= rand.y && casuta.Jos() <= rand.Jos());
                ui::Actiune a;
                AERO_CHECK(Click(u, Id::PrinMagazin, 2, &a) && a.ce == Ce::PrinMagazin && a.index == 2);
                AERO_CHECK(u.DubluClick(casuta.x + 5, casuta.y + 5).ce == Ce::Nimic && u.Sus(casuta.x + 5, casuta.y + 5).ce == Ce::Nimic);  // pressed fast, it is not turned off again, nor is the game started
                AERO_CHECK(u.Tasta(VK_SPACE, false).index == 2 && u.Tasta(VK_SPACE, false, true).ce == Ce::Nimic);
                // a double click on a row that was not chosen, where its box comes up after the first press: it is the row's, and the game starts
                u.Selecteaza(0);
                Fa(u, t, c, w, 700, 1.0f);
                const float bx = casuta.x + 5, by = casuta.y + 5;
                u.Jos(bx, by);
                AERO_CHECK(u.Sus(bx, by).ce == Ce::Nimic && u.Selectat() == 2);
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(u.GasesteZona(Id::PrinMagazin, 2, nullptr));  // else this looked at nothing
                a = u.DubluClick(bx, by);
                AERO_CHECK(a.ce == Ce::Joaca && a.index == 2 && u.Sus(bx, by).ce == Ce::Nimic);
                // the wheel has taken the chosen row away: the key changes nothing that is not seen
                AERO_CHECK(u.Roata(-20.0f));
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(!u.GasesteZona(Id::PrinMagazin, 2, nullptr) && u.Selectat() == 2 && u.Tasta(VK_SPACE, false).ce == Ce::Nimic);
                u.Roata(20.0f);
                Fa(u, t, c, w, 700, 1.0f);
                j[2].prinMagazin = true;
                u.Selecteaza(-1);
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(Casute() == std::vector<int>{2} && u.Tasta(VK_SPACE, false).ce == Ce::Nimic);
                u.date().magazinePornesc = false;  // Windows 7
                u.Selecteaza(2);
                Fa(u, t, c, w, 700, 1.0f);
                AERO_CHECK(Casute().empty() && u.Tasta(VK_SPACE, false).ce == Ce::Nimic);
            }
    }
    SeteazaLimba(t, inainte);
}

// Whatever the official check says, every link of the card leads to a page that is there: the site, the code, the licence and the site's two pages about the project
void TestLegaturileFisei(gfx::Text& t) {
    for (const int potrivire : {-1, 0, 1, 2}) {
        Interfata u(t);
        u.date() = DateTest();
        u.date().potrivire = potrivire;
        u.FaraAnimatii(true);
        u.ArataPagina(Pagina::Fisa);
        Cadru c;
        std::set<std::wstring> gasite;
        for (const unsigned tasta : {VK_HOME, VK_END}) {
            u.Tasta(tasta, false);
            Fa(u, t, c, 1100, 700, 1.0f);
            ui::Actiune a;
            for (int i = 0; i < 20; ++i)
                if (Click(u, Id::Legatura, i, &a) && a.ce == Ce::Deschide) gasite.insert(a.url);
        }
        const std::string limba = i18n::Cod(i18n::Curenta());
        AERO_CHECK((gasite == std::set<std::wstring>{app::LegaturaSite(L"", limba), app::LegaturaCod(), app::LegaturaLicenta(), app::LegaturaSite(L"#/about", limba), app::LegaturaSite(L"#/story", limba)}));
    }
    // the launcher's own file could not be read: said as unknown, not as something that is still being worked out
    Interfata u(t);
    u.date() = DateTest();
    u.date().potrivire = -1;
    u.date().sha256.clear();
    const std::wstring lucreaza = i18n::T(i18n::Text::Computing);
    AERO_CHECK(u.TextFisa().find(L"SHA-256: " + lucreaza + L"\r\n") != std::wstring::npos);
    u.date().shaGata = true;
    AERO_CHECK(u.TextFisa().find(L"SHA-256: —\r\n") != std::wstring::npos && u.TextFisa().find(lucreaza) == std::wstring::npos);
}

// The status line (Spune, Taci): what does not fit in the smallest window is a window with OK, whole; what a check nobody asked for says always fits, so
// nothing opens by itself; and a message goes when it is not true any more, without taking another one with it
void TestBaraDeStare(gfx::Text& t) {
    const Limba inainte = i18n::Curenta();
    int lungi = 0;
    for (const Limba lb : i18n::kLimbi) {
        SeteazaLimba(t, lb);
        Interfata u(t);
        u.date() = DateTest();
        u.date().mesaj.clear();
        u.FaraAnimatii(true);
        Cadru c;
        Fa(u, t, c, 800, 540, 1.0f);
        std::wstring al, altul;
        for (int s = 0; s <= static_cast<int>(update::StareOnline::EroareDisc); ++s)
            for (const char* winhttp : {"", "6.1.7601.17514", "6.1.7601.24000"})
                for (const bool buton : {false, true}) {
                    update::RezultatOnline ro;
                    ro.stare = static_cast<update::StareOnline>(s);
                    ro.eticheta = "V1.0 Build 149 (ALEXANDRIA) Pre-release";
                    ro.problema = update::Problema::BuildMinim;
                    ro.detaliu = "cannot write (error 112)";
                    ro.unde = "feed:send";
                    const std::wstring m = ui::MesajOnline(ro, buton, winhttp);
                    if (m.empty()) continue;
                    if (!buton && !u.IncapeMesaj(m)) std::printf("  too long for the status line: %s\n", json::Utf8(m).c_str());
                    AERO_CHECK(buton || u.IncapeMesaj(m));
                    u.Spune(m, al, L"Title");
                    if (!u.DialogDeschis()) {
                        AERO_CHECK(u.IncapeMesaj(m) && u.date().mesaj == m && al == m);
                        continue;
                    }
                    ++lungi;
                    AERO_CHECK(!u.IncapeMesaj(m) && al.empty() && u.date().mesaj.empty() && u.DialogCurent().text == m && u.DialogCurent().titlu == L"Title" &&
                               !u.DialogCurent().instaleaza);
                    t.GolesteTaiate();
                    Fa(u, t, c, 800, 540, 1.0f);
                    AERO_CHECK(t.Taiate().empty());
                    u.InchideDialog();
                }
        u.Taci(al);
        // taken back only while the line still shows it
        u.Spune(L"about one thing", al, L"");
        u.Spune(L"about another", altul, L"");
        AERO_CHECK(u.date().mesaj == L"about another");
        u.Taci(al);
        AERO_CHECK(u.date().mesaj == L"about another" && al.empty());
        u.Taci(altul);
        AERO_CHECK(u.date().mesaj.empty() && altul.empty());
        // a window that waits for an answer is never replaced
        u.ArataDialog(DialogLung());
        u.Spune(std::wstring(300, L'm'), al, L"Title");
        AERO_CHECK(u.DialogCurent().instaleaza && u.date().mesaj == al && al.size() == 300);
        // a window that a small screen has made narrower than the smallest one: what fits is asked of that one
        std::wstring m = L"m";
        while (u.IncapeMesaj(m + L"m")) m += L'm';
        Fa(u, t, c, 1100, 540, 1.0f);
        AERO_CHECK(u.IncapeMesaj(m) && !u.IncapeMesaj(m + L"m"));
        Fa(u, t, c, 680, 540, 1.0f);
        AERO_CHECK(!u.IncapeMesaj(m) && u.IncapeMesaj(m.substr(0, m.size() / 2)));
    }
    AERO_CHECK(lungi > 0);  // else this looked at nothing
    SeteazaLimba(t, inainte);
}

// a page scrolled to its end keeps the margin it has at the top, above the status bar
void TestMargineaDeJos(gfx::Text& t) {
    Cadru c;
    for (const Limba limba : {Limba::En, Limba::Ro}) {
        SeteazaLimba(t, limba);
        for (const bool modern : {false, true})
            for (const float s : {1.0f, 1.25f, 1.5f, 2.0f})
                for (const Pagina p : {Pagina::Setari, Pagina::Fisa}) {
                    Interfata u(t);
                    u.date() = DateTest();
                    u.date().placa = {TipMotor::D3D11, 0xb000, 12ull << 30, false};
                    u.date().modAles = modern ? ModGrafic::Modern : ModGrafic::Classic;
                    u.FaraAnimatii(true);
                    u.ArataPagina(p);
                    const int w = static_cast<int>(800 * s), h = static_cast<int>(540 * s);
                    Fa(u, t, c, w, h, s);
                    u.Tasta(VK_END, false);
                    Fa(u, t, c, w, h, s);
                    Drept r;
                    const bool fisa = p == Pagina::Fisa;
                    AERO_CHECK(u.GasesteZona(fisa ? Id::CopiazaTot : Id::AdaugaDosar, 0, &r));
                    // the last thing on the page: the button itself, or the edge of the panel it is in (10 px lower)
                    const float jos = r.Jos() + (fisa ? 0.0f : 10.0f * s), margine = static_cast<float>(h) - 26.0f * s - jos;
                    if (std::fabs(margine - 16.0f * s) > 2.0f)
                        std::printf("  page %d at %.2f: %.1f px under its last element\n", static_cast<int>(p), static_cast<double>(s), static_cast<double>(margine));
                    AERO_CHECK(std::fabs(margine - 16.0f * s) <= 2.0f);
                }
    }
}

// Stop and the progress while games are looked for; "Add a folder" inside a portable copy's empty library
void TestScanareaVazuta(gfx::Text& t) {
    SeteazaLimba(t, Limba::En);
    Cadru c;
    ui::Actiune a;
    for (const bool modern : {false, true}) {
        Interfata u(t);
        u.date().placa = {TipMotor::D3D11, 0xb000, 12ull << 30, false};
        u.date().modAles = modern ? ModGrafic::Modern : ModGrafic::Classic;
        // an empty library: the installed copy has the page's button; the portable one also has one under the text, which does the same
        Fa(u, t, c, 1100, 700, 1.0f);
        AERO_CHECK(u.GasesteZona(Id::AdaugaDosar, 0, nullptr) && !u.GasesteZona(Id::AdaugaDosar, 1, nullptr));
        AERO_CHECK(!u.GasesteZona(Id::OpresteScanarea, 0, nullptr) && u.TextScanare().empty());
        u.date().portabil = true;
        for (const int h : {540, 700}) {
            Fa(u, t, c, 800, h, 1.0f);
            Drept r;
            AERO_CHECK(u.GasesteZona(Id::AdaugaDosar, 1, &r) && r.x > 300 && r.Dreapta() < 500 && r.y > 100 && r.Jos() < static_cast<float>(h - 26));
            AERO_CHECK(Click(u, Id::AdaugaDosar, 1, &a) && a.ce == Ce::AdaugaDosar);
        }
        // looking: Stop is there, the hint is not, and the window's timer draws the next step, not every refresh of the screen
        u.date().scaneaza = true;
        u.date().scanareLocuri = {L"D:\\Jocuri", L"C:\\"};
        u.date().scanareUnde = 1;
        u.date().scanareDosare = 1234;
        u.Iese();
        u.Construieste(c.l, 1100, 700, 1.0f, 10.0);
        AERO_CHECK(!u.Construieste(c.l, 1100, 700, 1.0f, 20.0));
        Drept stop, adauga;
        AERO_CHECK(u.GasesteZona(Id::OpresteScanarea, 0, &stop) && u.GasesteZona(Id::AdaugaDosar, 0, &adauga));
        AERO_CHECK(stop.Dreapta() < adauga.x && !u.GasesteZona(Id::AdaugaDosar, 1, nullptr));
        AERO_CHECK(Click(u, Id::OpresteScanarea, 0, &a) && a.ce == Ce::OpresteScanarea);
        AERO_CHECK(u.TextScanare() == L"Looking for games… C:\\ · 1234 folders");
        u.date().scanareUnde = 0;
        u.date().scanareDosare = 1;
        AERO_CHECK(u.TextScanare() == L"Looking for games… D:\\Jocuri · 1 folder");
        for (const int x : {-1, 2}) {  // no such place: nothing said
            u.date().scanareUnde = x;
            AERO_CHECK(u.TextScanare().empty());
        }
    }
}

// The update window: modal (the page behind does not answer), Install / Not now / OK / Esc / Enter, its own scrolling;
// the texts word for word, in English and translated
void TestDialogUpdate(gfx::Text& t) {
    SeteazaLimba(t, Limba::En);
    // the messages, word for word
    AERO_CHECK(ui::MesajProblema(update::Problema::Deteriorat) == L"The update package is damaged. Copy it again and retry.");
    AERO_CHECK(ui::MesajProblema(update::Problema::MaiVechi) == L"This update is older than your version.");
    AERO_CHECK(ui::MesajProblema(update::Problema::Pentru32) == L"This package is for 32-bit Windows.");
    AERO_CHECK(ui::MesajProblema(update::Problema::Pentru64) == L"This package is for 64-bit Windows.");
    AERO_CHECK(ui::MesajProblema(update::Problema::AltProdus) == L"This file is not an Aero Game Launcher update.");
    update::RezultatUpdater rr;
    rr.restaurat = true;
    rr.problema = "failed";
    AERO_CHECK(ui::DialogDupaUpdate(rr, {}, L"x").text == L"The update could not be installed. Your previous version was restored.");
    // each result says its own thing, and the package is blamed only when it is the package (from where it came: a file or a download)
    const wchar_t *kNeinstalat = L"The update could not be installed. Nothing was changed. Try again; if it still fails, use the full installer.",
                  *kSters = L"The downloaded update was damaged and was deleted. Try again later.";
    const struct {
        const char *problema, *sursa;
        const wchar_t* text;
    } rezultate[] = {
        {"rollback_failed", "file",
         L"The update could not be undone, and Aero Game Launcher may not start. Restart Windows, then run the full installer. Your library and settings are kept."},
        {"not_installed", "file", kNeinstalat},
        {"not_installed", "download", kNeinstalat},
        {"journal", "",
         L"An interrupted update could not be finished, and its data cannot be read. If Aero Game Launcher does not work correctly, run the full installer."},
        {"busy", "file", L"The update was not installed: the launcher did not close in time. Try again."},
        {"damaged", "file", L"The update package is damaged. Copy it again and retry."},
        {"damaged", "download", kSters},
        {"damaged", "", L"The update package is damaged. Copy it again and retry."},  // an older updater's result
        {"older", "download", L"This update is older than your version."},
        {"for_32", "file", L"This package is for 32-bit Windows."},
        {"for_64", "file", L"This package is for 64-bit Windows."},
        {"not_ours", "file", L"This file is not an Aero Game Launcher update."},
        {"min_build", "file", L"This update cannot be installed over your version. Use the full installer instead."},
    };
    for (const auto& x : rezultate) {
        update::RezultatUpdater y;
        y.problema = x.problema;
        y.sursa = x.sursa;
        const ui::Dialog dr = ui::DialogDupaUpdate(y, {}, L"x");
        if (dr.text != x.text) std::printf("  %s / %s\n", x.problema, x.sursa);
        AERO_CHECK(dr.text == x.text && !dr.bun && !dr.instaleaza);
    }
    using ui::SursaPachet;
    using update::Motiv;
    for (const SursaPachet s : {SursaPachet::Fisier, SursaPachet::Descarcat}) {
        AERO_CHECK(ui::MesajProblema(update::Problema::Deteriorat, Motiv::Citire, s) == kNeinstalat);
        AERO_CHECK(ui::MesajProblema(update::Problema::MaiVechi, Motiv::Niciunul, s) == L"This update is older than your version.");
    }
    AERO_CHECK(ui::MesajProblema(update::Problema::Deteriorat, Motiv::Trunchiat, SursaPachet::Descarcat) == kSters);
    AERO_CHECK(ui::DialogRefuzat(update::Problema::Deteriorat, Motiv::Semnatura).text == L"The update package is damaged. Copy it again and retry.");
    update::Changelog cl;
    cl.tip = "pre-release";
    cl.sectiuni.push_back({"New", {"Install update from file"}});
    ui::Dialog d = ui::DialogVerificat("V0.9 Build 0 (ALEXANDRIA) Pre-release", cl);
    AERO_CHECK(d.titlu == L"Verified: V0.9 Build 0 (ALEXANDRIA) Pre-release" && d.instaleaza && d.bun);
    AERO_CHECK(d.text.empty() && d.sectiuni.size() == 1 && d.sectiuni[0].randuri.size() == 1);
    // no kind of version, and no tag, has a note of the launcher's own: only what the signed changelog says about the version is shown, word for word
    for (const char* tip : {"pre-release", "beta", "alpha", "stable"})
        for (const char* tag : {"v0.9-build0", "v0.9-build0.3", "v1.0-build31", ""}) {
            cl.tip = tip;
            cl.tag = tag;
            cl.nota.clear();
            AERO_CHECK(ui::DialogVerificat("x", cl).text.empty());
            cl.nota = "A note of its own.";
            AERO_CHECK(ui::DialogVerificat("x", cl).text == L"A note of its own.");
        }
    cl.nota.clear();
    update::RezultatUpdater ok;
    ok.ok = true;
    d = ui::DialogDupaUpdate(ok, cl, L"V1.0 Build 1 (ALEXANDRIA)");
    AERO_CHECK(d.bun && !d.instaleaza && d.titlu == L"Updated to V1.0 Build 1 (ALEXANDRIA)" && d.sectiuni.size() == 1);
    update::Manifest m;
    m.versiune = "V1.0";
    m.build = 35;
    m.rev = 1;
    m.nume = "DANUBIUS";
    AERO_CHECK(ui::EtichetaManifest(m) == "V1.0 Build 35.1 (DANUBIUS)");
    // at start, a package the automatic check downloaded earlier
    d = ui::DialogGata("V1.0 Build 1 (ALEXANDRIA)", cl);
    AERO_CHECK(d.titlu == L"V1.0 Build 1 (ALEXANDRIA) is ready. Install it now?" && d.instaleaza && d.bun && d.sectiuni.size() == 1);
    // once a check that the person has asked for is over, "Checking for updates…" never stays: whatever it found, whatever else is on the screen, updates on or off
    using ui::CeUrmeaza;
    using ui::DupaCautare;
    int raman = 0;
    for (int s = 0; s <= static_cast<int>(update::StareOnline::EroareDisc); ++s)
        for (int i = 0; i < 16; ++i) raman += CeUrmeaza(static_cast<update::StareOnline>(s), true, i & 1, i & 2, i & 4, i & 8) == DupaCautare::Nimic;
    AERO_CHECK(raman == 0);
    using S = update::StareOnline;
    // the package is there: its window, but not over one that waits for an answer; then it is said, unless it is the one that is offered already
    AERO_CHECK(CeUrmeaza(S::Gata, true, false, false, false, false) == DupaCautare::Ofera && CeUrmeaza(S::Gata, true, true, false, true, false) == DupaCautare::Spune &&
               CeUrmeaza(S::Gata, true, true, true, true, false) == DupaCautare::Taci);
    // nobody asked: what is new is said, the same package again is not, with the updates off nothing is; an old "could not be reached" goes only when it is over
    AERO_CHECK(CeUrmeaza(S::Gata, false, false, false, true, false) == DupaCautare::Spune && CeUrmeaza(S::Gata, false, false, true, true, false) == DupaCautare::Nimic &&
               CeUrmeaza(S::Disponibil, false, false, false, true, true) == DupaCautare::Taci && CeUrmeaza(S::LaZi, false, false, false, false, false) == DupaCautare::Taci &&
               CeUrmeaza(S::FaraConexiune, false, false, false, false, false) == DupaCautare::Nimic);
    // the status line after an online check: the button hears every outcome, the automatic check only what is new
    update::RezultatOnline ro;
    ro.eticheta = "V1.0 Build 1 (ALEXANDRIA)";
    ro.stare = update::StareOnline::LaZi;
    AERO_CHECK(ui::MesajOnline(ro, true) == L"You have the newest version." && ui::MesajOnline(ro, false).empty());
    ro.stare = update::StareOnline::FaraConexiune;
    AERO_CHECK(ui::MesajOnline(ro, true) == L"The update server could not be reached. Try again later." && ui::MesajOnline(ro, false).empty());
    ro.stare = update::StareOnline::FaraTls;
    AERO_CHECK(ui::MesajOnline(ro, true) ==
                   L"This PC could not make a secure connection to the update server. Use Install update from file." &&
               ui::MesajOnline(ro, false).empty());
    ro.stare = update::StareOnline::Disponibil;
    AERO_CHECK(ui::MesajOnline(ro, true) == L"V1.0 Build 1 (ALEXANDRIA) is available. Press Check for updates to download it." &&
               ui::MesajOnline(ro, false) == ui::MesajOnline(ro, true));
    ro.stare = update::StareOnline::Gata;
    AERO_CHECK(ui::MesajOnline(ro, true).empty() &&  // the update window says it
               ui::MesajOnline(ro, false) == L"V1.0 Build 1 (ALEXANDRIA) was downloaded. It will be offered at the next start.");
    ro.stare = update::StareOnline::Deteriorat;
    AERO_CHECK(ui::MesajOnline(ro, true) == L"The downloaded update was damaged and was deleted. Try again later." &&
               ui::MesajOnline(ro, false).empty());
    ro.stare = update::StareOnline::Refuzat;
    ro.problema = update::Problema::BuildMinim;
    // this launcher is too old for it: said without being asked too, or nobody would ever know. Any other refusal only when asked
    AERO_CHECK(ui::MesajOnline(ro, true) == ui::MesajProblema(update::Problema::BuildMinim) && ui::MesajOnline(ro, false) == ui::MesajOnline(ro, true));
    ro.problema = update::Problema::Windows;
    ro.minWindows = "10.0.17763";
    AERO_CHECK(ui::MesajOnline(ro, true) == L"This version needs Windows 10 (build 17763) or newer." && ui::MesajOnline(ro, false) == ui::MesajOnline(ro, true));
    update::RezultatUpdater cere;  // the same after the updater has refused it
    cere.problema = "min_windows";
    cere.detaliu = "10.0.22000";
    AERO_CHECK(ui::DialogDupaUpdate(cere, {}, L"").text == L"This version needs Windows 11 (build 22000) or newer." && !ui::DialogDupaUpdate(cere, {}, L"").bun);
    AERO_CHECK(ui::DialogRefuzat(update::Problema::Windows, update::Motiv::Niciunul, ui::SursaPachet::Fisier, "10.0").text == L"This version needs Windows 10 or newer.");
    ro.problema = update::Problema::AltProdus;
    AERO_CHECK(!ui::MesajOnline(ro, true).empty() && ui::MesajOnline(ro, false).empty());
    ro.stare = update::StareOnline::EroareDisc;
    ro.detaliu = "There is not enough space on the disk";
    AERO_CHECK(ui::MesajOnline(ro, true) == L"The update could not be downloaded: There is not enough space on the disk");
    ro.stare = update::StareOnline::Oprita;
    AERO_CHECK(ui::MesajOnline(ro, true).empty() && ui::MesajOnline(ro, false).empty());
    // Windows 7 (KB3140245): a failed connection after the button says what the version of winhttp.dll means; the automatic
    // check stays quiet, and on any other Windows (winhttp.dll 10.0…, or not read) the general message stays word for word
    const std::wstring kWin7Lipsa =
        L"Windows 7: the TLS 1.2 support that updates need is missing (winhttp.dll 6.1.7601.17514; it comes with 6.1.7601.23375). "
        L"Install Microsoft's update KB3140245, or use Install update from file.";
    const std::wstring kWin7Exista =
        L"Windows 7: the TLS 1.2 support is there (winhttp.dll 6.1.7601.24000). Check the PC's date and time and the internet "
        L"connection, or use Install update from file.";
    ro.detaliu.clear();
    ro.unde = "feed:send";
    for (const update::StareOnline s : {update::StareOnline::FaraTls, update::StareOnline::FaraConexiune}) {
        ro.stare = s;
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.17514") == kWin7Lipsa);
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.24000") == kWin7Exista);
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.23375") ==
                   L"Windows 7: the TLS 1.2 support is there (winhttp.dll 6.1.7601.23375). Check the PC's date and time and the internet "
                   L"connection, or use Install update from file.");
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7600.16385") == ui::MesajOnline(ro, true));  // no SP1: never runs; the general message
        for (const char* v : {"6.1.7601.17514", "6.1.7601.24000", "6.1.7600.16385"}) AERO_CHECK(ui::MesajOnline(ro, false, v).empty());
        AERO_CHECK(ui::MesajOnline(ro, true, "10.0.26100.10068") == ui::MesajOnline(ro, true));
        AERO_CHECK(ui::MesajOnline(ro, true, "") == ui::MesajOnline(ro, true));
        // the server did answer (404, 503): its connection was made, so the PC's date is not what is wrong
        ro.status = 503;
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.17514") == ui::MesajOnline(ro, true) && ui::MesajOnline(ro, true, "6.1.7601.24000") == ui::MesajOnline(ro, true));
        ro.status = 0;
    }
    ro.unde = "feed:set_option";  // WinHTTP refused TLS 1.2 itself: missing, even with a newer file
    ro.stare = update::StareOnline::FaraTls;
    AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.24000") ==
               L"Windows 7: the TLS 1.2 support that updates need is missing (winhttp.dll 6.1.7601.24000; it comes with 6.1.7601.23375). "
               L"Install Microsoft's update KB3140245, or use Install update from file.");
    // only a failed connection: every other outcome on Windows 7 says what it says everywhere
    for (const update::StareOnline s : {update::StareOnline::LaZi, update::StareOnline::Disponibil, update::StareOnline::Deteriorat,
                                        update::StareOnline::Oprita, update::StareOnline::Gata}) {
        ro.stare = s;
        AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.17514") == ui::MesajOnline(ro, true) &&
                   ui::MesajOnline(ro, false, "6.1.7601.17514") == ui::MesajOnline(ro, false));
    }
    ro.unde.clear();
    SeteazaLimba(t, Limba::Ro);
    ro.stare = update::StareOnline::FaraConexiune;
    ro.unde = "feed:send";
    AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.17514") ==
               L"Windows 7: lipsește suportul TLS 1.2 de care au nevoie actualizările (winhttp.dll 6.1.7601.17514; vine cu 6.1.7601.23375). "
               L"Instalați actualizarea Microsoft KB3140245 sau folosiți Instalare actualizare din fișier.");
    AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7601.24000") ==
               L"Windows 7: suportul TLS 1.2 există (winhttp.dll 6.1.7601.24000). Verificați data și ora PC-ului și conexiunea la internet "
               L"sau folosiți Instalare actualizare din fișier.");
    AERO_CHECK(ui::MesajOnline(ro, true, "6.1.7600.16385") == ui::MesajOnline(ro, true));
    ro.unde.clear();
    AERO_CHECK(ui::DialogGata("V1.0 Build 1 (ALEXANDRIA)", cl).titlu == L"Actualizarea V1.0 Build 1 (ALEXANDRIA) este gata. Doriți să o instalați acum?");
    ro.stare = update::StareOnline::LaZi;
    AERO_CHECK(ui::MesajOnline(ro, true) == L"Aveți cea mai nouă versiune.");
    AERO_CHECK(ui::MesajProblema(update::Problema::MaiVechi) == L"Această actualizare este mai veche decât versiunea instalată.");
    AERO_CHECK(ui::DialogVerificat("V1.0 Build 1 (ALEXANDRIA)", cl).titlu == L"Verificat: V1.0 Build 1 (ALEXANDRIA)");
    SeteazaLimba(t, Limba::En);

    Interfata u(t);
    u.date() = DateTest();
    u.FaraAnimatii(true);
    Cadru c;
    Fa(u, t, c, 1100, 700, 1.0f);
    Drept tab;
    AERO_CHECK(u.GasesteZona(Id::Tab, 1, &tab));
    ui::Actiune a;

    // Install: closes the window and asks the launcher to install
    u.ArataDialog(DialogLung());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(u.DialogDeschis() && u.GasesteZona(Id::DialogInstaleaza, 0, nullptr) && u.GasesteZona(Id::DialogInchide, 0, nullptr));
    // modal: a click on a tab behind it does nothing; neither do the keys of the page
    u.Jos(tab.x + 4, tab.y + 4);
    AERO_CHECK(u.Sus(tab.x + 4, tab.y + 4).ce == Ce::Nimic && u.DialogDeschis() && u.PaginaCurenta() == Pagina::Biblioteca);
    AERO_CHECK(u.Tasta(VK_TAB, true).ce == Ce::Nimic && u.PaginaCurenta() == Pagina::Biblioteca);
    // its own scrolling: the wheel and the keys move the changelog, not the library
    Drept inainte, dupa;
    AERO_CHECK(u.GasesteZona(Id::Degetar, 1, &inainte));  // a long changelog: the window's own scrollbar
    u.Roata(-3.0f);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(u.GasesteZona(Id::Degetar, 1, &dupa) && dupa.y > inainte.y);
    u.Tasta(VK_END, false);
    Fa(u, t, c, 1100, 700, 1.0f);
    Drept jos;
    AERO_CHECK(u.GasesteZona(Id::Degetar, 1, &jos) && jos.y > dupa.y);
    AERO_CHECK(!u.GasesteZona(Id::Degetar, 0, nullptr));  // the library's bar is not clickable under the window
    u.Tasta(VK_HOME, false);
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::DialogInstaleaza, 0, &a) && a.ce == Ce::InstaleazaUpdate && !u.DialogDeschis());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(!u.GasesteZona(Id::DialogFundal, 0, nullptr) && Click(u, Id::Tab, 1, &a) && a.ce == Ce::Pagina);  // the page answers again

    // Not now; Esc; Enter (= Install); a refusal has only OK (Enter = OK)
    u.ArataDialog(DialogLung());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::DialogInchide, 0, &a) && a.ce == Ce::InchideDialog && !u.DialogDeschis());
    u.ArataDialog(DialogLung());
    AERO_CHECK(u.Tasta(VK_ESCAPE, false).ce == Ce::InchideDialog && !u.DialogDeschis());
    u.ArataDialog(DialogLung());
    AERO_CHECK(u.Tasta(VK_RETURN, false).ce == Ce::InstaleazaUpdate && !u.DialogDeschis());
    u.ArataDialog(ui::DialogRefuzat(update::Problema::Pentru32));
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(!u.GasesteZona(Id::DialogInstaleaza, 0, nullptr) && !u.GasesteZona(Id::Degetar, 1, nullptr));  // short: no bar
    AERO_CHECK(u.Tasta(VK_RETURN, false).ce == Ce::InchideDialog && !u.DialogDeschis());
    // the menu cannot stay open under it
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::ButonMod, 0) && u.MeniuDeschis());
    u.ArataDialog(ui::DialogRefuzat(update::Problema::MaiVechi));
    AERO_CHECK(!u.MeniuDeschis());
    Fa(u, t, c, 1100, 700, 1.0f);
    AERO_CHECK(Click(u, Id::DialogInchide, 0, &a) && a.ce == Ce::InchideDialog);

    // the version card's channel is what the label above it says, never another word for the same version; with no word there, the build's channel
    u.date().canal = "beta";
    AERO_CHECK(u.TextFisa().find(L"\r\nChannel: Pre-release\r\n") != std::wstring::npos && u.TextFisa().find(L"Beta") == std::wstring::npos);
    for (const wchar_t* eticheta : {L"V1.0 Build 1 (ALEXANDRIA)", L"V1.0 Build 1", L"V1.0 Build 1 (ALEXANDRIA) "}) {
        u.date().eticheta = eticheta;
        u.date().canal = "stable";
        AERO_CHECK(u.TextFisa().find(L"\r\nChannel: Stable\r\n") != std::wstring::npos);
        u.date().canal = "beta";
        AERO_CHECK(u.TextFisa().find(L"\r\nChannel: Beta\r\n") != std::wstring::npos);
    }
}

// app/Legaturi.h, where the two addresses are written, and the site agree on them
void TestLegaturi() {
    AERO_CHECK(std::wstring(app::kDepozit) == L"chronarch-dev/aero-game-launcher" && app::LegaturaCod() == L"https://github.com/chronarch-dev/aero-game-launcher");
    // the site leaves an address out until it exists, and it is not on every PC
    std::vector<std::uint8_t> b;
    std::string e;
    json::Valoare v;
    int spuse = 0;
    if (fs::CitesteFisier(fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\site_nou\\configurare.json"), b, 1u << 20, &e)) {
        AERO_CHECK(json::Parseaza(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), v, &e));
        for (const auto& [cheie, aici] : {std::pair{"github_repo", app::LegaturaCod()}, std::pair{"site_url", std::wstring(app::kSite)}}) {
            std::string scris;
            if (!v.Text(cheie, scris)) continue;
            ++spuse;
            AERO_CHECK(json::Utf16(scris) == aici);
        }
    }
    if (spuse < 2) Sarite(2 - spuse, "the new site does not have its addresses yet");
    AERO_CHECK(app::LegaturaSite(L"#/transparency", "ro") == L"https://aerogamelauncher.pages.dev/ro/transparency/" && app::LegaturaSite(L"", "ro") == app::kSite);
    // The pages that the launcher's paragraphs link to are there, in the launcher's languages (the site is made by its own generator: not on every PC)
    const std::wstring iesire = fs::CaleCompleta(DosarExe() + L"\\..\\..\\..\\site_nou\\iesire");
    const int pagini = 2 * static_cast<int>(std::size(i18n::kLimbi));
    if (GetFileAttributesW((iesire + L"\\index.html").c_str()) == INVALID_FILE_ATTRIBUTES) return Sarite(pagini, "the new site has not been built here");
    for (const Limba l : i18n::kLimbi)
        for (const wchar_t* pagina : {L"#/about", L"#/story"}) {
            std::wstring f = app::LegaturaSite(pagina, i18n::Cod(l)).substr(std::wstring(app::kSite).size());
            std::replace(f.begin(), f.end(), L'/', L'\\');
            AERO_CHECK(GetFileAttributesW((iesire + f + L"index.html").c_str()) != INVALID_FILE_ATTRIBUTES);
        }
}

// samples for the eyes (not compared): mostre_ui\<mode>_<lang>_<page>.png
void ScrieMostre(gfx::Text& t) {
    const std::wstring dosar = DosarExe() + L"\\mostre_ui";
    fs::PermiteDosar(dosar);
    std::string e;
    fs::CreeazaDosare(dosar, &e);
    bool scrise = true;
    const Limba inainte = i18n::Curenta();
    Cadru c;
    const wchar_t* pagini[] = {L"library", L"settings", L"card"};
    for (const Limba lb : i18n::kLimbi) {
        SeteazaLimba(t, lb);
        for (const bool modern : {false, true})
            for (int p = 0; p < 8; ++p) {
                Interfata u(t);
                u.date() = DateTest();
                u.date().jocuri.resize(p == 7 ? 0 : 14);
                u.date().portabil = p == 7;
                if (p == 6) {
                    u.date().scaneaza = true;
                    u.date().scanareLocuri = {L"D:\\"};
                    u.date().scanareDosare = 1234;
                }
                u.date().mesaj = L"Ready";
                u.date().modAles = modern ? ModGrafic::Modern : ModGrafic::Classic;
                u.FaraAnimatii(true);
                u.ArataPagina(static_cast<Pagina>(p >= 6 ? 0 : p % 3));
                u.Selecteaza(2);
                Fa(u, t, c, 1100, 700, 1.0f);
                if (p == 3) {  // the menu open over the library
                    u.ArataPagina(Pagina::Biblioteca);
                    Fa(u, t, c, 1100, 700, 1.0f);
                    Click(u, Id::ButonMod, 0);
                    Fa(u, t, c, 1100, 700, 1.0f);
                }
                if (p == 4 || p == 5) {  // the update window: a verified package over the settings, a refusal over the card
                    u.ArataDialog(p == 4 ? DialogLung() : ui::DialogRefuzat(update::Problema::Deteriorat));
                    Fa(u, t, c, 1100, 700, 1.0f);
                }
                gfx::Imagine img;
                gfx::Rasterizeaza(c.l, c.a, img);
                std::vector<std::uint8_t> png;
                const std::wstring nume = dosar + L"\\" + (modern ? L"modern_" : L"classic_") + json::Utf16(i18n::Cod(lb)) + L"_" +
                                          (p == 3 ? L"menu" : p == 4 ? L"update" : p == 5 ? L"update_refused" : p == 6 ? L"scanning" : p == 7 ? L"empty_portable" : pagini[p]) + L".png";
                scrise = gfx::CodificaPng(img, png, &e) && fs::ScrieFisier(nume, png.data(), png.size(), &e) && scrise;
            }
    }
    AERO_CHECK(scrise);  // else old ones would be looked at
    SeteazaLimba(t, inainte);
    t.GolesteTaiate();
}

// the Windows line of the version card: the revision only when it was read (installed), never invented
void TestRevizie(gfx::Text& t) {
    Interfata u(t);
    u.date() = DateTest();
    AERO_CHECK(u.TextFisa().find(L"build 26300 ·") != std::wstring::npos);
    AERO_CHECK(u.TextFisa().find(L"26300.") == std::wstring::npos);
    u.date().ubr = 7171;
    AERO_CHECK(u.TextFisa().find(L"build 26300.7171 ·") != std::wstring::npos);
    u.date().windows.build = 0;  // unknown build: no revision on its own either
    AERO_CHECK(u.TextFisa().find(L".7171") == std::wstring::npos);
}

// the version card says what the installer says: the 32-bit build on a 64-bit Windows is not supported
void TestX86PeX64(gfx::Text& t) {
    const struct {
        bool build64, windows64;
        os::Stare stare;
        const wchar_t *en, *ro;
    } cazuri[] = {
        {true, true, os::Stare::Oficial, L" · x64 · supported\r\n", L" · x64 · acceptat\r\n"},
        {false, false, os::Stare::Oficial, L" · x86 · supported\r\n", L" · x86 · acceptat\r\n"},
        {false, true, os::Stare::Oficial, L" · x64 · 32-bit build on 64-bit Windows: not supported. Use the 64-bit version.\r\n",
         L" · x64 · Versiune pe 32 de biți pe Windows pe 64 de biți: nu este acceptată. Folosiți versiunea pe 64 de biți.\r\n"},
        {true, true, os::Stare::Blocat, L" · x64 · unofficial\r\n", L" · x64 · neoficial\r\n"},
    };
    const Limba inainte = i18n::Curenta();
    for (const auto& c : cazuri) {
        Interfata u(t);
        u.date() = DateTest();
        u.date().build64 = c.build64;
        u.date().windows64 = c.windows64;
        u.date().windows.stare = c.stare;
        u.date().windows.compat = false;  // its note would follow on the same line
        SeteazaLimba(t, Limba::En);
        AERO_CHECK(u.TextFisa().find(c.en) != std::wstring::npos);
        SeteazaLimba(t, Limba::Ro);
        AERO_CHECK(u.TextFisa().find(c.ro) != std::wstring::npos);
    }
    SeteazaLimba(t, inainte);
}

}  // namespace

void TestUi() {
    TestPlaci();
    TestMarkdown();
    TestLegaturi();
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gfx::Text t;
    std::string e;
    const bool pornit = t.Porneste(&e);
    if (!pornit) std::printf("  DirectWrite: %s\n", e.c_str());
    AERO_CHECK(pornit);
    if (pornit) {
        TestFaraTextTaiat(t);
        TestMesajulLimitei(t);
        TestModuri(t);
        TestClickuri(t);
        TestPereche(t);
        TestSubMouse(t);
        TestMagazinele(t);
        TestLegaturileFisei(t);
        TestBaraDeStare(t);
        TestScanareaVazuta(t);
        TestMargineaDeJos(t);
        TestDialogUpdate(t);
        TestRevizie(t);
        TestX86PeX64(t);
        ScrieMostre(t);
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

}  // namespace aero::test
