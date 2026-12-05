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

/* one pass: how the guard's verdicts compare with the labels, and for the mistakes what said so. The source of a
   mistake is found by weighing the same card twice — once with no genre blocked, once with the genres on: what
   guards only in the second was the genre's doing (the current code names a blocked genre as its category, so the
   reason alone cannot tell a report from a genre) */
static void pass(const char *what, const char *genres) {
  printf("== %s\n", what);
  printf("   %-9s %8s %8s %8s   of the wrongly guarded: report, words, genre\n", "", "guarded", "wrong", "missed");
  for (int lv = 0; lv < 3; lv++) {
    int guarded = 0, wrong = 0, missed = 0, wrep = 0, wword = 0, wgen = 0, unk = 0, unkg = 0;
    for (int i = 0; i < n; i++) {
      ParGuide g; pg_of(&t[i], &g);
      GuardConf a = cf(lv, ""), b = cf(lv, genres);
      int wa = GUARD_W_NONE, wb = GUARD_W_NONE;
      int ga = guard_check(&t[i].it, g.n ? &g : NULL, &a, &wa);
      int gb = genres && *genres ? guard_check(&t[i].it, g.n ? &g : NULL, &b, &wb) : ga;
      int got = ga || gb;                                     /* what the person's rules actually do with this card */
      int want = t[i].want <= lv;                             /* and what a parent asked for at this strictness */
      if (got) guarded++;
      if (got && !want) {
        wrong++;
        if (!ga) wgen++; else if (wa >= PG_CATS) wword++; else wrep++;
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
        GuardConf a = cf(lv, ""), b = cf(lv, genres);
        int wa = GUARD_W_NONE, wb = GUARD_W_NONE;
        int ga = guard_check(&t[i].it, g.n ? &g : NULL, &a, &wa);
        int gb = genres && *genres ? guard_check(&t[i].it, g.n ? &g : NULL, &b, &wb) : ga;
        int got = ga || gb, want = t[i].want <= lv;
        if (got == want) continue;
        printf("               %-9s %-26s lv=%d%d%d%d%d want=%d got=%s by %s\n", t[i].it.id, t[i].it.name,
          t[i].lv[0], t[i].lv[1], t[i].lv[2], t[i].lv[3], t[i].lv[4], t[i].want, got ? "guarded" : "clear",
          !got ? "—" : (!ga ? "genre" : wa >= PG_CATS ? guard_why_name(wa) : "the report"));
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
