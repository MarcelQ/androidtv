#include "core/parental.h"
#include "core/net.h"
#include "core/json.h"
#include "core/i18n.h"
#include "core/store.h"
#include <sys/stat.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* the IMDb id inside an id: an episode's "tt0944947:3:5" is its show's, and so is its guide */
static int tt_of(const char *id, char *out, size_t cap) {
  size_t n = 0; if (!id || strncmp(id, "tt", 2) || n >= cap) return 0;
  while (id[n] && id[n] != ':' && n + 1 < cap) { out[n] = id[n]; n++; } out[n] = 0; return n > 2; }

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
