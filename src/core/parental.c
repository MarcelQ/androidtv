#include "core/parental.h"
#include "core/net.h"
#include "core/json.h"
#include "core/i18n.h"
#include "core/store.h"
#include "core/rating.h"                                   /* rating_cc: whose age rating to read; rating_age: what a label means */
#include <sys/stat.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <strings.h>

#define PG_URL "https://api.tiffara.com/titles/%s/parentsGuide"
#define KEEP 60
static const char *CAT_KEY[PG_CATS] = { "SEXUAL_CONTENT", "VIOLENCE", "PROFANITY", "ALCOHOL_DRUGS", "FRIGHTENING_INTENSE_SCENES" };
static const char *CAT_NAME[PG_CATS] = { "Nudity", "Violence", "Profanity", "Drugs and alcohol", "Frightening scenes" };
static const char *LVL_KEY[PG_VOTES] = { "none", "mild", "moderate", "severe" }; /* (their order: PG_MILD..PG_SEVERE) */

/* the sentences the guide writes under a category, kept as its own notes are written: up to four a category, each ended
   inside 200 bytes at a word boundary, and a share for each category of the title's ceiling. The same ceiling
   tests/guard/corpus/collect.py keeps, so the words the counting run measures are the words the app reads. */
#define SENT_MAX 4
#define SENT_LEN 200
#define PG_TXTCB 900                                                    /* one category's share: measured 690 bytes the most a category of any corpus title holds */

/* The reports this run has in hand. The votes and the levels ride inside ParGuide; the sentences stay beside it, one
   answer's block of five runs of words (one per category, an empty category an empty run). 60 titles x 1.5 kB: a title's
   own words are the biggest thing the guard reads, and the picture cache is worth far more than this. */
typedef struct { char id[16]; ParGuide g; char txt[PG_TXTB]; int txtn; } Kept;
static Kept kept[KEEP]; static int keptN, keptNext;

/* kept on disk too, 30 days (an answer that says nothing: 3 days), so a title seen before needs no request: cache/pg/<id>.
   One line per answer: "v2 <at> <n> <cat> <lvl>… <named> <the votes, twenty numbers> <bytes> <the words>". A file written
   before the votes and the words were kept is read as it stands (it begins with its date, and its answer carries no
   counts): parental_conf then has nothing to count, which is the safe way round — no counts never makes a report worth
   less than it was, it only says nothing about how sure the voters were. */
static void disk_path(const char *id, char *out, size_t cap) { snprintf(out, cap, "%s/cache/pg/%s", store_data_dir(), id); }
static int disk_read(const char *id, Kept *k) {
  char p[1300]; disk_path(id, p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return 0;
  char first[16]; long at = 0; int v2 = 0, n = 0, ok = 0;
  if (fscanf(f, "%15s", first) == 1) {
    if (!strcmp(first, "v2")) { v2 = 1; ok = fscanf(f, "%ld %d", &at, &n) == 2; }
    else ok = sscanf(first, "%ld", &at) == 1 && fscanf(f, "%d", &n) == 1; }
  memset(k, 0, sizeof *k); snprintf(k->id, sizeof k->id, "%s", id);
  if (ok && (n < 0 || n > PG_CATS)) ok = 0;
  for (int i = 0; ok && i < n; i++) {
    int c = 0, l = 0; ok = fscanf(f, "%d %d", &c, &l) == 2 && c >= 0 && c < PG_CATS && l >= 1 && l <= 3;
    if (ok) { k->g.cat[i] = c; k->g.lvl[i] = l; } }
  if (ok) k->g.n = n;
  if (v2 && ok) {                                                       /* what the answer is made of: the counts, and the guide's words */
    int nm = 0; ok = fscanf(f, "%d", &nm) == 1 && nm >= 0 && nm < (1 << PG_CATS); k->g.named = nm;
    for (int c = 0; ok && c < PG_CATS; c++) for (int l = 0; ok && l < PG_VOTES; l++) {
      int v = 0; ok = fscanf(f, "%d", &v) == 1 && v >= 0 && v <= 1000000; if (ok) k->g.vote[c][l] = v; }
    int tl = 0; if (ok) ok = fscanf(f, "%d", &tl) == 1 && tl >= 0 && tl < PG_TXTB;
    if (ok && tl) { ok = fgetc(f) == ' ' && (int)fread(k->txt, 1, (size_t)tl, f) == tl; if (ok) k->txtn = tl; } }
  k->txt[PG_TXTB - 1] = 0;                                              /* however far the words got, the block ends where the array does */
  fclose(f);
  if (!ok || time(NULL) - at > (n ? 30 : 3) * 86400L) return 0;
  return 1; }
static void disk_write(const char *id, const Kept *k) {
  char p[1300], d[1300]; snprintf(d, sizeof d, "%s/cache/pg", store_data_dir()); mkdir(d, 0755); disk_path(id, p, sizeof p);
  FILE *f = fopen(p, "w"); if (!f) return;
  fprintf(f, "v2 %ld %d", (long)time(NULL), k->g.n);                    /* (the words hold no newline: their control characters are turned into spaces as they are read, so one answer is one line) */
  for (int i = 0; i < k->g.n; i++) fprintf(f, " %d %d", k->g.cat[i], k->g.lvl[i]);
  fprintf(f, " %d", k->g.named);
  for (int c = 0; c < PG_CATS; c++) for (int l = 0; l < PG_VOTES; l++) fprintf(f, " %d", k->g.vote[c][l]);
  fprintf(f, " %d", k->txtn);
  if (k->txtn) { fputc(' ', f); fwrite(k->txt, 1, (size_t)k->txtn, f); }
  fprintf(f, "\n"); fclose(f); }
static void keep(const Kept *k) {
  for (int i = 0; i < keptN; i++) if (!strcmp(kept[i].id, k->id)) { kept[i] = *k; return; }
  Kept *e = &kept[keptNext]; keptNext = (keptNext + 1) % KEEP; if (keptN < KEEP) keptN++; *e = *k; }
typedef struct Ask { char id[16]; int nw; ParGuideCb cb[4]; void *ud[4]; struct Ask *next; } Ask; /* waiters on one request */
static Ask *flying; /* the requests on their way: a second ask for one joins it */

/* the IMDb id inside an id: an episode's "tt0944947:3:5" is its show's, and so is its guide. The id may come bare or
   with the addon's kind in front of it ("imdb:tt0111167"), which is read the way board.c's guard_tt reads it: "tt" at the
   start of the id or just after a colon, digits behind it, an id's worth of them (eight, which is what IMDb's own are),
   and an episode's season and episode after a colon are left off. Anything else that happens to hold "tt" — a channel's
   or a link's id — is not an IMDb id and gets no report asked for it. */
static int tt_of(const char *id, char *out, size_t cap) {
  if (!id) return 0;
  for (const char *p = id; (p = strstr(p, "tt")); p++) {
    if (p != id && p[-1] != ':') continue;
    if (p[2] < '0' || p[2] > '9') continue;
    size_t n = 2; while (n < 12 && p[n] >= '0' && p[n] <= '9') n++;
    if (n < 8 || n >= cap) continue;
    memcpy(out, p, n); out[n] = 0; return 1; }
  return 0; }

/* a category's level: the one with the most votes other than "none", dropped when "none" has as many or more
   (some vote for everything: without this every film would show all five). The counts are kept as well: a level standing
   on three votes is not the same statement as one standing on nine hundred, and parental_conf reads the difference */
static int lvl_ix(const char *s) { for (int k = 0; k < PG_VOTES; k++) if (!strcmp(s, LVL_KEY[k])) return k; return -1; }
static int level_of(const cJSON *cat, int v[PG_VOTES]) {
  double best = 0; int lv = 0; const cJSON *b;
  cJSON_ArrayForEach(b, js_arr(cat, "severityBreakdowns")) {
    int k = lvl_ix(js_str(b, "severityLevel", "")); if (k < 0) continue;
    double d = js_num(b, "voteCount", 0); if (d < 0) d = 0; v[k] += d > 1000000 ? 1000000 : (int)d;
    if (k && d > best) { best = d; lv = k; } }
  return lv && best > v[0] ? lv : 0; }

/* one of the guide's sentences, ended where a word ends: the same cut the corpus makes, so what is weighed there is what
   is read here. Runs of spaces (the notes come over as more than one line) become one, and every control character
   becomes a space so the answer's own text cannot break the line it is kept on */
static int sent_of(const char *s, char *out, size_t cap) {
  char b[SENT_LEN + 4]; size_t o = 0; int over = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (*p < 0x20 || *p == 0x7f) { if (o && o < SENT_LEN && b[o - 1] != ' ') b[o++] = ' '; continue; }
    if (o >= SENT_LEN) { over = 1; break; }
    b[o++] = (char)*p; }
  while (o && b[o - 1] == ' ') o--;
  if (over) { size_t sp = o; while (sp && b[sp - 1] != ' ') sp--;   /* the words before the last space stay, when that space sits past the fortieth character (the cut collect.py makes) */
    if (sp && sp - 1 > 40) o = sp - 1;
    if (o + 3 < sizeof b) { memcpy(b + o, "...", 3); o += 3; } }
  if (!o || o >= cap) return 0;
  memcpy(out, b, o); out[o] = 0; return (int)o; }
static int app_sent(Kept *k, const char *piece) {                       /* into the block, until its ceiling; 0 when there is no room left */
  size_t l = strlen(piece);
  if (!l || (size_t)k->txtn + l + 1 >= PG_TXTB) return 0;
  memcpy(k->txt + k->txtn, piece, l); k->txtn += (int)l; return 1; }

static void on_net(int st, const unsigned char *body, size_t len, void *ud) {
  Ask *a = ud; (void)len; if (st == -1) { for (Ask **pp = &flying; *pp; pp = &(*pp)->next) if (*pp == a) { *pp = a->next; break; } free(a); return; }
  Kept k; memset(&k, 0, sizeof k); snprintf(k.id, sizeof k.id, "%s", a->id);
  cJSON *j = st == 200 ? net_json(body) : NULL; const cJSON *c;
  for (int cat = 0; cat < PG_CATS; cat++) {
    const cJSON *gc = NULL; cJSON_ArrayForEach(c, js_arr(j, "parentsGuide")) if (!strcmp(js_str(c, "category", ""), CAT_KEY[cat])) { gc = c; break; }
    if (gc) {
      k.g.named |= 1 << cat;                                            /* named at all: an answer its voters say is empty is not a page nobody wrote */
      int lv = level_of(gc, k.g.vote[cat]);
      if (lv && k.g.n < PG_CATS) { k.g.cat[k.g.n] = cat; k.g.lvl[k.g.n] = lv; k.g.n++; }
      int got = 0, bytes = 0; const cJSON *rv = NULL;                   /* and what it says is in that category, in words */
      cJSON_ArrayForEach(rv, js_arr(gc, "reviews")) {
        const char *t = js_str(rv, "text", ""); if (!*t) continue;
        char piece[SENT_LEN + 8]; int l = sent_of(t, piece, sizeof piece);
        if (l <= 0 || got >= SENT_MAX || bytes + l + 1 > PG_TXTCB) continue;
        if (!app_sent(&k, piece)) break;
        got++; bytes += l + 1; } }
    if (k.txtn < PG_TXTB) k.txt[k.txtn++] = 0; }                        /* the category's run ends, empty ones too: the position is what says which category this is */
  k.txt[PG_TXTB - 1] = 0;
  net_json_free(j);
  int nm = 0; for (int b = 0; b < PG_CATS; b++) if (k.g.named & (1 << b)) nm++;
  fprintf(stderr, "[parental] %s: status %d, %d categories, %d named, %d votes and %d bytes of the guide's own words\n",
    a->id, st, k.g.n, nm, k.g.vote[0][0] + k.g.vote[1][0] + k.g.vote[2][0] + k.g.vote[3][0] + k.g.vote[4][0], k.txtn);
  if (st == 200) { keep(&k); disk_write(a->id, &k); } /* (a failure is not kept: asked again next time) */
  for (Ask **pp = &flying; *pp; pp = &(*pp)->next) if (*pp == a) { *pp = a->next; break; }
  for (int i = 0; i < a->nw; i++) if (a->cb[i]) a->cb[i](&k.g, a->ud[i]); free(a); }

void parental_get(const char *id, ParGuideCb cb, void *ud) {
  char t[16]; if (!tt_of(id, t, sizeof t)) return; /* (an episode: its show's guide) */
  for (int i = 0; i < keptN; i++) if (!strcmp(kept[i].id, t)) { if (cb) cb(&kept[i].g, ud); return; }
  { Kept k; if (disk_read(t, &k)) { keep(&k); if (cb) cb(&k.g, ud); return; } }
  for (Ask *f = flying; f; f = f->next) if (!strcmp(f->id, t)) { if (cb && f->nw < 4) { f->cb[f->nw] = cb; f->ud[f->nw] = ud; f->nw++; } return; } /* (already on its way) */
  Ask *a = calloc(1, sizeof *a); if (!a) return; snprintf(a->id, sizeof a->id, "%s", t); if (cb) { a->cb[0] = cb; a->ud[0] = ud; a->nw = 1; }
  char url[160]; snprintf(url, sizeof url, PG_URL, t); if (!net_get(url, on_net, a)) { free(a); return; } a->next = flying; flying = a;
}
const char *parental_cat_name(int cat) { return cat >= 0 && cat < PG_CATS ? T(CAT_NAME[cat]) : ""; }

/* ---- IMDb's own age rating for the same title: its certificate cards. The same unofficial mirror, the same one request
   per title, the same memory-then-disk shape as a report (30 days; 3 when nothing readable came back). It is evidence of
   how grown-up a title is and never of which category that is about, and it is picked by country in the order
   tests/guard/corpus/collect.py picks it, so the number measured there is the number weighed here. */
#define CERT_URL "https://api.tiffara.com/titles/%s/certificates"
#define CERT_MAX 64                                             /* cards of one title: 54 was the most over the corpus's 107 */
static const char *CERT_CC[] = { "US", "GB", "IE", "CA", "AU", "NZ", "DE", "FR", "SE", "NO", "DK", "FI", "NL", "PT", "ES", "IT", "BR", "AR" };
static const char *CERT_WEAK[] = { "self-rating", "self-applied", "self applied", "netflix", "amazon", "google play", "prime video",
  "lsv", "suggestion", "video rating", "video", "dvd", "bluray", "blu-ray", "vhs", "cut", "re-rating", "new rating", "old rating",
  "edited", "tv rating", "streaming" };                                        /* an entry that is not what a country's own board decided for its cinemas */

/* have: this run knows what IMDb says about the title, including that it says nothing — so a title with no card opens the
   disk once rather than once a frame, which matters because the guard reads the age while it weighs a card. */
typedef struct { char id[16]; ParCert c; int have; } CKept;
static CKept ckept[KEEP]; static int ckeptN, ckeptNext;
typedef struct CAsk { char id[16]; int nw; ParCertCb cb[4]; void *ud[4]; struct CAsk *next; } CAsk;
static CAsk *cflying;
typedef struct { char cc[4], lab[24]; int age, weak; } Card;   /* one country's card, as the answer writes it */

static void ckeep_add(const CKept *k) {
  for (int i = 0; i < ckeptN; i++) if (!strcmp(ckept[i].id, k->id)) { ckept[i] = *k; return; }
  CKept *e = &ckept[ckeptNext]; ckeptNext = (ckeptNext + 1) % KEEP; if (ckeptN < KEEP) ckeptN++; *e = *k; }

/* a card's label as an age: core/rating.c's table (the one the viewer notice's age comes from too, so the age on a card and
   the age the person's language was chosen for agree), plus the one pair a single table cannot hold: a bare "M" is 15 in
   Australia and 16 in New Zealand, so that letter is read by its country here and nowhere else. */
static int cert_age(const char *cc, const char *lab) {
  if (lab && *lab == 'M' && !lab[1] && !strncasecmp(cc, "AU", 2)) return 15;
  if (lab && *lab == 'M' && !lab[1] && !strncasecmp(cc, "NZ", 2)) return 16;
  Rating r; memset(&r, 0, sizeof r); snprintf(r.rating, sizeof r.rating, "%s", lab ? lab : "");
  return rating_age(&r); }
static int cert_weak(const cJSON *x) {
  const cJSON *a; cJSON_ArrayForEach(a, js_arr(x, "attributes")) {
    const char *s = cJSON_IsString(a) ? a->valuestring : ""; if (!*s) continue;
    for (size_t i = 0; i < sizeof CERT_WEAK / sizeof CERT_WEAK[0]; i++) if (strcasestr(s, CERT_WEAK[i])) return 1; }
  return 0; }

/* The highest readable age a country wrote down, weak entries included, and `weak` set when that entry is one or when the
   country's own entries disagree. Taking a non-weak card first would be the wrong politeness: A Christmas Story carries a
   US board card of 1979 reading "PG" and later US entries reading higher, and the older one is the only unqualified entry
   of the three — so "the surest entry, then the highest age" hands the guard a 7 for a title the same country later sent
   at 13, and the age chip on its card says so out loud. An age is asked for as a floor and shown as a fact, so the highest
   reading of the country is the honest one; what the entry was (board, streaming, an edited print) is said beside it
   instead of deciding which card is believed. This is also the rule the corpus states (tests/guard/corpus/README.md:
   "read at its highest age, and an entry marked self-applied, streaming, home-video, cut or edited is kept but marked
   weak"), so the app and the measurement read the same card. */
static int cert_best(const Card *cd, int n, const char *cc2) {
  int pick = -1;
  for (int i = 0; i < n; i++) {
    if (strncasecmp(cd[i].cc, cc2, 2) || cd[i].age < 0) continue;
    if (pick < 0 || cd[i].age > cd[pick].age) pick = i; }
  return pick; }

static void cert_path(const char *id, char *out, size_t cap) { snprintf(out, cap, "%s/cache/cert/%s", store_data_dir(), id); }
static int cert_read(const char *id, CKept *k) {
  char p[1300]; cert_path(id, p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return 0;
  char ln[128]; int ok = 0, age = -1, weak = 0, nc = 0, hi = 0, lo = 0; long at = 0; char cc[8] = "", lab[32] = "";
  if (fgets(ln, sizeof ln, f)) {
    /* Nine fields, the last of them allowed to be empty: a title IMDb lists no cards for has no country and no label to
       name. An empty last field makes the run at the end of the format fail, and a cache line read as broken is a cache
       line treated as absent — which for such a title would mean opening its missing file once a frame forever instead of
       once a run. So seven fields is a whole line, and its label is whatever is left after them, spaces and all. */
    char l2[40];
    int n = sscanf(ln, "v1 %ld %d %d %d %d %d %7s %39[^\n]", &at, &age, &weak, &nc, &hi, &lo, cc, l2);
    ok = n >= 7 && age >= -1 && age <= 25 && weak >= 0 && weak <= 1 && nc >= 0 && nc <= 512 && hi >= 0 && hi <= 25 && lo >= 0 && lo <= 25;
    if (ok) { const char *s = n >= 8 ? l2 : ""; while (*s == ' ') s++;
      size_t l = strlen(s); while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ')) l--;
      if (l > sizeof lab - 1) l = sizeof lab - 1; memcpy(lab, s, l); lab[l] = 0; }
    if (!strcmp(cc, "---")) cc[0] = 0; }            /* (written for a title IMDb lists no cards for) */
  fclose(f);
  if (!ok || time(NULL) - at > (age >= 0 ? 30 : 3) * 86400L) return 0;
  memset(k, 0, sizeof *k); snprintf(k->id, sizeof k->id, "%s", id);
  k->c.age = age; k->c.weak = weak; k->c.nc = nc; k->c.hi = hi; k->c.lo = lo;
  snprintf(k->c.cc, sizeof k->c.cc, "%.3s", cc); snprintf(k->c.lab, sizeof k->c.lab, "%.23s", lab);
  k->have = 1; return 1; }
static void cert_write(const char *id, const CKept *k) {
  char p[1300], d[1300]; snprintf(d, sizeof d, "%s/cache/cert", store_data_dir()); mkdir(d, 0755); cert_path(id, p, sizeof p);
  FILE *f = fopen(p, "w"); if (!f) return;
  /* %.3s, not %3s: the field is a country code of two or three letters and must not be padded out to three, because the
     label behind it is read as the rest of the line and a pad character would be the first thing it saw. */
  fprintf(f, "v1 %ld %d %d %d %d %d %.3s %s\n", (long)time(NULL), k->c.age, k->c.weak, k->c.nc, k->c.hi, k->c.lo,
          k->c.cc[0] ? k->c.cc : "---", k->c.lab); fclose(f); }

static void on_cert(int st, const unsigned char *body, size_t len, void *ud) {
  CAsk *a = ud; (void)len;
  if (st == -1) { for (CAsk **pp = &cflying; *pp; pp = &(*pp)->next) if (*pp == a) { *pp = a->next; break; } free(a); return; }
  cJSON *j = st == 200 ? net_json(body) : NULL;
  Card cd[CERT_MAX]; int n = 0; const cJSON *x;
  cJSON_ArrayForEach(x, js_arr(j, "certificates")) {
    if (n >= CERT_MAX) break;
    const char *c2 = js_str(js_obj(x, "country"), "code", ""), *lab = js_str(x, "rating", "");
    if (!*c2 || !*lab) continue;
    snprintf(cd[n].cc, sizeof cd[n].cc, "%.3s", c2);
    for (char *p = cd[n].cc; *p; p++) *p = (char)toupper((unsigned char)*p);
    size_t o = 0; for (const unsigned char *p = (const unsigned char *)lab; *p && o + 1 < sizeof cd[n].lab; p++)
      cd[n].lab[o++] = (*p < 0x20 || *p == 0x7f) ? ' ' : (char)*p;          /* one card stays one field of one line */
    while (o && cd[n].lab[o - 1] == ' ') o--; cd[n].lab[o] = 0;
    cd[n].age = cert_age(cd[n].cc, cd[n].lab); cd[n].weak = cert_weak(x); n++; }
  net_json_free(j);
  ParCert c; memset(&c, 0, sizeof c); c.age = -1; c.nc = n;
  int hi = -1, lo = -1;
  for (int i = 0; i < n; i++) if (cd[i].age >= 0) { if (hi < cd[i].age) hi = cd[i].age; if (lo < 0 || cd[i].age < lo) lo = cd[i].age; }
  c.hi = hi > 0 ? hi : 0; c.lo = lo > 0 ? lo : 0;
  int pick = -1; const char *own = rating_cc();
  if ((pick = cert_best(cd, n, own)) < 0)
    for (size_t i = 0; i < sizeof CERT_CC / sizeof CERT_CC[0] && pick < 0; i++)
      if (strncasecmp(CERT_CC[i], own, 2)) pick = cert_best(cd, n, CERT_CC[i]);
  if (pick < 0) {                        /* none of those countries has a readable card: the highest readable age anywhere,
                                            a weak entry included — the same reason as in cert_best, and the entry's own
                                            kind is said with weak rather than chosen round to hide it */
    for (int i = 0; i < n; i++) if (cd[i].age >= 0 && (pick < 0 || cd[i].age > cd[pick].age)) pick = i; }
  if (pick >= 0) { c.age = cd[pick].age; c.weak = cd[pick].weak; snprintf(c.cc, sizeof c.cc, "%.3s", cd[pick].cc); snprintf(c.lab, sizeof c.lab, "%.23s", cd[pick].lab);
    /* weak also means the country itself did not say one thing: several readable ages from one board card to another is
       a title whose rating moved (a 1979 cinema card, a later video card, an edited print), and a person reading the age
     on the card is entitled to know the number behind it was argued about. */
    int chi = -1, clo = -1;
    for (int i = 0; i < n; i++) if (!strncasecmp(cd[i].cc, c.cc, 2) && cd[i].age >= 0) { if (chi < cd[i].age) chi = cd[i].age; if (clo < 0 || cd[i].age < clo) clo = cd[i].age; }
    if (chi > clo) c.weak = 1; }
  fprintf(stderr, "[parental] %s certificates: status %d, %d countries, age %d%s%s%s\n", a->id, st, n, c.age,
    c.age >= 0 ? " from " : "", c.age >= 0 ? c.cc : "", c.age >= 0 && c.weak ? " (a streaming, self-applied or re-cut entry, or that country wrote several ages)" : "");
  CKept k; memset(&k, 0, sizeof k); snprintf(k.id, sizeof k.id, "%s", a->id); k.c = c; k.have = 1;
  if (st == 200) { ckeep_add(&k); cert_write(a->id, &k); }                 /* (a failure is not kept: asked again next time) */
  for (CAsk **pp = &cflying; *pp; pp = &(*pp)->next) if (*pp == a) { *pp = a->next; break; }
  for (int i = 0; i < a->nw; i++) if (a->cb[i]) a->cb[i](&c, a->ud[i]); free(a); }

void certificates_get(const char *id, ParCertCb cb, void *ud) {
  char t[16]; if (!tt_of(id, t, sizeof t)) return;                        /* an episode: its show's cards, as its guide is */
  for (int i = 0; i < ckeptN; i++) if (!strcmp(ckept[i].id, t)) { if (ckept[i].have) { if (cb) cb(&ckept[i].c, ud); return; } break; }
  /* ^ an entry kept by a look alone (parental_cert_known, drawing a card) says only that there was no file to read: the
     title is asked for as usual, and the look is what stops that file being opened again for the same card a frame later */
  { CKept k; if (cert_read(t, &k)) { ckeep_add(&k); if (cb) cb(&k.c, ud); return; } }
  for (CAsk *f = cflying; f; f = f->next) if (!strcmp(f->id, t)) { if (cb && f->nw < 4) { f->cb[f->nw] = cb; f->ud[f->nw] = ud; f->nw++; } return; }   /* (already on its way: this one is told when it lands) */
  /* A page of cards is a hundred titles, and a page turned is a hundred more: three asks on their way is what the mirror
     is owed, whoever asked. The same title joining a flying ask costs nothing, so a slow mirror slows the rest rather
     than being leaned on; the asks that wait are simply asked again when the cards are weighed again. */
  { int fly = 0; for (CAsk *f = cflying; f; f = f->next) fly++; if (fly >= 3) return; }
  CAsk *a = calloc(1, sizeof *a); if (!a) return; snprintf(a->id, sizeof a->id, "%s", t);
  if (cb) { a->cb[0] = cb; a->ud[0] = ud; a->nw = 1; }
  char url[160]; snprintf(url, sizeof url, CERT_URL, t);
  if (!net_get(url, on_cert, a)) { free(a); return; } a->next = cflying; cflying = a; }

/* what is known right now, without asking and without waiting: 0 when nothing is (which weighs as no certificate at all,
   never as a certificate for all ages). A title asked about before but not answered is opened from disk once, and the
   answer stays in memory for the run; when a card arrives later the guard weighs the card again (core/guard.c keeps the
   age its verdict was weighed with). */
/* what is kept for a title, memory then disk, asked for neither: the pointer is into this file's own table, so take what
   is needed from it at once rather than holding it across another title. NULL when nothing is kept — which for a title
   IMDb has no cards for is a fact, and is remembered as one so its missing file is opened once a run, not once a frame. */
const ParCert *parental_cert_known(const char *id) {
  char t[16]; if (!tt_of(id, t, sizeof t)) return NULL;
  for (int i = 0; i < ckeptN; i++) if (!strcmp(ckept[i].id, t)) return ckept[i].have ? &ckept[i].c : NULL;
  CKept k; if (!cert_read(t, &k)) { memset(&k, 0, sizeof k); snprintf(k.id, sizeof k.id, "%s", t); k.c.age = -1; k.have = 0; }
  ckeep_add(&k);
  for (int i = 0; i < ckeptN; i++) if (!strcmp(ckept[i].id, t)) return ckept[i].have ? &ckept[i].c : NULL;
  return NULL; }

int parental_cert_age(const char *id) {
  const ParCert *c = parental_cert_known(id);
  return c && c->age > 0 ? c->age : 0; }

/* ---- what the app already has for a title, read without asking. The boards and the title page show the report's words
   where titles are chosen (ui/report.c): a card that only wants words to draw asks the mirror nothing at all, and over
   the reports a device has already gathered (208 on the one this work was driven on) that is most of what a person sees. */
static char pgNone[KEEP][16]; static int pgNoneN, pgNoneNext;    /* asked the disk, found no file: said once per title, never once a frame */
static int pg_seen_none(const char *id) { for (int i = 0; i < pgNoneN; i++) if (!strcmp(pgNone[i], id)) return 1; return 0; }

const ParGuide *parental_known(const char *id) {
  char t[16]; if (!tt_of(id, t, sizeof t)) return NULL;
  for (int i = 0; i < keptN; i++) if (!strcmp(kept[i].id, t)) return &kept[i].g;
  if (pg_seen_none(t)) return NULL;
  Kept k;
  if (!disk_read(t, &k)) {
    int j = pgNoneN < KEEP ? pgNoneN++ : pgNoneNext; pgNoneNext = (pgNoneNext + 1) % KEEP; snprintf(pgNone[j], sizeof pgNone[j], "%s", t);
    return NULL; }
  keep(&k);
  for (int i = 0; i < keptN; i++) if (!strcmp(kept[i].id, t)) return &kept[i].g;
  return NULL; }

/* the age as the country whose cards the app reads wrote it: IMDb's own label, letter for letter ("12", "15", "18",
   "12A", "Tous publics"), and the country's code in front of it when that card is not the country the app's language
   points at — a Polish card on an English television reads "PL 12", because whose number it is belongs with the number.
   With no card kept, the official rating the viewer notice uses (core/rating.c: TMDB for the app's country, else Wikidata)
   says it in that country's letters. A number is never turned into another country's letters, and letters into a number:
   a television in the United Kingdom shows 12/15/18 because that is the card it has, not because 13 was renamed.
   0 and -1 mean what ParCert.age means: an age for all ages, and nothing known. */
int parental_age_label(const char *id, char *out, size_t cap) {
  if (out && cap) out[0] = 0;
  char t[16]; if (!tt_of(id, t, sizeof t)) return -1;
  const ParCert *c = parental_cert_known(t);
  if (c && c->age >= 0 && c->lab[0]) {
    if (out) { if (!strncasecmp(c->cc, rating_cc(), 2)) snprintf(out, cap, "%.23s", c->lab);
               else snprintf(out, cap, "%.3s %.23s", c->cc, c->lab); }
    return c->age; }
  const Rating *r = rating_known(t);
  int ag = rating_age(r);
  if (r && ag >= 0 && r->rating[0]) { if (out) snprintf(out, cap, "%s", r->rating); return ag; }
  return -1; }

/* the guide's sentences for one category of a title whose answer is in hand ("" when it wrote none, or when this run has
   let the answer go again: the words are only ever read where the report itself is, so losing them loses nothing that
   stands). The block is five runs of words in the categories' order; an empty category is an empty run */
const char *parental_text(const char *id, int cat) {
  char t[16]; if (cat < 0 || cat >= PG_CATS || !tt_of(id, t, sizeof t)) return "";
  for (int i = 0; i < keptN; i++) if (!strcmp(kept[i].id, t)) {
    const char *p = kept[i].txt, *end = kept[i].txt + kept[i].txtn;
    for (int c = 0; c < cat && p < end; c++) p += strlen(p) + 1;
    return p < end ? p : ""; }
  return ""; }
