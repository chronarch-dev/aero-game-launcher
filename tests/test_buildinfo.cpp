// Tests: the build information (the label in the launcher's corner, the version numbers, the commit, the architecture).
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "Test.h"
#include "common/BuildInfo.h"

namespace aero::test {

void TestBuildInfo() {
    using namespace aero::build;
    const char* label = LabelA();
    AERO_CHECK(label != nullptr && std::strncmp(label, "V", 1) == 0);
    AERO_CHECK(std::strstr(label, " Build ") != nullptr);
    const Version v = Ver();
    char expect[64] = {};
    std::snprintf(expect, sizeof expect, "V%u.%u Build %u", v.major, v.minor, v.build);
    if (v.rev) std::snprintf(expect, sizeof expect, "V%u.%u Build %u.%u", v.major, v.minor, v.build, v.rev);
    const std::size_t n = std::strlen(expect);
    AERO_CHECK(std::strncmp(label, expect, n) == 0 && label[n] == ' ');  // the whole number: "Build 0.3" is not "Build 0"
    // the wide label is the same text
    const wchar_t* w = Label();
    bool same = std::wcslen(w) == std::strlen(label);
    for (size_t i = 0; same && label[i]; ++i) same = (w[i] == static_cast<wchar_t>(static_cast<unsigned char>(label[i])));
    AERO_CHECK(same);
    // the commit: 7 lowercase hex characters, or "local"
    const wchar_t* c = Commit();
    bool hex = std::wcslen(c) == 7;
    for (size_t i = 0; hex && c[i]; ++i) hex = (c[i] >= L'0' && c[i] <= L'9') || (c[i] >= L'a' && c[i] <= L'f');
    AERO_CHECK(hex || std::wcscmp(c, L"local") == 0);
    AERO_CHECK(CommitTime() >= 0);
#if defined(_M_X64)
    AERO_CHECK(std::wcscmp(Arch(), L"x64") == 0);
#else
    AERO_CHECK(std::wcscmp(Arch(), L"x86") == 0);
#endif
}

}  // namespace aero::test
