#!/usr/bin/env python3
"""Reference implementation of the EXE detection (see the architecture badge in the launcher).

  python tools/exe_probe.py <file.exe> [...]      prints one JSON line per file

Reads only headers, with every offset bounds-checked, so truncated or corrupt files never crash it.
The C++ classifier must give the same 'kind' for the same file (used to build its test expectations).
kind: 16-bit | 32-bit | 64-bit | ARM64 | .NET (AnyCPU) | .NET (32-bit preferred) | MS-DOS | not-exe | other
"""
import json, struct, sys
from pathlib import Path

# Windows consoles and pipes default to a legacy code page: always print UTF-8
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

MACHINE = {0x014C: "x86", 0x8664: "x64", 0xAA64: "ARM64", 0x01C4: "ARMNT", 0x0200: "IA64"}
COR_ILONLY, COR_32BITREQUIRED, COR_32BITPREFERRED = 0x1, 0x2, 0x20000


class R:
    def __init__(self, data: bytes):
        self.d = data

    def u(self, fmt: str, off: int):
        n = struct.calcsize(fmt)
        if off < 0 or off + n > len(self.d):
            return None
        return struct.unpack_from("<" + fmt, self.d, off)[0]

    def cstr(self, off: int, limit: int = 260):
        if off < 0 or off >= len(self.d):
            return None
        end = self.d.find(b"\0", off, off + limit)
        return self.d[off:end if end >= 0 else off + limit].decode("ascii", "replace")


def probe(data: bytes) -> dict:
    r = R(data)
    if data[:2] != b"MZ":
        return {"kind": "not-exe"}
    lfanew = r.u("I", 0x3C)
    sig = data[lfanew:lfanew + 4] if lfanew is not None and 0x40 <= lfanew < len(data) - 4 else b""
    if sig[:2] == b"NE":
        return {"kind": "16-bit", "format": "NE", "target_os": {1: "OS/2", 2: "Windows"}.get(r.u("B", lfanew + 0x36), "?")}
    if sig[:2] in (b"LE", b"LX"):
        return {"kind": "other", "format": sig[:2].decode()}
    if sig != b"PE\0\0":
        return {"kind": "MS-DOS", "format": "MZ"}
    fh = lfanew + 4
    machine, nsec = r.u("H", fh), r.u("H", fh + 2)
    timestamp, opt_size, chars = r.u("I", fh + 4), r.u("H", fh + 16), r.u("H", fh + 18)
    opt = fh + 20
    magic = r.u("H", opt)
    if None in (machine, nsec, opt_size, chars, magic) or magic not in (0x10B, 0x20B):
        return {"kind": "other", "format": "PE", "error": "bad optional header"}
    pe32p = magic == 0x20B
    out = {
        "format": "PE32+" if pe32p else "PE32", "machine": MACHINE.get(machine, hex(machine)),
        "timestamp": timestamp, "large_address_aware": bool(chars & 0x20), "dll": bool(chars & 0x2000),
        "os_version": f"{r.u('H', opt + 40)}.{r.u('H', opt + 42)}",
        "subsystem_version": f"{r.u('H', opt + 48)}.{r.u('H', opt + 50)}",
        "subsystem": {2: "gui", 3: "console"}.get(r.u("H", opt + 68), str(r.u("H", opt + 68))),
    }
    nrva = r.u("I", opt + (108 if pe32p else 92)) or 0
    dd = opt + (112 if pe32p else 96)

    def ddir(i):
        if i >= min(nrva, 16):
            return 0, 0
        return r.u("I", dd + 8 * i) or 0, r.u("I", dd + 8 * i + 4) or 0

    secs = []
    sh = opt + opt_size
    for i in range(min(nsec, 96)):
        b = sh + 40 * i
        va, vs, rs, rp = r.u("I", b + 12), r.u("I", b + 8), r.u("I", b + 16), r.u("I", b + 20)
        if None in (va, vs, rs, rp):
            break
        secs.append((va, max(vs, rs), rp, data[b:b + 8].rstrip(b"\0").decode("ascii", "replace")))
    out["sections"] = [s[3] for s in secs]

    def off(rva):
        for va, size, rp, _ in secs:
            if va <= rva < va + size:
                return rp + (rva - va)
        return None

    imports = []
    irva, _ = ddir(1)
    o = off(irva) if irva else None
    for i in range(4096 if o is not None else 0):
        d = o + 20 * i
        name_rva = r.u("I", d + 12)
        if name_rva is None or (name_rva == 0 and r.u("I", d) == 0):
            break
        n = off(name_rva)
        s = r.cstr(n) if n is not None else None  # None: the name would be past the end of the file
        if s is not None:
            imports.append(s)
    drva, _ = ddir(13)
    o = off(drva) if drva else None
    for i in range(4096 if o is not None else 0):
        d = o + 32 * i
        name_rva = r.u("I", d + 4)
        if not name_rva:
            break
        n = off(name_rva)
        s = r.cstr(n) if n is not None else None
        if s is not None:
            imports.append(s + " (delay)")
    out["imports"] = imports

    crva, _ = ddir(14)
    co = off(crva) if crva else None
    if co is not None:
        flags = r.u("I", co + 16) or 0
        out["clr_flags"] = flags
        if machine == 0x014C and flags & COR_ILONLY and not flags & COR_32BITREQUIRED:
            out["kind"] = ".NET (AnyCPU)"
        elif machine == 0x014C and flags & COR_32BITREQUIRED and flags & COR_32BITPREFERRED:
            out["kind"] = ".NET (32-bit preferred)"
        elif machine == 0x014C:
            out["kind"] = "32-bit"
        else:
            out["kind"] = {0x8664: "64-bit", 0xAA64: "ARM64"}.get(machine, "other")
        out["dotnet"] = True
    else:
        out["kind"] = {0x014C: "32-bit", 0x8664: "64-bit", 0xAA64: "ARM64"}.get(machine, "other")
    return out


if __name__ == "__main__":
    for p in sys.argv[1:]:
        try:
            res = probe(Path(p).read_bytes())
        except OSError as e:
            res = {"kind": "error", "error": str(e)}
        print(json.dumps({"file": p, **res}, ensure_ascii=False))
