#!/usr/bin/env python3
"""latest-beta.json, here in tests/update: the file that the launcher asks the site for, as tools/new_release.py itself writes it. AeroTests reads it, so the two cannot come apart.

  python tests/update/make_feed.py            write it
  python tests/update/make_feed.py --check    is it still what new_release.py writes? (0 = yes, 1 = no)
"""
import importlib.util
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "latest-beta.json"


def feed() -> str:
    spec = importlib.util.spec_from_file_location("new_release", HERE.parent.parent / "tools" / "new_release.py")
    nr = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(nr)
    d = {"version": "V1.0", "build": 5, "rev": 0, "name": "SAMPLE", "type": "beta", "channel": "beta", "date": "2026-12-26",
         "sections": [{"title": "New", "lines": ["A sample for the tests, never published."]}]}
    d["label"], d["tag"] = nr.label(d), nr.make_tag(d["version"], d["build"], d["rev"])
    d["files"] = nr.file_names(d["version"], d["build"], d["rev"], d["name"], d["type"])
    d["sha256"] = {f: f"{i:x}" * 64 for i, f in enumerate(d["files"], 10)}
    d["size"] = {f: 1000 + i for i, f in enumerate(d["files"])}
    return json.dumps(nr.latest([d])["beta"], ensure_ascii=False, indent=1) + "\n"


def main() -> int:
    said = feed()
    if "--check" not in sys.argv[1:]:
        OUT.write_text(said, encoding="utf-8", newline="\n")
        print(f"{OUT.name}: written")
        return 0
    same = OUT.is_file() and OUT.read_text(encoding="utf-8") == said
    print(f"{OUT.name}: " + ("OK" if same else "not what tools/new_release.py writes now: python tests/update/make_feed.py"))
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
