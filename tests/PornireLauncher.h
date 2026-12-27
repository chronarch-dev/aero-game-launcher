// The only place where a test starts the launcher's own exe. On the PC of the person who runs the tests, a launcher that does not know it is
// portable would write in that person's folders, walk the drives and go on the internet. So everything that keeps it inside the test's folder is looked at
// BEFORE it starts, on the disk and in what it is given: one thing missing, and it is not started. What it starts itself ends with it.
#pragma once
#include <windows.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/Cifre.h"
#include "launcher/RulareCerinte.h"

namespace aero::test {

struct PornireLauncher {
    std::wstring dosar;      // the test's folder, next to AeroTests.exe: everything below must lead into it
    std::wstring exe;        // the launcher, in a folder of its own
    std::wstring argumente;  // after the exe
    std::wstring birou;      // the name of a desktop for its windows; empty = the one of this process
    std::map<std::wstring, std::wstring> mediu;  // the variables it gets instead of this process' own
};

// For a launcher that is at `exe`: portable.flag next to it, settings with the updates off where a portable copy looks for them, and LOCALAPPDATA,
// APPDATA, USERPROFILE, TEMP and TMP in the test's folder
PornireLauncher Pregateste(const std::wstring& dosar, const std::wstring& exe, const std::wstring& argumente);
// What is missing; "" = whatever arguments reach it, it stays in the test's folder and asks nothing of the internet by itself
std::string CeLipseste(const PornireLauncher& p);

class LauncherPornit {
public:
    explicit LauncherPornit(const PornireLauncher& p);  // CeLipseste first
    ~LauncherPornit();                                  // it ends, and so does everything it has started
    LauncherPornit(const LauncherPornit&) = delete;
    LauncherPornit& operator=(const LauncherPornit&) = delete;
    explicit operator bool() const { return proces_ != nullptr; }
    HANDLE Proces() const { return proces_; }
    DWORD Pid() const { return pid_; }
    const std::string& DeCeNu() const { return deCeNu_; }  // why it was not started

private:
    HANDLE proces_ = nullptr, job_ = nullptr;
    DWORD pid_ = 0;
    std::string deCeNu_;
};

// This program itself, with --consume (Consum.h) and nothing else: another one like the canary that asks for it. nullptr = it did not start; the caller closes it.
// `caNume`: a copy of it under that name, in a folder of its own next to it: a program that only has the name of another
struct Consum;
HANDLE PornesteConsum(const Consum& c, const std::wstring& caNume = {});

// The canary, measured by the class that measures the launcher (src/app, the requirements tool). It takes any command line, so a test that used it by
// itself could start the launcher past this door: here it starts only this program, only with --consume
class ConsumMasurat {
public:
    explicit ConsumMasurat(const Consum& c, bool faraJob = false);
    ~ConsumMasurat();
    ConsumMasurat(const ConsumMasurat&) = delete;
    ConsumMasurat& operator=(const ConsumMasurat&) = delete;
    explicit operator bool() const;
    const std::string& Pasi() const;
    bool CopiiNumarati() const;
    std::optional<bool> ACreatCopii() const;
    std::optional<app::cifre::Citire> Citeste() const;
    std::vector<app::cifre::Citire> Urmareste(DWORD ms) const;
    std::optional<std::uint64_t> Varf() const;
    int Cod(DWORD ms) const;  // its exit code, once it has ended; -1 = it has not, in `ms`

private:
    struct Ascuns;
    std::unique_ptr<Ascuns> a_;
};
// The requirements tool itself (src/launcher), which starts whatever exe it is told to: here that is always a copy of this program, made now in a folder of its
// own next to AeroTests.exe and called as the launcher is (FalsLauncher.h). Its data stay in that folder
struct ProbaUnealta {
    std::wstring nume;                                        // of the folder
    std::string minciuni;                                     // its false.txt
    bool doarVerifica = false, folosit = false;
    std::wstring nivel = L"classic";                          // "" = all of them
    std::wstring rol = L"minimum";
    std::wstring raport;                                     // --report, from that folder; "" = where it is by default
    std::function<void(const std::wstring& dosar)> inainte;  // once the folder is there, before the tool starts
    launcher::ProbaCerinte proba;
};
struct RaspunsUnealta {
    int cod = -1;  // -1 = the folder could not be made
    std::string json, text;  // what it wrote this time: the measurement, or why there is none; beside --report, else in the data folder
    std::string ecran;       // what it said on the screen
    std::wstring dosar;
    bool cerinteRamas = false;  // data\cerinte is still there
};
RaspunsUnealta IncearcaUnealta(const ProbaUnealta& p);
// The same tool, in a folder that has no launcher in it, so nothing can be started: for the times it has to refuse before that. The exit code
int UnealtaRefuza(const std::wstring& dosarExe, const std::wstring& raport, std::string* ecran);
// What the class that measures reads of one process, by its number
app::cifre::UnProces CitesteProces(DWORD pid);
// From now on this process is in a job that lets nothing out of it, as when the tool is started by a program with a job of its own. It cannot be undone
bool IntraInJob();

// Every way a test file could start a program: Windows', C's, and the launcher's own functions and classes
extern const std::vector<std::string> kPorniri;
// The files in a folder of tests that have one of them. Left out: this door itself, and test_reparatii.cpp for four of the launcher's own functions, which it
// checks with a copy of AeroTests in the place of every program. Those four are left out by their names, wherever they are in the list
std::vector<std::string> AltePorniri(const std::wstring& dosarTeste);

}  // namespace aero::test
