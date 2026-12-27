// Aero Game Launcher - the real window driven without the mouse, as a person would drive it: the selftest (perf.frames and the others) and the "use" scenario
// of the requirements tool go the same way, so their figures speak of the same thing.
#pragma once
#include "launcher/Aplicatie.h"

namespace aero::launcher::drum {

// presses what is there now; false = it is not on this page
inline bool Click(Aplicatie& app, ui::Interfata::Id id, int index) {
    gfx::Drept d;
    if (!app.Ui().GasesteZona(id, index, &d)) return false;
    const float x = d.x + d.w / 2, y = d.y + d.h / 2;
    app.Ui().Misca(x, y);
    app.Ui().Jos(x, y);
    app.Executa(app.Ui().Sus(x, y));
    return true;
}
inline void Tasta(Aplicatie& app, unsigned vk) { app.Executa(app.Ui().Tasta(vk, false)); }

// What is done before frame `k`: the library scrolled, the version card, the graphics menu, the settings; then from the start again, every 80 frames. The caller draws
// that frame: the one that Windows would ask for after a key is taken back, or there would be two
inline void Pas(Aplicatie& app, int k) {
    const int pas = k % 80;
    if (pas < 30) Tasta(app, VK_DOWN);
    else if (pas == 30) Tasta(app, VK_HOME);
    else if (pas == 35) app.Ui().ArataPagina(ui::Pagina::Fisa);
    else if (pas > 35 && pas < 50) Tasta(app, VK_DOWN);
    else if (pas == 50) Click(app, ui::Interfata::Id::ButonMod, 0);
    else if (pas == 56 && app.Ui().MeniuDeschis()) Tasta(app, VK_ESCAPE);
    else if (pas == 60) app.Ui().ArataPagina(ui::Pagina::Setari);
    else if (pas == 70) {
        app.Ui().ArataPagina(ui::Pagina::Biblioteca);
        Tasta(app, VK_HOME);
    }
    ValidateRect(app.Fereastra(), nullptr);
}

}  // namespace aero::launcher::drum
