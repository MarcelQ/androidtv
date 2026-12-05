/* tests/guard/corpus.c : the content guard weighed over a labelled corpus (tests/guard/corpus/).
   It answers one question the unit tests cannot: how often the guard keeps a card's picture back when a parent
   would not have wanted it, and how often it lets a card stand when they would. Each corpus title carries the
   report the app would have (its five category levels), the card the person would have seen (name, summary, genres)
   and the verdict a sensible parent was asked for — the least strictness at which that title's art should be kept
   back, or never. The rule that made those labels is written in corpus/README.md; this file only counts.

   Informational by design: it prints the numbers, and fails only when the corpus itself cannot be read. Every
   later change to the weighing has then a number to be measured against, in its own commit message. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include "core/guard.h"
#include "cJSON.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("corpus: FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* the store and the clock, standing in as they do for the weighing test: the rules here are handed to the guard
   directly, so only its kept-out list and its "shown clear" table read the store, and nothing writes it */
static double clk = 1000; double app_now(void); double app_now(void) { return clk; clk += 0.01; }
const char *store_get(const char *key, const char *def);
const char *store_get(const char *key, const char *def) { (void)key; return def; }
void store_set(const char *key, const char *value);
void store_set(const char *key, const char *value) { (void)key; (void)value; }

#define MAX 256
typedef struct { Item it; int lv[PG_CATS], want, cert, certweak, certn; char certcc[4], certlab[16];
                 int pgv[PG_CATS][4], haspv[PG_CATS]; char *pgt[PG_CATS]; } T;   /* want: 0 gentle, 1 balanced, 2 strict, 3 never; cert: the age the title's own country gave it, -1 when nothing says; certn: how many countries IMDb lists at all; pgv: the four vote counts of the report's own levels (none, mild, moderate, severe) for every category the report names, haspv whether it named it at all, pgt: the sentences the report wrote under that category */
static T t[MAX]; static int n;
static char senta[MAX][PG_CATS][820]; static int sentBytes;   /* collect.py keeps at most 1500 bytes of them per title */

/* what-if, and corpus-side only: the certification is not a source the guard reads yet — its client comes later, and
   GUARD_W_CERT is only reserved. What is measured here is the policy the counting run exists to justify: that a title
   the guard has nothing to say about is kept back when its age rating alone is grown-up enough, at a floor per
   strictness (a gentle look wants 15 or R, a balanced one 13, a strict one 12). So the run asks, for every card it lets
   stand today, whether that rule would have kept it back — and says how many of those the labels call never, which is
   the honest way to see what a floor costs as well as what it catches. */
static const int CERT_FLOOR[3] = { 15, 13, 12 };

static int cmp_tt(const void *a, const void *b) { return strcmp(((const T *)a)->it.id, ((const T *)b)->it.id); }

static int load(const char *dir) {
  DIR *d = opendir(dir); if (!d) { printf("corpus: no such directory: %s\n", dir); return 0; }
  struct dirent *e; char path[1024];
  while ((e = readdir(d)) != NULL) {
    size_t l = strlen(e->d_name);
    if (l < 6 || strcmp(e->d_name + l - 5, ".json") || n >= MAX) continue;
    snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
    FILE *f = fopen(path, "rb"); if (!f) continue;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 65536) { fclose(f); continue; }
    char *b = malloc((size_t)sz + 1); if (!b) { fclose(f); break; }
    size_t got = fread(b, 1, (size_t)sz, f); fclose(f); b[got] = 0;
    cJSON *j = cJSON_Parse(b); free(b);
    if (!j) { printf("corpus: unreadable: %s\n", path); fails++; continue; }
    T *x = &t[n++]; memset(x, 0, sizeof *x);
    const cJSON *v;
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "tt"))) snprintf(x->it.id, sizeof x->it.id, "%s", v->valuestring);
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "name"))) snprintf(x->it.name, sizeof x->it.name, "%s", v->valuestring);
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "desc"))) snprintf(x->it.description, sizeof x->it.description, "%s", v->valuestring);
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "genres"))) snprintf(x->it.genres, sizeof x->it.genres, "%s", v->valuestring);
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "guard"))) x->want = (int)v->valueint;
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "lv")) && cJSON_IsArray(v)) {
      int i = 0; for (const cJSON *c = v->child; c && i < PG_CATS; c = c->next, i++) x->lv[i] = (int)c->valueint; }
    x->cert = -1;
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "cert")) && cJSON_IsObject(v)) {
      const cJSON *cc = cJSON_GetObjectItemCaseSensitive(v, "cc"), *lab = cJSON_GetObjectItemCaseSensitive(v, "lab");
      const cJSON *ag = cJSON_GetObjectItemCaseSensitive(v, "age"), *wk = cJSON_GetObjectItemCaseSensitive(v, "weak");
      if (cJSON_IsNumber(ag)) x->cert = (int)ag->valueint;
      if (cJSON_IsString(cc)) snprintf(x->certcc, sizeof x->certcc, "%s", cc->valuestring);
      if (cJSON_IsString(lab)) snprintf(x->certlab, sizeof x->certlab, "%s", lab->valuestring);
      if (cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(v, "n"))) x->certn = (int)cJSON_GetObjectItemCaseSensitive(v, "n")->valueint;
      x->certweak = cJSON_IsNumber(wk) ? (int)wk->valueint : 0; }
    { int si = (int)(x - t);                      /* what the report is made of: the votes behind each level, and the
                                                     sentences written under it — both kept, neither weighed by the guard yet */
      if ((v = cJSON_GetObjectItemCaseSensitive(j, "pgv")) && cJSON_IsArray(v)) {
        int c = 0;
        for (const cJSON *cat = v->child; cat && c < PG_CATS; cat = cat->next, c++) {
          if (cJSON_IsArray(cat) && cat->child) {        /* an empty list means the report says nothing about this category */
            int l = 0; for (const cJSON *q = cat->child; q && l < 4; q = q->next, l++) x->pgv[c][l] = (int)q->valueint;
            x->haspv[c] = 1; }
        }
      }
      if ((v = cJSON_GetObjectItemCaseSensitive(j, "pgt")) && cJSON_IsArray(v)) {
        int c = 0;
        for (const cJSON *cat = v->child; cat && c < PG_CATS; cat = cat->next, c++) {
          if (cJSON_IsArray(cat)) {
            char *dst = senta[si][c]; size_t used = 0;
            for (const cJSON *s = cat->child; s; s = s->next) {
              if (!cJSON_IsString(s) || !s->valuestring || !*s->valuestring) continue;
              size_t room = sizeof senta[si][c] - used;
              int w = snprintf(dst + used, room, "%s ", s->valuestring);
              if (w < 0 || (size_t)w >= room) break;
              used += (size_t)w; }
            if (used) { sentBytes += (int)used; x->pgt[c] = dst; } }
        }
      }
    }
    cJSON_Delete(j);
  }
  closedir(d); qsort(t, (size_t)n, sizeof t[0], cmp_tt);
  return n > 40;
}

/* the rules as the app reads them at that strictness: every category on, that level's own packs, its words read, and
   the genres either nothing blocked (a parent who named none) or all six offered (what they get when they block the
   broad ones: Horror, True crime, Crime, War, Erotic, Anime) */
static GuardConf cf(int level, const char *genres) {
  GuardConf c; memset(&c, 0, sizeof c);
  c.mode = 1; c.level = level; c.cats = guard_def_cats(level); c.themes = guard_def_themes(level);
  c.text = guard_def_text(level); c.why = 1; c.genres = genres; return c; }

static int has_report(const T *x) { for (int c = 0; c < PG_CATS; c++) if (x->lv[c]) return 1; return 0; }

static void pg_of(const T *x, ParGuide *g) {
  memset(g, 0, sizeof *g);
  for (int c = 0; c < PG_CATS; c++) if (x->lv[c]) { g->cat[g->n] = c; g->lvl[g->n++] = x->lv[c]; } }

/* one source on its own, everything else asleep: what a report alone, the words alone or the blocked genres alone
   would do with this card. The reason the guard names cannot tell these apart (a blocked genre reports itself as its
   category, and a pack that reaches the line names itself over a report that was there first), so the mistakes are
   attributed by asking each source alone rather than by reading the tag. Each probe is weighed under its own id: the
   verdict cache keys on the id, and a words-only probe in the pass that blocks no genre is otherwise the very config
   the pass itself just weighed, cache entry and all */
static int alone(const T *x, int lvl, const char *genres, int useR, int useW, int useG, const char **who) {
  ParGuide g; pg_of(x, &g);
  GuardConf c = cf(lvl, useG ? genres : "");
  if (!useW) c.text = 0;
  const ParGuide *pg = useR && g.n ? &g : NULL;
  Item q; memcpy(&q, &x->it, sizeof q);
  size_t l = strlen(q.id); if (l + 2 < sizeof q.id) { q.id[l] = (char)('r' + useG * 2 + useW); q.id[l + 1] = 0; }
  int w = GUARD_W_NONE, v = guard_check(&q, pg, &c, &w);
  if (who) *who = v ? (useR ? "the report" : useW ? guard_why_name(w) : "the genre") : "";
  return v;
}

/* one pass: how the guard's verdicts compare with the labels, and for the mistakes which sources could have said so */
static void pass(const char *what, const char *genres) {
  printf("== %s\n", what);
  printf("   %-9s %8s %8s %8s   wrongly guarded on: report, words, genre\n", "", "guarded", "wrong", "missed");
  for (int lv = 0; lv < 3; lv++) {
    int guarded = 0, wrong = 0, missed = 0, wrep = 0, wword = 0, wgen = 0, unk = 0, unkg = 0;
    int cf_add = 0, cf_never = 0, cf_norep = 0, cf_thin = 0;
    for (int i = 0; i < n; i++) {
      ParGuide g; pg_of(&t[i], &g);
      GuardConf c = cf(lv, genres);
      int w = GUARD_W_NONE;
      int got = guard_check(&t[i].it, g.n ? &g : NULL, &c, &w);   /* what the person's rules do with this card */
      int want = t[i].want <= lv;                                 /* and what a parent asked for at this strictness */
      if (got) guarded++;
      if (got && !want) {
        wrong++;                                                  /* a source is counted when it guards on its own */
        if (alone(&t[i], lv, genres, 1, 0, 0, NULL)) wrep++;
        if (alone(&t[i], lv, genres, 0, 1, 0, NULL)) wword++;
        if (genres && *genres && alone(&t[i], lv, genres, 0, 0, 1, NULL)) wgen++;
      }
      if (!got && want) missed++;
      if (!has_report(&t[i])) { unk++; if (got) unkg++; }
      if (!got && t[i].cert >= CERT_FLOOR[lv]) {                  /* the certification floor, what-if: it would speak where nothing else did */
        cf_add++; if (t[i].want == 3) cf_never++;
        if (!has_report(&t[i])) cf_norep++; else cf_thin++; }
    }
    const char *LN[3] = { "gentle", "balanced", "strict" };
    printf("   %-9s %8d %8d %8d   %d, %d, %d\n", LN[lv], guarded, wrong, missed, wrep, wword, wgen);
    printf("             titles with no report at all: %d, of which something guarded them: %d\n", unk, unkg);
    printf("             what-if a certification of %d or more guarded a card by itself: +%d cards kept back"
           " (%d with no report at all, %d whose report the guard already had), of the new ones %d labelled never\n",
      CERT_FLOOR[lv], cf_add, cf_norep, cf_thin, cf_never);
    if (getenv("SB_CORPUS_LIST")) {
      for (int i = 0; i < n; i++) {
        ParGuide g; pg_of(&t[i], &g);
        GuardConf c = cf(lv, genres);
        int w = GUARD_W_NONE;
        int got = guard_check(&t[i].it, g.n ? &g : NULL, &c, &w), want = t[i].want <= lv;
        if (got == want) continue;
        const char *a = "", *b = "", *cc = "";
        if (got) { alone(&t[i], lv, genres, 1, 0, 0, &a); alone(&t[i], lv, genres, 0, 1, 0, &b);
          if (genres && *genres) alone(&t[i], lv, genres, 0, 0, 1, &cc); }
        char by[160]; snprintf(by, sizeof by, "%s%s%s%s", *a ? a : "nothing alone", *b ? " + " : "", b,
          *cc ? " + the genre" : "");
        printf("               %-9s %-26s want=%d got=%s   by %s\n", t[i].it.id, t[i].it.name, t[i].want,
          got ? "guarded" : "clear", by);
      }
    }
  }
}

/* the report's own strength, corpus side only: what the counting run needs to know before P4 lets the vote counts set
   the guard's confidence. For every category a report names, the level it settled on, the count behind it, and the
   count of its strongest rival (which may be "none": the report's own answer to "was there anything at all"). Then how
   those fall out under the rule P4 intends — settled at 25 votes or more and twice its rival, thin under 10, sound in
   between — and how many of the settled ones are titles the labels want left alone, which is the price of trusting a
   count without looking at what was counted. */
static void report_strength(void) {
  int cat = 0, withv = 0, withs = 0;
  int wb[5] = { 0, 0, 0, 0, 0 };                        /* the count behind the level: under 10, 10..24, 25..99, 100..999, 1000 or more */
  int cf[4] = { 0, 0, 0, 0 };                           /* thin, sound, settled, and settled on a title the labels call never */
  for (int i = 0; i < n; i++) {
    int hv = 0, hs = 0;
    for (int c = 0; c < PG_CATS; c++) {
      if (t[i].haspv[c]) hv = 1;
      if (t[i].pgt[c]) hs = 1;
      if (!t[i].lv[c] || !t[i].haspv[c]) continue;      /* only the categories the app weighed; the report's own level */
      int win = t[i].pgv[c][t[i].lv[c]], rival = 0, hi = t[i].lv[c];
      cat++;
      for (int l = 0; l < 4; l++) if (l != hi && t[i].pgv[c][l] > rival) rival = t[i].pgv[c][l];
      wb[win < 10 ? 0 : win < 25 ? 1 : win < 100 ? 2 : win < 1000 ? 3 : 4]++;
      int k = win < 10 ? 0 : (win >= 25 && win >= 2 * rival) ? 2 : 1;
      cf[k]++;
      if (k == 2 && t[i].want == 3) cf[3]++; }
    if (hv) withv++;
    if (hs) withs++; }
  printf("what a report is made of: %d titles carry the vote counts and %d carry sentences of their own (%d bytes of "
         "them, the most the app will keep per title); %d weighed categories\n", withv, withs, sentBytes, cat);
  printf("             the votes behind the level a report settled on: under 10: %d, 10-24: %d, 25-99: %d, 100-999: %d, "
         "1000 or more: %d\n", wb[0], wb[1], wb[2], wb[3], wb[4]);
  printf("             as P4 would read them (25 votes or more and twice its rival is settled, under 10 is thin): "
         "thin %d, sound %d, settled %d — of the settled ones %d belong to titles the labels want left alone\n",
    cf[0], cf[1], cf[2], cf[3]);
}

int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : getenv("SB_CORPUS");
  if (!dir) { printf("corpus: no directory given (SB_CORPUS or one argument)\n"); return 1; }
  const char *assets = getenv("GM_ASSETS");
  guard_init(assets);                                              /* the words the app ships, or the built-in ones */
  int words = 0; for (int i = 0; i < GUARD_THEMES; i++) words += guard_theme_words(i);
  if (!load(dir)) { printf("corpus: could not read %s\n", dir); return 1; }
  int rep = 0; for (int i = 0; i < n; i++) if (has_report(&t[i])) rep++;
  printf("corpus: %d titles, %d with a report, %d with none — words: %s (%d), every category on\n",
    n, rep, n - rep, assets ? "the asset's packs" : "built in", words);
  int cc_ok = 0, cc_weak = 0; char ccs[64] = "";
  for (int i = 0; i < n; i++) {
    if (t[i].cert >= 0) cc_ok++;
    if (t[i].certweak) cc_weak++;
    if (t[i].certcc[0] && !strstr(ccs, t[i].certcc)) { if (strlen(ccs) + 4 < sizeof ccs) strcat(ccs, t[i].certcc), strcat(ccs, " "); }
  }
  printf("certifications stored for %d of them (an age this table can read), %d of them a home-video or self-"
         "applied entry rather than the board's; countries used: %s\n", cc_ok, cc_weak, ccs);
  report_strength();
  if (getenv("SB_CORPUS_LIST")) {
    printf("   the titles with no report, and what the certificates say about them:\n");
    for (int i = 0; i < n; i++) if (!has_report(&t[i]))
      printf("     %-11s %-34s %-4s %-10s %2d  (countries %2d)\n",
        t[i].it.id, t[i].it.name, t[i].certcc, t[i].certlab, t[i].cert, t[i].certn);
  }
  char all[128]; guard_genres_list((1 << GUARD_GENRES) - 1, all, sizeof all);
  pass("the person's own rules, no genre blocked", "");
  pass("the same, with every offered genre blocked", all);          /* what blocking the broad genres really costs */
  printf("corpus: ok\n");
  return fails ? 1 : 0;
}
