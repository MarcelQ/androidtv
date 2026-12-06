/* tests/labels: the age legend (core/agelabels.c) weighed against the engine it explains (core/rating.c, core/guard.c).
   The promise the legend makes is that the ages a person is shown are the ages the app weighs with — so this suite walks
   it in both directions:
     every mark the legend names must be one the app can read, and read to the age the legend's own table gives it;
     every mark the app reads by letter must be named by the legend, or a card can wear a mark no page explains.
   The cuts and the certification floors are pinned to their numbers as well: the settings' sentence quotes "15 gentle,
   13 balanced, 12 strict" and the legend quotes the same three from guard_cert_floor, so a silent change of one of them
   would leave words on screen that the guard no longer acts on. (The page itself holds no numbers of its own — screens/
   agelabel.c asks rating_age, guard_cut and guard_cert_floor as it draws — which is why weighing the content unit against
   the engine is enough to keep the words and the arithmetic tied together.)
   The network, the store, TMDB, the language and IMDb's certificate cards are stood in for. */
#include "core/agelabels.h"
#include "core/guard.h"
#include "core/parental.h"
#include "core/rating.h"
#include "core/net.h"
#include "core/tmdb.h"
#include "core/i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* --- the stands-in (this unit asks nothing of them: the legend's arithmetic is pure) --- */
double app_now(void) { return 1000; }
const char *store_get(const char *k, const char *d) { (void)k; return d; }
void store_set(const char *k, const char *v) { (void)k; (void)v; }
const char *parental_text(const char *id, int cat) { (void)id; (void)cat; return ""; }
int parental_cert_age(const char *id) { (void)id; return -1; }
const char *i18n_lang(void) { return "en"; }
const char *T(const char *en) { return en; }
unsigned tmdb_request(const char *path, NetCb cb, void *ud) { (void)path; (void)cb; (void)ud; return 0; }
unsigned net_get(const char *url, NetCb cb, void *ud) { (void)url; (void)cb; (void)ud; return 0; }
cJSON *net_json(const unsigned char *body) { (void)body; return 0; }
void net_json_free(cJSON *j) { (void)j; }
/* the host stand-in for the Android libc's strcasestr (this MinGW does not declare it): core/rating.c and core/parental.c call it */
char *strcasestr(const char *h, const char *n) {
  size_t l = strlen(n);
  for (; *h; h++) if (!strncasecmp(h, n, l)) return (char *)h;
  return NULL; }

static int fails, shown;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static int age_of(const char *lab) { Rating r; memset(&r, 0, sizeof r); snprintf(r.rating, sizeof r.rating, "%s", lab); return rating_age(&r); }

int main(void) {
  int gn = 0; const AgeGroup *gr = agelabel_groups(&gn);
  int bn = 0; const AgeBand *bd = agelabel_bands(&bn);
  int ln = 0; const RateLab *labs = rating_labs(&ln);

  /* --- the legend's own shape: nothing blank, no mark twice inside one board's list --- */
  CHECK(gn > 0); CHECK(bn == 3);                                       /* three boards' groups plus, and the app's three looks */
  for (int g = 0; g < gn; g++) {
    CHECK(gr[g].board && gr[g].board[0]); CHECK(gr[g].note && gr[g].note[0]); CHECK(gr[g].n > 0);
    for (int k = 0; k < gr[g].n; k++) {
      CHECK(gr[g].labs[k].lab && gr[g].labs[k].lab[0]);
      for (int q = 0; q < k; q++) CHECK(strcasecmp(gr[g].labs[q].lab, gr[g].labs[k].lab) != 0); /* a mark once a board */
    }
    /* a group whose marks share one meaning must say that meaning in its own line (they carry no words of their own) */
    int bare = 0; for (int k = 0; k < gr[g].n; k++) if (!gr[g].labs[k].means) bare++;
    if (bare) CHECK(bare == gr[g].n);                                  /* either every mark has its own words, or none does */
  }
  for (int b = 0; b < bn; b++) { CHECK(bd[b].name && bd[b].name[0]); CHECK(bd[b].means && bd[b].means[0]); }
  CHECK(agelabel_level(1) && agelabel_level(2) && agelabel_level(3) && strcmp(agelabel_level(1), agelabel_level(2)));

  /* --- one way round: every mark the legend names is one the app can read, at an age worth showing --- */
  for (int g = 0; g < gn; g++) for (int k = 0; k < gr[g].n; k++) {
    const char *lab = gr[g].labs[k].lab;
    int age = age_of(lab);
    CHECK(age >= 0);                                                   /* nothing on the page may print "no age known" */
    int inTable = 0, tabAge = -1;
    for (int q = 0; q < ln; q++) if (!strcasecmp(labs[q].lab, lab)) { inTable = 1; tabAge = labs[q].age; break; }
    if (rating_lab_numeric(lab)) CHECK(age == atoi(lab));              /* a number is read as it stands */
    else if (inTable) CHECK(age == tabAge);                            /* the words and the table agree, to the year */
    else CHECK(!strcmp(lab, "ALL"));                                   /* the one word the engine answers before its table — and the legend names it */
    shown++;
  }
  /* a board's own word for all ages must never carry an age: a card wearing one is kept back by nothing */
  for (int g = 0; g < gn; g++) {
    int bare = 0; for (int k = 0; k < gr[g].n; k++) if (!gr[g].labs[k].means) bare = 1;
    if (!bare) continue;
    for (int k = 0; k < gr[g].n; k++) CHECK(age_of(gr[g].labs[k].lab) == 0);
  }

  /* --- the other way: no mark the app reads by letter may go unexplained --- */
  for (int q = 0; q < ln; q++) {
    int named = 0;
    for (int g = 0; g < gn; g++) for (int k = 0; k < gr[g].n; k++)
      if (!strcasecmp(gr[g].labs[k].lab, labs[q].lab)) named = 1;
    if (!named) { printf("the engine reads \"%s\" as %d years, and no group of the legend names it\n", labs[q].lab, labs[q].age); }
    CHECK(named);
    CHECK(labs[q].lab && labs[q].lab[0]);
    CHECK(!rating_lab_numeric(labs[q].lab));                           /* the table is for letters; digits need no row */
    CHECK(age_of(labs[q].lab) == labs[q].age);                         /* what the table says and what rating_age answers */
  }
  printf("%d marks on the legend, %d marks the engine reads by letter, %d groups, %d looks\n", shown, ln, gn, bn);

  /* --- digits read as they stand, and the marks deliberately left unread --- */
  CHECK(rating_lab_numeric("12") && !rating_lab_numeric("12A") && !rating_lab_numeric("M/14") && !rating_lab_numeric(""));
  CHECK(age_of("12") == 12); CHECK(age_of("16") == 16); CHECK(age_of("18") == 18);
  CHECK(age_of("12+") == 12); CHECK(age_of("M/14") == 14); CHECK(age_of("PEGI 12") == 12);
  CHECK(age_of("M") == -1);                                            /* Australia's 15, New Zealand's 16: read by country, never guessed here */
  CHECK(age_of("") == -1); CHECK(age_of(NULL) == -1);
  CHECK(age_of("ALL") == 0); CHECK(age_of("Tous publics") == 0);
  CHECK(age_of("R") == 16);                                            /* pinned on purpose: the app's own nearest age, said plainly on the page */
  CHECK(age_of("PG-13") == 13 && age_of("TV-14") == 13);               /* two marks, one age, weighed the same */

  /* --- the cuts and floors the legend quotes are the engine's, and their numbers are the ones Settings' sentence says --- */
  CHECK(guard_cut(0) == 3 && guard_cut(1) == 2 && guard_cut(2) == 1);
  CHECK(guard_cert_floor(0) == 15 && guard_cert_floor(1) == 13 && guard_cert_floor(2) == 12);
  for (int b = 0; b < bn; b++) {
    int cut = guard_cut(b);
    CHECK(cut >= 1 && cut <= 3);                                       /* every look's line names a real level, never "nothing said" */
    CHECK(strcmp(agelabel_level(cut), agelabel_level(0)) != 0);
  }
  CHECK(guard_cert_floor(2) <= guard_cert_floor(1));                   /* a stricter look keeps more back, never less */
  CHECK(guard_cert_floor(1) <= guard_cert_floor(0));

  printf("%s\n", fails ? "LABELS: FAILURES" : "labels: ok");
  return fails ? 1 : 0; }
