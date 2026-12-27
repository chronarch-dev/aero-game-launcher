#!/usr/bin/env python3
"""Update packages made by tools/agupdate.py itself, for AeroTests: what the tool signs is checked in C++
(tests/test_update.cpp).

  python tests/update/make_packages.py           writes tests/update/*.agupdate and tests/update/expected.json
  python tests/update/make_packages.py --check   exit code 1 if a file on disk differs from what would be written

The key is the public test vector of RFC 8032 (section 7.1, TEST 1): everyone knows its private half, so no launcher build
trusts it (the real key exists only encrypted on the owner's PC and in the repository's secrets). The good packages come from
agupdate.pack() itself; each broken one is a good one rebuilt as a valid ZIP with exactly one thing changed, so the launcher
meets the intended fault and not a CRC error. expected.json says, per package, what agupdate.verify() answers and what the
launcher must answer ("ok", "damaged", "not_ours": aero::update::Problema). Working files go to out/tests_update/ (ignored by git).
"""
import argparse, base64, io, json, sys, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import agupdate  # noqa: E402
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey  # noqa: E402

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

# RFC 8032, 7.1, TEST 1 (public test vector)
SEED = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
PUB = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
agupdate.load_private = lambda: Ed25519PrivateKey.from_private_bytes(SEED)  # pack() signs with the test key, nothing else

WORK = ROOT / "out" / "tests_update"
SRC = WORK / "src"
FILES = {
    "app/AeroGame.exe": b"MZ test launcher (not a program)",
    "app/AeroUpdater.exe": b"MZ test updater (not a program)",
    "app/lang/ro.json": '{"hello": "salut, ăâîșț"}\n'.encode("utf-8"),
}
# the shape of changelog/<tag>.json (the release workflow packs that file): label, note, sections [{title, lines}]
CHANGELOG = json.dumps({"label": "V1.0 Build 5 (ALEXANDRIA)", "note": "",
                        "sections": [{"title": "New", "lines": ["Test package"]}, {"title": "Stability", "lines": []}]},
                       indent=1).encode("utf-8")

# the three versions of states.json (tests/test_stari.cpp): A = the old one, B = the update, C = the installer's. Each file says whose it is
STATE_FILES = {"u": "AeroUpdater.exe", "w": "app/comun.dll", "v": "app/doar_in_A.dll", "n": "app/doar_in_B.dll", "c": "app/doar_in_C.dll",
               "e": "AeroGame.exe"}
STATE_VERSIONS = {"A": (11, "uwve"), "B": (12, "uwne"), "C": (13, "uwce")}


def pack(out: Path, arch="x64", build=5, rev=0, min_build=0, product=None, omit=(), changelog=True, files=None) -> bytes:
    src = SRC if not omit and files is None else WORK / ("src_" + out.stem)  # other files: a source folder of its own
    for rel, data in (files or FILES).items():
        if rel in omit:
            continue
        p = src / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    cl = WORK / "changelog.json"
    cl.write_bytes(changelog if isinstance(changelog, bytes) else CHANGELOG)
    a =argparse.Namespace(dir=str(src), out=str(out), version="V1.0", build=str(build), rev=str(rev), name="ALEXANDRIA",
                           channel="stable", arch=arch, min_build=str(min_build), changelog=str(cl) if changelog else None)
    old = agupdate.PRODUCT
    agupdate.PRODUCT = product or old
    try:
        agupdate.pack(a)
    finally:
        agupdate.PRODUCT = old
    return out.read_bytes()


def rebuild(data: bytes, change=lambda n, b: b, add=()) -> bytes:
    """The package again, entry by entry like pack() writes it; change(name, bytes) -> new bytes, or None to drop the entry."""
    src = zipfile.ZipFile(io.BytesIO(data))
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
        def put(name, b):
            zi = zipfile.ZipInfo(name, agupdate.FIXED_TIME)
            zi.compress_type = zipfile.ZIP_STORED
            z.writestr(zi, b)
        for n in src.namelist():
            b = change(n, src.read(n))
            if b is not None:
                put(n, b)
        for n, b in add:
            put(n, b)
    return out.getvalue()


def flip(b: bytes, i: int = 10) -> bytes:
    return b[:i] + bytes([b[i] ^ 1]) + b[i + 1:]


def build(work: Path) -> dict:
    work.mkdir(parents=True, exist_ok=True)
    ok64 = pack(work / "ok_x64.agupdate")
    fara_cl = pack(work / "fara_changelog.agupdate", build=6, changelog=False)
    p = {
        "fara_changelog.agupdate": (fara_cl, "ok"),
        # the changelog is shown before the install: it is signed through the manifest like the files
        "changelog_modificat.agupdate": (rebuild(ok64, lambda n, b: b.replace(b"Test package", b"Free coins!!")
                                                 if n == "changelog.json" else b), "damaged"),
        "changelog_lipsa.agupdate": (rebuild(ok64, lambda n, b: None if n == "changelog.json" else b), "damaged"),
        "changelog_nesemnat.agupdate": (rebuild(fara_cl, add=[("changelog.json", CHANGELOG)]), "damaged"),
        "ok_x64.agupdate": (ok64, "ok"),
        "ok_x86.agupdate": (pack(work / "ok_x86.agupdate", arch="x86"), "ok"),
        "min_build_3.agupdate": (pack(work / "min_build_3.agupdate", build=7, rev=1, min_build=3), "ok"),
        # a newer version without app/lang/ro.json: installed over the one above, the file must leave (into the backup)
        "fara_lang.agupdate": (pack(work / "fara_lang.agupdate", build=9, omit=("app/lang/ro.json",)), "ok"),
        "alt_produs.agupdate": (pack(work / "alt_produs.agupdate", product="Another Launcher"), "not_ours"),
        "nu_e_zip.agupdate": (b"This is not an update package.\n", "not_ours"),
        "fara_semnatura.agupdate": (rebuild(ok64, lambda n, b: None if n == "manifest.sig" else b), "not_ours"),
        "semnatura_stricata.agupdate": (rebuild(ok64, lambda n, b: flip(b) if n == "manifest.sig" else b), "damaged"),
        "manifest_modificat.agupdate": (rebuild(ok64, lambda n, b: b.replace(b'"build": 5', b'"build": 9')
                                                if n == "manifest.json" else b), "damaged"),
        "fisier_modificat.agupdate": (rebuild(ok64, lambda n, b: flip(b, 3) if n == "files/app/AeroUpdater.exe" else b), "damaged"),
        "fisier_lipsa.agupdate": (rebuild(ok64, lambda n, b: None if n == "files/app/AeroUpdater.exe" else b), "damaged"),
        "fisier_in_plus.agupdate": (rebuild(ok64, add=[("files/app/extra.dll", b"MZ not in the manifest")]), "damaged"),
        "cale_nesigura.agupdate": (rebuild(ok64, add=[("files/../evil.dll", b"MZ outside")]), "damaged"),
        "intrare_necunoscuta.agupdate": (rebuild(ok64, add=[("readme.txt", b"an entry the format does not have")]), "damaged"),
    }
    for v, (number, letters) in STATE_VERSIONS.items():
        name = f"state_{v.lower()}.agupdate"
        p[name] = (pack(work / name, build=number, files={STATE_FILES[x]: (x + v).encode() for x in letters},
                        changelog=CHANGELOG.replace(b"Build 5", b"Build %d" % number)), "ok")
    assert b'"build": 9' in rebuild(ok64, lambda n, b: b.replace(b'"build": 5', b'"build": 9') if n == "manifest.json" else b)
    assert b"Free coins!!" in p["changelog_modificat.agupdate"][0] and len(b"Free coins!!") == len(b"Test package")
    return p


def limits(work: Path) -> None:
    """The launcher's limits (src/update/AgUpdate.h): the tool makes a package at each of them, refuses one over, and says so of one
    made by a tool that did not know them."""
    longest = "d" * 59 + "/ă.x"  # 64 bytes in UTF-8
    assert len(longest.encode("utf-8")) == 64
    pack(work / "limit_ok.agupdate", files={longest: b"x"}, build=65535, rev=999, min_build=65535)
    pub_b64 = base64.b64encode(PUB).decode()
    if agupdate.verify(str(work / "limit_ok.agupdate"), pub_b64):
        sys.exit("FAIL: a package at the limits is refused")
    known = agupdate.MAX_PATH_BYTES, agupdate.MAX_BUILD, agupdate.MAX_REV
    for name, k in (("limit_path", {"files": {"d" + longest: b"x"}}), ("limit_build", {"build": 65536}), ("limit_rev", {"rev": 1000}),
                    ("limit_min_build", {"min_build": 65536})):
        out = work / (name + ".agupdate")
        try:
            pack(out, **k)
        except SystemExit:
            pass
        else:
            sys.exit(f"FAIL {name}: agupdate.pack made a package the launcher refuses")
        agupdate.MAX_PATH_BYTES = agupdate.MAX_BUILD = agupdate.MAX_REV = 1 << 20
        try:
            pack(out, **k)
        finally:
            agupdate.MAX_PATH_BYTES, agupdate.MAX_BUILD, agupdate.MAX_REV = known
        if len(agupdate.verify(str(out), pub_b64)) != 1:
            sys.exit(f"FAIL {name}: agupdate.verify does not see it")
    # the person's data and the transaction's folders are never packed, whatever the letters; a name that only begins the same is
    for name in (*agupdate.RESERVED, "Data"):
        try:
            pack(work / "reserved.agupdate", files={name + "/x": b"x"})
        except SystemExit:
            continue
        sys.exit(f"FAIL {name}: agupdate.pack made a package the launcher refuses")
    pack(work / "not_reserved.agupdate", files={"database/x": b"x", "app/data/x": b"x"})


def expected_for(packages: dict, folder: Path) -> str:
    pub_b64 = base64.b64encode(PUB).decode()
    files = {}
    for name, (data, launcher) in packages.items():
        problems = agupdate.verify(str(folder / name), pub_b64)
        if (launcher == "ok") != (not problems):
            sys.exit(f"FAIL {name}: agupdate.verify says {problems or 'VALID'}, but the launcher is expected to say {launcher}")
        e = {"launcher": launcher, "python": problems}
        if launcher == "ok":
            with zipfile.ZipFile(folder / name) as z:
                e["manifest"] = json.loads(z.read("manifest.json"))
                e["has_changelog"] = "changelog.json" in z.namelist()
        files[name] = e
    return json.dumps({"comment": "written by tests/update/make_packages.py with tools/agupdate.py; do not edit",
                       "public_key": PUB.hex(), "files": files}, indent=1, sort_keys=True, ensure_ascii=True) + "\n"


def main() -> int:
    check = "--check" in sys.argv[1:]
    work = WORK / ("check" if check else "made")
    packages = build(work)
    limits(work)
    folder = work if check else HERE
    if check:
        for name, (data, _) in packages.items():
            (work / name).write_bytes(data)
    else:
        for name, (data, _) in packages.items():
            (HERE / name).write_bytes(data)
    text = expected_for(packages, folder)
    if not check:
        (HERE / "expected.json").write_bytes(text.encode("utf-8"))
        print(f"OK: {len(packages)} packages + expected.json in tests/update")
        return 0
    bad = [n for n, (data, _) in packages.items() if not (HERE / n).is_file() or (HERE / n).read_bytes() != data]
    exp = HERE / "expected.json"
    if not exp.is_file() or exp.read_bytes().decode("utf-8") != text:
        bad.append("expected.json")
    bad += sorted(f"{p.name} (not made here)" for p in HERE.glob("*.agupdate") if p.name not in packages)
    print("OK: tests/update is up to date" if not bad else "FAIL: tests/update differs: " + ", ".join(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
