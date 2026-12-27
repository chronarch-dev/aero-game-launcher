// Aero Game Launcher - the requirements report: what the launcher uses, at every graphics level. Everything here can be tried without a launcher and without a
// window: when the PC may be measured, what becomes of the runs, the report and its short version in Romanian, the processor's frequency, the space on the
// disk, the folder that is taken away at the end. What starts the launcher and reads it is launcher/RulareCerinte.cpp.
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app/Cifre.h"
#include "app/Locuri.h"
#include "app/PlacaPc.h"
#include "app/Scenarii.h"
#include "app/Setari.h"

namespace aero::app::cerinte {

// ------------------------------------------------------------------------------------------------------------------------------
// What the launcher that is measured tells about itself, in two small files in its own data folder: nobody can see these from outside
inline constexpr wchar_t kFisierPornit[] = L"started.json", kFisierMasurat[] = L"measured.json";
struct Pornit {  // right after its first image: from here the time of the scenario is counted
    double startMs = 0;
    std::string motor, nivel;  // "Direct3D 11"; the level it really draws ("classic" when the card cannot do the one that was asked for)
    int nivelD3D = 0;          // 0xb000 = 11_0; 0 = none
    std::uint64_t memoriePlaca = 0;
    bool software = false;     // the processor draws
    int latime = 0, inaltime = 0;
    bool acoperita = false;    // a window of another program stands over a part of its own (app/Ecran.h). Never for one that is drawn off the screen
};
struct Masurat {  // when its scenario is over
    std::optional<std::uint64_t> videoVarf;  // the most it has asked for (gfx/ContorVideo.h); nullopt = something of a size nobody knows
    std::uint64_t videoAcum = 0;             // what it holds at the same moment as `videoWindows`
    std::optional<std::uint64_t> videoWindows;
    std::optional<double> placaMs, cadruMs, cadrePierdute;  // "use" only
    std::string motor;       // what has drawn: "use" starts its engine again before and after the frames are timed, and that may be another one than Pornit::motor
    bool acoperita = false;  // as Pornit::acoperita, at its end
};
std::string InJson(const Pornit& p);
std::string InJson(const Masurat& m);
bool DinJson(std::string_view text, Pornit& p);
bool DinJson(std::string_view text, Masurat& m);

// ------------------------------------------------------------------------------------------------------------------------------
// May this PC be measured now?
inline constexpr double kAltiiProcent = 10, kLiberMinimMb = 512;
// The video card, before a start and while the launcher runs. dwm.exe is not one of the others: it puts our windows on the screen. Its part is said beside theirs.
// Over kVecini a level is still measured, but somebody else had a hand in the times of its frames: said, and those are not for the page of requirements
inline constexpr double kPlacaProcent = 5, kPlacaInTimpul = 10, kVecini = 2;
inline constexpr unsigned kAsteaptaSecunde = 60;
struct Situatie {
    bool steag = false;        // portable.flag is next to the exe: it is not made here
    bool altLauncher = false;  // another launcher of this copy is open
    int ecran = 0;             // SHQueryUserNotificationState; 0 = Windows did not say
    std::string program;       // who has the whole screen, when somebody has it: a file name, no path (app/Ecran.h). "" = nobody can say
    std::uint64_t liberMb = 0;
    std::optional<double> varfVechiMb;  // the peak in the report of the last time
    double altiiProcent = 100;          // what the other programs use of the whole processor
    std::optional<double> dwmProcent;   // and dwm.exe, before anything of ours is on the screen: somebody else draws. nullopt = it is in the figure above
    std::optional<double> placaProcent;  // how much of the time the video card works for others (app/PlacaPc.h). nullopt = Windows does not say: what depends
                                         // on the card is not measured then
    bool placaCelMult = false;           // it is at most that much: a part of dwm.exe may still be in it
    double placaLimita = kPlacaProcent;  // the one it went over: kPlacaInTimpul when that was seen while the launcher ran
    // RaportNescris, NuSeScrie: which file is in the way (its name, no path), and what is the matter with it. "" = it is the folder
    std::string fisier;
    enum class Fisier { Bun, EDosar, DoarCitire, Deschis, Altceva } ceAre = Fisier::Bun;
    int ecranW = 0, ecranH = 0;  // EcranMic: the main screen, as it is
};
// EcranMic ("screen_too_small"): only --only-check says it, before anybody waits for nothing. A measurement leaves such a level out by itself
enum class Piedica { Niciuna, FaraSteag, AltLauncher, Joc, EcranBlocat, PutinaMemorie, Ocupat, EcranOcupat, PlacaOcupata, ExeSchimbat, NuPorneste, NuSeScrie, DateInAltaParte, RaportNescris, EcranMic, DatePersonale };

// The memory that must be free: twice the peak that is expected, or Windows starts to move memory to the disk and the times lie. Without an earlier report
// nobody knows the peak: 512 MB, and never less
double LiberCeruta(std::optional<double> varfVechiMb);
Piedica CeImpiedica(const Situatie& s);
// A busy PC, a busy video card and a window over the whole screen go away by themselves: they are waited for, looked at every second. Nothing else is. `secunde` = how long it
// may still wait, all the reasons together, and less when it comes back: one start of the launcher has one minute, not one for each reason or each try
Piedica AsteaptaLiber(const std::function<Situatie()>& citeste, const std::function<void(unsigned ms)>& dormi, unsigned* secunde, Situatie* ultima = nullptr);
const char* Cod(Piedica p);                             // "pc_busy", in the report
// The same for the person, in Romanian without diacritics (the console of Windows 7). `camp` = Raport::camp
std::string Explica(Piedica p, const Situatie& s, const std::string& camp = {});

// ------------------------------------------------------------------------------------------------------------------------------
// The runs
struct Rulare {  // one start of the launcher; what a scenario does not measure stays empty
    std::string picata;                      // why it says nothing ("exit_code", "no_answer", "uncounted_child", "wrong_level"); "" = good
    Piedica opreste = Piedica::Niciuna;      // the PC cannot be measured any more: everything ends here
    std::optional<double> startMs, memorieMb, varfMb, nucleu, procesor, scrieri, scrisi, videoMb, videoWindowsMb, placaMs, cadruMs, cadrePierdute;
    std::optional<double> dwm;               // what dwm.exe used meanwhile to put it on the screen, in percent of one core, as `nucleu`
    std::optional<double> placaAltii, placaDwm;  // how much of the time the video card worked for others, and for dwm.exe (InTimpul)
    bool altiiCelMult = false, dwmCelPutin = false, altiiNehotarati = false;  // InTimpul::...
    std::optional<double> procesorAltii;     // "use": what the others used of the whole processor while the frames were timed. InTimpul::altiiProcent is of the seconds after that
    std::optional<bool> videoSePotriveste;  // what was counted and what Windows says, at the same moment
    bool software = false;                   // the processor draws, as Pornit::software
    bool acoperita = false;                  // Pornit::acoperita or Masurat::acoperita
};
// From the readings before Scenariu::dela and after it. false = it ended before its time
bool DinCitiri(const std::vector<cifre::Citire>& inainte, const std::vector<cifre::Citire>& dupa, const Scenariu& s, unsigned nuclee, Rulare& r);
// Rulare::placaAltii and ::software first: when nobody can say whether the card was free, the times of the card and of the frames are not figures of the
// launcher. Frames drawn by the processor do not wait for a card: their times are the launcher's all the same
void DinRaspuns(const Masurat& m, Rulare& r);
// An engine of the card about which Windows says nothing for one of the programs whose part is counted
struct MotorMut {
    std::string program;  // "dwm.exe", "launcher", "game"
    int placa = 1;        // which card of this PC, from 1
    std::uint32_t nod = 0;
    std::string fel;      // FelulMotorului; "" = nobody says
    bool operator==(const MotorMut&) const = default;
};
// What the others did while the launcher ran
struct InTimpul {
    std::uint64_t masurate = 0;        // the processor time of what we measure and of the game we started beside it, 100 ns: not the others'
    double altiiProcent = 100;         // of the whole processor
    std::optional<double> dwmProcent;  // of the whole processor
    // how much of the time the video card worked: for everybody, for the others, for dwm.exe. In "use" only as long as the frames are timed (app::CadreMs): what somebody
    // did after that has not touched them, and spread over the whole run it would look like less
    std::optional<double> placaTot, placaAltii, placaDwm;
    // the part of dwm.exe is at least that much: some of its engines say nothing. The others' is at most that much: a part of ours, or of dwm.exe, may still be in it
    bool altiiCelMult = false, dwmCelPutin = false;
    bool altiiNehotarati = false;  // ... and that would be over the limit: it may be only that part, so there is no figure and nobody can decide
    std::vector<MotorMut> mute;    // which ones, without MotorMut::fel
    bool ecranBlocat = false;      // the screen was locked at its end: Windows shows nothing then, and what is not shown costs less
};
// The video card at one moment: for everybody, and for each of the programs whose part is known
struct ClipaPlaca {
    std::optional<TimpiPlaca> tot, launcher, joc, dwm;
};
// InTimpul::placa... from two of them. When Windows does not say at one of the two what the launcher itself used, nobody can tell its work from the others': not known. The
// game's part, or dwm.exe's, stays among the others' then, and so does whatever a silent engine did for one of the three: under the limit the others are at most that much, over
// it they may be only that part, and nobody can decide: not known either. A game about which nothing is said at either moment never opened the card: what is left is the others'.
// If it had, and Windows only kept silent about it, its work is taken for a neighbour's and the run is refused. The other way round a real neighbour could pass for the game. A PC
// is not refused for what Windows does not say; the times of the frames are not written, that is all
void DinPlaca(const ClipaPlaca& a, const ClipaPlaca& b, InTimpul& x);
// Situatie::placaProcent from two of them, before a start: nothing of ours is there. The same rule: when dwm.exe's part is not known, the others are over the limit for
// certain only without it. `celMult` = Situatie::placaCelMult
std::optional<double> PlacaInainte(const ClipaPlaca& a, const ClipaPlaca& b, bool* celMult = nullptr);
// What the video card did for the others before each start, all the starts together: what was seen before the last one says nothing about those before it
struct InaintePorniri {
    std::optional<double> altii;  // the most of them all; nullopt = Windows said it before none
    bool celMult = false;         // ... at most that much
    unsigned porniri = 0, faraRaspuns = 0;  // how many starts there were, and before how many of them it was not known
    std::optional<double> dwm;  // the most that dwm.exe used, in percent of one core, with nothing of ours on the screen: as much of Rulare::dwm may be for somebody else
    void Adauga(const Situatie& s, unsigned nuclee);
};
// Was the PC somebody else's meanwhile? Then the run says nothing about the launcher
Piedica CeAStricat(const InTimpul& x);
// The times of the frames and of the card, in the first half of "use", ms
void DinCadre(const std::vector<double>& cadre, const std::vector<double>& placa, Masurat& m);
// Why there is no figure. InAfara ("offscreen") and Acoperita ("covered"): the times of the frames and what dwm.exe used belong to a window that is seen, and there was none, or somebody
// else's stood over it
enum class DeCe { Nemasurat, Sarit, Instabil, InAfara, Acoperita };
struct Cifra {
    std::optional<cifre::Rezumat> cifra;
    DeCe deCe = DeCe::Nemasurat;
};
struct NivelMasurat {
    std::string nume;
    Marime marime = kFullHd;
    std::string sarit;  // why it was left out ("no_video_card", "small_screen"); "" = measured
    bool stabil = true;
    Cifra start, memRepaus, memFolosit, memVarf, nucleuRepaus, nucleuFolosit, nucleuJoc, procRepaus, procFolosit, procJoc, dwmRepaus, dwmFolosit, dwmJoc, video, videoWindows, placa,
        cadru, cadrePierdute, placaAltii, placaDwm, procesorAltii, scrieri, scrisi;
    std::optional<bool> software;     // its frames were drawn by the processor; nullopt = "use" was not measured
    // somebody else had more than kVecini of the video card while they were timed (never when the processor draws them), or kAltiiProcent of the processor, whoever draws. nullopt =
    // the others' part of the card is not known, or it is over that but only "at most": nobody can decide
    std::optional<bool> cuVecini;
    bool altiiCelMult = false, dwmCelPutin = false, altiiNehotarati = false;  // in one of the runs at least
    bool acoperita = false;           // in one of the runs at least
    std::optional<double> varfulRularilor;  // the most memory that one of its runs took, also when it is no figure of a window (memVarf): so much must be free, twice, the next time
    std::vector<std::string> picate;  // "idle_writes", "video_memory", "run_use_exit_code"
};
// One run of "use" in a window of app::kProba, after all the levels: the video memory that was counted beside what Windows says of it, where the images of the window are too. A level
// that is drawn off the screen has no such images, and this is what they are reckoned from. Its processor and its peak are not those of a window either: nothing is shown, so they are
// said here as well. It is no level, none of its figures is in theirs, and when it fails nothing else does
struct ProbaFereastra {
    std::string nivel;
    std::optional<double> numarat, windows;  // MB
    std::string deCe;                        // why there are none: "small_screen", "run_exit_code", "pc_busy"
    std::optional<double> varf, nucleu;      // Rulare::varfMb, Rulare::nucleu
};
// All the scenarios of one level at one size, each three times. When the memory of the three differs by more than 10%, the three are done once more; if they
// still differ, that scenario gives no figure at all. A run whose memory could not be read, or whose peak is under its memory, has failed: it is never 0.
// `opreste` = why everything had to end
NivelMasurat MasoaraNivel(const std::string& nume, const Marime& marime, const std::vector<Scenariu>& scenarii, const std::function<Rulare(const Scenariu&)>& ruleaza, Piedica* opreste);

// ------------------------------------------------------------------------------------------------------------------------------
// The processor's frequency now, turbo and all. Not from its name: an overclocked one still has the maker's figure there. For the person who reads the report,
// never for the page of requirements
struct Frecventa {
    std::optional<double> mhz;
    std::string deCe;  // why there is none
};
Frecventa AlegeFrecventa(const std::vector<double>& probe);  // five of them, within 2% of one another
Frecventa MasoaraFrecventa();
// One probe, in MHz: a chain of 32-bit multiplications (3 cycles on every processor since 2006) with an exclusive or after each (1 cycle), every one waiting for
// the one before it. `alta` = a chain of additions and exclusive ors instead, 1 cycle each: the two must agree, or one of these numbers of cycles is wrong here
double ProbaFrecventa(bool alta = false);

struct Spatiu {
    std::uint64_t marime = 0, peDisc = 0;  // the sizes of the files, and the room they take on the disk
};
// Everything below a folder, links not followed; `fara` (a full path, or empty) and what is below it left out. nullopt = something in it could not be read, or
// it is not there: a part of it is not its size, and nothing is guessed
std::optional<Spatiu> SpatiulDosarului(const std::wstring& dosar, const std::wstring& fara);

// Is the folder `data` really beside the exe? Not when it, or `cerinte` in it, is a link to another place: nothing is written there and nothing deleted
bool DateleLaLocul(const Locuri& loc);
// Which of the two is not (its full path); "" = both are in their place
std::wstring DusInAltaParte(const Locuri& loc);

// Deletes data\cerinte\ and nothing else, and only when it is where it should be: not when it, or a folder above it up to the exe, is a link that leads
// somewhere else. A folder that is not there is fine
bool StergeCerinte(const Locuri& loc, std::string* eroare);

// ------------------------------------------------------------------------------------------------------------------------------
// The report
struct Raport {
    Piedica oprit = Piedica::Niciuna;  // it could not measure
    Situatie situatie;
    bool doarVerifica = false;
    std::string camp;  // a name or a path was found in this field ("os", "levels[0].name"), and it was not written. Never what was found
    // what nobody looked at stays empty, and is written as not measured: never 0, never ""
    std::string eticheta, exeSha256, arch, rol, os, motor;
    int nivelD3D = 0;
    std::optional<std::uint64_t> memoriePlacaMb, memorieInstalataMb;
    bool placaCelPutin = false;         // the card has at least memoriePlacaMb (PlacaCelPutin)
    std::optional<unsigned> protectie;  // the screen saver begins after so many seconds in which nobody touches the PC; 0 = it is off, nullopt = Windows did not say
    Frecventa frecventa;
    std::optional<bool> copiiNumarati;
    std::vector<MotorMut> mute;  // each of them once, whatever the number of runs
    InaintePorniri inainte;
    std::vector<NivelMasurat> niveluri;
    std::optional<ProbaFereastra> proba;  // nullopt = nobody asked for it: --role minimum, or --level
    std::vector<std::string> lipsesc;  // CeLipseste: with any of them the report that is there stays
    std::optional<Spatiu> instalat, date;
    unsigned secunde = 0;  // how long it takes, reckoned
    bool curat = true;     // data\cerinte\ is gone
    bool scris = true;     // there is a file with all of it: not when there is no place for one
    std::string nou;       // it could not take the place of the old one, which somebody opened meanwhile: the name it was given instead (Scrie)
};
// Windows tells a program of 32 bits about no more than 3 GB or so of a video card's memory: from there on the card has at least that much
inline constexpr bool PlacaCelPutin(std::uint64_t mb, std::size_t pointer = sizeof(void*)) { return pointer == 4 && mb >= 3072; }
bool EBun(const Raport& r);  // measured, stable, and no check failed
// It came to its end and has every figure: all the runs of each level that was not left out. With them "no" is a result too (it writes to the disk when it does nothing); a run
// without an answer, or three that do not agree, are not
bool AreToateCifrele(const Raport& r);
// The figures that a report has and a newer one does not, each with its reason: "classic 1920x1080 frame_ms_p95: not_measured", "modern 3840x2160: not_asked". Only what was
// measured of the launcher, its levels and its room on the disk; a figure that neither of them has is no loss, and a field that the newer one does not know is of another version.
// What cannot be read has no figures. "offscreen" is no loss: that was not a figure of a window before either. A level that was measured with nobody beside it is not given away for the
// same one with neighbours, or about which nobody can decide: "classic 1920x1080 neighbours: with_neighbours"
std::vector<std::string> CeLipseste(std::string_view dinainte, std::string_view nou);
int CodIesire(const Raport& r);  // 0 = measured (--only-check: the PC is free), 1 = something failed or is not stable, 2 = it could not measure
std::string InJson(const Raport& r);
// For the person: yes or no first, at most 30 lines, ASCII
std::string Text(const Raport& r);
// The biggest peak in an earlier report (MB); when it has none of its own (it could not measure, or not stable), the one it knew from before. nullopt = none
std::optional<double> VarfulDinRaport(std::string_view json);
// A report has no path in it, and no name of a PC or of a person, as a whole word. An account may be called "use", "game" or as the build is: what the report
// says by itself on any PC is not that name. Not looked for: a name shorter than 3 letters, or without a letter (it cannot be told from a figure)
bool FaraDatePersonale(const std::string& text, const std::vector<std::string>& nume);
// What may be written: the report, or, when such a name or a path got into it, one that says only that and in which field, never what it was
// (Piedica::DatePersonale). The program that has the whole screen may be called as the person is: then only its name is left out, and the reason stays
Raport DeScris(const Raport& r, const std::vector<std::string>& nume);

// The files of a run. A run never touches a measurement that is already there, except to put a new one in its place, at the end, when it is ready (AreToateCifrele) and has no
// fewer figures than that one (CeLipseste). Why it could not measure is written in two files of its own ("..._refuz"), and so is a run that does not have all its figures. `raport` is the measurement's; --only-check has its
// own two beside it ("..._check"), whatever it says
struct Fisiere {
    std::wstring json, text;            // the measurement, or the answer of --only-check
    std::wstring refuzJson, refuzText;  // it could not measure, or not all of it
    std::vector<std::wstring> vechi;    // where the peak of the last time is looked for, in this order
};
Fisiere FisierelePentru(const std::wstring& raport, bool doarVerifica);
// Tried, with a file of its own in the folder they go to: a quarter of an hour of measuring must not end with nowhere to put it. The old ones are looked at as well: a folder
// with that name, one that is marked read-only or is open in another program cannot be replaced. Nothing that is there is touched. `doarRefuzul` = only the last two files;
// `cine` = Situatie::fisier and ::ceAre
bool SePotScrie(const Fisiere& f, bool doarRefuzul = false, Situatie* cine = nullptr);
std::optional<double> VarfulDinainte(const Fisiere& f);
// Writes DeScris(r, nume), both ways, where it belongs; a measurement also takes away the refusal of the time before. `text` = the short version of what was
// written, or should have been. The exit code; 2 also when it could not take its place: somebody opened the old one after SePotScrie. What was measured is not lost then. It is put
// beside it, with the hour in its name, and the text begins with that
int Scrie(const Fisiere& f, const Raport& r, const std::vector<std::string>& nume, std::string* text = nullptr);

}  // namespace aero::app::cerinte
