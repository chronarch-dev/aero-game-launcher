// Aero Game Launcher - see Masurator.h.
#include "app/Masurator.h"

#include <psapi.h>

#include "update/Updater.h"

namespace aero::app {
namespace {

std::uint64_t Numar(const FILETIME& t) { return ULARGE_INTEGER{{t.dwLowDateTime, t.dwHighDateTime}}.QuadPart; }

// 100 ns units, from a clock that never goes back
std::uint64_t Ceas() {
    LARGE_INTEGER f{}, t{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    const auto frecventa = static_cast<std::uint64_t>(f.QuadPart), acum = static_cast<std::uint64_t>(t.QuadPart);
    return acum / frecventa * 10000000 + acum % frecventa * 10000000 / frecventa;
}

bool Memorie(HANDLE p, PROCESS_MEMORY_COUNTERS_EX& m) {
    m.cb = sizeof m;
    return K32GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m) != FALSE;
}

// How many programs were ever tied to the job this process is in; nullopt = it is in none, or Windows does not say
std::optional<std::uint32_t> InJobulNostru() {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION b{};
    if (!QueryInformationJobObject(nullptr, JobObjectBasicAccountingInformation, &b, sizeof b, nullptr)) return std::nullopt;
    return b.TotalProcesses;
}

// The processes of a job; nullopt = Windows does not say. They may be more by the time the list is read: then once more, with room for them
std::optional<std::vector<DWORD>> Procese(HANDLE job) {
    for (DWORD loc = 16; loc < 65536; loc *= 4) {
        std::vector<ULONG_PTR> b(loc + sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) / sizeof(ULONG_PTR));
        auto* const l = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(b.data());
        if (!QueryInformationJobObject(job, JobObjectBasicProcessIdList, l, static_cast<DWORD>(b.size() * sizeof(ULONG_PTR)), nullptr)) {
            if (GetLastError() == ERROR_MORE_DATA) continue;
            return std::nullopt;
        }
        std::vector<DWORD> r;
        for (DWORD i = 0; i < l->NumberOfProcessIdsInList; ++i) r.push_back(static_cast<DWORD>(l->ProcessIdList[i]));
        return r;
    }
    return std::nullopt;
}

}  // namespace

cifre::UnProces IntreabaProces(HANDLE job, DWORD pid) {
    cifre::UnProces u;
    const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    u.deschis = p != nullptr;
    u.negasit = !p && GetLastError() == ERROR_INVALID_PARAMETER;
    if (p) {
        PROCESS_MEMORY_COUNTERS_EX m{};
        BOOL alNostru = FALSE;
        DWORD cod = STILL_ACTIVE;
        if (Memorie(p, m)) u.memorie = m.PrivateUsage;
        if (IsProcessInJob(p, job, &alNostru)) u.alNostru = alNostru != FALSE;
        u.terminat = GetExitCodeProcess(p, &cod) && cod != STILL_ACTIVE;  // the last question: one that ends meanwhile has ended, not refused
        CloseHandle(p);
    }
    return u;
}

Masurator::Masurator(const CerereMasurare& c) : inainte_(InJobulNostru()) {
    if (!c.faraJob) {
        job_ = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &li, sizeof li)) {
            pasi_ = "no job object (error " + std::to_string(GetLastError()) + ")";
            if (job_) CloseHandle(job_);
            job_ = nullptr;
        }
    }
    const std::wstring dosar = c.exe.substr(0, c.exe.find_last_of(L'\\'));
    PROCESS_INFORMATION pi{};
    const auto Porneste = [&](DWORD flaguri) {
        std::wstring linie = update::Argument(c.exe) + (c.argumente.empty() ? L"" : L" ") + c.argumente;
        STARTUPINFOW si{};
        si.cb = sizeof si;
        return CreateProcessW(c.exe.c_str(), linie.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | flaguri, nullptr, dosar.c_str(), &si, &pi) != FALSE;
    };
    bool pornit = Porneste(CREATE_BREAKAWAY_FROM_JOB);
    if (!pornit && GetLastError() == ERROR_ACCESS_DENIED) {  // the job this process is in lets nothing out
        pasi_ += "the outer job lets nothing out; ";
        pornit = Porneste(0);
    }
    if (!pornit) {
        pasi_ += "it did not start (error " + std::to_string(GetLastError()) + ")";
        if (job_) CloseHandle(job_);
        job_ = nullptr;
        return;
    }
    if (job_ && !AssignProcessToJobObject(job_, pi.hProcess)) {
        pasi_ += "Windows refused the job (error " + std::to_string(GetLastError()) + "); ";
        CloseHandle(job_);
        job_ = nullptr;
    }
    pasi_ += job_ ? "in a job of its own" : "without a job";
    proces_ = pi.hProcess;
    if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
        pasi_ += "; it did not start (error " + std::to_string(GetLastError()) + ")";
        TerminateProcess(proces_, 9);
        CloseHandle(proces_);
        proces_ = nullptr;
    }
    CloseHandle(pi.hThread);
}

Masurator::~Masurator() {
    if (job_) {
        TerminateJobObject(job_, 9);
        CloseHandle(job_);
    } else if (proces_) {
        TerminateProcess(proces_, 9);
    }
    if (proces_) {
        WaitForSingleObject(proces_, 5000);
        CloseHandle(proces_);
    }
}

std::optional<bool> Masurator::ACreatCopii() const {
    if (job_ || !proces_) return std::nullopt;
    return cifre::APornitAltul(inainte_, InJobulNostru());
}

std::optional<cifre::Citire> Masurator::Citeste() const {
    if (!proces_ || WaitForSingleObject(proces_, 0) != WAIT_TIMEOUT) return std::nullopt;
    cifre::Citire c;
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (job_) {
        JOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION j{};  // the processes that have already ended are in it too
        c.ceas = Ceas();
        if (!QueryInformationJobObject(job_, JobObjectBasicAndIoAccountingInformation, &j, sizeof j, nullptr)) return std::nullopt;
        c.kernel = static_cast<std::uint64_t>(j.BasicInfo.TotalKernelTime.QuadPart);
        c.utilizator = static_cast<std::uint64_t>(j.BasicInfo.TotalUserTime.QuadPart);
        c.scrieri = j.IoInfo.WriteOperationCount;
        c.scrisi = j.IoInfo.WriteTransferCount;
        // all of them or none: a sum without one of them is a smaller program than the one that runs
        std::uint64_t suma = 0;
        const auto procese = Procese(job_);
        bool toate = procese.has_value();
        for (std::size_t i = 0; toate && i < procese->size(); ++i) {
            const std::optional<std::uint64_t> x = cifre::MemorieInGrup(IntreabaProces(job_, (*procese)[i]));
            toate = x.has_value();
            suma += x.value_or(0);
        }
        if (toate && suma > 0) c.privata = suma;
        return c;
    }
    FILETIME creat{}, iesit{}, kernel{}, utilizator{};
    IO_COUNTERS io{};
    c.ceas = Ceas();
    if (!GetProcessTimes(proces_, &creat, &iesit, &kernel, &utilizator) || !GetProcessIoCounters(proces_, &io) || !Memorie(proces_, m)) return std::nullopt;
    c.kernel = Numar(kernel);
    c.utilizator = Numar(utilizator);
    c.scrieri = io.WriteOperationCount;
    c.scrisi = io.WriteTransferCount;
    c.privata = m.PrivateUsage;
    return c;
}

std::vector<cifre::Citire> Masurator::Urmareste(DWORD ms) const {
    std::vector<cifre::Citire> r;
    const std::uint64_t capat = Ceas() + std::uint64_t{ms} * 10000;
    for (;;) {
        const std::optional<cifre::Citire> c = Citeste();
        if (!c) return r;
        r.push_back(*c);
        const std::uint64_t acum = Ceas();
        if (acum >= capat) return r;
        const auto raman = static_cast<DWORD>((capat - acum + 9999) / 10000);
        if (WaitForSingleObject(proces_, raman < kPasMs ? raman : kPasMs) != WAIT_TIMEOUT) return r;
    }
}

std::optional<std::uint64_t> Masurator::Varf() const {
    if (job_) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{};
        if (!QueryInformationJobObject(job_, JobObjectExtendedLimitInformation, &l, sizeof l, nullptr)) return std::nullopt;
        return l.PeakJobMemoryUsed;
    }
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (!proces_ || !Memorie(proces_, m)) return std::nullopt;
    return m.PeakPagefileUsage;
}

}  // namespace aero::app
