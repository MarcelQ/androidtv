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

static int ids;
static Item mk(const char *name, const char *desc) {
  Item it; memset(&it, 0, sizeof it);
  snprintf(it.id, sizeof it.id, "imdb:tt%04d", ++ids);
  snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.description, sizeof it.description, "%s", desc); return it;
}

int main(void) {
  const char *dir = getenv("GM_ASSETS"); if (!dir) { printf("GM_ASSETS not given\n"); return 1; }
  guard_init(dir);
  for (int t = 0; t < GUARD_THEMES; t++) CHECK(guard_theme_words(t) >= 25); /* the asset's packs are fuller than the built-in */
  CHECK(!strstr(guard_theme_id(-1), "x"));

  GuardConf c; memset(&c, 0, sizeof c);
  c.mode = 1; c.level = 1; c.cats = (1 << PG_CATS) - 1; c.themes = (1 << GUARD_THEMES) - 1; c.text = 1;

  /* the asset's own strong words guard on their own */
  { Item it = mk("The Cartel", "");      CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* drugs: cartel 2 */
  { Item it = mk("Fentanyl Street", ""); CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* drugs: fentanyl 2 */
  { Item it = mk("The Gunman", "");      CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* weapons: gunman 2 (the asset's list, not the built-in's) */
  { Item it = mk("Halloween Town", "");  CHECK(guard_check(&it, NULL, &c, NULL) == 1); }  /* holidays: halloween 2 */
  { Item it = mk("The Coven", "wicca and its rites"); CHECK(guard_check(&it, NULL, &c, NULL) == 1); }
  { Item it = mk("Plain Walk", "a quiet morning of thinking"); CHECK(guard_check(&it, NULL, &c, NULL) == 0); }

  /* a gentle look keeps the holiday pack off, and a lone strong word sleeps with it off */
  { GuardConf g; memset(&g, 0, sizeof g);
    g.mode = 1; g.level = 0; g.cats = guard_def_cats(0); g.themes = guard_def_themes(0); g.text = guard_def_text(0);
    Item it = mk("A Christmas Tale", ""); CHECK(guard_check(&it, NULL, &g, NULL) == 0);
    Item it2 = mk("Horrors and Demons", ""); CHECK(guard_check(&it2, NULL, &g, NULL) == 1); } /* two strong horror words: the gentle look guards them (the horror pack is on at every level) */

  printf("guard asset: ok\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
