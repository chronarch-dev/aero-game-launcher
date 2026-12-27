// Aero Game Launcher - see DialogUpdate.h.
#include "ui/DialogUpdate.h"

#include "common/I18n.h"
#include "common/Json.h"

namespace aero::ui {
namespace {

using i18n::T;
using i18n::Text;

void PuneChangelog(Dialog& d, const update::Changelog& cl) {
    for (const update::SectiuneChangelog& s : cl.sectiuni) {
        Dialog::Sectiune x;
        x.titlu = json::Utf16(s.titlu);
        for (const std::string& r : s.randuri) x.randuri.push_back(json::Utf16(r));
        d.sectiuni.push_back(std::move(x));
    }
}

Dialog Refuz(std::wstring text) {
    Dialog d;
    d.bun = false;
    d.titlu = T(Text::Updates);
    d.text = std::move(text);
    return d;
}

}  // namespace

std::wstring MesajProblema(update::Problema p, update::Motiv m, SursaPachet s, std::string_view minWindows) {
    switch (p) {
        case update::Problema::Windows: return i18n::F(Text::UpdateNeedsWindows, {{L"windows", update::NumeWindows(minWindows)}});
        case update::Problema::AltProdus: return T(Text::UpdateNotOurs);
        case update::Problema::MaiVechi: return T(Text::UpdateOlder);
        case update::Problema::Pentru32: return T(Text::UpdateFor32);
        case update::Problema::Pentru64: return T(Text::UpdateFor64);
        case update::Problema::BuildMinim: return T(Text::UpdateNeedsInstaller);
        case update::Problema::Niciuna:
        case update::Problema::Deteriorat: break;
    }
    if (update::EDinDisc(m)) return T(Text::UpdateNotInstalled);
    return T(s == SursaPachet::Descarcat ? Text::UpdateDownloadDamaged : Text::UpdateDamaged);
}

std::string EtichetaManifest(const update::Manifest& m) {
    std::string s = m.versiune + " Build " + std::to_string(m.build);
    if (m.rev) s += "." + std::to_string(m.rev);
    return s + " (" + m.nume + ")";
}

Dialog DialogVerificat(const std::string& eticheta, const update::Changelog& cl) {
    Dialog d;
    d.bun = true;
    d.instaleaza = true;
    d.titlu = i18n::F(Text::UpdateVerified, {{L"label", json::Utf16(eticheta)}});
    d.text = json::Utf16(cl.nota);  // what its changelog says about the version, if it says anything
    PuneChangelog(d, cl);
    return d;
}

Dialog DialogRefuzat(update::Problema p, update::Motiv m, SursaPachet s, std::string_view minWindows) { return Refuz(MesajProblema(p, m, s, minWindows)); }

Dialog DialogDupaUpdate(const update::RezultatUpdater& r, const update::Changelog& cl, const std::wstring& etichetaCurenta) {
    if (r.ok) {
        Dialog d;
        d.bun = true;
        d.titlu = i18n::F(Text::UpdateDone, {{L"label", etichetaCurenta}});
        PuneChangelog(d, cl);
        return d;
    }
    if (r.problema == "rollback_failed") return Refuz(T(Text::UpdateRollbackFailed));
    if (r.restaurat || r.problema == "failed") return Refuz(T(Text::UpdateRolledBack));
    if (r.problema == "busy") return Refuz(T(Text::UpdateBusy));
    if (r.problema == "journal") return Refuz(T(Text::UpdateJournal));
    if (r.problema == "not_installed") return Refuz(T(Text::UpdateNotInstalled));
    if (r.problema == "not_ours") return Refuz(T(Text::UpdateNotOurs));
    if (r.problema == "older") return Refuz(T(Text::UpdateOlder));
    if (r.problema == "for_32") return Refuz(T(Text::UpdateFor32));
    if (r.problema == "for_64") return Refuz(T(Text::UpdateFor64));
    if (r.problema == "min_build") return Refuz(T(Text::UpdateNeedsInstaller));
    if (r.problema == "min_windows") return DialogRefuzat(update::Problema::Windows, update::Motiv::Niciunul, SursaPachet::Fisier, r.detaliu);
    // "damaged": a downloaded one is deleted by this same start (update::PachetDescarcat)
    return Refuz(T(r.sursa == "download" ? Text::UpdateDownloadDamaged : Text::UpdateDamaged));
}

Dialog DialogNuPorneste(const std::wstring& eroare) { return Refuz(i18n::F(Text::UpdateCannotStart, {{L"error", eroare}})); }

Dialog DialogCalePreaLunga(const update::VerdictCale& v) {
    return Refuz(i18n::F(Text::UpdatePathTooLong, {{L"n", std::to_wstring(v.lungime)}, {L"max", std::to_wstring(v.maxim)}}));
}

Dialog DialogSetariNecitite(const std::string& eroare) {
    Dialog d = Refuz(i18n::F(Text::SettingsNotRead, {{L"error", i18n::DeCe(eroare)}}));
    d.titlu = T(Text::Settings);
    return d;
}
Dialog DialogSetariDeteriorate(const std::wstring& copie) {
    Dialog d = Refuz(i18n::F(Text::SettingsDamaged, {{L"path", copie}}));
    d.titlu = T(Text::Settings);
    return d;
}

Dialog DialogGata(const std::string& eticheta, const update::Changelog& cl) {
    Dialog d = DialogVerificat(eticheta, cl);
    d.titlu = i18n::F(Text::UpdateReady, {{L"label", json::Utf16(eticheta)}});
    return d;
}

DupaCautare CeUrmeaza(update::StareOnline stare, bool apasat, bool fereastra, bool acelasi, bool areText, bool oprite) {
    const bool gata = stare == update::StareOnline::Gata;
    const bool buton = apasat && !(gata && fereastra);  // a window that waits for an answer keeps its place: the package is offered at the next start then
    if (gata && buton) return DupaCautare::Ofera;
    if (gata && acelasi) return apasat ? DupaCautare::Taci : DupaCautare::Nimic;
    // turned off while it ran: what an automatic check has found is not offered any more, so nothing is promised
    if (areText && (buton || !oprite)) return DupaCautare::Spune;
    // also after a check nobody asked for: "could not be reached" is over
    return apasat || stare == update::StareOnline::LaZi || oprite ? DupaCautare::Taci : DupaCautare::Nimic;
}

std::wstring MesajOnline(const update::RezultatOnline& r, bool buton, std::string_view winhttp) {
    const std::wstring et = json::Utf16(r.eticheta);
    // an answer that came (404, 503, a page that is no list) came through TLS: then the date and the connection are fine
    if (buton && r.status == 0 && (r.stare == update::StareOnline::FaraTls || r.stare == update::StareOnline::FaraConexiune)) {
        const std::wstring v = json::Utf16(std::string(winhttp));
        switch (update::SuportTlsWin7(winhttp, r.unde)) {
            case update::SuportTls::Lipseste: return i18n::F(Text::Win7TlsMissing, {{L"version", v}});
            case update::SuportTls::Exista: return i18n::F(Text::Win7TlsPresent, {{L"version", v}});
            case update::SuportTls::NuSeAplica: break;  // not Windows 7: the general message below
        }
    }
    switch (r.stare) {
        case update::StareOnline::Disponibil: return i18n::F(Text::UpdateAvailable, {{L"label", et}});
        case update::StareOnline::Gata: return buton ? std::wstring() : i18n::F(Text::UpdateDownloaded, {{L"label", et}});
        case update::StareOnline::Oprita: return {};
        case update::StareOnline::LaZi: return buton ? T(Text::UpdateNone) : std::wstring();
        case update::StareOnline::FaraConexiune: return buton ? T(Text::UpdateNoConnection) : std::wstring();
        case update::StareOnline::FaraTls: return buton ? T(Text::UpdateNoSecure) : std::wstring();
        case update::StareOnline::Deteriorat: return buton ? T(Text::UpdateDownloadDamaged) : std::wstring();
        // this launcher, or this Windows, is too old for the update: said without being asked too, or it would stay at its version for ever and nobody would know
        case update::StareOnline::Refuzat: {
            const bool ramane = r.problema == update::Problema::BuildMinim || r.problema == update::Problema::Windows;
            return buton || ramane ? MesajProblema(r.problema, update::Motiv::Niciunul, SursaPachet::Descarcat, r.minWindows) : std::wstring();
        }
        case update::StareOnline::EroareDisc:
            return buton ? i18n::F(Text::UpdateDownloadFailed, {{L"error", i18n::DeCe(r.detaliu)}}) : std::wstring();
    }
    return {};
}

}  // namespace aero::ui
