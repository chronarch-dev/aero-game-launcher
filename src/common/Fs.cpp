// Aero Game Launcher - the file layer. See Fs.h.
#include "Fs.h"

#include <windows.h>

#include <atomic>

namespace aero::fs {
namespace {

SRWLOCK g_lacat = SRWLOCK_INIT;
std::vector<std::wstring> g_dosare;   // full paths, each ending with '\'
std::vector<std::wstring> g_fisiere;  // full paths
Contoare g_contoare;
std::atomic<unsigned> g_nrTemporar{0};
thread_local unsigned t_intrebari = 0;  // CaleReala, Raspunde

class Exclusiv {
public:
    Exclusiv() { AcquireSRWLockExclusive(&g_lacat); }
    ~Exclusiv() { ReleaseSRWLockExclusive(&g_lacat); }
    Exclusiv(const Exclusiv&) = delete;
    Exclusiv& operator=(const Exclusiv&) = delete;
};

bool Egal(const std::wstring& a, std::size_t n, const std::wstring& b) {
    // case-insensitive, like the file system (ordinal: no locale rules)
    return a.size() >= n && b.size() >= n &&
           CompareStringOrdinal(a.c_str(), static_cast<int>(n), b.c_str(), static_cast<int>(n), TRUE) == CSTR_EQUAL;
}

bool Esec(std::string* eroare, const std::string& m) {
    if (eroare) *eroare = m;
    return false;
}

std::string Cod(const char* ce) { return std::string(ce) + " (error " + std::to_string(GetLastError()) + ")"; }

std::atomic<unsigned> g_rabdare{1000};

// Done again while somebody else holds the file: an antivirus looks at one that was just written, a backup program copies it. Never for longer than the patience
// (Fs.h). false = the last try's error is in GetLastError
template <class F>
bool Rabda(F&& incearca) {
    for (const ULONGLONG dinainte = GetTickCount64(); !incearca(); Sleep(50)) {
        const DWORD e = GetLastError();
        const bool tinut = e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED;
        if (!tinut || GetTickCount64() - dinainte >= g_rabdare) {
            SetLastError(e);
            return false;
        }
    }
    return true;
}

// Windows 7: a file or a folder that was deleted is there until whoever looks at it lets go, and until then neither its folder can go nor another one take its name
void AsteaptaSaPlece(const std::wstring& c) {
    Rabda([&c] { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_ACCESS_DENIED; });
}

void Refuzat(const std::wstring& cale) {
    Exclusiv l;
    ++g_contoare.refuzate;
    g_contoare.ultimaRefuzata = cale;
}

void Scris() {
    Exclusiv l;
    ++g_contoare.scrieri;
}

bool EsteReparse(const std::wstring& cale) {
    const DWORD a = GetFileAttributesW(cale.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

std::wstring Parinte(const std::wstring& cale) {
    const std::size_t i = cale.find_last_of(L'\\');
    return i == std::wstring::npos ? std::wstring() : cale.substr(0, i);
}

static_assert(kMaxCale == MAX_PATH - 1 && kMaxDosar == MAX_PATH - 13);

enum class Fel { Buna, PreaLunga, Invalida };

// CaleCompleta, and why there is none
std::wstring Completa(const std::wstring& cale, Fel& fel) {
    fel = Fel::Invalida;
    if (cale.empty() || cale.find(L'\0') != std::wstring::npos) return {};
    // device and "verbatim" paths skip the normal rules: never used for a file (app/Discuri.cpp only asks a volume which bus it is on)
    if (cale.rfind(L"\\\\?\\", 0) == 0 || cale.rfind(L"\\\\.\\", 0) == 0 || cale.rfind(L"\\??\\", 0) == 0) return {};
    // MAX_PATH and more: Windows refuses it without the "\\?\" form, and what is written with that form Explorer may not open or delete
    fel = Fel::PreaLunga;
    if (cale.size() > kMaxCale) return {};
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetFullPathNameW(cale.c_str(), MAX_PATH, buf, nullptr);
    if (n > kMaxCale) return {};
    fel = n == 0 ? Fel::Invalida : Fel::Buna;
    std::wstring r(buf, n);
    // the trailing separator of a folder is not part of its name
    while (r.size() > 3 && r.back() == L'\\') r.pop_back();
    return r;
}

// The full path if it may be written, else "" and why in `eroare`: too long (only said), or not allowed (refused, counted)
std::wstring Permisa(const std::wstring& cale, std::string* eroare, bool faraLegatura = false) {
    Fel fel = Fel::Invalida;
    std::wstring c = Completa(cale, fel);
    if (fel == Fel::PreaLunga) {
        Esec(eroare, "path too long");
        return {};
    }
    if (c.empty() || !EsteInauntru(c) || (faraLegatura && EsteReparse(c))) {
        Refuzat(cale);
        Esec(eroare, faraLegatura ? "refused: outside the allowed folders, or a link" : "refused: outside the allowed folders");
        return {};
    }
    return c;
}

// The folders above an allowed one, when they are missing: they are made on the way to it, and nothing else may be written in them. On a new Windows account there may be no
// %LOCALAPPDATA%\Programs yet, and the installer is allowed only in its own folder there
bool CreeazaDrumul(const std::wstring& dosar, std::string* eroare) {
    bool deasupra = false;
    AcquireSRWLockShared(&g_lacat);
    for (const std::wstring& d : g_dosare) deasupra = deasupra || Acopera(dosar, d) > 0;
    ReleaseSRWLockShared(&g_lacat);
    if (!deasupra) {
        Refuzat(dosar);
        return Esec(eroare, "refused: outside the allowed folders");
    }
    const std::wstring p = Parinte(dosar);
    if (!p.empty() && p.size() < dosar.size() && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES && !CreeazaDrumul(p, eroare)) return false;
    if (!CreateDirectoryW(dosar.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return Esec(eroare, Cod("cannot create the folder"));
    Scris();
    return true;
}

}  // namespace

void Rabdare(unsigned ms) { g_rabdare = ms; }

bool CuRabdare(const std::wstring& cale, const std::function<bool()>& incearca) {
    if (incearca()) return true;
    const DWORD e = GetLastError();
    const bool tinut = e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION;  // "access denied" here is somebody else's folder: waiting opens nothing
    if (tinut && EsteInauntru(cale) && Rabda(incearca)) return true;
    if (!tinut || GetLastError() == ERROR_SUCCESS) SetLastError(e);
    return false;
}

std::wstring CaleCompleta(const std::wstring& cale) {
    Fel fel = Fel::Invalida;
    return Completa(cale, fel);
}

FaraFerestre::FaraFerestre() : pus_(SetThreadErrorMode(SEM_FAILCRITICALERRORS, &vechi_) != FALSE) {}
FaraFerestre::~FaraFerestre() {
    if (pus_) SetThreadErrorMode(vechi_, nullptr);
}

unsigned IntrebariReale() { return t_intrebari; }

bool Raspunde(const std::wstring& loc) {
    ++t_intrebari;
    const FaraFerestre f;
    // "access denied" is an answer too: somebody may be let into one folder of a share and not into the share itself
    return GetFileAttributesW(loc.c_str()) != INVALID_FILE_ATTRIBUTES || GetLastError() == ERROR_ACCESS_DENIED;
}

std::wstring CaleReala(const std::wstring& dosar) {
    ++t_intrebari;
    const FaraFerestre f;
    const std::wstring intreaga = CaleCompleta(dosar);
    std::wstring aici = intreaga, rest;
    while (!aici.empty()) {
        const HANDLE h = CreateFileW(aici.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            std::wstring r(32768, L'\0');
            DWORD n = 0;
            // the volume's own name first (one volume may have two letters, or none); a network folder only has the second form
            for (const DWORD fel : {DWORD{VOLUME_NAME_GUID}, DWORD{VOLUME_NAME_DOS}, DWORD{VOLUME_NAME_NT}}) {
                n = GetFinalPathNameByHandleW(h, r.data(), static_cast<DWORD>(r.size()), FILE_NAME_NORMALIZED | fel);
                if (n > 0 && n < r.size()) break;
                n = 0;
            }
            CloseHandle(h);
            if (n == 0) break;
            r.resize(n);
            while (!r.empty() && r.back() == L'\\') r.pop_back();
            return r + rest;
        }
        // the server or the share does not answer: neither would the folders above this one, each after its own wait
        if (const DWORD e = GetLastError(); e == ERROR_BAD_NETPATH || e == ERROR_BAD_NET_NAME || e == ERROR_NETNAME_DELETED ||
                                            e == ERROR_NETWORK_UNREACHABLE || e == ERROR_HOST_UNREACHABLE)
            break;
        const std::size_t p = aici.find_last_of(L'\\');
        if (p == std::wstring::npos || p + 1 == aici.size()) break;  // a drive that is not there
        rest = aici.substr(p) + rest;
        aici = aici.substr(0, p);
        if (aici.size() == 2 && aici[1] == L':') aici += L'\\';  // "D:" would be that drive's current folder
    }
    return intreaga.empty() ? dosar : intreaga;
}

std::size_t Acopera(std::wstring_view dosar, std::wstring_view cale) {
    std::size_t n = dosar.size();
    while (n > 0 && dosar[n - 1] == L'\\') --n;  // "C:\" as "C:"
    if (n == 0 || cale.size() < n || (cale.size() > n && cale[n] != L'\\')) return 0;
    return CompareStringOrdinal(dosar.data(), static_cast<int>(n), cale.data(), static_cast<int>(n), TRUE) == CSTR_EQUAL ? n : 0;
}

bool PermiteDosar(const std::wstring& dosar) {
    std::wstring d = CaleCompleta(dosar);
    if (d.empty()) return false;
    if (d.back() != L'\\') d += L'\\';
    Exclusiv l;
    g_dosare.push_back(std::move(d));
    return true;
}

bool PermiteFisier(const std::wstring& fisier) {
    std::wstring f = CaleCompleta(fisier);
    if (f.empty()) return false;
    Exclusiv l;
    g_fisiere.push_back(std::move(f));
    return true;
}

void Reseteaza() {
    Exclusiv l;
    g_dosare.clear();
    g_fisiere.clear();
    g_contoare = Contoare{};
}

bool EsteInauntru(const std::wstring& cale) {
    const std::wstring c = CaleCompleta(cale);
    if (c.empty()) return false;
    std::vector<std::wstring> dosare, fisiere;
    {
        AcquireSRWLockShared(&g_lacat);
        dosare = g_dosare;
        fisiere = g_fisiere;
        ReleaseSRWLockShared(&g_lacat);
    }
    for (const std::wstring& f : fisiere)
        if (f.size() == c.size() && Egal(f, f.size(), c)) return !EsteReparse(c);
    for (const std::wstring& d : dosare) {
        // the allowed folder itself (to create it on the first start); it may be a junction: the user chose where it lives
        if (c.size() + 1 == d.size() && Egal(d, c.size(), c)) return true;
        if (c.size() <= d.size() || !Egal(d, d.size(), c)) continue;
        // every folder below the allowed one, and the target itself: no junction, no symbolic link
        for (std::size_t i = d.size(); i <= c.size(); ++i) {
            if (i == c.size() || c[i] == L'\\') {
                if (EsteReparse(c.substr(0, i))) return false;
            }
        }
        return true;
    }
    return false;
}

Contoare Stare() {
    AcquireSRWLockShared(&g_lacat);
    Contoare c = g_contoare;
    ReleaseSRWLockShared(&g_lacat);
    return c;
}

bool CreeazaDosare(const std::wstring& dosar, std::string* eroare) {
    const std::wstring d = Permisa(dosar, eroare);
    if (d.empty()) return false;
    const DWORD a = GetFileAttributesW(d.c_str());
    if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) ? true : Esec(eroare, "a file has the folder's name (error 183)");  // the codes: i18n::DeCe says them in the person's language
    if (d.size() > kMaxDosar) return Esec(eroare, "path too long");  // before its parents: nothing is left behind
    const std::wstring p = Parinte(d);
    if (!p.empty() && p.size() < d.size() && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
        if (!(EsteInauntru(p) ? CreeazaDosare(p, eroare) : CreeazaDrumul(p, eroare))) return false;
    }
    if (!CreateDirectoryW(d.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return Esec(eroare, Cod("cannot create the folder"));
    Scris();
    return true;
}

FisierNou::~FisierNou() {
    if (h_) {
        CloseHandle(static_cast<HANDLE>(h_));
        DeleteFileW(temporar_.c_str());
    }
}

bool FisierNou::Deschide(const std::wstring& cale, std::string* eroare) {
    if (h_) return Esec(eroare, "already open");
    tinta_ = Permisa(cale, eroare);
    if (tinta_.empty()) return false;
    // the longest suffix, not this one's: whether a path fits must not depend on the process id
    if (tinta_.size() + kMaxSufix > kMaxCale) return Esec(eroare, "path too long");
    temporar_ = tinta_ + L".aero-tmp" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++g_nrTemporar);
    const HANDLE h = CreateFileW(temporar_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return Esec(eroare, Cod("cannot create the file"));
    h_ = h;
    return true;
}

bool FisierNou::Scrie(const void* date, std::size_t n, std::string* eroare) {
    if (!h_) return Esec(eroare, "not open");
    const auto* p = static_cast<const std::uint8_t*>(date);
    while (n > 0) {
        const DWORD bucata = n > (1u << 30) ? (1u << 30) : static_cast<DWORD>(n);
        DWORD scris = 0;
        if (!WriteFile(static_cast<HANDLE>(h_), p, bucata, &scris, nullptr) || scris != bucata) return Esec(eroare, Cod("cannot write"));
        p += bucata;
        n -= bucata;
    }
    return true;
}

bool FisierNou::Termina(std::string* eroare) {
    if (!h_) return Esec(eroare, "not open");
    const HANDLE h = static_cast<HANDLE>(h_);
    const bool flush = FlushFileBuffers(h) != 0;
    const std::string deCe = flush ? std::string() : Cod("cannot flush");  // now: the two calls below leave codes of their own
    CloseHandle(h);
    h_ = nullptr;
    if (!flush) {
        DeleteFileW(temporar_.c_str());
        return Esec(eroare, deCe);
    }
    const auto Pune = [this] { return MoveFileExW(temporar_.c_str(), tinta_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0; };
    const DWORD acolo = GetFileAttributesW(tinta_.c_str());  // a folder with that name, or a file marked read-only: waiting changes nothing
    if (!(acolo != INVALID_FILE_ATTRIBUTES && (acolo & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY)) ? Pune() : Rabda(Pune))) {
        // "access denied" is also what Windows says when somebody holds the file that is replaced: asked for itself, it says which of the two it is
        if (GetLastError() == ERROR_ACCESS_DENIED) {
            const HANDLE t = CreateFileW(tinta_.c_str(), DELETE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (t != INVALID_HANDLE_VALUE) CloseHandle(t);
            SetLastError(t == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION ? ERROR_SHARING_VIOLATION : ERROR_ACCESS_DENIED);
        }
        const std::string m = Cod("cannot put the file in place");
        DeleteFileW(temporar_.c_str());
        return Esec(eroare, m);
    }
    Scris();
    return true;
}

bool ScrieFisier(const std::wstring& cale, const void* date, std::size_t n, std::string* eroare) {
    FisierNou f;
    return f.Deschide(cale, eroare) && f.Scrie(date, n, eroare) && f.Termina(eroare);
}

bool StergeFisier(const std::wstring& cale, std::string* eroare) {
    const std::wstring c = Permisa(cale, eroare);
    if (c.empty()) return false;
    const auto Pleaca = [&c] {
        if (DeleteFileW(c.c_str())) return true;
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    };
    if (GetFileAttributesW(c.c_str()) == INVALID_FILE_ATTRIBUTES && Pleaca()) return true;  // there was none
    if (!Pleaca()) {
        const DWORD e = GetLastError();
        const DWORD a = e == ERROR_ACCESS_DENIED ? GetFileAttributesW(c.c_str()) : 0;
        const bool dosar = a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
        // read-only (a backup program, a copy from a CD): as in StergeArbore, the mark does not keep a file that has to go
        if (!dosar && a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY)) SetFileAttributesW(c.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
        if (dosar || !Rabda(Pleaca)) return Esec(eroare, "cannot delete (error " + std::to_string(dosar ? e : GetLastError()) + ")");
    }
    AsteaptaSaPlece(c);
    Scris();
    return true;
}

void StergeTemporare(const std::wstring& dosar) {
    const std::wstring d = CaleCompleta(dosar), semn = L".aero-tmp";
    if (d.empty()) return;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileExW((d + L"\\*" + semn + L"*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        // exactly <name>.aero-tmp<number>-<number>: another file with these letters in its name is somebody's
        const std::wstring n = f.cFileName;
        const std::size_t p = n.rfind(semn);
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || p == std::wstring::npos || p == 0) continue;
        const std::wstring nr = n.substr(p + semn.size());
        const std::size_t m = nr.find(L'-');
        if (m == std::wstring::npos || m == 0 || m + 1 == nr.size() || nr.find(L'-', m + 1) != std::wstring::npos ||
            nr.find_first_not_of(L"0123456789-") != std::wstring::npos)
            continue;
        std::string e;
        StergeFisier(d + L"\\" + n, &e);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

bool Muta(const std::wstring& din, const std::wstring& la, std::string* eroare) {
    const std::wstring a = Permisa(din, eroare), b = a.empty() ? std::wstring() : Permisa(la, eroare);
    if (b.empty()) return false;
    const DWORD at = GetFileAttributesW(a.c_str());
    if (at == INVALID_FILE_ATTRIBUTES || (at & FILE_ATTRIBUTE_DIRECTORY)) return Esec(eroare, "nothing to move (not a file)");
    const std::wstring p = Parinte(b);
    if (!p.empty() && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES && !CreeazaDosare(p, eroare)) return false;
    if (!Rabda([&] { return MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH) != 0; })) return Esec(eroare, Cod("cannot move the file"));
    Scris();
    return true;
}

bool MutaDosar(const std::wstring& din, const std::wstring& la, std::string* eroare) {
    const std::wstring a = Permisa(din, eroare, true), b = a.empty() ? std::wstring() : Permisa(la, eroare, true);
    if (b.empty()) return false;
    const DWORD at = GetFileAttributesW(a.c_str());
    if (at == INVALID_FILE_ATTRIBUTES || !(at & FILE_ATTRIBUTE_DIRECTORY)) return Esec(eroare, "nothing to move (not a folder)");
    if (b.size() > kMaxDosar) return Esec(eroare, "path too long");
    if (GetFileAttributesW(b.c_str()) != INVALID_FILE_ATTRIBUTES) return Esec(eroare, "the target folder exists");
    const std::wstring p = Parinte(b);
    if (!p.empty() && GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES && !CreeazaDosare(p, eroare)) return false;
    if (!Rabda([&] { return MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_WRITE_THROUGH) != 0; })) return Esec(eroare, Cod("cannot move the folder"));
    Scris();
    return true;
}

bool EFolosit(const std::wstring& fisier) {
    const std::wstring f = CaleCompleta(fisier);
    if (f.empty() || !EsteInauntru(f)) return false;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (Rabda([&] {
            h = CreateFileW(f.c_str(), DELETE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            return h != INVALID_HANDLE_VALUE;
        })) {
        CloseHandle(h);
        return false;
    }
    const DWORD e = GetLastError();
    return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND;
}

namespace {

// A folder that has just been emptied. On Windows 7 a file deleted while an antivirus still looks at it is there until it lets go: "not empty" for a moment
bool ScoateDosar(const std::wstring& d) {
    return Rabda([&d] {
        if (RemoveDirectoryW(d.c_str())) return true;
        if (GetLastError() == ERROR_DIR_NOT_EMPTY) SetLastError(ERROR_SHARING_VIOLATION);
        return false;
    });
}

// below a folder already checked: links are removed as links, real folders are emptied first
bool StergeInterior(const std::wstring& d, std::string* eroare) {
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_NO_MORE_FILES ? true : Esec(eroare, "cannot list the folder (error " + std::to_string(e) + ")");
    }
    bool ok = true;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        const std::wstring p = d + L"\\" + n;
        const bool dosar = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), f.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
        bool sters = false, spus = false;
        std::string dinauntru;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) sters = dosar ? RemoveDirectoryW(p.c_str()) != 0 : DeleteFileW(p.c_str()) != 0;
        else if (dosar) {
            spus = !StergeInterior(p, &dinauntru);  // what stopped it in there is the reason, not the code its search has ended with
            sters = !spus && ScoateDosar(p);
        } else sters = Rabda([&p] { return DeleteFileW(p.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND; });  // it may go by itself while it is waited for
        if (sters) Scris();
        else if (ok) ok = Esec(eroare, spus ? dinauntru : Cod("cannot delete"));
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return ok;
}

}  // namespace

bool StergeArbore(const std::wstring& dosar, std::string* eroare) {
    const std::wstring d = Permisa(dosar, eroare, true);
    if (d.empty()) return false;
    const DWORD a = GetFileAttributesW(d.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return true;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return Esec(eroare, "not a folder");
    if (!StergeInterior(d, eroare)) return false;
    if (!ScoateDosar(d)) return Esec(eroare, Cod("cannot delete the folder"));
    AsteaptaSaPlece(d);
    Scris();
    return true;
}

bool StergeDosarGol(const std::wstring& dosar) {
    const std::wstring d = Permisa(dosar, nullptr, true);
    if (d.empty()) return false;
    if (!Rabda([&d] { return RemoveDirectoryW(d.c_str()) != 0; })) return false;  // not empty (or missing): it stays, without waiting
    AsteaptaSaPlece(d);
    Scris();
    return true;
}

bool CitesteFisier(const std::wstring& cale, std::vector<std::uint8_t>& out, std::size_t maxim, std::string* eroare) {
    out.clear();
    HANDLE h = INVALID_HANDLE_VALUE;
    // one of ours that somebody holds is waited for; one of a game's is passed by: the search opens thousands of them
    if (!CuRabdare(cale, [&] {
            h = CreateFileW(cale.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            return h != INVALID_HANDLE_VALUE;
        }))
        return Esec(eroare, Cod("cannot open the file"));
    LARGE_INTEGER m{};
    bool ok = GetFileSizeEx(h, &m) != 0 && m.QuadPart >= 0;
    if (ok && static_cast<std::uint64_t>(m.QuadPart) > maxim) {
        CloseHandle(h);
        return Esec(eroare, "file too large (error 223)");
    }
    if (ok) {
        out.resize(static_cast<std::size_t>(m.QuadPart));
        std::size_t poz = 0;
        while (ok && poz < out.size()) {
            const std::size_t rest = out.size() - poz;
            const DWORD bucata = rest > (1u << 30) ? (1u << 30) : static_cast<DWORD>(rest);
            DWORD citit = 0;
            ok = ReadFile(h, out.data() + poz, bucata, &citit, nullptr) != 0;
            if (ok && citit != bucata) {  // it has become shorter meanwhile
                SetLastError(ERROR_HANDLE_EOF);
                ok = false;
            }
            poz += citit;
        }
    }
    const std::string deCe = ok ? std::string() : Cod("cannot read the file");
    CloseHandle(h);
    if (!ok) {
        out.clear();
        return Esec(eroare, deCe);
    }
    return true;
}

}  // namespace aero::fs
