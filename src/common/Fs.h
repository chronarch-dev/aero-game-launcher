// Aero Game Launcher - every file the launcher writes goes through here.
// At start the program says where it may write: "data" in its own folder in portable mode (or %LOCALAPPDATA%\AeroGameLauncher when
// installed), plus the files the selftest was told to write (--report, --shots, --summary, --history, --result). Anything else
// is refused and counted, and so is any path that passes through a junction or a symbolic link below an allowed folder.
// Writes are atomic: a temporary file next to the target, flushed, then renamed over it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aero::fs {

// The longest paths Windows takes without the "\\?\" form (never used here), in characters: a file (MAX_PATH less the final NUL) and a new
// folder (CreateDirectoryW keeps 12 more for a short file name in it). Everything below answers a longer one with "path too long": nothing
// is written, and it is not counted as refused, because nobody tried to write outside the allowed places.
constexpr std::size_t kMaxCale = 259, kMaxDosar = 247;
// The most FisierNou adds to a name while it writes the file: ".aero-tmp" + a process id + "-" + a number
constexpr std::size_t kMaxSufix = 9 + 10 + 1 + 10;

// Where the launcher may write. false = the path is not usable (CaleCompleta gives nothing): the place is not allowed, and every write
// there will fail, so the caller must say so.
bool PermiteDosar(const std::wstring& dosar);    // everything inside this folder (absolute)
bool PermiteFisier(const std::wstring& fisier);  // exactly this file (absolute)
void Reseteaza();                                // forget the allowed places and the counters (tests)
// How long a file that another program holds is waited for, ms, before it is moved, replaced, deleted, or (one inside an allowed folder) read: an antivirus lets go in a moment.
// 1000 when nobody says it; the updater and the installer, which have no window that would wait, are more patient
void Rabdare(unsigned ms);
// The same patience for a file that is opened elsewhere (the package of an update): `incearca` leaves Windows' error in GetLastError, and is called again only
// while another program holds the file, and only for one inside an allowed folder
bool CuRabdare(const std::wstring& cale, const std::function<bool()>& incearca);

// The full, normalized path (GetFullPathNameW: "." and ".." resolved). Empty if the path is not usable
// (empty, too long, a device path like \\.\ or \\?\, a NUL inside).
std::wstring CaleCompleta(const std::wstring& cale);
// The folder itself, whatever the way to it: junctions, SUBST letters and short names followed to their end. Only for comparing (the name of a
// lock): never opened as a file. The part that does not exist yet stays as it is written, so the answer is the same before the folder is made
// and after. What Windows cannot say comes back as CaleCompleta. It opens the folder, so it waits for a disk that sleeps: never on the window's
// thread once the window is there.
std::wstring CaleReala(const std::wstring& dosar);
// Is it there (a drive, a server's share, a file on one of them)? It waits as CaleReala does.
bool Raspunde(const std::wstring& loc);
// how many times this thread has asked these two (lib.wiring: the window's thread does not)
unsigned IntrebariReale();

// While it lives, this thread gets an error code instead of a window about a drive with no disk in it (Windows 7 and newer)
class FaraFerestre {
public:
    FaraFerestre();
    ~FaraFerestre();
    FaraFerestre(const FaraFerestre&) = delete;
    FaraFerestre& operator=(const FaraFerestre&) = delete;

private:
    unsigned long vechi_ = 0;
    bool pus_ = false;
};
// How much of `cale` the folder covers: its length when it is the folder itself or above it, else 0. Only the letters are compared: for two ways
// to the same folder, give it CaleReala of both.
std::size_t Acopera(std::wstring_view dosar, std::wstring_view cale);

// true if `cale` is inside an allowed folder or is an allowed file, and no folder below the allowed one (nor the file itself,
// if it exists) is a reparse point (junction, symbolic link, mount point)
bool EsteInauntru(const std::wstring& cale);

struct Contoare {
    std::uint64_t scrieri = 0;   // successful writes, renames, folder creations and deletions
    std::uint64_t refuzate = 0;  // refused because outside (or through a reparse point)
    std::wstring ultimaRefuzata;
};
Contoare Stare();

bool ScrieFisier(const std::wstring& cale, const void* date, std::size_t n, std::string* eroare);
bool CreeazaDosare(const std::wstring& dosar, std::string* eroare);  // with its parents, those above the allowed folder too: only on the way to it, and nothing else in them
bool StergeFisier(const std::wstring& cale, std::string* eroare);    // a file that does not exist counts as deleted
// Moves (renames) a file; both ends must be allowed, the target must not exist (its folder is created). Across volumes it is
// copied and then deleted. The updates' transaction is made of these.
bool Muta(const std::wstring& din, const std::wstring& la, std::string* eroare);
// Renames a folder with everything in it, on the same volume. Both ends must be allowed; a link is refused, and so is a target that
// exists (Windows would refuse it too, but only after some of the checks). A file open in it makes it fail with nothing moved.
bool MutaDosar(const std::wstring& din, const std::wstring& la, std::string* eroare);
// Another program holds the file, for longer than the patience above, so it could not be moved or deleted now. Only asks: the file is not changed. false = free, or missing.
bool EFolosit(const std::wstring& fisier);
// Deletes a folder and everything below it. It never goes through a junction or a symbolic link: those are removed as links,
// what they point to is not touched. The folder itself must be allowed and must not be a link. A missing folder counts as deleted.
bool StergeArbore(const std::wstring& dosar, std::string* eroare);
// Deletes a folder only if it is empty (the uninstaller: a file the person put next to the program keeps its folder). true = gone.
bool StergeDosarGol(const std::wstring& dosar);
// The temporary files (FisierNou's) that a killed program or a power cut left in this folder, not below it. One that is being written now is held
// by its writer and stays.
void StergeTemporare(const std::wstring& dosar);
// Reading is not restricted (the library reads game folders), only bounded in size.
bool CitesteFisier(const std::wstring& cale, std::vector<std::uint8_t>& out, std::size_t maxim, std::string* eroare);

// A large file written in pieces (an update being extracted): a temporary file until Termina() renames it into place.
// Destroyed without Termina(): the temporary file is deleted.
class FisierNou {
public:
    FisierNou() = default;
    ~FisierNou();
    FisierNou(const FisierNou&) = delete;
    FisierNou& operator=(const FisierNou&) = delete;
    bool Deschide(const std::wstring& cale, std::string* eroare);
    bool Scrie(const void* date, std::size_t n, std::string* eroare);
    bool Termina(std::string* eroare);

private:
    void* h_ = nullptr;  // HANDLE (nullptr = closed)
    std::wstring tinta_, temporar_;
};

}  // namespace aero::fs
