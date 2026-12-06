#!/usr/bin/env python3
"""Regenerates the content guard's labelled corpus (the .json files beside this one).

Not run by the tests: it needs the TV on the network, Cinemeta and the advisory API. The checked-in files are what
tests/guard/corpus.c counts over; this is how they were made, so the labels can be argued with rather than trusted.

  python3 collect.py [--adb <path>] [--device <host:port>] [--out <dir>]
  python3 collect.py --certs-only [--cc US]      # only adds the "cert" field to the files as they stand

What it takes:
  * every parental report the app itself keeps on disk (files/data/cache/pg/<tt>), read through run-as — the levels
    in those files are what the app weighed for itself (the vote plurality from core/parental.c), nothing is added;
  * a slice of that cache by what it says (every title with an empty answer, every title whose worst category is
    only mild — that is what the strict cut turns on — and a spread of the moderate and severe ones);
  * a slice of Cinemeta's own top catalogs (six cards per genre over seven genres): their name, summary and genres
    are what the theme word packs are weighed over, and their report is asked from the same advisory API the app
    uses, with the same plurality rule;
  * IMDb's own certification list for every one of them (/titles/<tt>/certificates): what the several dozen countries
    that reviewed this title said they would let a child watch. It names no category, so it is stored as one
    conservative local estimate for the country the device is set to, plus what it is elsewhere — the guard's rule for
    a title it has no report for at all, which is the certification's only real job.
Then every title gets Cinemeta's card (name, genres, summary: what a person would have seen) and a label from the
rule in README.md. Run the counting over them with: tests/guard/run.sh
"""
import argparse, json, os, re, ssl, subprocess, sys, time, urllib.request
from concurrent.futures import ThreadPoolExecutor

CATS = 5                                  # the guard's category order: sexuality, violence, profanity, drugs, frightening
GENRES = ["Family", "Animation", "Comedy", "Drama", "Crime", "Documentary", "Horror"]
PKG = "app.stremioorigin.tv"

# the two paths this file asks, each written once so that a source swap is a one-line change and not a hunt
API = "https://api.tiffara.com"            # an unofficial mirror of IMDb's Parents Guide: see README.md for its limits
REPORT_URL = API + "/titles/%s/parentsGuide"
CERT_URL = API + "/titles/%s/certificates"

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

def device_cc(adb, device):
    """the country the device is set to, as the app will read it from its locale; "US" when the device is not there"""
    try:
        loc = subprocess.run([adb, "-s", device, "shell", "getprop", "ro.product.locale"], capture_output=True, timeout=20)
        s = loc.stdout.decode("utf-8", "replace").strip()
        if "-" in s: return s.split("-")[-1][:2].upper()
    except Exception:
        pass
    return "US"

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

IDX = {"SEXUAL_CONTENT": 0, "VIOLENCE": 1, "PROFANITY": 2, "ALCOHOL_DRUGS": 3, "FRIGHTENING_INTENSE_SCENES": 4}
LV = {"none": 0, "mild": 1, "moderate": 2, "severe": 3}
# the guide's own sentences, kept as the guard will read them: a few per category, a few hundred bytes per title.
# IMDb writes them as short notes; cutting them any shorter loses the point of reading them at all
SENT_MAX, SENT_LEN, SENT_ALL = 4, 200, 1500

def pg_parse(o):
    """one parentsGuide answer, read the way core/parental.c reads it and one step further: the level most voted for
       per category (unless "none" has as many votes), the four vote counts of every category it names, and the
       sentences the guide itself wrote under each category. The levels are what the app weighed; the counts and the
       sentences are what it does not read yet, and are kept so the weighing can be argued about rather than guessed"""
    if o is None: return None
    lv = [0] * CATS
    votes = [[] for _ in range(CATS)]
    sents = [[] for _ in range(CATS)]
    tot = 0
    for c in o.get("parentsGuide") or []:
        i = IDX.get(c.get("category"))
        if i is None: continue
        if not votes[i]: votes[i] = [0] * 4                                # (a category the answer does not name stays []: no votes at all is not the same as four zeroes)
        none, best = 0, None
        for b in c.get("severityBreakdowns") or []:
            v, l = int(b.get("voteCount") or 0), LV.get(b.get("severityLevel"), 0)
            votes[i][l] = v
            if l == 0: none = v
            elif best is None or v > best[1]: best = (l, v)
        if best and best[1] > none: lv[i] = best[0]
        for rv in c.get("reviews") or []:
            t = " ".join((rv.get("text") or "").split())
            if not t: continue
            if len(t) > SENT_LEN:
                cut = t[:SENT_LEN]
                sp = cut.rfind(" ")
                if sp > 40: cut = cut[:sp]
                t = cut + "..."
            if tot + len(t) > SENT_ALL: break
            if len(sents[i]) < SENT_MAX:
                sents[i].append(t); tot += len(t) + 1
    return lv, votes, sents

def api_pg(tt):
    """the whole answer for a title, or None when the request never answered (which is not an empty answer)"""
    return pg_parse(get(REPORT_URL % tt))

def api_report(tt):
    """the report for a catalog card, weighed as core/parental.c weighs it: the level most voted for, unless
       "none" has as many votes; the API is an unofficial mirror of IMDb's Parents Guide and says so in README.
       None when the request never answered, which is not the same thing as an empty answer"""
    p = api_pg(tt)
    return p[0] if p else None

# ---- certifications: the same label-to-age reading core/rating.c uses, copied here so the corpus and the app cannot
# drift apart in silence (when rating.c's table changes, this one changes with it — the corpus's cert numbers are the
# test that they did). What rating.c has never seen are the labels IMDb's certificate cards use and TMDB's do not,
# and only the ones whose meaning is not in doubt; anything else stays unknown rather than guessed.
AGE_LABEL = {"G": 0, "TV-G": 0, "TV-Y": 0, "U": 0, "L": 0, "AL": 0, "TP": 0, "A": 0, "T": 0, "KN": 0, "S": 0,
             "PG": 7, "TV-PG": 7, "TV-Y7": 7, "TV-Y7-FV": 7, "PG-13": 13, "TV-14": 13, "12A": 12, "R": 16,
             "NC-17": 18, "TV-MA": 18, "X": 18}
AGE_BY_CC = {("AU", "M"): 15, ("NZ", "M"): 16, ("AR", "ATP"): 0, ("PE", "APT"): 0, ("SE", "BTL"): 0,
             ("MX", "AA"): 0, ("FR", "TOUS PUBLICS"): 0, ("BR", "LIVRE"): 0}
# an entry that was not the country's own theatre rating: a home-video or streaming rating, a self-assessment, an
# edited or cut print, an older reading of the same film. Worth knowing about, and weaker than what the board decided
WEAK = ("self-rating", "self-applied", "self applied", "netflix", "amazon", "google play", "prime video", "lsv",
        "suggestion", "video rating", "video", "dvd", "bluray", "blu-ray", "vhs", "cut", "re-rating", "new rating",
        "old rating", "edited", "tv rating", "streaming")
CERT_CC = ["US", "GB", "IE", "CA", "AU", "NZ", "DE", "FR", "SE", "NO", "DK", "FI", "NL", "PT", "ES", "IT", "BR", "AR"]

def cert_age(cc, lab):
    """a certification as an age, exactly as core/rating.c reads one: digits as they are, letters by what they mean
       in their country, a number inside the label when that is all it holds; -1 when nothing says"""
    s = (lab or "").strip()
    if not s: return -1
    if re.fullmatch(r"\d+", s): return int(s)
    u = s.upper()
    if u == "ALL": return 0
    if (cc.upper(), u) in AGE_BY_CC: return AGE_BY_CC[(cc.upper(), u)]
    if u in AGE_LABEL: return AGE_LABEL[u]
    m = re.search(r"\d+", s)
    if m:
        n = int(m.group(0))
        if 0 < n <= 21: return n
    return -1

def api_cert(tt, cc):
    """IMDb's certification list for a title, read down to the one estimate a guard can use: the age the country the
       device is set to gave it (then the countries nearest its language, then the theatre's own), taking the highest
       age a country wrote down when it gave several — "most episodes 16" and "some episodes 18" is a title you should
       assume is an 18. None when the request never answered, which is not the same as a title with no certificates."""
    o = get(CERT_URL % tt)
    if o is None: return None
    ent = []
    for c in o.get("certificates") or []:
        cc2 = ((c.get("country") or {}).get("code") or "").upper()
        lab = (c.get("rating") or "").strip()
        at = " ".join(a.lower() for a in (c.get("attributes") or []))
        if not cc2 or not lab: continue
        ent.append((cc2, lab, cert_age(cc2, lab), 1 if any(w in at for w in WEAK) else 0))
    if not ent: return {"cc": "", "lab": "", "age": -1, "weak": 0, "n": 0, "max": -1, "min": -1, "alts": []}
    def best(c2):                                   # the highest readable age a country wrote down, weak entries included:
                                                    # "the surest entry first" would take a 1979 cinema card over the
                                                    # higher one the same country wrote later for the video release, and
                                                    # hand the guard a child's age for a grown-up title. What the entry
                                                    # was is said with weak instead of deciding which card is believed —
                                                    # the same rule core/parental.c's cert_best() implements.
        cand = [e for e in ent if e[0] == c2 and e[2] >= 0]
        if not cand: return None
        p = max(cand, key=lambda e: e[2])
        return (p[0], p[1], p[2], 1 if (p[3] or len(set(e[2] for e in cand)) > 1) else 0)
    want = [cc.upper()] + [c for c in CERT_CC if c != cc.upper()]
    pick, pcc = None, ""
    for c2 in want:
        p = best(c2)
        if p: pick, pcc = p, c2; break
    if not pick:                                    # nothing any of those countries settled: the highest age anywhere
        known = [e for e in ent if e[2] >= 0]
        if known: pick = max(known, key=lambda e: e[2]); pcc = pick[0]
    strong = [e[2] for e in ent if not e[3] and e[2] >= 0]
    allk = [e[2] for e in ent if e[2] >= 0]
    alts = []
    for c2 in ("US", "GB"):
        if c2 == pcc: continue
        p = best(c2)
        if p: alts.append([p[0], p[1], p[2]])
    return {"cc": pcc, "lab": pick[1], "age": pick[2], "weak": pick[3], "n": len(ent),
            "max": max(strong) if strong else (max(allk) if allk else -1),
            "min": min(allk) if allk else -1, "alts": alts}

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

def write(out, rec):
    with open(os.path.join(out, rec["tt"] + ".json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(rec, ensure_ascii=False, separators=(",", ":")) + "\n")

def certs_for(out, tts, cc, adb=None, device=None, refresh=False):
    """the certification estimate for each title, asked one at a time with a pause; the files stand when it fails.
       refresh=True re-asks the titles that already have one: IMDb's certificate cards move (a 1979 cinema card, a later
       video card for the same film, a country joining the list), and when the reading rule changes the stored estimate
       has to be read again by the new rule or the corpus measures a rule the app no longer uses."""
    got = unk = miss = 0
    for i, tt in enumerate(tts):
        p = os.path.join(out, tt + ".json")
        if not os.path.isfile(p): continue
        with open(p, encoding="utf-8") as f: rec = json.load(f)
        if rec.get("cert") and not refresh: got += 1; continue       # already there: this run does not re-ask
        c = api_cert(tt, cc)
        if c is None: time.sleep(1.5); c = api_cert(tt, cc)         # a lost request is not an empty answer
        if c is None:
            miss += 1; print("  the certificate request did not answer for", tt)
        else:
            rec["cert"] = c; write(out, rec)
            if c["age"] >= 0: got += 1
            else: unk += 1
        if i < len(tts) - 1: time.sleep(0.25)
    print("certificates for the country the device reads (%s): %d with an age, %d with certificates this table cannot "
          "read, %d the API would not answer for" % (cc, got, unk, miss))
    return got, unk, miss

def pg_for(out, tts):
    """the vote counts and the guide's own sentences for each title, asked one at a time; the report and the label already
       in the file are left exactly as they are. A title whose answer now reads a different level than the file says is
       counted and left alone: the corpus keeps the report its label was made from, and the drift is the number this
       prints, not something to be quietly rewritten."""
    got = votes = sents = drift = miss = 0
    for i, tt in enumerate(tts):
        p = os.path.join(out, tt + ".json")
        if not os.path.isfile(p): continue
        with open(p, encoding="utf-8") as f: rec = json.load(f)
        if rec.get("pgv") and rec.get("pgt"): got += 1; continue                     # already there: this run does not re-ask
        a = api_pg(tt)
        if a is None: time.sleep(1.5); a = api_pg(tt)                                # a lost request is not an empty answer
        if a is None:
            miss += 1; print("  the report request did not answer for", tt); continue
        lv, votes5, sents5 = a
        rec["pgv"], rec["pgt"] = votes5, sents5
        if rec.get("lv") and lv and any(lv) and lv != list(rec["lv"]): drift += 1
        if any(votes5): votes += 1
        if any(sents5): sents += 1
        write(out, rec)
        got += 1
        if i < len(tts) - 1: time.sleep(0.3)
    print("report details for %d titles: %d with vote counts, %d with sentences of their own, %d the API would not "
          "answer for%s" % (got, votes, sents, miss, "" if not drift else ", and %d whose counts now weigh a different "
          "level than the report in the file (the file's own report stands, that is what its label was made from)" % drift))
    return got, votes, sents, drift, miss

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--adb", default=r"C:\Users\Marcel\AppData\Local\Android\Sdk\platform-tools\adb.exe")
    ap.add_argument("--device", default="192.168.5.136:5555")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--cc", default=None, help="the country to read the certification for (default: the device's)")
    ap.add_argument("--certs-only", action="store_true", help="only add the cert field to the files as they stand")
    ap.add_argument("--refresh-certs", action="store_true", help="with --certs-only: ask again for the titles that already have a certification, because the mirror's cards or the reading rule moved")
    ap.add_argument("--pg-only", action="store_true", help="only add the report's vote counts and sentences to the files as they stand")
    a = ap.parse_args()
    if not os.path.isdir(a.out): os.makedirs(a.out)

    if a.pg_only:
        tts = sorted(f[:-5] for f in os.listdir(a.out) if re.match(r"^tt\d{6,}\.json$", f))
        print("adding what the report is made of to %d titles as they stand (no card, no certification is re-asked)" % len(tts))
        pg_for(a.out, tts)
        return 0

    if a.certs_only:
        tts = sorted(f[:-5] for f in os.listdir(a.out) if re.match(r"^tt\d{6,}\.json$", f))
        cc = (a.cc or device_cc(a.adb, a.device)).upper()
        print("%s the certification of %d titles as they stand (no report, no card is re-asked)%s" %
              ("re-reading" if a.refresh_certs else "adding", len(tts),
               "" if a.cc else " -- asked from the device for its country, so pass --cc to keep it off the network"))
        certs_for(a.out, tts, cc, refresh=a.refresh_certs)
        return 0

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
    rep, det = {}, {}
    for tt in todo:                                     # one at a time with a pause: the mirror has no rate limit of its own
        p = api_pg(tt)
        if p is None: time.sleep(1.5); p = api_pg(tt)      # a lost request is not an empty answer
        rep[tt] = p[0] if p is not None else []
        if p is not None: det[tt] = (p[1], p[2])
        if p is None: print("  the API did not answer for", tt)
        time.sleep(0.3)
    with ThreadPoolExecutor(max_workers=5) as ex: meta = dict(zip(uniq, list(ex.map(cine, list(uniq)))))

    # cross-check: the app's own empty answers, asked again straight from the source
    empt = 0
    for tt, lv in g["none"]:
        r = api_report(tt)
        if r is not None and not any(r): empt += 1
        time.sleep(0.3)
    print("the %d titles the app has an empty answer for: the API calls %d of them empty too" % (len(g["none"]), empt))

    rows = []
    for tt, (lv, src) in sorted(uniq.items()):
        if lv is None: lv = rep.get(tt) or []
        if src == "catalog" and any(lv): src = "catalog+report"     # (a {} answer is no report, not an empty one)
        m = meta.get(tt) or {}
        lb, why = OVERRIDE.get(tt) or label(lv)
        rec = {"tt": tt, "src": src, "name": m.get("name", ""), "genres": m.get("genres", ""),
               "desc": m.get("desc", ""), "lv": lv, "guard": lb, "why": why}
        if tt in det: rec["pgv"], rec["pgt"] = det[tt]        # (asked in this run already: written with the record)
        rows.append(rec)
        write(a.out, rec)                                            # written first, so a failed run keeps its data
    for f in os.listdir(a.out):                                     # only now are the titles that fell away removed
        if re.match(r"^tt\d{6,}\.json$", f) and f[:-5] not in uniq: os.remove(os.path.join(a.out, f))
    cc = (a.cc or device_cc(a.adb, a.device)).upper()
    certs_for(a.out, sorted(uniq), cc)
    pg_for(a.out, sorted(uniq))     # (the titles asked in this run already keep their details; this asks the rest)
    by = {}
    for f in sorted(os.listdir(a.out)):
        if not re.match(r"^tt\d{6,}\.json$", f): continue
        with open(os.path.join(a.out, f), encoding="utf-8") as fh: r = json.load(fh)
        by.setdefault(r["guard"], []).append(r)
    print("labels: " + ", ".join("%s %d" % (["gentle", "balanced", "strict", "never"][k], len(v)) for k, v in sorted(by.items())))
    print("written:", len(rows), "into", a.out)
    return 0

if __name__ == "__main__":                                       # (importable, so the parsing can be tried on its own)
    sys.exit(main())
