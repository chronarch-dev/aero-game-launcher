#!/usr/bin/env python3
"""Exploratores program keys and Explorator codes.

The program was first called "Insider". The internal names stay (this file, INSIDER_KEY, AERO_INSIDER_KEY, InsiderKey.h and the
signed prefix AGL-INSIDER-v1): codes are signed with them and the secrets are stored under those names.

  keygen                    new Ed25519 key pair: PRIVATE (PKCS#8, base64) -> Cloudflare Pages secret INSIDER_KEY;
                            PUBLIC (raw, base64 + C array) -> src/update/InsiderKey.h in the launcher
  keygen --out <file>       same, but the PRIVATE key goes only to <file> (not printed); then encrypt it and delete the file
  issue --id N --lvl beta|alpha [--key-file <file>]   (or the key in the environment variable AERO_INSIDER_KEY)
                            issue a code locally, exactly as the website does (for the maintainer's own test machines)
  verify <code> --pub <b64> check a code the way the launcher does (prints id, level, issue date)

A code is "AGL1.<payload>.<signature>" (base64url). Signature: Ed25519 over b"AGL-INSIDER-v1\\n" + payload (as text).
Codes are issued when an Explorator application is accepted.
level beta -> Beta + Pre-release channels; level alpha -> Alpha too. Without a valid code the launcher offers Stable only.
"""
import argparse, base64, json, sys

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives import serialization

PREFIX = b"AGL-INSIDER-v1\n"


def unb64u(s):
    return base64.urlsafe_b64decode(s + "=" * (-len(s) % 4))


def b64u(b):
    return base64.urlsafe_b64encode(b).decode().rstrip("=")


def issue(id_, lvl, key_file=None):
    import datetime as dt, os
    raw = open(key_file, encoding="utf-8").read() if key_file else os.environ.get("AERO_INSIDER_KEY", "")
    if not raw.strip():
        raise SystemExit("no key: --key-file or AERO_INSIDER_KEY")
    der = base64.b64decode(raw.strip())
    key = serialization.load_der_private_key(der, password=None)
    payload = b64u(json.dumps({"id": id_, "lvl": lvl, "iat": dt.date.today().isoformat()}, separators=(",", ":")).encode())
    return f"AGL1.{payload}.{b64u(key.sign(PREFIX + payload.encode()))}"


def keygen(out=None):
    k = Ed25519PrivateKey.generate()
    der = k.private_bytes(serialization.Encoding.DER, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
    if out:
        with open(out, "w", encoding="utf-8") as f:
            f.write(base64.b64encode(der).decode() + "\n")
    pub = k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    if out:
        print(f"PRIVATE: written to {out} (not printed). Encrypt it now, and delete the file.")
    else:
        print("PRIVATE (Cloudflare Pages secret INSIDER_KEY; keep an offline copy; never commit):")
        print(base64.b64encode(der).decode())
    print("PUBLIC (launcher, src/update/InsiderKey.h):")
    print(base64.b64encode(pub).decode())
    print("C array: {" + ", ".join(f"0x{x:02x}" for x in pub) + "}")


def verify(code, pub_b64):
    try:
        tag, payload, sig = code.strip().split(".")
        assert tag == "AGL1"
        Ed25519PublicKey.from_public_bytes(base64.b64decode(pub_b64)).verify(unb64u(sig), PREFIX + payload.encode())
        d = json.loads(unb64u(payload))
        assert d.get("lvl") in ("beta", "alpha")
        return d
    except Exception:  # noqa: BLE001
        return None


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    kg = sp.add_parser("keygen"); kg.add_argument("--out")
    i = sp.add_parser("issue"); i.add_argument("--id", type=int, required=True); i.add_argument("--lvl", choices=["beta", "alpha"], required=True)
    i.add_argument("--key-file")
    v = sp.add_parser("verify"); v.add_argument("code"); v.add_argument("--pub", required=True)
    a = ap.parse_args()
    if a.cmd == "keygen":
        keygen(a.out)
    elif a.cmd == "issue":
        print(issue(a.id, a.lvl, a.key_file))
    else:
        d = verify(a.code, a.pub)
        print("VALID " + json.dumps(d) if d else "INVALID")
        sys.exit(0 if d else 1)
