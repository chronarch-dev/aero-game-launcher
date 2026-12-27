// Tests: a program that uses a known amount of memory and processor, so that what the requirements tool says can be checked against the truth:
//   AeroTests --consume <MB> <percent of one core> <seconds> [--spike <MB>] [--write <times>] [--child] [--closed] [--more <how many>] [--short <seconds>]
// --spike: that much more, for 100 ms, in the middle of its time. --write: so many times 1000 bytes into a file, then. --child: another one just like it.
// --closed: it does not let itself be read by other programs; with --child, only the other one. --more: so many others like it. --short: one more like it,
// which ends after so many seconds.
// Made so that a wrong tool is seen:
//  - it writes into all of its memory, then gives its working set back, so the memory in RAM is not the memory it owns;
//  - half of its processor time is spent in the kernel, half in its own code, so forgetting either of them halves the figure;
//  - it reckons what it has used from the processor's own cycles, not from the times Windows keeps, which are what is being checked.
#pragma once
#include <string>
#include <vector>

namespace aero::test {

struct Consum {
    unsigned mb = 0, procent = 0, secunde = 0, varf = 0, scrieri = 0;
    bool copil = false, inchis = false;
    unsigned inca = 0, scurt = 0;
};
bool CitesteConsum(const std::vector<std::wstring>& dupaConsume, Consum& c);  // false = not of that form
std::wstring LinieConsum(const Consum& c);                                    // the same, back as text
// The exit code: 0 = it has used what was asked, 2 = it could not start or get its memory, 3 = the PC was too busy to give it the processor time, 4 = its
// memory did not leave the RAM, so it would not show a tool that reads the wrong one
int Consuma(const Consum& c);
// From now on nobody else may open this process, as some protected programs do. false = Windows did not allow it
bool SeInchide();

// One of this process' rights is off for as long as this lives, and for the programs it starts meanwhile; then it is as it was. Whoever has the debug right on may open every program, a closed
// one too: the tools of a build server have it on, and so does what they start. A person's launcher does not
inline constexpr const wchar_t* kDreptDepanare = L"SeDebugPrivilege";
class FaraDrept {
public:
    explicit FaraDrept(const wchar_t* drept);
    ~FaraDrept();
    FaraDrept(const FaraDrept&) = delete;
    FaraDrept& operator=(const FaraDrept&) = delete;

private:
    const wchar_t* drept_;
    bool era_;
};
bool AreDrept(const wchar_t* drept);  // it is on now

}  // namespace aero::test
