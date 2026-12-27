#!/usr/bin/env python3
"""Release bookkeeping for Aero Game Launcher.

  prepare <nr>                 (local) create changelog/<tag>.json from row <nr> of the plan, a file that is not published
  prepare-security <tag>       (local) an urgent Security update on top of the published release <tag>:
                               same version, build and name, next free revision (Build 16 -> 16.1, 16.2 ...),
                               outside the plan, published without waiting for the real-hardware test
  tag <draft.json>             print the git tag of a draft
  info <draft.json>            print KEY=VALUE lines for GitHub Actions ($GITHUB_OUTPUT)
  notes <draft.json>           print the GitHub release notes (Markdown)
  add <draft.json> --sums SHA256SUMS.txt --dist <folder> [--date YYYY-MM-DD]
                               (after the packages are on GitHub) add the release to site_nou/date/releases.json and rewrite there
                               latest-stable.json, latest-beta.json, latest-alpha.json: one for each channel that has a release.
                               The site puts them at its root, where the launcher asks for them. --dist: the packages, for their size
  done <nr> [--unused]         (local) mark row <nr> in plan.csv as DA (or NEFOLOSIT) with today's date

AeroPack (MILIARIUM): every 50 updates, the first stable release from #50*k on also brings AeroPack k. From then on every label ends in
"AeroPack k" (before the suffix) until the next one. A release that brings an AeroPack gets "aeropack_sections" (its own new lines) next
to its normal sections; everything since the previous AeroPack is gathered from releases.json, never copied.

Channels: stable = Stable + Bugfix + cycle finals; beta = Beta + Pre-release; alpha = Alpha.
Row #0 is pre-release zero (V0.9 Build 0): beta channel, but it waits for the real-hardware test like a stable.
latest-beta.json = newest of stable+beta; latest-alpha.json = newest of everything.
"""
import argparse, csv, datetime as dt, hashlib, json, re, sys
from pathlib import Path

# Windows consoles and pipes default to a legacy code page: always print UTF-8
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
PLAN = ROOT / "_intern" / "plan" / "plan.csv"
DRAFTS = ROOT / "changelog"
SITE = ROOT / "site_nou" / "date"
# releases.json: one entry per published update, added by cmd_add; the latest-*.json are made from it.
# type: stable | beta | alpha | pre-release | bugfix. channel: stable | beta | alpha. files: exact names uploaded to the GitHub
# release with this tag. The file is public: it holds no documentation keys ("_help", "_example"); cmd_add drops any it finds.
RELEASES = SITE / "releases.json"
LEGATURI = ROOT / "src" / "app" / "Legaturi.h"  # the site and the repository, as the launcher has them: written once

TYPE = {"Stabil": "stable", "Stabil (finalul ciclului)": "stable", "Beta": "beta", "Alpha": "alpha",
        "Pre-release": "pre-release", "Bugfix (rezervă)": "bugfix"}
CHANNEL = {"Stabil": "stable", "Beta": "beta", "Alpha": "alpha"}
SUFFIX = {"beta": "_Beta", "alpha": "_Alpha", "pre-release": "_PreRelease", "security": "_Security"}
LABEL_SUFFIX = {"beta": " Beta update", "alpha": " Alpha update", "pre-release": " Pre-release", "security": " Security update"}
DEFAULT_SECTIONS = ["New", "Improved", "Graphics engine", "Performance", "Stability", "Security", "Languages", "Squashed bugs"]
AEROPACK_SECTIONS = ["New", "Improved", "Graphics engine", "Performance", "Stability", "Security", "Compatibility", "Rare bugs"]
CHANNEL_SET = {"stable": {"stable"}, "beta": {"stable", "beta"}, "alpha": {"stable", "beta", "alpha"}}


def addresses() -> dict:
    """{"site_url", "github"}: the two constants of src/app/Legaturi.h. The launcher takes an update only from that repository."""
    text = LEGATURI.read_text(encoding="utf-8")
    out = {}
    for key, name, shape in (("site_url", "kSite", r"https://[a-z0-9.-]+"), ("github", "kDepozit", r"[A-Za-z0-9-]+/[A-Za-z0-9._-]+")):
        m = re.findall(rf'\b{name} = L"([^"]*)"', text)
        if len(m) != 1 or not re.fullmatch(shape, m[0]):
            sys.exit(f"src/app/Legaturi.h: {name} is not written once, as an address: {m}")
        out[key] = m[0]
    return out


def registry():
    """tools/changelog_registry.py (TITLURI, required_langs, check_i18n): one source for the translated section titles and the languages.
    Loaded by its path, so it works with `python -I` too (no script directory on sys.path)."""
    import importlib.util
    spec = importlib.util.spec_from_file_location("changelog_registry", Path(__file__).resolve().parent / "changelog_registry.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def i18n_skeleton(d) -> dict:
    """The empty translations of a new draft: every launcher and site language, the English shape, the titles translated."""
    reg = registry()
    out = {}
    for l in reg.required_langs():
        tit = reg.TITLURI.get(l, {})
        t = {}
        if d.get("note"):
            t["note"] = ""
        t["sections"] = [{"title": tit.get(s["title"], s["title"]), "lines": []} for s in d["sections"]]
        if d.get("aeropack_sections"):
            t["aeropack_sections"] = [{"title": tit.get(s["title"], s["title"]), "lines": []} for s in d["aeropack_sections"]]
        out[l] = t
    return out


def read_plan():
    with PLAN.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def write_plan(rows):
    with PLAN.open("w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)


def split_build(b: str):
    m = re.fullmatch(r"(\d+)(?:\.(\d+))?", b.strip())
    if not m:
        raise SystemExit(f"bad build: {b}")
    return int(m.group(1)), int(m.group(2) or 0)


def make_tag(version: str, build: int, rev: int) -> str:
    return f"{version.lower()}-build{build}" + (f".{rev}" if rev else "")


def file_names(version, build, rev, name, typ):
    b = f"{build}.{rev}" if rev else f"{build}"
    rest = f"_{version}_Build{b}_{name}{SUFFIX.get(typ, '')}"
    # no .exe of ours has "launch" in its name: Windows 7 puts its compatibility layer on those (src/common/NumeExe.h). An .agupdate is not a program
    return [f"AeroGame{rest}_x64.exe", f"AeroGame{rest}_x86.exe", f"AeroGameLauncher{rest}_x64.agupdate", f"AeroGameLauncher{rest}_x86.agupdate"]


def check_names(p, d) -> None:
    """The launcher takes a package only by the names that this version has (src/update/Online.cpp, CitesteFeed). A draft written by hand may say others, and then everybody would
    read that the server does not answer."""
    tag, want = make_tag(d["version"], d["build"], d["rev"]), file_names(d["version"], d["build"], d["rev"], d["name"], d["type"])
    if not d["tag"] == Path(p).stem == tag:
        sys.exit(f"{p}: the tag of this version is {tag}, not {d['tag']}, and its draft is {tag}.json")
    if sorted(d["files"]) != sorted(want):
        sys.exit(f"{p}: the files of this version are {want}, not {d['files']}")
    may = registry().channels_of(d["label"])  # a Beta on "stable" would be offered to everybody
    if d["channel"] not in may:
        sys.exit(f"{p}: '{d['label']}' goes out on {' or '.join(sorted(may))}, not on '{d['channel']}'")


def label(d) -> str:
    b = f"{d['build']}.{d['rev']}" if d.get("rev") else f"{d['build']}"
    if d.get("aeropack_preview"):  # a Beta/Alpha that brings part of the next AeroPack early
        return f"{d['version']} Build {b} ({d['name']}) AeroPack {d['aeropack_preview']} Preview"
    ap = f" AeroPack {d['aeropack']}" if d.get("aeropack") else ""
    return f"{d['version']} Build {b} ({d['name']}){ap}{LABEL_SUFFIX.get(d['type'], '')}"


# the note shown on the site, in the launcher and in the GitHub release for a build that brings a part of the next AeroPack early. The other kinds have none: their label says what
# they are, and their changelog what is in them
AEROPACK_NOTE = "Early AeroPack {k} ({m} of {n} parts so far): the glass is still being polished, so something may wobble. Your library, saves and settings stay on your PC."


def preview_of(row):
    """The plan column "aeropack_preview" is empty or "AeroPack k Preview (m/n)"."""
    m = re.fullmatch(r"AeroPack (\d+) Preview \((\d+)/(\d+)\)", (row.get("aeropack_preview") or "").strip())
    return (int(m.group(1)), int(m.group(2)), int(m.group(3))) if m else None


def note_of(d) -> str:
    if not d.get("aeropack_preview"):
        return ""
    m, n = (d.get("aeropack_preview_part") or "0/0").split("/")
    return AEROPACK_NOTE.format(k=d["aeropack_preview"], m=m, n=n)


def ap_of(row) -> int:
    """The plan column "aeropack" is AP0 ... AP100 (AP0 = before the first AeroPack)."""
    v = (row.get("aeropack") or "AP0").strip().upper()
    return int(v[2:]) if v.startswith("AP") and v[2:].isdigit() else 0


def plan_json_row(nr: int):
    p = PLAN.with_suffix(".json")
    if not p.exists():
        return None
    return next((u for u in json.loads(p.read_text(encoding="utf-8"))["update_uri"] if u["nr"] == nr), None)


def load(p) -> dict:
    return json.loads(Path(p).read_text(encoding="utf-8"))


def save(p, data) -> None:
    Path(p).write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


def cmd_prepare(nr: int) -> None:
    rows = read_plan()
    row = next((r for r in rows if r["nr"] == str(nr)), None)
    if not row:
        sys.exit(f"#{nr} is not in the plan")
    before = [r for r in rows if int(r["nr"]) < nr and r["facut"] not in ("DA", "NEFOLOSIT")]
    if before:
        print(f"WARN: {len(before)} earlier row(s) not marked done, first is #{before[0]['nr']} {before[0]['eticheta']}")
    build, rev = split_build(row["build"])
    typ = TYPE[row["tip"]]
    d = {
        "nr": nr, "version": row["versiune"], "build": build, "rev": rev, "name": row["nume"],
        "type": typ, "channel": CHANNEL[row["canal"]], "final": row["tip"].startswith("Stabil (final"),
        "tag": make_tag(row["versiune"], build, rev), "aeropack": ap_of(row),
    }
    # the size category ("marime", "aeropack_marime") stays in the plan: the draft is public and goes signed into the package;
    # changelog_registry.py reads the length target from the plan's row
    if (row.get("aeropack_nou") or "").strip():
        d["aeropack_new"] = d["aeropack"]
    pv = preview_of(row)
    if pv:
        d["aeropack_preview"], d["aeropack_preview_part"] = pv[0], f"{pv[1]}/{pv[2]}"
    d["label"] = label(d)
    if d["label"] != row["eticheta"]:
        sys.exit(f"label mismatch: computed '{d['label']}' vs plan '{row['eticheta']}'")
    d["files"] = file_names(d["version"], build, rev, d["name"], typ)
    secs = DEFAULT_SECTIONS[:-1] + (["Preview"] if typ in ("beta", "alpha") else []) + \
        ([f"AeroPack {d['aeropack_preview']} Preview"] if d.get("aeropack_preview") else []) + ["Squashed bugs"]
    if note_of(d):
        d["note"] = note_of(d)
    d["sections"] = [{"title": s, "lines": []} for s in secs]
    if d.get("aeropack_new"):
        d["aeropack_sections"] = [{"title": s, "lines": []} for s in AEROPACK_SECTIONS]
    d["i18n"] = i18n_skeleton(d)
    if typ in ("stable", "bugfix") or nr == 0:
        # the checklist for the Windows 7 test PC (offline): 3-20 checks of what changed and where
        # it could break something old, in Romanian, nothing that needs internet. Each one is {"cum": "auto", "test": <selftest check>,
        # "ce"} when the automatic test can judge it, or {"cum": "manual", "zona", "unde", "ce", "vezi"} when it needs a person's eyes
        d["verificari"] = []
    DRAFTS.mkdir(exist_ok=True)
    out = DRAFTS / f"{d['tag']}.json"
    if out.exists():
        sys.exit(f"{out} already exists")
    save(out, d)
    print(f"{out.relative_to(ROOT)}  ->  {d['label']}  ({row['marime']}, ~{row['randuri_estimate']} lines)")
    if nr == 0:
        print("Pre-release zero: build the whole foundation listed below (the same functions as #1), test it hard, then the real-hardware gate.")
    print("Functions to implement:")
    for f in [x for x in row["functii"].split(" | ") if x]:
        print("  -", f)
    if row.get("in_test"):
        print("In test (preview):")
        for f in [x for x in row["in_test"].split(" | ") if x]:
            print("  -", f)
    if d.get("aeropack_preview"):
        u = plan_json_row(nr) or {}
        print(f"\nEarly AeroPack {d['aeropack_preview']} ({d['aeropack_preview_part']} of its parts, the rest comes with the stable AeroPack):")
        for f in u.get("aeropack_preview_functii", []):
            print("  -", f)
        if u.get("aeropack_preview_limbi"):
            print("Languages this build brings early (launcher pack + website, all in English first, then translated; they reach stable with AeroPack 1):")
            for f in u["aeropack_preview_limbi"]:
                print("  -", f)
        print(f"Write them in the section 'AeroPack {d['aeropack_preview']} Preview'. Note shown with this build: {d['note']}")
    if d.get("aeropack_new"):
        u = plan_json_row(nr) or {}
        print(f"\nThis release brings AeroPack {d['aeropack_new']} ({row.get('aeropack_marime') or '?'}; its own part: Mare 35-40 lines, Foarte mare 50-55).")
        print("AeroPack lines to implement (never remove or reduce anything):")
        for f in u.get("aeropack_functii", []):
            print(f"  - [{f['mod']}] {f['t']}")
        for g in u.get("aeropack_generate", []):
            print(f"  · {g}")
        print("Write them in 'aeropack_sections' (English). Everything since the previous AeroPack is gathered by the site")
        print("  from releases.json   (never copy those lines)")
        print(f"Gate: the report of AeroPack {d['aeropack_new']}, with VERDICT: DA")
    if "verificari" in d:
        print("Fill 'verificari' too (3-20 offline checks for the Windows 7 test PC, in Romanian: 'cum': 'auto' with 'test' + 'ce', or 'manual' with zona, unde, ce, vezi). The checklist script refuses an empty or online one.")
    print("Translate every line into 'i18n' (" + ", ".join(d["i18n"]) + "): the same sections, the same number of lines, the titles as")
    print("  written. Delete an empty section in English AND in every translation.")
    print("Fill the sections in English, delete the empty ones, then: python tools/changelog_registry.py check", out.relative_to(ROOT).as_posix())


def cmd_prepare_security(base_tag: str) -> None:
    rel = load(RELEASES).get("releases", []) if RELEASES.exists() else []
    base = next((r for r in rel if r["tag"] == base_tag), None)
    if not base:
        sys.exit(f"{base_tag} is not a published release")
    if base["channel"] != "stable":
        sys.exit("security updates go on top of a stable (or bugfix) release")
    used = {r.get("rev", 0) for r in rel if r["version"] == base["version"] and r["build"] == base["build"]}
    used |= {json.loads(f.read_text(encoding="utf-8")).get("rev", 0) for f in DRAFTS.glob("*.json")
             if json.loads(f.read_text(encoding="utf-8")).get("build") == base["build"]} if DRAFTS.exists() else set()
    if PLAN.exists():  # never take a revision the plan keeps for a Bugfix reserve (same tag)
        used |= {split_build(r["build"])[1] for r in read_plan() if split_build(r["build"])[0] == base["build"]}
    rev = max(used) + 1
    d = {"nr": None, "version": base["version"], "build": base["build"], "rev": rev, "name": base["name"], "type": "security",
         "channel": "stable", "final": False, "tag": make_tag(base["version"], base["build"], rev),
         "aeropack": base.get("aeropack", 0)}
    d["label"] = label(d)
    d["files"] = file_names(d["version"], d["build"], rev, d["name"], "security")
    d["sections"] = [{"title": "Security", "lines": []}, {"title": "Squashed bugs", "lines": []}]
    d["i18n"] = i18n_skeleton(d)
    DRAFTS.mkdir(exist_ok=True)
    out = DRAFTS / f"{d['tag']}.json"
    if out.exists():
        sys.exit(f"{out} already exists")
    save(out, d)
    print(f"{out.relative_to(ROOT)}  ->  {d['label']}")
    print("Write exactly what was fixed and what it could have affected (no exploit details), in English and in every 'i18n'")
    print("  language (" + ", ".join(d["i18n"]) + "), then tag and push.")


def cmd_info(p) -> None:
    d = load(p)
    check_names(p, d)  # release.yml asks for this first: a wrong name stops it before anything is built
    print(f"tag={d['tag']}")
    print(f"label={d['label']}")
    print(f"type={d['type']}")
    print(f"channel={d['channel']}")
    # pre-release-ul zero (#0) trece și el prin testul pe hardware real, ca V1.0 să fie utilizabilă din prima
    print(f"gate={'yes' if d['type'] in ('stable', 'bugfix') or d.get('nr') == 0 else 'no'}")
    print(f"security={'yes' if d['type'] == 'security' else 'no'}")
    print(f"version={d['version']}")
    print(f"build={d['build']}")
    print(f"rev={d['rev']}")
    print(f"name={d['name']}")
    print(f"aeropack={d.get('aeropack', 0)}")
    print(f"aeropack_new={d.get('aeropack_new', 0)}")
    for key, end in (("base", "_x64.agupdate"), ("installer", "_x64.exe")):  # the two names of a release, without the architecture
        print(f"{key}={next(f for f in d['files'] if f.endswith(end))[: -len(end)]}")


def cmd_notes(p) -> None:
    d = load(p)
    out = [f"## {d['label']}", ""]
    if d["type"] in ("stable", "bugfix") or d.get("nr") == 0:
        # only what was tested for this very version
        out += ["Tested before release: the 64-bit version on two physical PCs, with Windows 7 SP1 and Windows 11; the 32-bit version in a virtual machine, with Windows 7 SP1.", ""]
    elif d["type"] == "security":
        out += ["**Security update.** Install it as soon as possible: it fixes the problem described below.", ""]
    elif d["type"] == "pre-release":
        out += ["Release candidate for the next stable version. Beta channel.", ""]
    else:
        out += [f"{d['type'].capitalize()} channel: for people who want new features early.", ""]
    if note_of(d):
        out += [f"> {note_of(d)}", ""]
    for s in d["sections"]:
        if s["lines"]:
            out += [f"### {s['title']}"] + [f"- {ln}" for ln in s["lines"]] + [""]
    if d.get("aeropack_new"):
        out += [f"## AeroPack {d['aeropack_new']}", "",
                "Everything since the previous AeroPack is included. The full list is in the Version history.", ""]
        for s in d.get("aeropack_sections", []):
            if s["lines"]:
                out += [f"### {s['title']}"] + [f"- {ln}" for ln in s["lines"]] + [""]
    out += ["### Files",
            "- `*_x64.exe` — install on Windows 7 SP1, 10 or 11 (64-bit)",
            "- `*_x86.exe` — install on Windows 7 SP1 or 10 (32-bit)",
            "- `*.agupdate` — update package (automatic updates, or **Install update from file**)",
            "- `SHA256SUMS.txt` — checksums", "",
            f"The launcher shows these notes in its own language. The website: {addresses()['site_url']}"]
    print("\n".join(out))


def read_sums(p):
    sums = {}
    for ln in Path(p).read_text(encoding="utf-8").splitlines():
        m = re.fullmatch(r"([0-9a-fA-F]{64})\s+\*?(.+)", ln.strip())
        if m:
            sums[m.group(2).strip()] = m.group(1).lower()
    return sums


def cmd_add(p, sums_path, date, dist) -> None:
    d = load(p)
    check_names(p, d)
    sums = read_sums(sums_path)
    missing = [f for f in d["files"] if f not in sums]
    if missing:
        sys.exit(f"missing from SHA256SUMS: {missing}")
    sizes = {}
    for f in d["files"]:  # the very packages: what is written about them is what they are
        b = (Path(dist) / f).read_bytes() if (Path(dist) / f).is_file() else None
        if b is None or hashlib.sha256(b).hexdigest() != sums[f]:
            sys.exit(f"{f}: " + ("not in " + str(dist) if b is None else "another file than the one in SHA256SUMS"))
        sizes[f] = len(b)
    rel = load(RELEASES) if RELEASES.exists() else {"releases": []}
    rel = {k: v for k, v in rel.items() if not k.startswith("_")}  # documentation keys never reach the public file
    if any(r["tag"] == d["tag"] for r in rel["releases"]):
        sys.exit(f"{d['tag']} is already in releases.json")
    if any((r["build"], r.get("rev", 0)) == (d["build"], d["rev"]) for r in rel["releases"]):
        sys.exit(f"build {d['build']}.{d['rev']} is already in releases.json: the launcher tells two versions apart only by it")
    entry = {k: d[k] for k in ("version", "build", "rev", "name", "label", "type", "channel", "tag")}
    entry["aeropack"] = d.get("aeropack", 0)
    if d.get("aeropack_preview"):
        entry["aeropack_preview"] = d["aeropack_preview"]
        entry["aeropack_preview_part"] = d.get("aeropack_preview_part", "")
        sec = next((s for s in d["sections"] if s["title"] == f"AeroPack {d['aeropack_preview']} Preview"), None)
        if not sec or not sec["lines"]:
            sys.exit(f"the section 'AeroPack {d['aeropack_preview']} Preview' is empty")
    if note_of(d):
        entry["note"] = note_of(d)
    if d.get("aeropack_new"):
        entry["aeropack_new"] = d["aeropack_new"]
        entry["aeropack_sections"] = [s for s in d.get("aeropack_sections", []) if s["lines"]]
        if not entry["aeropack_sections"]:
            sys.exit("the AeroPack part of the changelog is empty")
    entry["date"] = date or dt.date.today().isoformat()
    entry["files"] = d["files"]
    entry["sha256"] = {f: sums[f] for f in d["files"]}
    entry["size"] = sizes
    entry["sections"] = [s for s in d["sections"] if s["lines"]]
    if not entry["sections"]:
        sys.exit("the changelog is empty")
    # the translations: the site shows the version history in the visitor's language. A missing or misshapen one stops
    # the publication here too (changelog_registry.py already refused it before the tag); cut exactly like the English above.
    reg = registry()
    errs, _ = [], []
    reg.check_i18n(d, errs, _)
    if errs:
        sys.exit("the translations are not complete:\n  " + "\n  ".join(errs))
    keep = [i for i, s in enumerate(d["sections"]) if s["lines"]]
    keep_ap = [i for i, s in enumerate(d.get("aeropack_sections", [])) if s["lines"]]
    entry["i18n"] = {}
    for l, t in d["i18n"].items():
        e = {"sections": [t["sections"][i] for i in keep]}
        if entry.get("note") and t.get("note"):
            e["note"] = t["note"]
        if entry.get("aeropack_sections"):
            e["aeropack_sections"] = [t["aeropack_sections"][i] for i in keep_ap]
        entry["i18n"][l] = e
    rel["releases"].append(entry)
    said = latest(rel["releases"])  # before anything is written: it stops when an address is not whole
    SITE.mkdir(parents=True, exist_ok=True)
    for ch, x in said.items():
        save(SITE / f"latest-{ch}.json", x)
    save(RELEASES, rel)  # the last one: until it is written, "add" can be run again
    print(f"added {d['label']} ({entry['date']})")


def latest(releases) -> dict:
    """{channel: what its latest-<channel>.json says}, only for the channels that have a release: before the first stable one there is nothing to say on "stable".
    The site's own test asks for the same files with this function."""
    gh, out = addresses()["github"], {}
    for ch, allowed in CHANNEL_SET.items():
        cand = [r for r in releases if r["channel"] in allowed]
        if not cand:
            continue
        r = max(cand, key=lambda x: (x["build"], x.get("rev", 0)))
        files = {}
        for arch in ("x64", "x86"):
            files[arch] = {}
            for ext in ("exe", "agupdate"):
                f = next(x for x in r["files"] if x.endswith(f"_{arch}.{ext}"))
                files[arch][ext] = {"name": f, "sha256": r["sha256"][f], "size": r["size"][f],
                                    "url": f"https://github.com/{gh}/releases/download/{r['tag']}/{f}"}
        out[ch] = {
            "channel": ch, "label": r["label"], "version": r["version"], "build": r["build"], "rev": r.get("rev", 0),
            "name": r["name"], "type": r["type"], "tag": r["tag"], "date": r["date"], "files": files, "aeropack": r.get("aeropack", 0), "aeropack_preview": r.get("aeropack_preview", 0), "note": r.get("note", ""),
            "changelog": [s for s in r["sections"]], "changelog_url": f"https://github.com/{gh}/releases/tag/{r['tag']}",
        }
    return out


def cmd_done(nr: int, unused: bool) -> None:
    rows = read_plan()
    row = next((r for r in rows if r["nr"] == str(nr)), None)
    if not row:
        sys.exit(f"#{nr} is not in the plan")
    if unused and not row["tip"].startswith("Bugfix"):
        sys.exit("only Bugfix reserve rows can be NEFOLOSIT")
    row["facut"] = "NEFOLOSIT" if unused else "DA"
    row["data_facut"] = dt.date.today().isoformat()
    write_plan(rows)
    nxt = next((r for r in rows if int(r["nr"]) > nr and r["facut"] not in ("DA", "NEFOLOSIT")), None)
    print(f"#{nr} {row['eticheta']} -> {row['facut']}")
    if nxt:
        print(f"Next: #{nxt['nr']} {nxt['eticheta']} ({nxt['tip']}, {nxt['marime']})")
    ap = next((r for r in rows if int(r["nr"]) > nr and (r.get("aeropack_nou") or "").strip()), None)
    if ap:
        left = [r for r in rows if nr < int(r["nr"]) <= int(ap["nr"]) and r["facut"] not in ("DA", "NEFOLOSIT")]
        nb = [r for r in left if not r["tip"].startswith("Bugfix")]
        print(f"Next AeroPack: {ap['aeropack_nou']} at #{ap['nr']} {ap['eticheta']}: {len(left)} update(s) left, {len(nb)} without bugfix reserves")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    sp.add_parser("prepare").add_argument("nr", type=int)
    sp.add_parser("prepare-security").add_argument("tag")
    for c in ("tag", "info", "notes"):
        sp.add_parser(c).add_argument("draft")
    a_ = sp.add_parser("add")
    a_.add_argument("draft"); a_.add_argument("--sums", required=True); a_.add_argument("--date"); a_.add_argument("--dist", required=True)
    d_ = sp.add_parser("done")
    d_.add_argument("nr", type=int); d_.add_argument("--unused", action="store_true")
    a = ap.parse_args()
    if a.cmd == "prepare":
        cmd_prepare(a.nr)
    elif a.cmd == "prepare-security":
        cmd_prepare_security(a.tag)
    elif a.cmd == "tag":
        print(load(a.draft)["tag"])
    elif a.cmd == "info":
        cmd_info(a.draft)
    elif a.cmd == "notes":
        cmd_notes(a.draft)
    elif a.cmd == "add":
        cmd_add(a.draft, a.sums, a.date, a.dist)
    else:
        cmd_done(a.nr, a.unused)


if __name__ == "__main__":
    main()
