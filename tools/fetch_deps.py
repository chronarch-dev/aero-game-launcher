#!/usr/bin/env python3
"""Automatic download of the third-party libraries listed in deps.json, verified by SHA-256.

  list                     show what is pinned
  pin <name> <version> <url> [--commit <sha>]
                           download once, show the SHA-256 and write it into deps.json
                           (only after the author approved the library; prefer the official release
                           archive over GitHub's auto-generated ones, whose bytes can change)
  fetch                    download every pinned library, refuse any file whose SHA-256 differs,
                           and unpack it into its 'dest' folder (cached in .deps-cache/)
Nothing is ever executed from a downloaded archive, and paths inside archives are checked.
A 'dest' folder is replaced, so it must lie below third_party/, with no link on the way to it.
"""
import argparse, hashlib, io, json, os, re, shutil, sys, tarfile, urllib.request, zipfile
from pathlib import Path, PurePosixPath

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
DEPS = ROOT / "deps.json"
CACHE = ROOT / ".deps-cache"


def load():
    return json.loads(DEPS.read_text(encoding="utf-8"))


def download(url: str) -> bytes:
    if not url.startswith("https://"):
        sys.exit(f"only https downloads: {url}")
    req = urllib.request.Request(url, headers={"User-Agent": "aero-fetch-deps"})
    with urllib.request.urlopen(req, timeout=120) as r:
        return r.read()


def safe_member(name: str) -> bool:
    p = PurePosixPath(name.replace("\\", "/"))
    return not p.is_absolute() and ".." not in p.parts and ":" not in name


def is_link(p: Path) -> bool:
    return p.is_symlink() or getattr(os.path, "isjunction", lambda _: False)(p)


def safe_dest(root: Path, dest) -> Path:
    """Where a library goes: strictly below <root>/third_party. What is there now gets deleted, so anything else stops the whole run: an empty name, ".", "..",
    third_party itself, another drive, a whole path, a name Windows would read in another way ("...", "x."), a link on the way."""
    parts = dest.split("/") if isinstance(dest, str) else []
    if len(parts) < 2 or parts[0] != "third_party" or not all(re.fullmatch(r"[A-Za-z0-9_-]+(\.[A-Za-z0-9_-]+)*", p) for p in parts):
        sys.exit(f"unsafe dest {dest!r}: a folder below third_party/ was expected; nothing was changed")
    p = root
    for part in parts:
        p = p / part
        if is_link(p):
            sys.exit(f"unsafe dest {dest!r}: {p} is a link; nothing was changed")
    return p


def unpack(data: bytes, url: str, root: Path, dest):
    dest = safe_dest(root, dest)
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True)
    if url.endswith(".zip"):
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for m in z.infolist():
                if not safe_member(m.filename):
                    sys.exit(f"unsafe path in archive: {m.filename}")
            z.extractall(dest)
    else:
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            keep, skipped = [], []
            for m in t.getmembers():
                if not safe_member(m.name):
                    sys.exit(f"unsafe path in archive: {m.name}")
                if m.isfile() or m.isdir():
                    keep.append(m)
                else:
                    # links and devices are never created on disk (some release archives use symlinks in their docs)
                    skipped.append(m.name)
            if hasattr(tarfile, "data_filter"):
                t.extractall(dest, members=keep, filter="data")
            else:
                t.extractall(dest, members=keep)
            if skipped:
                print(f"      skipped {len(skipped)} link(s)/device(s), not extracted (e.g. {skipped[0]})")
    # single top folder -> flatten
    kids = list(dest.iterdir())
    if len(kids) == 1 and kids[0].is_dir():
        tmp = dest.with_name(dest.name + ".tmp")
        kids[0].rename(tmp)
        dest.rmdir()
        tmp.rename(dest)


def cmd_list():
    for d in load()["deps"]:
        state = f"{d['version']} sha256 {d['sha256'][:16]}…" if d.get("sha256") else "NOT PINNED"
        print(f"{d['name']:12s} {state:40s} {d['license']:28s} {d['purpose']}")


def cmd_pin(name, version, url, commit):
    data = load()
    d = next((x for x in data["deps"] if x["name"] == name), None)
    if not d:
        sys.exit(f"{name} is not in deps.json (add it there first, with the author's approval)")
    blob = download(url)
    d.update(version=version, url=url, sha256=hashlib.sha256(blob).hexdigest(), commit=commit or d.get("commit", ""))
    DEPS.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8")
    print(f"pinned {name} {version}: sha256 {d['sha256']} ({len(blob)} bytes)")


def cmd_fetch():
    deps = load()["deps"]
    for d in deps:  # all of them, before anything is downloaded or replaced
        safe_dest(ROOT, d.get("dest"))
    CACHE.mkdir(exist_ok=True)
    bad = 0
    for d in deps:
        if not d.get("sha256"):
            print(f"SKIP  {d['name']}: not pinned yet")
            continue
        cached = CACHE / f"{d['name']}-{d['version']}-{d['sha256'][:12]}"
        blob = cached.read_bytes() if cached.exists() else download(d["url"])
        got = hashlib.sha256(blob).hexdigest()
        if got != d["sha256"]:
            print(f"FAIL  {d['name']}: SHA-256 {got} differs from the pinned {d['sha256']} - refused")
            bad += 1
            continue
        cached.write_bytes(blob)
        unpack(blob, d["url"], ROOT, d["dest"])
        print(f"OK    {d['name']} {d['version']} -> {d['dest']}")
    sys.exit(1 if bad else 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    sp.add_parser("list")
    p = sp.add_parser("pin")
    p.add_argument("name"); p.add_argument("version"); p.add_argument("url"); p.add_argument("--commit")
    sp.add_parser("fetch")
    a = ap.parse_args()
    if a.cmd == "list":
        cmd_list()
    elif a.cmd == "pin":
        cmd_pin(a.name, a.version, a.url, a.commit)
    else:
        cmd_fetch()


if __name__ == "__main__":
    main()
