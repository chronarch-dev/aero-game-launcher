#!/usr/bin/env python3
"""Changelog registry: no changelog line may ever repeat.

  python tools/changelog_registry.py check changelog/<tag>.json
  python tools/changelog_registry.py stats

The registry is every other draft in changelog/: a draft stays there after its release is published.
Lines are compared normalized: lower case, punctuation removed, spaces collapsed.
The changelog is translated: "i18n" must have, for every language of the launcher and of the site (the two have the same ones: those of
TITLURI, and English), the note (when the English has one), "sections"
and "aeropack_sections" with the English shape: the same sections in the same order, the titles from TITLURI, the same number of
lines, none empty. A missing language or line is an error (never a quiet fall back to English).
The size category of an update (how many lines to aim for) is internal: it stays in the plan, never in the draft, which is public
and goes signed into the update package. The length target is read from the plan's row; where the plan is not
there (GitHub), there is no target, only the other checks.
Exit code 0 = OK, 1 = problems found.
"""
import csv, json, re, sys, unicodedata
from pathlib import Path

# Windows consoles and pipes default to a legacy code page: always print UTF-8
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parent.parent
DRAFTS = ROOT / "changelog"
PLAN = ROOT / "_intern" / "plan" / "plan.csv"  # internal, not in the public repo

SECTIONS = ["New", "Improved", "Graphics engine", "Performance", "Stability", "Security", "Languages",
            "Preview", "Squashed bugs"]
# the AeroPack part of a release that brings one (MILIARIUM): its own lines only, sized "Mare" or "Foarte mare"
AEROPACK_SECTIONS = ["New", "Improved", "Graphics engine", "Performance", "Stability", "Security", "Compatibility", "Rare bugs"]
PREVIEW_TYPES = {"beta", "alpha"}
# the section titles in every translated language (the launcher shows them as the changelog writes them; the site the same). A new
# language (a language pack) adds its line here in the same update; a new section adds its title in every language.
TITLURI = {
    "ro": {"New": "Nou", "Improved": "Îmbunătățit", "Graphics engine": "Motorul grafic", "Performance": "Performanță",
           "Stability": "Stabilitate", "Security": "Securitate", "Languages": "Limbi", "Preview": "În test",
           "Squashed bugs": "Bug-uri reparate", "Compatibility": "Compatibilitate", "Rare bugs": "Bug-uri rare"},
    "de": {"New": "Neu", "Improved": "Verbessert", "Graphics engine": "Grafik-Engine", "Performance": "Leistung",
           "Stability": "Stabilität", "Security": "Sicherheit", "Languages": "Sprachen", "Preview": "Im Test",
           "Squashed bugs": "Behobene Fehler", "Compatibility": "Kompatibilität", "Rare bugs": "Seltene Fehler"},
    "es": {"New": "Novedades", "Improved": "Mejoras", "Graphics engine": "Motor gráfico", "Performance": "Rendimiento",
           "Stability": "Estabilidad", "Security": "Seguridad", "Languages": "Idiomas", "Preview": "En prueba",
           "Squashed bugs": "Errores corregidos", "Compatibility": "Compatibilidad", "Rare bugs": "Errores poco frecuentes"},
    "fr": {"New": "Nouveautés", "Improved": "Améliorations", "Graphics engine": "Moteur graphique", "Performance": "Performances",
           "Stability": "Stabilité", "Security": "Sécurité", "Languages": "Langues", "Preview": "En test",
           "Squashed bugs": "Bugs corrigés", "Compatibility": "Compatibilité", "Rare bugs": "Bugs rares"},
    "ar": {"New": "جديد", "Improved": "تحسينات", "Graphics engine": "محرك الرسوميات", "Performance": "الأداء",
           "Stability": "الاستقرار", "Security": "الأمان", "Languages": "اللغات", "Preview": "قيد الاختبار",
           "Squashed bugs": "الأخطاء المُصلحة", "Compatibility": "التوافق", "Rare bugs": "أخطاء نادرة"},
}
# a Security update must say what was fixed in the "Security" section
# changelog lines per update size (project rule); only a warning, never padding
TARGET = {"Mic": (5, 10), "Mediu": (15, 25), "Mare": (35, 40), "Foarte mare": (50, 55), "Uriaș": (75, 999)}
# the size category never goes into the draft (public, signed into the package): it stays in the internal plan
INTERNAL_KEYS = ("size", "aeropack_size")
_TERMS = [r"donat\w*", r"sponsor\w*", r"ko-fi", r"paypal", r"revolut"]
_LOCAL = Path(__file__).resolve().parent.parent / "_intern" / "cuvinte_interzise.txt"
if _LOCAL.exists():  # extra local list (not in the public repo)
    _TERMS += [l.strip() for l in _LOCAL.read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")]
FORBIDDEN = re.compile(r"\b(?:" + "|".join(f"(?:{x})" for x in _TERMS) + r")\b", re.I)
# updates are installed "from file": never name the medium (a gamepad "analog stick" line is fine)
MEDIA = re.compile(r"\b(usb|stick|flash ?drive|pen ?drive|memory stick)\b", re.I)
UPDATE_CTX = re.compile(r"\b(update|updates|install|installer|agupdate)\b", re.I)
# The channel of a version, from the end of its label. One rule, written here: new_release.py asks channels_of, and msbuild/Aero.targets, which cannot,
# has the same patterns (tests/tools/test_channels.py compares the three). A Beta or an Alpha is never on "stable": everybody would get it
CHANNEL_OF_END = (("beta", re.compile(r"( Beta| Beta update| Pre-release)$")), ("alpha", re.compile(r"( Alpha| Alpha update)$")))
# French typography (same rule as tools/site_check.py): a normal space before ":" ";" "!" "?" » or after « lets the sign wrap alone
# onto the next line. U+00A0 goes before ":" and inside « », U+202F before ";" "!" "?". Signs without a space ("D:") are fine.
FR_SPACE = re.compile(r" (?=[:;!?»])|(?<=«) ")


def norm(s: str) -> str:
    s = unicodedata.normalize("NFKC", s).lower()
    s = re.sub(r"[^\w\s]", " ", s)
    return re.sub(r"\s+", " ", s).strip()


def lines_of(entry):
    for sec in entry.get("sections", []):
        for ln in sec.get("lines", []):
            yield sec.get("title", ""), ln
    for sec in entry.get("aeropack_sections", []):
        for ln in sec.get("lines", []):
            yield "AeroPack · " + sec.get("title", ""), ln


def registry(exclude: Path = None):
    reg = {}
    if DRAFTS.exists():
        for f in sorted(DRAFTS.glob("*.json")):
            if exclude and f.resolve() == exclude.resolve():
                continue
            d = json.loads(f.read_text(encoding="utf-8"))
            for _, ln in lines_of(d):
                reg.setdefault(norm(ln), d.get("tag", f.stem))
    return reg


def plan_sizes(d):
    """(size, AeroPack size) of the draft's update, from its row in the internal plan; ("", "") when the plan is not here (GitHub)
    or has no such row. A Security update is outside the plan and always small."""
    if d.get("type") == "security":
        return "Mic", ""
    nr = d.get("nr")
    if nr is None or not PLAN.exists():
        return "", ""
    with PLAN.open(encoding="utf-8-sig", newline="") as f:
        row = next((r for r in csv.DictReader(f) if r.get("nr") == str(nr)), None)
    return (row.get("marime") or "", row.get("aeropack_marime") or "") if row else ("", "")


def required_langs():
    """Every language the changelog must be translated into, without "en": those that have the section titles here. A language comes to the launcher, the site and the changelog
    at once, so it adds its line to TITLURI first."""
    return sorted(TITLURI)


def check_i18n(d, errors, warns):
    """The translations: the same shape as the English, in every required language."""
    langs = required_langs()
    tr = d.get("i18n")
    if not isinstance(tr, dict):
        errors.append(f"'i18n' is missing: the changelog is translated into {', '.join(langs)}")
        return
    for extra in sorted(set(tr) - set(langs)):
        warns.append(f"i18n: '{extra}' is neither a launcher nor a site language (the two have the same languages)")
    for l in langs:
        t = tr.get(l)
        if not isinstance(t, dict):
            errors.append(f"i18n: the '{l}' translation is missing")
            continue
        if d.get("note") and not (isinstance(t.get("note"), str) and t["note"].strip()):
            errors.append(f"i18n.{l}: 'note' is missing (the English has one)")
        if not d.get("note") and t.get("note"):
            errors.append(f"i18n.{l}: a 'note' the English doesn't have")
        if l == "fr" and isinstance(t.get("note"), str) and FR_SPACE.search(t["note"]):
            errors.append(f"i18n.fr: 'note': normal space where French needs a no-break space: {t['note']!r}")
        seen = set()
        for key in ("sections", "aeropack_sections"):
            en = d.get(key) or []
            ts = t.get(key)
            if not en:
                if ts:
                    errors.append(f"i18n.{l}: '{key}' the English doesn't have")
                continue
            if not isinstance(ts, list) or len(ts) != len(en):
                errors.append(f"i18n.{l}.{key}: {len(ts) if isinstance(ts, list) else 'no'} sections, the English has {len(en)}")
                continue
            for i, (a, b) in enumerate(zip(en, ts)):
                want = TITLURI.get(l, {}).get(a.get("title"))
                if want is None:
                    errors.append(f"i18n.{l}: no '{l}' title for the section '{a.get('title')}' (add it to TITLURI)")
                    want = a.get("title")
                elif not isinstance(b, dict) or b.get("title") != want:
                    errors.append(f"i18n.{l}.{key}[{i}]: the title must be '{want}' (the translation of '{a.get('title')}')")
                la = a.get("lines", [])
                lb = b.get("lines") if isinstance(b, dict) else None
                if not isinstance(lb, list) or len(lb) != len(la):
                    errors.append(f"i18n.{l} [{want}]: {len(lb) if isinstance(lb, list) else 'no'} lines, the English has {len(la)}")
                    continue
                for k, (x, y) in enumerate(zip(la, lb)):
                    where = f"i18n.{l} [{want}] line {k + 1}"
                    if not isinstance(y, str) or not y.strip():
                        errors.append(f"{where}: empty (English: {x})")
                        continue
                    if y.strip() in ("…", "...") or "TODO" in y:
                        errors.append(f"{where}: placeholder line: {y}")
                    if FORBIDDEN.search(y):
                        errors.append(f"{where}: forbidden word: {y}")
                    if l == "fr" and FR_SPACE.search(y):
                        errors.append(f"{where}: normal space where French needs a no-break space: {y!r}")
                    if MEDIA.search(y) and UPDATE_CTX.search(x):
                        errors.append(f"{where}: say 'from file', never the medium: {y}")
                    n = norm(y)
                    if n in seen:
                        errors.append(f"{where}: repeated inside this update: {y}")
                    seen.add(n)
                    if y.strip() == x.strip() and len(norm(x)) > 24:
                        warns.append(f"{where}: the English text, word for word (not translated?): {y}")


def channels_of(label: str) -> set:
    """The channels that a version with this label may go out on: one, but for an "AeroPack k Preview", whose label does not say which."""
    for ch, end in CHANNEL_OF_END:
        if end.search(label):
            return {ch}
    return {"beta", "alpha"} if re.search(r" AeroPack \d+ Preview$", label) else {"stable"}


def check(path: Path) -> int:
    d = json.loads(path.read_text(encoding="utf-8"))
    tag = d.get("tag", path.stem)
    reg = registry(exclude=path)
    # a draft that is already published must not be counted against itself
    reg = {k: v for k, v in reg.items() if v != tag}
    errors, warns, seen = [], [], {}
    for k in INTERNAL_KEYS:
        if k in d:
            errors.append(f"'{k}' is internal (it stays in the plan): remove it from the draft, it would be published and signed")
    if d.get("channel") not in channels_of(d.get("label", "")):
        errors.append(f"'{d.get('label')}' goes out on {' or '.join(sorted(channels_of(d.get('label', ''))))}, not on '{d.get('channel')}'")
    size, ap_size = plan_sizes(d)
    titles = [s.get("title") for s in d.get("sections", [])]
    for t in titles:
        if t not in SECTIONS:
            errors.append(f"unknown section '{t}' (allowed: {', '.join(SECTIONS)})")
        if t == "Preview" and d.get("type") not in PREVIEW_TYPES:
            errors.append("'Preview' is only for Beta and Alpha updates")
    if len(titles) != len(set(titles)):
        errors.append("a section appears twice")
    total = 0
    for title, ln in lines_of(d):
        total += 1
        n = norm(ln)
        if not n:
            errors.append(f"[{title}] empty line")
            continue
        if ln.strip() in ("…", "...") or "TODO" in ln:
            errors.append(f"[{title}] placeholder line: {ln}")
        if FORBIDDEN.search(ln):
            errors.append(f"[{title}] forbidden word: {ln}")
        if MEDIA.search(ln) and UPDATE_CTX.search(ln):
            errors.append(f"[{title}] say 'from file', never the medium: {ln}")
        if n in seen:
            errors.append(f"[{title}] repeated inside this update: {ln}")
        seen[n] = True
        if n in reg:
            errors.append(f"[{title}] already published in {reg[n]}: {ln}")
    ap = d.get("aeropack_new")
    if d.get("aeropack_sections") is not None and not ap:
        errors.append("'aeropack_sections' only belongs to the release that brings an AeroPack")
    if ap:
        at = [s.get("title") for s in d.get("aeropack_sections", [])]
        for t in at:
            if t not in AEROPACK_SECTIONS:
                errors.append(f"unknown AeroPack section '{t}' (allowed: {', '.join(AEROPACK_SECTIONS)})")
        if len(at) != len(set(at)):
            errors.append("an AeroPack section appears twice")
        for s in d.get("aeropack_sections", []):
            if not s.get("lines"):
                errors.append(f"AeroPack section '{s.get('title')}' has no lines: remove it")
        apn = sum(len(s.get("lines", [])) for s in d.get("aeropack_sections", []))
        if not apn:
            errors.append(f"AeroPack {ap}: its own part is empty")
        lo, hi = TARGET.get(ap_size, (0, 10 ** 9))
        if apn and not (lo <= apn <= hi):
            warns.append(f"AeroPack {ap}: {apn} lines in its own part; target for '{ap_size}' (plan) is {lo}-{hi} (do not pad: write what is real)")
        if not d.get("label", "").endswith(f"AeroPack {ap}") and f"AeroPack {ap} " not in d.get("label", ""):
            errors.append(f"the label must carry 'AeroPack {ap}'")
    if d.get("type") == "security" and not any(s.get("title") == "Security" and s.get("lines") for s in d.get("sections", [])):
        errors.append("a Security update must say in 'Security' what was fixed and what it could have affected")
    for s in d.get("sections", []):
        if not s.get("lines"):
            errors.append(f"section '{s.get('title')}' has no lines: remove it")
    check_i18n(d, errors, warns)
    lo, hi = TARGET.get(size, (0, 10 ** 9))
    if total and not (lo <= total <= hi):
        warns.append(f"{total} lines; target for size '{size}' (plan) is {lo}-{hi if hi < 999 else '+'} (do not pad: write what is real)")
    for w in warns:
        print("WARN ", w)
    for e in errors:
        print("ERROR", e)
    if not total:
        print("ERROR no lines yet")
        return 1
    print("OK" if not errors else f"{len(errors)} problem(s)")
    return 1 if errors else 0


def stats() -> int:
    reg = registry()
    print(f"{len(reg)} unique lines registered")
    return 0


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "stats":
        sys.exit(stats())
    if len(sys.argv) != 3 or sys.argv[1] != "check":
        sys.exit(__doc__)
    sys.exit(check(Path(sys.argv[2])))
