// Aero Game Launcher - measures a program from outside, in a process of its own (the requirements tool). It takes any command line, so the same class
// that measures the launcher can be checked on a program whose memory and processor are known. It only reads: no administrator, no registry, no other tool.
//
// The program is tied to a Windows job before its first instruction, so whatever it starts is counted with it. Windows 7 has no jobs inside jobs: when this
// process is in one already, the program is first asked to be made outside of it; if that is refused too, only the program itself is read, and the caller must
// say so ("children": "not_counted") and refuse the run if it has started another program meanwhile (ACreatCopii).
#pragma once
#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "app/Cifre.h"

namespace aero::app {

struct CerereMasurare {
    std::wstring exe;        // full path
    std::wstring argumente;  // after the exe, as they are
    bool faraJob = false;    // as if Windows had refused the job (AeroTests: this PC does not refuse it)
};

// What Windows says now of one process of a job (nullptr = of any job), for cifre::MemorieInGrup
cifre::UnProces IntreabaProces(HANDLE job, DWORD pid);

class Masurator {
public:
    static constexpr DWORD kPasMs = 250;  // between two readings

    explicit Masurator(const CerereMasurare& c);  // starts it
    ~Masurator();                                 // ends it, with everything that is counted with it
    Masurator(const Masurator&) = delete;
    Masurator& operator=(const Masurator&) = delete;

    explicit operator bool() const { return proces_ != nullptr; }
    const std::string& Pasi() const { return pasi_; }  // how it was started, or why it was not
    HANDLE Proces() const { return proces_; }

    bool CopiiNumarati() const { return job_ != nullptr; }
    // Only when they are not counted: has it started one? nullopt = Windows does not say
    std::optional<bool> ACreatCopii() const;

    // As it is now. The memory: PrivateUsage, of every process that is counted, each once; one that cannot be read leaves the whole sum unknown. nullopt = it
    // has ended
    std::optional<cifre::Citire> Citeste() const;
    // Readings until `ms` have passed, one at each end; fewer when it ends before
    std::vector<cifre::Citire> Urmareste(DWORD ms) const;
    // The most memory it has had at one moment, bytes. Windows keeps it: a peak of 100 ms falls between two readings. From the job for everything together,
    // else the process' own; never one on top of the other. It is still there after the program has ended
    std::optional<std::uint64_t> Varf() const;

private:
    HANDLE proces_ = nullptr, job_ = nullptr;
    std::optional<std::uint32_t> inainte_;  // the programs ever tied to the job this process is in, before this one was started
    std::string pasi_;
};

}  // namespace aero::app
