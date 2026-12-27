#!/usr/bin/env python3
"""tools/fetch_deps.py unpack(): links are skipped (never created), unsafe paths abort, and only a folder below third_party/ is ever replaced.
Works on a made-up project in a temporary folder of its own; the real project is never given to it.
Run: python tests/tools/test_fetch_deps.py  (exit code 0 = OK)"""
import io, os, shutil, sys, tarfile, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import fetch_deps  # noqa: E402

GOOD = [("pkg/src/x.c", "file", b"int x;")]


def tar_with(entries):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w:gz") as t:
        for name, kind, payload in entries:
            ti = tarfile.TarInfo(name)
            if kind == "file":
                ti.size = len(payload)
                t.addfile(ti, io.BytesIO(payload))
            else:
                ti.type = tarfile.SYMTYPE
                ti.linkname = payload
                t.addfile(ti)
    return b.getvalue()


def aborts(blob, root, dest, why):
    try:
        fetch_deps.unpack(blob, "x.tar.gz", root, dest)
    except SystemExit as e:
        return why in str(e)
    return False


def everything(base):
    """each file below the test's folder, with what is in it"""
    return {p.relative_to(base).as_posix(): p.read_bytes() for p in sorted(base.rglob("*")) if p.is_file()}


def link(where, to):
    if sys.platform == "win32":
        import _winapi
        _winapi.CreateJunction(str(to), str(where))  # needs no administrator, unlike a symbolic link
    else:
        os.symlink(to, where, target_is_directory=True)


def main() -> int:
    base = Path(tempfile.mkdtemp(prefix="aero-fetch-")).resolve()
    try:
        checks = []
        root = base / "up" / "project"  # one more folder above it: ".." is the test's too
        for name in ("up/above.txt", "up/project/README.md", "up/project/src/main.c", "up/project/third_party/other/o.c", "up/project/third_party/a/old.c", "outside/keep.txt"):
            (base / name).parent.mkdir(parents=True, exist_ok=True)
            (base / name).write_bytes(name.encode())
        fetch_deps.unpack(tar_with(GOOD + [("pkg/evil", "sym", "../../../../Windows")]), "x.tar.gz", root, "third_party/a")
        d1 = root / "third_party" / "a"
        checks.append(("regular file kept", (d1 / "src" / "x.c").read_bytes() == b"int x;"))
        checks.append(("symlink not created", not (d1 / "evil").exists() and not (d1 / "evil").is_symlink()))
        checks.append(("the old version replaced", not (d1 / "old.c").exists()))
        checks.append(("../ refused", aborts(tar_with([("../outside.txt", "file", b"no")]), root, "third_party/b", "unsafe path")))
        checks.append(("nothing written outside", not (root / "third_party" / "outside.txt").exists()))
        checks.append(("absolute path refused", aborts(tar_with([("/abs.txt", "file", b"no")]), root, "third_party/c", "unsafe path")))

        link(root / "third_party" / "away", base / "outside")
        before = everything(base)
        whole = {"up/above.txt", "up/project/README.md", "up/project/src/main.c", "up/project/third_party/other/o.c", "up/project/third_party/a/src/x.c", "outside/keep.txt"}
        checks.append(("the made-up project is whole", whole <= set(before)))
        bad = [None, 5, "", ".", "..", "third_party", "third_party/", "third_party/.", "third_party/..", "third_party/...", "third_party/a.", "third_party/a ", "third_party//a",
               "third_party/../src", "third_party/a/../../src", "third_party\\a", "third_party\\..\\src", "src", "./third_party/a", "/third_party/a", "Z:third_party/a", "Z:/third_party/a",
               (root / "third_party" / "a").as_posix(), str(root / "third_party" / "a"), "third_party/away", "third_party/away/sub"]
        for dest in bad:
            checks.append((f"dest {str(dest).replace(str(base), '<temp>')!r} refused", aborts(tar_with(GOOD), root, dest, "unsafe dest")))
        checks.append(("and not one file changed", everything(base) == before))
        for name, ok in checks:
            print(("OK   " if ok else "FAIL ") + name)
        print(f"{sum(ok for _, ok in checks)} of {len(checks)}")
        return 0 if all(ok for _, ok in checks) else 1
    finally:
        shutil.rmtree(base, ignore_errors=True)  # a link in it is removed as a link


if __name__ == "__main__":
    sys.exit(main())
