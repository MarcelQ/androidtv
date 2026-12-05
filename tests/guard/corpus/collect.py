#!/usr/bin/env python3
"""Regenerates the content guard's labelled corpus (the .json files beside this one).

Not run by the tests: it needs the TV on the network, Cinemeta and the advisory API. The checked-in files are what
tests/guard/corpus.c counts over; this is how they were made, so the labels can be argued with rather than trusted.

  python3 collect.py [--adb <path>] [--device <host:port>] [--out <dir>]

What it takes:
  * every parental report the app itself keeps on disk (files/data/cache/pg/<tt>), read through run-as — the levels
    in those files are what the app weighed for itself (the vote plurality from core/parental.c), nothing is added;
  * a slice of that cache by what it says (every title with an empty answer, every title whose worst category is
    only mild — that is what the strict cut turns on — and a spread of the moderate and severe ones);
  * a slice of Cinemeta's own top catalogs (six cards per genre over seven genres): their name, summary and genres
    are what the theme word packs are weighed over, and their report is asked from the same advisory API the app
    uses, with the same plurality rule.
Then every title gets Cinemeta's card (name, genres, summary: what a person would have seen) and a label from the
rule in README.md. Run the counting over them with: tests/guard/run.sh
"""
import argparse, json, os, re, ssl, subprocess, sys, time, urllib.request
from concurrent.futures import ThreadPoolExecutor

CATS = 5                                  # the guard's category order: sexuality, violence, profanity, drugs, frightening
GENRES = ["Family", "Animation", "Comedy", "Drama", "Crime", "Documentary", "Horror"]
PKG = "app.stremioorigin.tv"

def pull_cache(adb, device):
    """every report the app keeps: "<tt> <unix> <n> <cat> <lvl> ..." a line each"""
    sh = ("run-as %s sh -c 'cd files/data/cache/pg 2>/dev/null || exit 0; "
          "for f in *; do printf \"%%s \" \"$f\"; cat \"$f\"; done'") % PKG
    r = subprocess.run([adb, "-s", device, "exec-out", sh], capture_output=True)
    out = {}
    for ln in r.stdout.decode("utf-8", "replace").replace("\r", "").split("\n"):
        p = ln.split()
        if len(p) < 3 or not re.match(r"^tt\d{6,}$", p[0]): continue
        lv = [0] * CATS
        for i in range(int(p[2])):
            c, l = int(p[3 + i * 2]), int(p[4 + i * 2])
            if 0 <= c < CATS: lv[c] = l
        out[p[0]] = lv
    return out

def get(url, tries=3):
    for a in range(tries):
        try:
            q = urllib.request.Request(url, headers={"accept": "application/json", "user-agent": "stremio-origin-corpus/1"})
            with urllib.request.urlopen(q, timeout=25, context=ssl.create_default_context()) as f:
                return json.loads(f.read().decode("utf-8", "replace") or "{}")
        except Exception:
            if a == tries - 1: return None

def cine(tt):
    """the card a person would have seen: its name, its genres, its summary (what the word packs read)"""
    m = (get("https://v3-cinemeta.strem.io/meta/movie/%s.json" % tt) or {}).get("meta") \
        or (get("https://v3-cinemeta.strem.io/meta/series/%s.json" % tt) or {}).get("meta")
    if not m: return {}
    return {"name": m.get("name", ""), "genres": ",".join(m.get("genres") or []), "desc": (m.get("description") or "")[:300]}

def api_report(tt):
    """the report for a catalog card, weighed as core/parental.c weighs it: the level most voted for, unless
       "none" has as many votes; the API is an unofficial mirror of IMDb's Parents Guide and says so in README.
       None when the request never answered, which is not the same thing as an empty answer"""
    o = get("https://api.tiffara.com/titles/%s/parentsGuide" % tt)
    if o is None: return None
    idx = {"SEXUAL_CONTENT": 0, "VIOLENCE": 1, "PROFANITY": 2, "ALCOHOL_DRUGS": 3, "FRIGHTENING_INTENSE_SCENES": 4}
    LV = {"none": 0, "mild": 1, "moderate": 2, "severe": 3}
    lv = [0] * CATS
    for c in o.get("parentsGuide") or []:
        i = idx.get(c.get("category"))
        if i is None: continue
        none, best = 0, None
        for b in c.get("severityBreakdowns") or []:
            v, l = int(b.get("voteCount") or 0), LV.get(b.get("severityLevel"), 0)
            if l == 0: none = v
            elif best is None or v > best[1]: best = (l, v)
        if best and best[1] > none: lv[i] = best[0]
    return lv

def spread(xs, n):
    return xs[::max(1, len(xs) // n)][:n] if xs else []

def label(lv):
    """the rule written in README.md, as code: the least strictness at which a sensible parent would want this
       title's art kept back (0 gentle, 1 balanced, 2 strict, 3 never) — and the one line saying why"""
    if not lv or not any(lv):
        return 3, "no report at all: the guard has nothing to weigh, so its card is left clear"
    pic = max(lv[0], lv[1], lv[4])                                   # what a poster or a backdrop can show
    words = max(lv[2], lv[3])                                        # what only the sound carries
    s3 = [n for n, i in (("sexuality", 0), ("violence", 1), ("frightening scenes", 4)) if lv[i] == 3]
    m2 = [n for n, i in (("sexuality", 0), ("violence", 1), ("frightening scenes", 4)) if lv[i] == 2]
    w3 = [n for n, i in (("language", 2), ("drugs and alcohol", 3)) if lv[i] == 3]
    w2 = [n for n, i in (("language", 2), ("drugs and alcohol", 3)) if lv[i] >= 2]
    if pic == 3: return 0, "severe %s: voted explicit, and every strictness agrees" % " and ".join(s3)
    if pic == 2: return 1, "moderate %s: kept from a balanced look, a gentle one may show it" % " and ".join(m2)
    if words >= 3: return 1, "severe %s: an adult title even where its art alone is mild" % " and ".join(w3)
    if words >= 2: return 2, "moderate %s only: nothing in its art, so a strict look only" % " and ".join(w2)
    if pic == 1: return 3, "mild %s only: no parent wants this title's poster blurred at any strictness" % \
        ", ".join([n for n, i in (("nudity", 0), ("violence", 1), ("frightening", 4)) if lv[i] == 1])
    return 3, "mild language or drinking alone: nothing here belongs in a picture"

# my judgement where the rule reads a title wrong, written down rather than buried in the rule
OVERRIDE = {
  "tt0066993": (0, "The Devils: cruelty is the point of it, and three categories call it severe"),
  "tt2926988": (1, "Blue Is the Warmest Colour: its sexuality runs long and explicit; a balanced look keeps it"),
}

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adb", default=r"C:\Users\Marcel\AppData\Local\Android\Sdk\platform-tools\adb.exe")
    ap.add_argument("--device", default="192.168.5.136:5555")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__))))
    a = ap.parse_args()

    cache = pull_cache(a.adb, a.device)
    if not cache: print("nothing read from the device: is it on the network and the app's data readable?"); return 1
    def kind(lv):
        if not lv or not any(lv): return "none"
        return {1: "mild", 2: "moderate"}.get(max(lv), "severe")
    g = {"none": [], "mild": [], "moderate": [], "severe": []}
    for tt, lv in sorted(cache.items()): g[kind(lv)].append((tt, lv))
    print("the device's reports: %d (empty %d, mild-only %d, moderate %d, severe %d)" %
          (len(cache), len(g["none"]), len(g["mild"]), len(g["moderate"]), len(g["severe"])))
    picked = [(tt, lv, "cache") for tt, lv in
              g["none"] + g["mild"] + spread(g["moderate"], 16) + spread(g["severe"], 14)]

    cards, seen = [], set()
    for gen in GENRES:
        got = 0
        for m in (get("https://v3-cinemeta.strem.io/catalog/movie/top/genre=%s.json" % gen) or {}).get("metas") or []:
            if not m.get("id") or not re.match(r"^tt\d{7}$", m["id"]) or m["id"] in seen: continue
            seen.add(m["id"]); picked.append((m["id"], None, "catalog")); got += 1
            if got >= 6: break
    uniq = {}
    for tt, lv, src in picked: uniq.setdefault(tt, (lv, src))
    print("writing %d titles (%d from the device, %d catalog cards)" %
          (len(uniq), sum(1 for _, (lv, s) in uniq.items() if s == "cache"), sum(1 for _, (lv, s) in uniq.items() if s == "catalog")))

    todo = [tt for tt, (lv, s) in uniq.items() if lv is None]
    rep = {}
    for tt in todo:                                     # one at a time with a pause: the mirror has no rate limit of its own
        r = api_report(tt)
        if r is None: time.sleep(1.5); r = api_report(tt)   # a lost request is not an empty answer
        rep[tt] = r if r is not None else []
        if r is None: print("  the API did not answer for", tt)
        time.sleep(0.3)
    with ThreadPoolExecutor(max_workers=5) as ex: meta = dict(zip(uniq, list(ex.map(cine, list(uniq)))))

    # cross-check: the app's own empty answers, asked again straight from the source
    empt = 0
    for tt, lv in g["none"]:
        r = api_report(tt)
        if r is not None and not any(r): empt += 1
        time.sleep(0.3)
    print("the %d titles the app has an empty answer for: the API calls %d of them empty too" % (len(g["none"]), empt))

    if not os.path.isdir(a.out): os.makedirs(a.out)
    for f in os.listdir(a.out):
        if f.endswith(".json"): os.remove(os.path.join(a.out, f))
    rows = []
    for tt, (lv, src) in sorted(uniq.items()):
        if lv is None: lv = rep.get(tt) or []
        if src == "catalog" and any(lv): src = "catalog+report"     # (a {} answer is no report, not an empty one)
        m = meta.get(tt) or {}
        lb, why = OVERRIDE.get(tt) or label(lv)
        rec = {"tt": tt, "src": src, "name": m.get("name", ""), "genres": m.get("genres", ""),
               "desc": m.get("desc", ""), "lv": lv, "guard": lb, "why": why}
        rows.append(rec)
        with open(os.path.join(a.out, tt + ".json"), "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(rec, ensure_ascii=False, separators=(",", ":")) + "\n")
    by = {}
    for r in rows: by.setdefault(r["guard"], []).append(r)
    print("labels: " + ", ".join("%s %d" % (["gentle", "balanced", "strict", "never"][k], len(v)) for k, v in sorted(by.items())))
    print("written:", len(rows), "into", a.out)
    return 0

sys.exit(main())
