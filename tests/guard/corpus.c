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
typedef struct { Item it; int lv[PG_CATS], want; } T;   /* want: 0 gentle, 1 balanced, 2 strict, 3 never */
static T t[MAX]; static int n;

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
    }
    const char *LN[3] = { "gentle", "balanced", "strict" };
    printf("   %-9s %8d %8d %8d   %d, %d, %d\n", LN[lv], guarded, wrong, missed, wrep, wword, wgen);
    printf("             titles with no report at all: %d, of which something guarded them: %d\n", unk, unkg);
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
  char all[128]; guard_genres_list((1 << GUARD_GENRES) - 1, all, sizeof all);
  pass("the person's own rules, no genre blocked", "");
  pass("the same, with every offered genre blocked", all);          /* what blocking the broad genres really costs */
  printf("corpus: ok\n");
  return fails ? 1 : 0;
}
