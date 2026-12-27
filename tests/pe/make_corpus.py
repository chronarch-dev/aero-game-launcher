#!/usr/bin/env python3
"""The EXE detection samples: small files built here byte by byte, never real programs.

  python tests/pe/make_corpus.py           writes tests/pe/*.bin and tests/pe/expected.json (what tools/exe_probe.py says)
  python tests/pe/make_corpus.py --check   exit code 1 if a file on disk differs from what would be written (CI)

AeroTests (tests/test_pe.cpp) probes every sample with the C++ PeProbe, from memory and from the file, and compares every
field with expected.json: the launcher and the reference must say the same thing about the same bytes. The samples are
.bin, not .exe: none of them is meant to run (most have no code at all). Each one is a case where a careless reader goes
wrong: offsets at the very end of the file, names after it, too many sections, a .NET header the PE header hides, ...
"""
import json, struct, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / "tools"))
from exe_probe import probe  # noqa: E402

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

LFANEW = 0x80


def align(n: int, a: int = 0x200) -> int:
    return (n + a - 1) // a * a


def dos(lfanew: int = LFANEW, size: int = LFANEW) -> bytearray:
    """An MZ header with e_lfanew, padded with zeros to `size`."""
    h = bytearray(max(size, 0x40))
    h[0:2] = b"MZ"
    struct.pack_into("<HH", h, 2, 0x90, 3)  # bytes on the last page, pages (like a linker's stub; not read)
    struct.pack_into("<I", h, 0x3C, lfanew)
    return h


def rdata(base, imports=(), delay=(), clr=None, names_off=None):
    """.rdata at RVA `base`: import descriptors, delay-import descriptors, the CLR header, then the DLL names.
    An int in `imports` is a raw descriptor with that name RVA (and a non-zero first field). With `names_off` the names
    are placed at that offset, past the section's raw data: they are referenced but not in the file.
    Returns (bytes, data directories {index: (rva, size)})."""
    n_imp = 20 * (len(imports) + 1) if imports else 0
    n_del = 32 * (len(delay) + 1) if delay else 0
    n_clr = 72 if clr is not None else 0
    start = n_imp + n_del + n_clr if names_off is None else names_off
    names, rva = bytearray(), {}
    for n in [*imports, *delay]:
        if isinstance(n, str) and n not in rva:
            rva[n] = base + start + len(names)
            names += n.encode("ascii") + b"\0"
    out, dirs = bytearray(), {}
    if imports:
        dirs[1] = (base + len(out), n_imp)
        for n in imports:
            out += struct.pack("<IIIII", 0x1000, 0, 0, n if isinstance(n, int) else rva[n], 0x1000)
        out += bytes(20)
    if delay:
        dirs[13] = (base + len(out), n_del)
        for n in delay:
            out += struct.pack("<IIIIIIII", 1, rva[n], 0, 0, 0, 0, 0, 0)
        out += bytes(32)
    if clr is not None:
        dirs[14] = (base + len(out), 72)
        out += struct.pack("<IHHIIII", 72, 2, 5, 0, 0, clr, 0x06000001) + bytes(72 - 24)
    if names_off is None:
        out += names
    return bytes(out), dirs


def pe(machine=0x014C, plus=False, chars=0x0102, subsystem=2, ss=(6, 1), osv=(6, 1), nrva=16, ts=0x5F5E1000,
       imports=(), delay=(), clr=None, names_off=None, rdata_vsize=None, dirs=None, extra=(), nsec=None, magic=None,
       text_name=b".text", rdata_name=b".rdata", text=b"\xC3", cut=None) -> bytes:
    """A small PE: the headers, .text (one RET), .rdata (see rdata()), then the `extra` sections, empty.
    With a one-byte .text, .rdata is at RVA 0x2000 and the extra sections start at 0x3000."""
    opt_size = 240 if plus else 224
    rdata_va = align(0x1000 + len(text), 0x1000)
    rd, dd = rdata(rdata_va, imports, delay, clr, names_off)
    dd.update(dirs or {})
    vs_rd = rdata_vsize if rdata_vsize is not None else max(len(rd), 1)
    secs = [(text_name, 0x1000, len(text), text), (rdata_name, rdata_va, vs_rd, rd)]
    secs += [(n, rdata_va + align(vs_rd, 0x1000) + 0x1000 * i, 0, b"") for i, n in enumerate(extra)]
    table_off = LFANEW + 24 + opt_size
    raw = align(table_off + 40 * len(secs))
    body, table = bytearray(), bytearray()
    for name, va, vsize, data in secs:
        rawsize = align(len(data)) if data else 0
        rawptr = raw + len(body) if data else 0
        table += struct.pack("<8sIIIIIIHHI", name, vsize, va, rawsize, rawptr, 0, 0, 0, 0, 0x40000040)
        body += data.ljust(rawsize, b"\0")
    opt = bytearray(opt_size)
    struct.pack_into("<H", opt, 0, magic if magic is not None else (0x20B if plus else 0x10B))
    struct.pack_into("<I", opt, 16, 0x1000)                      # AddressOfEntryPoint
    struct.pack_into("<II", opt, 32, 0x1000, 0x200)              # SectionAlignment, FileAlignment
    struct.pack_into("<HH", opt, 40, *osv)                       # OperatingSystemVersion
    struct.pack_into("<HH", opt, 48, *ss)                        # SubsystemVersion
    struct.pack_into("<II", opt, 56, 0x3000 + 0x1000 * len(extra), raw)  # SizeOfImage, SizeOfHeaders
    struct.pack_into("<H", opt, 68, subsystem)
    struct.pack_into("<I", opt, 108 if plus else 92, nrva)       # NumberOfRvaAndSizes
    for i, (rva, size) in dd.items():
        struct.pack_into("<II", opt, (112 if plus else 96) + 8 * i, rva, size)
    f = dos()
    f += b"PE\0\0" + struct.pack("<HHIIIHH", machine, len(secs) if nsec is None else nsec, ts, 0, 0, opt_size, chars)
    f += opt + table
    f += bytes(raw - len(f))
    f += body
    return bytes(f[:cut] if cut is not None else f)


def ne(target: int, length: int = 0x40) -> bytes:
    h = bytearray(length)
    h[0:2] = b"NE"
    if length > 0x36:
        h[0x36] = target
    return bytes(dos() + h)


def sig_at_end(lfanew_from_end: int, tail: bytes = b"PE\0\0") -> bytes:
    """`tail` at the end of a 0x100-byte file, e_lfanew = file size - lfanew_from_end."""
    size = 0x100
    f = dos(lfanew=size - lfanew_from_end, size=size)
    f[size - lfanew_from_end:size - lfanew_from_end + len(tail)] = tail
    return bytes(f[:size])


SAMPLES = {
    # not an executable
    "gol.bin": b"",
    "un_octet.bin": b"M",
    "zm.bin": b"ZM" + bytes(62),
    "zip.bin": b"PK\x03\x04" + bytes(60),
    # MS-DOS (MZ without a valid new header)
    "mz_doar_semnatura.bin": b"MZ",
    "mz_dos.bin": bytes(dos(lfanew=0, size=0x40)) + b"\xB4\x4C\xCD\x21" + bytes(28),  # e_lfanew 0, then "exit" code
    "mz_lfanew_sub_0x40.bin": bytes(dos(lfanew=0x20, size=0x100)),
    "mz_lfanew_dupa_sfarsit.bin": bytes(dos(lfanew=0x10000, size=0x100)),
    "mz_lfanew_la_limita.bin": sig_at_end(4),       # e_lfanew = size - 4: exe_probe.py wants at least 5 bytes there
    "mz_semnatura_alta.bin": bytes(dos(size=0x100)[:LFANEW]) + b"XY\0\0" + bytes(0x7C),
    "mz_pe_fara_zerouri.bin": bytes(dos(size=0x100)[:LFANEW]) + b"PE\x01\0" + bytes(0x7C),
    # 16-bit (NE) and the other "new" headers
    "ne_windows.bin": ne(2),
    "ne_os2.bin": ne(1),
    "ne_tinta_necunoscuta.bin": ne(4),
    "ne_trunchiat.bin": ne(2, length=0x20),
    "le.bin": bytes(dos(size=0x100)[:LFANEW]) + b"LE\0\0" + bytes(0x7C),
    "lx.bin": bytes(dos(size=0x100)[:LFANEW]) + b"LX\0\0" + bytes(0x7C),
    # PE: architectures
    "pe32_x86_gui.bin": pe(chars=0x0122, imports=("kernel32.dll", "user32.dll", "d3d9.dll"), delay=("xinput1_3.dll",)),
    "pe32p_x64_consola.bin": pe(machine=0x8664, plus=True, chars=0x0022, subsystem=3, ss=(10, 0), osv=(10, 0),
                                 imports=("KERNEL32.dll",)),
    "pe_arm64.bin": pe(machine=0xAA64, plus=True, imports=("kernel32.dll",)),
    "pe_armnt.bin": pe(machine=0x01C4),
    "pe_ia64.bin": pe(machine=0x0200, plus=True),
    "pe_masina_necunoscuta.bin": pe(machine=0x01C0),
    "pe_dll.bin": pe(chars=0x2102, subsystem=2),
    "pe_subsistem_altul.bin": pe(subsystem=16, ss=(5, 1), osv=(4, 0)),
    # PE: broken headers
    "pe_magic_gresit.bin": pe(magic=0x0107),
    "pe_antet_trunchiat.bin": pe(cut=LFANEW + 4 + 10),
    "pe_lfanew_minus_5.bin": sig_at_end(5),          # PE\0\0 found, the file header is not in the file
    "pe_doar_magic.bin": pe(cut=LFANEW + 24 + 2),    # everything after the magic is missing: versions print "None"
    # PE: sections
    "pe_sectiuni_trunchiate.bin": pe(extra=(b".data", b".tls", b".reloc"), cut=LFANEW + 24 + 224 + 40 * 3 + 30),
    "pe_200_de_sectiuni.bin": pe(extra=tuple(b"s%d" % i for i in range(198))),
    "pe_nume_sectiuni_ciudate.bin": pe(text_name=b".t\xe9xt", rdata_name=b"12345678", extra=(b"UPX0",)),
    # PE: imports
    "pe_import_dupa_sfarsit.bin": pe(imports=("kernel32.dll",), delay=("d3d9.dll",), names_off=0x1000, rdata_vsize=0x1100),
    "pe_import_neterminat.bin": pe(imports=("kernel32.dll", "user32.dll"), cut=0x400 + 30),
    "pe_import_nume_zero.bin": pe(imports=("kernel32.dll", 0, "ddraw.dll")),
    "pe_import_rva_in_afara.bin": pe(imports=("kernel32.dll", 0x9000, "winmm.dll")),
    "pe_nrva_13.bin": pe(nrva=13, imports=("kernel32.dll",), delay=("d3d9.dll",), clr=0x1),
    "pe_nrva_urias.bin": pe(nrva=0xFFFFFFFF, imports=("kernel32.dll",)),
    # the C++ reader reads files in 64 KiB blocks: here .rdata starts at 0xFE00, the names at 0xFF50 (11 + 1 import
    # descriptors, 2 + 1 delay ones), 26 bytes each, so the 7th name (0xFFEC-0x10005) is cut by the block boundary 0x10000
    "pe_bloc_64k.bin": pe(text=b"\xC3" + bytes(0xFC00 - 1), imports=tuple("biblioteca_%02d_de_test.dll" % i for i in range(11)),
                          delay=("d3dx9_43.dll", "xinput1_3.dll")),
    # .NET (the CLR header decides, the PE header says x86)
    "net_anycpu.bin": pe(imports=("mscoree.dll",), clr=0x1),
    "net_32_preferat.bin": pe(imports=("mscoree.dll",), clr=0x20003),
    "net_32_preferat_fara_ilonly.bin": pe(imports=("mscoree.dll",), clr=0x20002),
    "net_32_cerut.bin": pe(imports=("mscoree.dll",), clr=0x3),
    "net_flaguri_zero.bin": pe(imports=("mscoree.dll",), clr=0x0),
    "net_x64.bin": pe(machine=0x8664, plus=True, chars=0x0022, clr=0x1),
    "net_arm64.bin": pe(machine=0xAA64, plus=True, clr=0x1),
    "net_clr_dupa_sfarsit.bin": pe(dirs={14: (0x2800, 72)}, rdata_vsize=0x1000),
}


def build():
    files = {name: data for name, data in SAMPLES.items()}
    expected = {name: probe(data) for name, data in files.items()}
    text = json.dumps({"comment": "written by tests/pe/make_corpus.py from tools/exe_probe.py; do not edit",
                       "files": expected}, indent=1, sort_keys=True, ensure_ascii=True) + "\n"
    return files, text


def main() -> int:
    check = "--check" in sys.argv[1:]
    files, text = build()
    bad = []
    for name, data in files.items():
        p = HERE / name
        if check:
            if not p.is_file() or p.read_bytes() != data:
                bad.append(name)
        else:
            p.write_bytes(data)
    exp = HERE / "expected.json"
    if check:
        if not exp.is_file() or exp.read_bytes().decode("utf-8") != text:
            bad.append("expected.json")
        on_disk = {p.name for p in HERE.glob("*.bin")}
        bad += sorted(f"{n} (not in SAMPLES)" for n in on_disk - set(files))
        print("OK: tests/pe is up to date" if not bad else "FAIL: tests/pe differs: " + ", ".join(bad))
        return 1 if bad else 0
    exp.write_bytes(text.encode("utf-8"))
    print(f"OK: {len(files)} samples + expected.json in tests/pe")
    return 0


if __name__ == "__main__":
    sys.exit(main())
