#!/usr/bin/env python3
"""The channel of a version, from the end of its label. The rule is written in tools/changelog_registry.py; tools/new_release.py asks that one, and
msbuild/Aero.targets, which cannot, has its own patterns: here the three are asked the same things.

  python tests/tools/test_channels.py        0 = they agree, 1 = a problem was found
"""
import importlib.util, re, sys
from html import unescape
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
bad = []


def check(ok, what):
    print(("OK    " if ok else "FAIL  ") + what)
    if not ok:
        bad.append(what)


def module(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


reg, rel = module("changelog_registry"), module("new_release")
targets = (ROOT / "msbuild" / "Aero.targets").read_text(encoding="utf-8")


def pattern(name):
    m = re.search(rf"<{name}>.*?\('\$\(AeroLabel\)', '(.*?)'\)\)</{name}>", targets)
    return unescape(m[1]) if m else "(?!)"  # not there: it fits nothing


def of_the_build(label):  # as the conditions of _AeroChannelOk put the three together
    out = {ch for name, chs in (("_AeroChBeta", {"beta"}), ("_AeroChAlpha", {"alpha"}), ("_AeroChPreview", {"beta", "alpha"})) if re.search(pattern(name), label) for ch in chs}
    return out or {"stable"}


def of_the_registry(label):
    return reg.channels_of(label) if hasattr(reg, "channels_of") else None


def accepted(label, channel, build=0, rev=0, version="V0.9", kind="beta"):
    """does new_release.py take this version on this channel?"""
    d = {"version": version, "build": build, "rev": rev, "name": "ALEXANDRIA", "type": kind, "channel": channel, "label": label}
    d["tag"], d["files"] = rel.make_tag(version, build, rev), rel.file_names(version, build, rev, "ALEXANDRIA", kind)
    try:
        rel.check_names(f"changelog/{d['tag']}.json", d)
    except SystemExit:
        return False
    return True


for label, want in {
    "V0.9 Build 0 (ALEXANDRIA) Beta": {"beta"},
    "V0.9 Build 0.1 (ALEXANDRIA) Beta": {"beta"},
    "V1.0 Build 7 (DANUBIUS) Alpha": {"alpha"},
    "V1.0 Build 7 (DANUBIUS) Beta update": {"beta"},
    "V1.0 Build 7 (DANUBIUS) Alpha update": {"alpha"},
    "V0.9 Build 0 (ALEXANDRIA) Pre-release": {"beta"},
    "V1.0 Build 9 (DANUBIUS) AeroPack 1 Preview": {"beta", "alpha"},
    "V1.0 Build 1 (ALEXANDRIA)": {"stable"},
    "V1.0 Build 1.1 (ALEXANDRIA) Security update": {"stable"},
    "V1.0 Build 2 (BETA)": {"stable"},  # a code name is no maturity
    "V1.0 Build 2 (ALPHA)": {"stable"},
}.items():
    check(of_the_registry(label) == want, f"changelog_registry.py: {label} -> {', '.join(sorted(want))}")
    check(of_the_build(label) == want, f"Aero.targets: {label} -> {', '.join(sorted(want))}")
    kind = "stable" if want == {"stable"} else sorted(want)[0]
    for ch in ("stable", "beta", "alpha"):
        check(accepted(label, ch, kind=kind) == (ch in want), f"new_release.py: {label} on {ch}: {'taken' if ch in want else 'refused'}")

# What each channel is told. The first Beta, the one after it, then V1.0 Build 1: whoever has a Beta gets it, and "stable" never says a Beta
def release(label, channel, version, build, rev, kind):
    files = rel.file_names(version, build, rev, "ALEXANDRIA", kind)
    return {"version": version, "build": build, "rev": rev, "name": "ALEXANDRIA", "label": label, "type": kind, "channel": channel, "tag": rel.make_tag(version, build, rev),
            "date": "2027-01-01", "files": files, "sha256": {f: "0" * 64 for f in files}, "size": {f: 1 for f in files}, "sections": []}


beta0 = release("V0.9 Build 0 (ALEXANDRIA) Beta", "beta", "V0.9", 0, 0, "beta")
beta01 = release("V0.9 Build 0.1 (ALEXANDRIA) Beta", "beta", "V0.9", 0, 1, "beta")
one = release("V1.0 Build 1 (ALEXANDRIA)", "stable", "V1.0", 1, 0, "stable")
after = release("V1.0 Build 2 (ALEXANDRIA) Beta", "beta", "V1.0", 2, 0, "beta")
said = lambda *r: {ch: x["label"] for ch, x in rel.latest(list(r)).items()}
check("stable" not in said(beta0) and said(beta0)["beta"] == beta0["label"], "only the first Beta: there is no latest-stable.json")
check(said(beta0, beta01)["beta"] == beta01["label"], "a second Beta reaches whoever has the first")
check(said(beta0, beta01, one) == {"stable": one["label"], "beta": one["label"], "alpha": one["label"]}, "V1.0 Build 1 reaches everybody")
check(said(beta0, one, after) == {"stable": one["label"], "beta": after["label"], "alpha": after["label"]}, "a Beta after it is never on stable")

# no note of its own for a kind of version: what the changelog says is enough, and none promises a version that is not coming
for kind in ("beta", "alpha", "pre-release", "stable"):
    check(rel.note_of({"type": kind, "tag": "v0.9-build0"}) == "", f"no note is added to a version of the kind {kind}")

print("OK" if not bad else f"{len(bad)} problem(s)")
sys.exit(1 if bad else 0)
