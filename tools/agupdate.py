#!/usr/bin/env python3
"""Aero Game Launcher - .agupdate packages (reference implementation).

Commands
  keygen [--out <file>]          new Ed25519 key pair (base64). With --out the private key goes only to <file>. Private key -> GitHub secret
                                 AERO_SIGNING_KEY; public key -> src/update/PublicKey.h
  pack  <dir> <out.agupdate> --version V1.0 --build 1 [--rev 0] --name ALEXANDRIA
        --channel stable --arch x64 [--min-build 0]
                                 sign with the key in env AERO_SIGNING_KEY (base64, 32-byte seed)
  verify <file.agupdate> --pub <base64>
                                 check signature, hashes and paths; exit code 0 = valid

Format: ZIP (stored, no compression) containing manifest.json, manifest.sig, changelog.json (optional)
and files/<relative path>. manifest.sig = Ed25519 (RFC 8032) signature over the exact bytes of
manifest.json. The changelog is signed too: when the package has one, the manifest says its size and
SHA-256 ("changelog": {"size", "sha256"}); a changelog the manifest does not list, or one that differs,
makes the package invalid (the launcher shows it as "what this version brings" before installing).
The launcher (C++, Monocypher optional/monocypher-ed25519.c: crypto_ed25519_check)
must accept exactly what this tool produces.
"""
import argparse, base64, hashlib, json, os, sys, zipfile
from pathlib import Path, PurePosixPath

# Windows consoles and pipes default to a legacy code page: always print UTF-8
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

try:
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
    from cryptography.hazmat.primitives import serialization
except ImportError:  # pragma: no cover
    sys.exit("this Python has no 'cryptography' package, and packages are signed with it")

PRODUCT = "Aero Game Launcher"
MAX_FILES = 20000
MAX_TOTAL = 2 * 1024 ** 3          # 2 GiB uncompressed
FIXED_TIME = (2020, 1, 1, 0, 0, 0)  # deterministic ZIP timestamps
# The launcher's own limits (src/update/AgUpdate.h: kMaxCaleInPachet, kBuildMaxim, kRevMaxim): how long the launcher's folder may be is
# counted from them, so a package over them is never made
MAX_PATH_BYTES = 64                # a file's path inside the package, UTF-8
MAX_BUILD = 65535                  # a part of the exe's version is 16 bits
MAX_REV = 999


def b64(b: bytes) -> str:
    return base64.b64encode(b).decode()


def keygen(out=None) -> None:
    k = Ed25519PrivateKey.generate()
    seed = k.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
    pub = k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    if out:
        # the private key goes only to the file, to be encrypted at once; it is never printed
        with open(out, "w", encoding="utf-8") as f:
            f.write(b64(seed) + "\n")
        print(f"PRIVATE: written to {out} (not printed). Encrypt it now, and delete the file.")
    else:
        print("PRIVATE (GitHub secret AERO_SIGNING_KEY, keep an offline copy, never commit):")
        print(b64(seed))
    print("PUBLIC (src/update/PublicKey.h):")
    print(b64(pub))
    print("C array: {" + ", ".join(f"0x{x:02x}" for x in pub) + "}")


def load_private() -> Ed25519PrivateKey:
    v = os.environ.get("AERO_SIGNING_KEY", "").strip()
    if not v:
        sys.exit("AERO_SIGNING_KEY is not set")
    seed = base64.b64decode(v)
    if len(seed) != 32:
        sys.exit("AERO_SIGNING_KEY must be a base64 32-byte Ed25519 seed")
    return Ed25519PrivateKey.from_private_bytes(seed)


def safe_rel(p: str) -> bool:
    if not p or p.startswith(("/", "\\")) or "\\" in p or ":" in p:
        return False
    parts = PurePosixPath(p).parts
    return all(x not in ("", ".", "..") for x in parts)


# The person's data and the transaction's own folders (src/update/Tranzactie.cpp, CaleRezervata): the launcher refuses a package that has one of them, but
# only when it installs it, so such a package is never made
RESERVED = ("data", "portable.flag", ".aero-new", ".aero-old", ".aero-new-prev", ".aero-old-prev")


def reserved(p: str) -> bool:
    return p.split("/", 1)[0].lower() in RESERVED


def over_limits(build, rev, min_build, paths) -> list:
    """What the launcher would refuse as too large or too long (empty = nothing)."""
    out = [f"{name} out of range (0-{top}): {n}" for name, n, top in
           (("build", build, MAX_BUILD), ("rev", rev, MAX_REV), ("min_build", min_build, MAX_BUILD))
           if not (type(n) is int and 0 <= n <= top)]
    return out + [f"path too long ({len(p.encode('utf-8'))} bytes, at most {MAX_PATH_BYTES}): {p}" for p in paths
                  if len(p.encode("utf-8")) > MAX_PATH_BYTES]


def pack(a) -> None:
    src = Path(a.dir)
    if not src.is_dir():
        sys.exit(f"not a directory: {src}")
    files = []
    for f in sorted(p for p in src.rglob("*") if p.is_file()):
        if f.is_symlink():
            sys.exit(f"symlink not allowed: {f}")
        rel = f.relative_to(src).as_posix()
        if not safe_rel(rel):
            sys.exit(f"unsafe path: {rel}")
        if reserved(rel):
            sys.exit(f"not a file of the program (is this a folder where the launcher has run?): {rel}")
        data = f.read_bytes()
        files.append({"path": rel, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()})
    if not files:
        sys.exit("no files to pack")
    over = over_limits(int(a.build), int(a.rev), int(a.min_build), [f["path"] for f in files])
    if over:
        sys.exit("\n".join(over))
    manifest = {
        "product": PRODUCT, "format": 1,
        "version": a.version, "build": int(a.build), "rev": int(a.rev), "name": a.name,
        "channel": a.channel, "arch": a.arch, "min_windows": "6.1", "min_build": int(a.min_build),
        "files": files,
    }
    changelog = Path(a.changelog).read_bytes() if a.changelog else None
    if changelog is not None:
        json.loads(changelog.decode("utf-8"))  # a changelog that is not JSON is a mistake: stop here, not in the launcher
        manifest["changelog"] = {"size": len(changelog), "sha256": hashlib.sha256(changelog).hexdigest()}
    mbytes = json.dumps(manifest, ensure_ascii=False, indent=1, sort_keys=True).encode("utf-8")
    sig = load_private().sign(mbytes)
    out = Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
        def put(name, data):
            zi = zipfile.ZipInfo(name, FIXED_TIME)
            zi.compress_type = zipfile.ZIP_STORED
            z.writestr(zi, data)
        put("manifest.json", mbytes)
        put("manifest.sig", sig)
        if changelog is not None:
            put("changelog.json", changelog)
        for fe in files:
            put("files/" + fe["path"], (src / fe["path"]).read_bytes())
    print(f"{out}  ({len(files)} files, sha256 {hashlib.sha256(out.read_bytes()).hexdigest()})")


def verify(path: str, pub_b64: str) -> list:
    """Return a list of problems (empty = valid)."""
    problems = []
    try:
        pub = Ed25519PublicKey.from_public_bytes(base64.b64decode(pub_b64))
    except Exception as e:  # noqa: BLE001
        return [f"bad public key: {e}"]
    try:
        z = zipfile.ZipFile(path)
    except Exception as e:  # noqa: BLE001
        return [f"not a valid package: {e}"]
    with z:
        names = z.namelist()
        if len(names) != len(set(names)):
            problems.append("duplicate entries")
        if len(names) > MAX_FILES + 3:
            problems.append("too many entries")
        for n in names:
            if not (n in ("manifest.json", "manifest.sig", "changelog.json") or (n.startswith("files/") and safe_rel(n[6:]))):
                problems.append(f"unexpected or unsafe entry: {n}")
        if "manifest.json" not in names or "manifest.sig" not in names:
            return problems + ["manifest or signature missing"]
        mbytes = z.read("manifest.json")
        try:
            pub.verify(z.read("manifest.sig"), mbytes)
        except Exception:  # noqa: BLE001
            return problems + ["SIGNATURE INVALID"]
        m = json.loads(mbytes)
        if m.get("product") != PRODUCT:
            problems.append("wrong product")
        problems += over_limits(m.get("build"), m.get("rev", 0), m.get("min_build", 0), [fe.get("path", "") for fe in m.get("files", [])])
        cl = m.get("changelog")
        if "changelog.json" in names:
            data = z.read("changelog.json")
            if not isinstance(cl, dict):
                problems.append("changelog not signed")
            elif len(data) != cl.get("size") or hashlib.sha256(data).hexdigest() != cl.get("sha256"):
                problems.append("changelog hash/size mismatch")
        elif cl is not None:
            problems.append("missing changelog")
        total = 0
        listed = set()
        for fe in m.get("files", []):
            p = fe.get("path", "")
            listed.add("files/" + p)
            if not safe_rel(p):
                problems.append(f"unsafe path in manifest: {p}")
                continue
            info = z.getinfo("files/" + p) if ("files/" + p) in names else None
            if info is None:
                problems.append(f"missing file: {p}")
                continue
            total += info.file_size
            if info.file_size != fe.get("size") or hashlib.sha256(z.read(info)).hexdigest() != fe.get("sha256"):
                problems.append(f"hash/size mismatch: {p}")
        extra = {n for n in names if n.startswith("files/")} - listed
        if extra:
            problems.append(f"files not in manifest: {sorted(extra)[:5]}")
        if total > MAX_TOTAL:
            problems.append("package too large")
    return problems


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    sp.add_parser("keygen").add_argument("--out", help="write the private key to this file instead of printing it")
    p = sp.add_parser("pack")
    p.add_argument("dir"); p.add_argument("out")
    p.add_argument("--version", required=True); p.add_argument("--build", required=True)
    p.add_argument("--rev", default="0"); p.add_argument("--name", required=True)
    p.add_argument("--channel", required=True, choices=["stable", "beta", "alpha"])
    p.add_argument("--arch", required=True, choices=["x86", "x64"])
    p.add_argument("--min-build", default="0"); p.add_argument("--changelog")
    v = sp.add_parser("verify")
    v.add_argument("file"); v.add_argument("--pub", required=True)
    a = ap.parse_args()
    if a.cmd == "keygen":
        keygen(a.out)
    elif a.cmd == "pack":
        pack(a)
    else:
        probs = verify(a.file, a.pub)
        print("VALID" if not probs else "\n".join(probs))
        sys.exit(1 if probs else 0)


if __name__ == "__main__":
    main()
