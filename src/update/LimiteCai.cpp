// Aero Game Launcher - see LimiteCai.h.
#include "update/LimiteCai.h"

#include <algorithm>

#include "app/Locuri.h"
#include "common/Fs.h"
#include "common/NumeExe.h"
#include "update/Online.h"
#include "update/UltimaVerificare.h"
#include "update/Updater.h"

namespace aero::update {

std::size_t CaleDeLucru::Maxim() const {
    const std::size_t m = (dosar ? fs::kMaxDosar : fs::kMaxCale), n = cale.size() + (scris ? fs::kMaxSufix : 0);
    return n < m ? m - n : 0;
}

std::vector<CaleDeLucru> CaiDeLucru(std::size_t caleInPachet) {
    const Loc l{L"R", L"D"};  // one letter each: what follows it is what a path adds to that folder
    std::vector<CaleDeLucru> v;
    const auto pune = [&v](const std::wstring& c, bool scris, bool dosar = false) { v.push_back({c.substr(1), c[0] == L'D', scris, dosar}); };
    // a package's file, as long as it may be: directly in the folder, or the shortest name in the longest folder
    const auto pachet = [&](const std::wstring& in, bool scris) {
        pune(in + L"\\" + std::wstring(caleInPachet, L'x'), scris);
        if (caleInPachet > 2) pune(in + L"\\" + std::wstring(caleInPachet - 2, L'x'), false, true);
    };
    const Resturi r = ResturiTranzactie(l);
    for (const std::wstring& d : r.dosare) {
        const bool parcat = d.ends_with(L"-prev");  // the whole folder is moved there, nothing is written in it
        if (d[0] == L'R') pachet(d, !parcat);
        else pune(d + L"\\changelog.json", !parcat);  // the next version's manifest, signature and changelog
    }
    for (const std::wstring& f : r.fisiere) pune(f, true);
    pachet(l.radacina, false);
    pachet(DosarCopie(l, kBuildMaxim, kRevMaxim), false);
    pune(l.radacina + L"\\portable.flag", true);
    for (const std::wstring& f : {FisierChangelog(l), FisierRezultat(l), ExeUpdater(l), DosarUpdate(l) + L"\\setup.agupdate",
                                  FisierDescarcat(l, std::string(64, '0')), FisierUltimaVerificare(l.date)})
        pune(f, true);
    app::Argumente portabil;
    portabil.portabil = true;  // <exe folder>\data: the same file names as in an installed copy
    const app::Locuri a = app::Calculeaza(portabil, L"R\\" AERO_EXE, false, L"");
    for (const std::wstring& f : {a.setari, a.biblioteca}) pune(l.date + f.substr(a.date.size()), true);
    pune(l.date + a.setari.substr(a.date.size()) + L".damaged", true);  // app/Setari
    return v;
}

LimiteCai Limite() {
    LimiteCai m{fs::kMaxDosar, fs::kMaxDosar};  // the two folders themselves must be made
    for (const CaleDeLucru& c : CaiDeLucru()) {
        std::size_t& x = c.inDate ? m.date : m.radacina;
        x = std::min(x, c.Maxim());
    }
    return m;
}

VerdictCale VerificaCaile(const Loc& l) {
    const LimiteCai m = Limite();
    if (l.radacina.size() > m.radacina) return {false, false, l.radacina.size(), m.radacina};
    if (l.date.size() > m.date) return {false, true, l.date.size(), m.date};
    return {};
}

}  // namespace aero::update
