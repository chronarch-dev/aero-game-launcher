// Tests - see PornireLauncher.h.
#include "PornireLauncher.h"

#include <algorithm>
#include <cstdio>

#include "Consum.h"
#include "app/Argumente.h"
#include "app/Locuri.h"
#include "app/Masurator.h"
#include "app/Setari.h"
#include "common/Fs.h"
#include "common/Json.h"
#include "update/Updater.h"

namespace aero::test {
namespace {

constexpr const wchar_t* kVariabile[] = {L"LOCALAPPDATA", L"APPDATA", L"USERPROFILE", L"TEMP", L"TMP"};

std::wstring DosarTeste() {
    wchar_t b[MAX_PATH] = {};
    const std::wstring s(b, GetModuleFileNameW(nullptr, b, MAX_PATH));
    return s.substr(0, s.find_last_of(L'\\'));
}
std::wstring Parinte(const std::wstring& c) { return c.substr(0, c.find_last_of(L'\\')); }
DWORD Atribute(const std::wstring& c) { return GetFileAttributesW(c.c_str()); }
bool EDosar(const std::wstring& c) { return Atribute(c) != INVALID_FILE_ATTRIBUTES && (Atribute(c) & FILE_ATTRIBUTE_DIRECTORY); }
bool EFisier(const std::wstring& c) { return Atribute(c) != INVALID_FILE_ATTRIBUTES && !(Atribute(c) & FILE_ATTRIBUTE_DIRECTORY); }
// below it, wherever a link leads
bool Inauntru(const std::wstring& dosar, const std::wstring& c) {
    const std::wstring a = fs::CaleReala(dosar), b = fs::CaleReala(c);
    return !dosar.empty() && !c.empty() && b.size() > a.size() && fs::Acopera(a, b) > 0;
}
std::wstring Variabila(const PornireLauncher& p, const wchar_t* nume) {
    const auto i = p.mediu.find(nume);
    return i == p.mediu.end() ? std::wstring() : i->second;
}
// where it keeps its data when none of its arguments reaches it: the launcher's own rule
app::Locuri FaraArgumente(const PornireLauncher& p) {
    return app::Calculeaza({}, p.exe, EFisier(Parinte(p.exe) + L"\\portable.flag"), Variabila(p, L"LOCALAPPDATA"));
}

// this process' variables with those of the launcher in their place, as CreateProcessW wants them: in the order of their names
std::wstring Mediu(const PornireLauncher& p) {
    const auto Nume = [](const std::wstring& s) { return s.substr(0, s.find(L'=', 1)); };  // "=D:=D:\\x" is one of Windows' own
    const auto Compara = [](const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE); };
    std::vector<std::wstring> v;
    if (wchar_t* const b = GetEnvironmentStringsW()) {
        for (const wchar_t* s = b; *s; s += wcslen(s) + 1)
            if (std::none_of(p.mediu.begin(), p.mediu.end(), [&](const auto& m) { return Compara(m.first, Nume(s)) == CSTR_EQUAL; })) v.emplace_back(s);
        FreeEnvironmentStringsW(b);
    }
    for (const auto& [nume, valoare] : p.mediu) v.push_back(nume + L"=" + valoare);
    std::sort(v.begin(), v.end(), [&](const std::wstring& a, const std::wstring& b) { return Compara(Nume(a), Nume(b)) == CSTR_LESS_THAN; });
    std::wstring r;
    for (const std::wstring& s : v) r.append(s).push_back(L'\0');
    r.push_back(L'\0');
    return r;
}

}  // namespace

PornireLauncher Pregateste(const std::wstring& dosar, const std::wstring& exe, const std::wstring& argumente) {
    PornireLauncher p{dosar, exe, argumente, {}, {}};
    std::string e;
    for (const wchar_t* v : kVariabile) {
        p.mediu[v] = dosar + L"\\user\\" + v;
        fs::CreeazaDosare(p.mediu[v], &e);
    }
    fs::ScrieFisier(Parinte(exe) + L"\\portable.flag", "", 0, &e);
    const app::Locuri l = FaraArgumente(p);
    app::Setari s;
    s.updateuri = app::ModUpdate::Oprit;
    fs::CreeazaDosare(l.date, &e);
    app::Salveaza(l.setari, s, &e);
    return p;  // whatever could not be made, CeLipseste says
}

std::string CeLipseste(const PornireLauncher& p) {
    if (!Inauntru(DosarTeste(), p.dosar)) return "the test's folder is not next to AeroTests.exe";
    if (!Inauntru(p.dosar, Parinte(p.exe))) return "the launcher is not in the test's folder";
    if (!EFisier(Parinte(p.exe) + L"\\portable.flag")) return "portable.flag is not next to the launcher";
    for (const wchar_t* v : kVariabile)
        if (const std::wstring d = Variabila(p, v); !EDosar(d) || !Inauntru(p.dosar, d)) return json::Utf8(v) + " does not lead into the test's folder";
    const app::Locuri l = FaraArgumente(p);
    if (!l.portabil || !Inauntru(p.dosar, l.date)) return "its data would not be in the test's folder";
    // the address of the updates is asked only while its settings let it look for them (launcher/Aplicatie, PornesteVerificarea)
    app::Setari s;
    if (!EFisier(l.setari) || app::Incarca(l.setari, s) != app::StareSetari::Citite || s.updateuri != app::ModUpdate::Oprit) return "the updates are not off: it would go on the internet";
    return {};
}

LauncherPornit::LauncherPornit(const PornireLauncher& p) : deCeNu_(CeLipseste(p)) {
    if (!deCeNu_.empty()) return;
    // it is tied to this object before its first instruction; if it cannot be, it does not run at all
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &li, sizeof li)) {
        deCeNu_ = "no job object (error " + std::to_string(GetLastError()) + ")";
        return;
    }
    std::wstring linie = update::Argument(p.exe) + (p.argumente.empty() ? L"" : L" ") + p.argumente, mediu = Mediu(p), birou = p.birou;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    if (!birou.empty()) si.lpDesktop = birou.data();
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(p.exe.c_str(), linie.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, mediu.data(), Parinte(p.exe).c_str(), &si,
                        &pi)) {
        deCeNu_ = "CreateProcessW (error " + std::to_string(GetLastError()) + ")";
        return;
    }
    if (AssignProcessToJobObject(job_, pi.hProcess) && ResumeThread(pi.hThread) != static_cast<DWORD>(-1)) {
        proces_ = pi.hProcess;
        pid_ = pi.dwProcessId;
    } else {
        deCeNu_ = "it could not be tied to the test (error " + std::to_string(GetLastError()) + ")";
        TerminateProcess(pi.hProcess, 9);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(pi.hThread);
}

LauncherPornit::~LauncherPornit() {
    if (job_) {
        TerminateJobObject(job_, 9);
        CloseHandle(job_);
    }
    if (proces_) {
        WaitForSingleObject(proces_, 5000);
        CloseHandle(proces_);
    }
}

HANDLE PornesteConsum(const Consum& c, const std::wstring& caNume) {
    std::wstring exe = DosarTeste() + L"\\AeroTests.exe";
    if (!EFisier(exe)) {  // asked by a copy of this program under another name, in a folder of its own: another one like it
        exe.resize(32768);
        exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
    }
    if (!caNume.empty()) {
        const std::wstring eu = exe, dosar = DosarTeste() + L"\\teste_nume";
        exe = dosar + L"\\" + caNume;
        CreateDirectoryW(dosar.c_str(), nullptr);
        if (caNume.find_first_of(L"\\/:") != std::wstring::npos || !CopyFileW(eu.c_str(), exe.c_str(), FALSE)) return nullptr;
    }
    std::wstring linie = update::Argument(exe) + L" --consume " + LinieConsum(c);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), linie.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return nullptr;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

struct ConsumMasurat::Ascuns {
    app::Masurator m;
};
ConsumMasurat::ConsumMasurat(const Consum& c, bool faraJob)
    : a_(new Ascuns{app::Masurator({DosarTeste() + L"\\AeroTests.exe", L"--consume " + LinieConsum(c), faraJob})}) {}
ConsumMasurat::~ConsumMasurat() = default;
ConsumMasurat::operator bool() const { return static_cast<bool>(a_->m); }
const std::string& ConsumMasurat::Pasi() const { return a_->m.Pasi(); }
bool ConsumMasurat::CopiiNumarati() const { return a_->m.CopiiNumarati(); }
std::optional<bool> ConsumMasurat::ACreatCopii() const { return a_->m.ACreatCopii(); }
std::optional<app::cifre::Citire> ConsumMasurat::Citeste() const { return a_->m.Citeste(); }
std::vector<app::cifre::Citire> ConsumMasurat::Urmareste(DWORD ms) const { return a_->m.Urmareste(ms); }
std::optional<std::uint64_t> ConsumMasurat::Varf() const { return a_->m.Varf(); }
int ConsumMasurat::Cod(DWORD ms) const {
    DWORD cod = 0;
    return a_->m && WaitForSingleObject(a_->m.Proces(), ms) == WAIT_OBJECT_0 && GetExitCodeProcess(a_->m.Proces(), &cod) ? static_cast<int>(cod) : -1;
}

RaspunsUnealta IncearcaUnealta(const ProbaUnealta& p) {
    RaspunsUnealta r;
    const std::wstring toate = DosarTeste() + L"\\teste_unealta";
    r.dosar = toate + L"\\" + p.nume;
    app::Locuri loc;
    loc.portabil = true;
    loc.dosarExe = r.dosar;
    loc.exe = r.dosar + L"\\AeroGame.exe";
    loc.date = r.dosar + L"\\data";
    loc.setari = loc.date + L"\\settings.json";
    loc.biblioteca = loc.date + L"\\library.json";
    std::string e;
    // the exe is always this program: whatever was there is deleted first, and a copy that was not made is not started
    if (p.nume.empty() || p.nume.find_first_of(L"\\/:.") != std::wstring::npos || !fs::PermiteDosar(toate) || !fs::StergeArbore(r.dosar, &e) || !fs::CreeazaDosare(loc.date, &e) ||
        !CopyFileW((DosarTeste() + L"\\AeroTests.exe").c_str(), loc.exe.c_str(), TRUE) || !fs::ScrieFisier(r.dosar + L"\\portable.flag", "", 0, &e) ||
        !fs::ScrieFisier(r.dosar + L"\\false.txt", p.minciuni.data(), p.minciuni.size(), &e))
        return r;
    if (p.inainte) p.inainte(r.dosar);
    app::Argumente a;
    a.portabil = a.cerinte = true;
    a.doarVerifica = p.doarVerifica;
    a.rol = p.rol;
    a.nivel = p.nivel;
    if (!p.raport.empty()) a.raport = r.dosar + L"\\" + p.raport;
    launcher::ProbaCerinte proba = p.proba;
    proba.consolaJos = false;
    proba.peEcran = [&r](const std::string& t) { r.ecran += t; };
    r.cod = launcher::RuleazaCerinte(a, loc, os::Verifica(), p.folosit, proba);
    const auto Continut = [&](const std::wstring& cale) {
        std::vector<std::uint8_t> b;
        return fs::CitesteFisier(cale, b, 16u << 20, &e) ? std::string(b.begin(), b.end()) : std::string();
    };
    // what this run has written: the short check in its own files, a refusal or a run without all its figures in "..._refuz", else the measurement
    const auto Baza = [&](const std::wstring& alMasuratorii) {
        const std::wstring alta = alMasuratorii + (p.doarVerifica ? L"_check" : L"_refuz");
        return p.doarVerifica || (r.cod != 0 && EFisier(alta + L".json")) ? alta : alMasuratorii;
    };
    std::wstring baza = Baza(a.raport.substr(0, a.raport.find_last_of(L'.')));
    if (a.raport.empty() || !EFisier(baza + L".json")) baza = Baza(loc.date + L"\\requirements");
    r.json = Continut(baza + L".json");
    r.text = Continut(baza + L".txt");
    r.cerinteRamas = EDosar(loc.date + L"\\" + app::kDosarCerinte);
    return r;
}

int UnealtaRefuza(const std::wstring& dosarExe, const std::wstring& raport, std::string* ecran) {
    app::Locuri loc;
    loc.portabil = true;
    loc.dosarExe = dosarExe;
    loc.exe = dosarExe + L"\\AeroGame.exe";
    loc.date = dosarExe + L"\\data";
    if (EFisier(loc.exe)) return -1;
    app::Argumente a;
    a.portabil = a.cerinte = true;
    a.rol = L"minimum";
    a.nivel = L"classic";
    a.raport = raport;
    launcher::ProbaCerinte proba;
    proba.clipaMs = 10;
    proba.consolaJos = false;
    proba.pc.dormi = [](unsigned) {};
    proba.peEcran = [ecran](const std::string& t) { *ecran += t; };
    return launcher::RuleazaCerinte(a, loc, os::Verifica(), false, proba);
}

app::cifre::UnProces CitesteProces(DWORD pid) { return app::IntreabaProces(nullptr, pid); }

bool IntraInJob() {
    const HANDLE job = CreateJobObjectW(nullptr, nullptr);  // never closed: it lives as long as this process
    return job && AssignProcessToJobObject(job, GetCurrentProcess());
}

const std::vector<std::string> kPorniri = {"CreateProcess", "ShellExecute", "WinExec", "_wsystem", "std::system", "_spawn", "_wspawn", "_popen", "_wpopen",
                                           "PornesteDinNou", "PornesteUpdater", "ReiaUpdateNeterminat", "PornesteProgram", "Masurator", "RuleazaCerinte"};

std::vector<std::string> AltePorniri(const std::wstring& dosarTeste) {
    std::vector<std::string> r;
    WIN32_FIND_DATAW f{};
    const HANDLE h = FindFirstFileW((dosarTeste + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return {"the test files were not found"};
    do {
        const std::wstring n = f.cFileName;
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == L"PornireLauncher.cpp") continue;
        std::vector<std::uint8_t> b;
        std::string e;
        if (!fs::CitesteFisier(dosarTeste + L"\\" + n, b, 16u << 20, &e)) r.push_back(json::Utf8(n) + ": " + e);
        const std::string text(b.begin(), b.end());
        for (const std::string& ce : kPorniri) {
            // by name, not by its place in the list: one more in the list must not let another one through
            if (n == L"test_reparatii.cpp" && (ce == "PornesteDinNou" || ce == "PornesteUpdater" || ce == "ReiaUpdateNeterminat" || ce == "PornesteProgram")) continue;
            if (text.find(ce) != std::string::npos) r.push_back(json::Utf8(n) + ": " + ce);
        }
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return r;
}

}  // namespace aero::test
