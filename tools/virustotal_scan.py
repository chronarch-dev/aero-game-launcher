#!/usr/bin/env python3
"""Sends the files of a release to VirusTotal (public API, free for free software; needs env VT_API_KEY).

  upload <file> [...]     (release workflow) send the release files to VirusTotal
Without VT_API_KEY it skips cleanly (exit 0), so releases never block on it.
Public API limits: 4 requests per minute, 500 per day -> one request every 16 seconds.
A detection on a brand-new, unsigned executable is usually a false positive: the author reports it to the
antivirus vendor.
"""
import argparse, json, mimetypes, os, sys, time, urllib.error, urllib.request, uuid
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

API = "https://www.virustotal.com/api/v3"
PAUSE = 16


def key():
    k = os.environ.get("VT_API_KEY", "").strip()
    if not k:
        print("VirusTotal: VT_API_KEY is not set, skipped")
        sys.exit(0)
    return k


def call(method, path, k, body=None, ctype=None):
    req = urllib.request.Request(API + path, data=body, method=method, headers={"x-apikey": k, "accept": "application/json"})
    if ctype:
        req.add_header("Content-Type", ctype)
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return r.status, json.load(r)
    except urllib.error.HTTPError as e:
        return e.code, {}


def upload(files):
    k = key()
    for f in files:
        p = Path(f)
        if p.stat().st_size > 32 * 1024 * 1024:
            st, j = call("GET", "/files/upload_url", k)
            url = j.get("data", "")
            time.sleep(PAUSE)
        else:
            url = API + "/files"
        b = uuid.uuid4().hex
        body = (f"--{b}\r\nContent-Disposition: form-data; name=\"file\"; filename=\"{p.name}\"\r\n"
                f"Content-Type: {mimetypes.guess_type(p.name)[0] or 'application/octet-stream'}\r\n\r\n").encode() + p.read_bytes() + f"\r\n--{b}--\r\n".encode()
        req = urllib.request.Request(url, data=body, method="POST", headers={"x-apikey": k, "Content-Type": f"multipart/form-data; boundary={b}"})
        try:
            with urllib.request.urlopen(req, timeout=300) as r:
                print(f"uploaded {p.name}: {json.load(r)['data']['id']}")
        except urllib.error.HTTPError as e:
            print(f"WARN upload {p.name}: HTTP {e.code}")
        time.sleep(PAUSE)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    u = sp.add_parser("upload"); u.add_argument("files", nargs="+")
    upload(ap.parse_args().files)


if __name__ == "__main__":
    main()
