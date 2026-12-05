/* tests/guard: the theme pack asset itself (assets/guard_themes.json).
   Every pack loads, holds room of words, and its strong ones guard as the code's do. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/guard.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* guard.c's own clock and store, standing in as they do for the weighing test (guard_ask_open reads the rules). The
   store keeps nothing here: this test only reads the rules and the words, and never writes a kept-out title */
static double clk = 1000; double app_now(void); double app_now(void) { return clk; }
const char *store_get(const char *key, const char *def);
const char *store_get(const char *key, const char *def) { (void)key; return def; }
void store_set(const char *key, const char *value);
void store_set(const char *key, const char *value) { (void)key; (void)value; }
const char *parental_text(const char *id, int cat);
const char *parental_text(const char *id, int cat) { (void)id; (void)cat; return ""; }   /* no report in hand in this test: only the asset's words are weighed */
int parental_cert_age(const char *id);
int parental_cert_age(const char *id) { (void)id; return 0; }                           /* no certificate kept either: the guard's age rules are weighed in tests/guard/test.c */

static int ids;
static Item mk(const char *name, const char *desc) {
  Item it; memset(&it, 0, sizeof it);
  snprintf(it.id, sizeof it.id, "imdb:tt%04d", ++ids);
  snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.description, sizeof it.description, "%s", desc); return it;
}

int main(void) {
  const char *dir = getenv("GM_ASSETS"); if (!dir) { printf("GM_ASSETS not given\n"); return 1; }
  guard_init(dir);
  for (int t = 0; t < GUARD_THEMES; t++) {
    CHECK(guard_theme_words(t) >= 25);                                 /* the asset's packs are fuller than the built-in */
    CHECK(guard_theme_phrases(t) >= 4); }                              /* and every pack writes down its two-word thoughts */
  CHECK(!strstr(guard_theme_id(-1), "x"));
  CHECK(!strcmp(guard_why_name(GUARD_W_CERT), "Its age rating"));      /* reserved for the certification to come */

  GuardConf c; memset(&c, 0, sizeof c);
  c.mode = 1; c.level = 1; c.cats = (1 << PG_CATS) - 1; c.themes = (1 << GUARD_THEMES) - 1; c.text = 1; c.why = 1;

  /* the asset's own strong words, written in a title, guard at a balanced look */
  { Item it = mk("The Cartel", "");      CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* drugs: cartel 2 */
  { Item it = mk("Fentanyl Street", ""); CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* drugs: fentanyl 2 */
  { Item it = mk("The Gunman", "");      CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* weapons: gunman 2 (the asset's list, not the built-in's) */
  { Item it = mk("The Coven", "wicca and its rites"); CHECK(guard_check(&it, NULL, &c, NULL) == 1); }
  { Item it = mk("Plain Walk", "a quiet morning of thinking"); CHECK(guard_check(&it, NULL, &c, NULL) == 0); }

  /* the celebrations are names, not pictures: "Halloween Town" is a mild title at a balanced look, and only the strict
     one keeps its poster back; the occult words in the same pack still carry their weight */
  { Item it = mk("Halloween Town", ""); GuardConf s = c; s.level = 2;
    CHECK(guard_check(&it, NULL, &c, NULL) == 0); CHECK(guard_check(&it, NULL, &s, NULL) == 1); }
  { Item it = mk("Black Mass", "");     CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* the pair says severe */

  /* the asset's phrases: the pair's words need not be in the pack, they are the thought; how far apart they may sit is
     written with them; a sentence that denies one of them denies the pair */
  { Item it = mk("Velvet Archive", "it contains graphic violence"); CHECK(guard_check(&it, NULL, &c, NULL) == 1); }
  { Item it = mk("Velvet Archive II", "it contains graphic, long winded violence"); CHECK(guard_check(&it, NULL, &c, NULL) == 0); }
  { Item it = mk("Graphic", "a long film about violence");          CHECK(guard_check(&it, NULL, &c, NULL) == 0); }
  { Item it = mk("Quiet Valley", "there was no sexual assault in it"); CHECK(guard_check(&it, NULL, &c, NULL) == 0); }
  { Item it = mk("School Picture Day", "a film about a school shooting"); int w = 9;
    CHECK(guard_check(&it, NULL, &c, &w) == 1 && w == GUARD_W_THEME(GT_WEAPONS)); }
  { Item it = mk("A Child Is Hurt", "a child is self harmed on screen"); int w = 9;   /* the grief pack's phrase, and its own name */
    CHECK(guard_check(&it, NULL, &c, &w) == 1 && w == GUARD_W_THEME(GT_GRIEF)); }

  /* a gentle look keeps the holiday pack off, and one word in a blurb is never a verdict of its own */
  { GuardConf g; memset(&g, 0, sizeof g);
    g.mode = 1; g.level = 0; g.cats = guard_def_cats(0); g.themes = guard_def_themes(0); g.text = guard_def_text(0);
    Item it = mk("A Christmas Tale", ""); CHECK(guard_check(&it, NULL, &g, NULL) == 0);
    Item it2 = mk("Plain Talk", "a man kills once"); CHECK(guard_check(&it2, NULL, &g, NULL) == 0);
    Item it3 = mk("Horrors and Demons", ""); CHECK(guard_check(&it3, NULL, &g, NULL) == 1); } /* two strong horror words in the title, agreeing: the gentle look guards them (the horror pack is on at every level) */

  printf("guard asset: ok\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
