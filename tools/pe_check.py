#!/usr/bin/env python3
"""Windows 7 guard for our own binaries (run in CI on every build):

  python tools/pe_check.py --arch x64 out/x64/Release/*.exe out/x64/Release/*.dll

Fails if a binary:
- is not the expected architecture (x86 = PE32 i386, x64 = PE32+ AMD64)
- asks for a Windows newer than 7 (subsystem / OS version above 6.1), or older than 7 (below 6.1: then Windows 2000, XP and
  Vista would try to start it, instead of refusing it themselves)
- contains a test hook that could skip the Windows check (--simulate-os / AERO_TEST_HOOKS): those exist only in Debug and
  UpdateTest builds, never in Release
- is an UpdateTest build (the test key, the name), or does not have the official update key
- imports a function that is not in tools/win7_imports.json, the list of those looked up in Windows 7 SP1
- imports a DLL that is not on a clean Windows 7 SP1 (static CRT: no vcruntime/msvcp/ucrt/api-ms-win-*)
- imports a DLL that is not a KnownDLL on Windows 7 SP1: Windows 7 looks for those FIRST in the exe's own folder, so a
  version.dll / bcrypt.dll / dwmapi.dll put next to the installer (in Downloads, say) would run before our code. Such DLLs are
  loaded at run time from the system folder by full path (src/common/Dll.h, IncarcaDllSistem), never imported (nor delay-loaded:
  the delay-load helper searches the same way).
- has "launch" in its file name: Windows 7 has a rule for "*launch*.exe" and puts its compatibility layer on such a program, before our first line; the layer
  brings along DLLs that are looked for next to the exe first (src/common/NumeExe.h)
Windows 10/11-only functions must be loaded at run time (GetProcAddress), never imported.
Add a DLL to WIN7_DLLS, or a function to win7_imports.json, only after checking it exists on a clean Windows 7 SP1.
"""
import argparse, base64, glob, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from exe_probe import R, probe  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
WIN7_IMPORTS = Path(__file__).resolve().parent / "win7_imports.json"

# Windows consoles and pipes default to a legacy code page: always print UTF-8
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

WIN7_DLLS = {
    "kernel32.dll", "user32.dll", "gdi32.dll", "advapi32.dll", "shell32.dll", "shlwapi.dll", "ole32.dll",
    "oleaut32.dll", "comctl32.dll", "comdlg32.dll", "uxtheme.dll", "dwmapi.dll", "version.dll", "winmm.dll",
    "imm32.dll", "msimg32.dll", "usp10.dll", "psapi.dll", "dbghelp.dll", "rpcrt4.dll", "setupapi.dll",
    "hid.dll", "cfgmgr32.dll", "powrprof.dll", "userenv.dll", "wtsapi32.dll", "propsys.dll",
    "windowscodecs.dll", "d3d9.dll", "d3d11.dll", "dxgi.dll", "d2d1.dll", "dwrite.dll", "xinput9_1_0.dll",
    "winhttp.dll", "wininet.dll", "crypt32.dll", "bcrypt.dll", "ncrypt.dll", "wintrust.dll", "secur32.dll",
    "ws2_32.dll", "iphlpapi.dll", "mpr.dll", "netapi32.dll", "ntdll.dll", "dsound.dll", "mmdevapi.dll",
    "avrt.dll", "msacm32.dll", "oleacc.dll", "urlmon.dll", "wldap32.dll", "credui.dll", "sxs.dll",
}
# HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs on a clean Windows 7 SP1 (always loaded from the system folder),
# plus ntdll.dll, which the system maps into every process before anything else
WIN7_KNOWN_DLLS = {
    "advapi32.dll", "clbcatq.dll", "comdlg32.dll", "difxapi.dll", "gdi32.dll", "iertutil.dll", "imagehlp.dll", "imm32.dll",
    "kernel32.dll", "lpk.dll", "msctf.dll", "msvcrt.dll", "normaliz.dll", "nsi.dll", "ole32.dll", "oleaut32.dll", "psapi.dll",
    "rpcrt4.dll", "sechost.dll", "setupapi.dll", "shell32.dll", "shlwapi.dll", "urlmon.dll", "user32.dll", "usp10.dll",
    "wininet.dll", "wldap32.dll", "ws2_32.dll", "ntdll.dll",
}
FORBIDDEN_PREFIX = ("api-ms-win-", "ext-ms-", "vcruntime", "msvcp", "ucrtbase", "concrt", "vccorlib")
# test hooks that may never ship (they could make the Windows check believe another Windows)
TEST_HOOKS = ("--simulate-os", "AERO_TEST_HOOKS")


def test_hooks(data: bytes) -> list:
    found = []
    for h in TEST_HOOKS:
        if h.encode("ascii") in data or h.encode("utf-16-le") in data:
            found.append(h)
    return found


def key_in(text: str) -> bytes:
    """The first Ed25519 public key (32 bytes, base64) written in a file."""
    return base64.b64decode(re.search(r"[A-Za-z0-9+/]{43}=", text).group(0))


def official_key() -> bytes:
    return key_in((ROOT / "src/update/PublicKey.h").read_text(encoding="utf-8"))


def test_key() -> bytes:
    return key_in((ROOT / "tests/keys/update_test.pub").read_text(encoding="utf-8"))


def trust(data: bytes) -> list:
    """Whose updates does it install? A Release build has the official key and nothing of the UpdateTest one."""
    errs = []
    if official_key() not in data:
        errs.append("the official update key (src/update/PublicKey.h) is not in it: it could not install our updates")
    if test_key() in data or "UpdateTest".encode("utf-16-le") in data:
        errs.append("this is an UpdateTest build (it trusts the test key): never published")
    return errs


def import_names(data: bytes) -> dict:
    """What it takes from each DLL by name: {"kernel32.dll": {"CreateFileW", ...}}; a function taken by number is "#17"."""
    r = R(data)
    opt = r.u("I", 0x3C) + 24
    wide = r.u("H", opt) == 0x20B
    first = opt + r.u("H", opt - 4)
    secs = [[r.u("I", first + 40 * i + k) for k in (12, 8, 16, 20)] for i in range(r.u("H", opt - 18))]

    def off(rva):
        return next((rp + rva - va for va, vs, rs, rp in secs if va <= rva < va + max(vs, rs)), None)

    out = {}
    d = off(r.u("I", opt + (120 if wide else 104)) or 0)
    while d is not None and r.u("I", d + 12):
        names = out.setdefault(r.cstr(off(r.u("I", d + 12))).lower(), set())
        t = off(r.u("I", d) or r.u("I", d + 16))
        size, top = (8, 1 << 63) if wide else (4, 1 << 31)
        while v := r.u("Q" if wide else "I", t):
            names.add(f"#{v & 0xFFFF}" if v & top else r.cstr(off(v) + 2))
            t += size
        d += 20
    return out


def too_new(data: bytes) -> list:
    """The functions nobody has looked up yet: one that is not in Windows 7 SP1 keeps the whole program from starting there, before our code can say why."""
    known = json.loads(WIN7_IMPORTS.read_text(encoding="utf-8"))
    return sorted(f"{dll}!{name}" for dll, names in import_names(data).items() for name in names if name not in known.get(dll, []))


def check(path: str, arch: str) -> list:
    data = Path(path).read_bytes()
    info = probe(data)
    errs = trust(data)
    name = Path(path).name.lower()
    if name.endswith(".exe") and "launch" in name:
        errs.append('"launch" in the file name: Windows 7 puts its compatibility layer on it (src/common/NumeExe.h)')
    for f in too_new(data) if info.get("format") in ("PE32", "PE32+") else []:
        errs.append(f"imports {f}, which is not in tools/win7_imports.json: when Windows 7 SP1 has it, add it there; else load it at run time (GetProcAddress)")
    want = {"x86": ("PE32", "x86"), "x64": ("PE32+", "x64")}[arch]
    if (info.get("format"), info.get("machine")) != want:
        errs.append(f"architecture {info.get('format')}/{info.get('machine')}, expected {want[0]}/{want[1]}")
    for key in ("subsystem_version", "os_version"):
        v = info.get(key, "0.0")
        maj, mnr = (int(x) for x in v.split("."))
        if (maj, mnr) > (6, 1):
            errs.append(f"{key} {v} > 6.1: will not start on Windows 7 (link with /SUBSYSTEM:WINDOWS,6.01)")
        if key == "subsystem_version" and (maj, mnr) < (6, 1):
            errs.append(f"{key} {v} < 6.1: Windows 2000 / XP / Vista would try to start it (link with /SUBSYSTEM:WINDOWS,6.01)")
    for h in test_hooks(data):
        errs.append(f"contains the test hook {h!r}: never in a Release build (#ifdef AERO_TEST_HOOKS)")
    for imp in info.get("imports", []):
        dll = imp.replace(" (delay)", "").lower()
        if dll.startswith(FORBIDDEN_PREFIX):
            errs.append(f"imports {imp}: use the static CRT (/MT) and no API sets")
        elif dll not in WIN7_DLLS and not dll.startswith("aero"):
            errs.append(f"imports {imp}: not verified on a clean Windows 7 SP1")
        elif dll not in WIN7_KNOWN_DLLS:
            errs.append(f"imports {imp}: not a KnownDLL on Windows 7, so a {dll} next to the exe would be loaded instead; "
                        "load it at run time with IncarcaDllSistem (src/common/Dll.h)")
    return errs


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--arch", required=True, choices=["x86", "x64"])
    ap.add_argument("files", nargs="+")
    a = ap.parse_args()
    files = []
    for pat in a.files:
        hits = glob.glob(pat)
        if hits:
            files += hits
        elif not any(c in pat for c in "*?["):
            files.append(pat)  # a plain path that does not exist -> reported as an error below
    if not files:
        print("FAIL nothing to check:", " ".join(a.files))
        return 1
    bad = 0
    for f in files:
        errs = check(f, a.arch) if Path(f).is_file() else ["file not found"]
        print(("OK   " if not errs else "FAIL ") + f)
        for e in errs:
            print("     -", e)
        bad += bool(errs)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
