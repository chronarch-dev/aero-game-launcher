#!/usr/bin/env python3
"""tools/pe_check.py on a real Release build and on copies of it, changed in memory: a function Windows 7 does not have, an UpdateTest build.
Run after a build: python tests/tools/test_pe_check.py out/x64/Release  (exit code 0 = OK)"""
import sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import pe_check  # noqa: E402


def errors(data: bytes, arch: str, name: str = "x.exe") -> list:
    with tempfile.TemporaryDirectory(prefix="aero-pe-") as d:
        p = Path(d) / name
        p.write_bytes(data)
        return pe_check.check(str(p), arch)


def main() -> int:
    out = ROOT / (sys.argv[1] if len(sys.argv) > 1 else "out/x64/Release")
    arch = "x86" if out.parent.name == "Win32" else "x64"
    checks = []
    for exe in (out / "app" / "AeroGame.exe", out / "app" / "AeroUpdater.exe", out / "AeroSetup.exe"):
        data = exe.read_bytes()
        checks.append((f"{exe.name}: as built", pe_check.check(str(exe), arch) == []))
        found = [errors(data, arch, n) for n in ("Aero Game LAUNCHER.exe", "AeroGameLauncher_V1.0_Build1_ALEXANDRIA_x64.exe")]
        checks.append((f"{exe.name}: under a name Windows 7 has a rule for", all(len(f) == 1 and "file name" in f[0] for f in found)))
        checks.append((f"{exe.name}: under the name the installer is downloaded with", errors(data, arch, "AeroGame_V1.0_Build1_ALEXANDRIA_x64.exe") == []))
        names = pe_check.import_names(data)
        checks.append((f"{exe.name}: its imports are read", len(names) >= 5 and "CreateFileW" in names.get("kernel32.dll", ())))
        # a name of the same length that no Windows has, in the place of one it takes: exactly that one is reported
        old, new = b"GetSystemTimeAsFileTime\0", b"GetSystemTimeAsFileTimX\0"
        found = errors(data.replace(old, new), arch)
        checks.append((f"{exe.name}: a function that is not on the list", data.count(old) == 1 and len(found) == 1 and "kernel32.dll!GetSystemTimeAsFileTimX" in found[0]))
        found = errors(data.replace(pe_check.official_key(), pe_check.test_key()), arch)
        checks.append((f"{exe.name}: the test key in the place of the official one", len(found) == 2 and any("UpdateTest" in e for e in found)))
        found = errors(data + "\u00b7 UpdateTest".encode("utf-16-le"), arch)
        checks.append((f"{exe.name}: the UpdateTest name", len(found) == 1 and "UpdateTest" in found[0]))
        for how in ("ascii", "utf-16-le"):  # as a text of one byte per letter, and as the launcher's own arguments are written
            found = errors(data + "--simulate-os".encode(how), arch)
            checks.append((f"{exe.name}: a test hook, {how}", len(found) == 1 and "test hook" in found[0]))
    for name, ok in checks:
        print(("OK   " if ok else "FAIL ") + name)
    return 0 if checks and all(ok for _, ok in checks) else 1


if __name__ == "__main__":
    sys.exit(main())
