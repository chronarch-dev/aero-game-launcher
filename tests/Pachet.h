// Aero Game Launcher - update packages made by the tests themselves, signed with a key that exists only here.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "common/Ed25519.h"
#include "common/Json.h"
#include "common/Sha256.h"
#include "common/Zip.h"

namespace aero::test {

struct CheiePachet {
    std::uint8_t secreta[64] = {}, publica[32] = {};
    CheiePachet() {
        std::uint8_t samanta[32];
        for (std::size_t i = 0; i < sizeof samanta; ++i) samanta[i] = static_cast<std::uint8_t>(i + 1);  // a test key, used only here
        aero::ed25519::Pereche(samanta, secreta, publica);
    }
};

struct Pac {
    std::int64_t build = 5, rev = 0, minBuild = 0;
    std::vector<std::pair<std::string, std::string>> fisiere;  // path, content; in this order in the manifest
    std::string minWindows = "6.1";
};

inline std::vector<std::uint8_t> Fa(const CheiePachet& k, const Pac& p) {
    using aero::json::Valoare;
    Valoare lista = Valoare::Lista();
    for (const auto& f : p.fisiere) {
        Valoare x = Valoare::Obiect();
        x.Pune("path", Valoare::Text(f.first));
        x.Pune("sha256", Valoare::Text(aero::sha256::Hex(aero::sha256::Calculeaza(f.second.data(), f.second.size()))));
        x.Pune("size", Valoare::Intreg(static_cast<std::int64_t>(f.second.size())));
        lista.Adauga(std::move(x));
    }
    Valoare m = Valoare::Obiect();
    m.Pune("arch", Valoare::Text("x64"));
    m.Pune("build", Valoare::Intreg(p.build));
    m.Pune("channel", Valoare::Text("stable"));
    m.Pune("files", std::move(lista));
    m.Pune("format", Valoare::Intreg(1));
    m.Pune("min_build", Valoare::Intreg(p.minBuild));
    m.Pune("min_windows", Valoare::Text(p.minWindows));
    m.Pune("name", Valoare::Text("ALEXANDRIA"));
    m.Pune("product", Valoare::Text("Aero Game Launcher"));
    m.Pune("rev", Valoare::Intreg(p.rev));
    m.Pune("version", Valoare::Text("V1.0"));
    const std::string mj = aero::json::Scrie(m, true);
    std::uint8_t sig[64];
    aero::ed25519::Semneaza(sig, k.secreta, mj.data(), mj.size());
    std::vector<aero::zip::IntrareNoua> z = {{"manifest.json", mj}, {"manifest.sig", std::string(reinterpret_cast<const char*>(sig), sizeof sig)}};
    for (const auto& f : p.fisiere) z.push_back({"files/" + f.first, f.second});
    return aero::zip::Creeaza(z);
}

}  // namespace aero::test
