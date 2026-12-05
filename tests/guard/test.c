/* tests/guard: the content guard's weighing (src/core/guard.c).
   Built-in words (no asset): parental levels, the packs over name and summary, blocked genres,
   the strictness cuts, whole-word matching, and the verdict cache. */
#include <stdio.h>
#include <string.h>
#include "core/guard.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* guard.c keeps when a title was shown clear on the app's clock, and its rules are read from the store: both stand in
   here — a clock the test moves by hand, and a few keys the rules read as if a person had set them */
static double clk = 1000; double app_now(void); double app_now(void) { return clk; }
static struct { const char *k, *v; } svals[8]; static int nsval;
const char *store_get(const char *key, const char *def);
const char *store_get(const char *key, const char *def) {
  for (int i = 0; i < nsval; i++) if (!strcmp(svals[i].k, key)) return svals[i].v;
  return def; }
static void sset(const char *k, const char *v) { for (int i = 0; i < nsval; i++) if (!strcmp(svals[i].k, k)) { svals[i].v = v; return; } svals[nsval].k = k; svals[nsval].v = v; nsval++; }

static int ids;
static Item mk(const char *name, const char *desc, const char *genres) {
  Item it; memset(&it, 0, sizeof it);
  snprintf(it.id, sizeof it.id, "imdb:tt%04d", ++ids); /* each title its own (the verdict cache keys on the id) */
  snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.description, sizeof it.description, "%s", desc);
  snprintf(it.genres, sizeof it.genres, "%s", genres ? genres : ""); return it;
}

static GuardConf cf(int mode, int level) {
  GuardConf c; memset(&c, 0, sizeof c);
  c.mode = mode; c.level = level; c.cats = (1 << PG_CATS) - 1; c.themes = (1 << GUARD_THEMES) - 1;
  c.text = 1; c.why = 1; return c;
}
static int verdict(const Item *it, const ParGuide *pg, GuardConf *c) { return guard_check(it, pg, c, NULL); }

int main(void) {
  guard_init(NULL);                                                  /* the words built in */
  for (int t = 0; t < GUARD_THEMES; t++) CHECK(guard_theme_words(t) > 8);
  CHECK(guard_theme_cat(GT_ROMANCE) == PG_NUDITY); CHECK(guard_theme_cat(GT_WEAPONS) == PG_VIOLENCE);
  CHECK(guard_theme_cat(GT_GRIEF) == PG_FRIGHT);

  /* --- the mode --- */
  { Item it = mk("A Quiet Film", "", NULL); GuardConf c = cf(0, 2);
    CHECK(verdict(&it, NULL, &c) == 0); }                            /* off: nothing weighs */
  { Item it = mk("A Quiet Film", "", NULL); GuardConf c = cf(1, 2);
    CHECK(verdict(&it, NULL, &c) == 0); }                            /* plain and empty: clear at every strictness */

  /* --- the guide's levels --- */
  ParGuide pgMod; memset(&pgMod, 0, sizeof pgMod); pgMod.n = 1; pgMod.cat[0] = PG_VIOLENCE; pgMod.lvl[0] = PG_MODERATE;
  ParGuide pgSev; memset(&pgSev, 0, sizeof pgSev); pgSev.n = 1; pgSev.cat[0] = PG_NUDITY; pgSev.lvl[0] = PG_SEVERE;
  ParGuide pgMild; memset(&pgMild, 0, sizeof pgMild); pgMild.n = 1; pgMild.cat[0] = PG_PROFANITY; pgMild.lvl[0] = PG_MILD;
  { Item it = mk("War Stories", "", NULL);
    GuardConf g = cf(2, 0), b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, &pgMod, &g) == 0);                            /* gentle: a moderate report passes */
    CHECK(verdict(&it, &pgMod, &b) == 1);                            /* balanced: a moderate one guards */
    int cat = -1; GuardConf sc = cf(1, 2); CHECK(guard_check(&it, &pgMod, &sc, &cat) == 1 && cat == PG_VIOLENCE); /* and names its reason */
    Item it2 = mk("Some Drama", "", NULL);
    CHECK(verdict(&it2, &pgSev, &g) == 1);                           /* gentle: a severe report guards */
    Item it3 = mk("Rowdy Comedy", "", NULL);
    CHECK(verdict(&it3, &pgMild, &b) == 0);                          /* balanced: language alone passes... */
    CHECK(verdict(&it3, &pgMild, &s) == 1);                          /* ...strict: anything reported guards */
    Item it4 = mk("Another Drama", "", NULL); GuardConf onlyNud = cf(2, 0); onlyNud.cats = 1 << PG_NUDITY;
    CHECK(verdict(&it4, &pgMod, &onlyNud) == 0); }                   /* violence off: its guide says nothing to the guard */

  /* --- the packs over name and summary --- */
  { Item it = mk("A Death in the Family", "a quiet village story", NULL); /* one hint, in the name */
    GuardConf g = cf(2, 0), b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 1); }
  { Item it = mk("Vengeance", "a story of revenge and one bully", NULL); /* two hints: full marks */
    CHECK(verdict(&it, NULL, &(GuardConf){0}) == 0);
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 1); }
  { Item it = mk("The Killer", "", NULL);                            /* one strong word guards at balanced */
    GuardConf g = cf(2, 0), b = cf(2, 1);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 1); }
  { Item it = mk("Office Life", "meetings, memos, a printer", NULL); /* nothing in it */
    CHECK(verdict(&it, NULL, &(GuardConf){0}) == 0);
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("The Sexist Hour", "a satire about sexism", NULL);  /* whole words: "sexist" is not "sex" */
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("Uncut", "a KILLER and his knife", NULL);           /* no case; two words across the case */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 1); }
  { Item it = mk("Lovers", "a romance, more romance, so much romance", NULL); /* the same word again is still one hint */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 0);
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 1); }
  { Item it = mk("Words", "a murder plain", NULL); GuardConf b = cf(2, 1); b.text = 0;
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* the words are not read: the packs sleep */
  { Item it = mk("Tales", "guns and a war", NULL); GuardConf b = cf(2, 0); b.themes = 1 << GT_DRUGS;
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* only the packs the user turned on look */

  /* --- the holiday pack (Christmas, Halloween and their like) --- */
  { Item it = mk("A Christmas Tale", "", NULL);                       /* one holiday word: strong, but a single one */
    GuardConf g = cf(2, 0), b = cf(2, 1);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 1); }
  { Item it = mk("Santa's Sleigh", "santa and the sleigh", NULL);     /* two: full marks, a gentle look guards */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 1);
    GuardConf off = cf(2, 0); off.themes &= ~(1 << GT_HOLIDAYS);
    CHECK(verdict(&it, NULL, &off) == 0); }                           /* the pack switched off: the words sleep */
  { Item it = mk("Yule Log Fires", "a yule and solstice tale", NULL); /* and when it guards, it names itself: never folded into "Frightening scenes" */
    int w = 9; GuardConf b = cf(1, 1);
    CHECK(guard_check(&it, NULL, &b, &w) == 1 && w == GUARD_W_THEME(GT_HOLIDAYS));
    CHECK(!strcmp(guard_why_name(w), "Pagan holidays"));
    CHECK(!strcmp(guard_why_name(GUARD_W_CAT(PG_FRIGHT)), "Frightening scenes")); }
  { Item it = mk("The Haunted Heath", "a graveyard and a witch", NULL); /* these words guard even without the holiday pack: the horror pack has them */
    GuardConf off = cf(2, 1); off.themes &= ~(1 << GT_HOLIDAYS);
    CHECK(verdict(&it, NULL, &off) == 1); }
  CHECK(guard_def_themes(1) & (1 << GT_HOLIDAYS));                    /* on by default at balanced and strict... */
  CHECK(!(guard_def_themes(0) & (1 << GT_HOLIDAYS)));                 /* ...off at a gentle look: it stays for the parent to choose */

  /* --- the blocked genres --- */
  { Item it = mk("The Haunting", "", "Horror,Thriller"); GuardConf g = cf(2, 0); g.genres = "Horror";
    CHECK(verdict(&it, NULL, &g) == 1);                              /* instant three: gentle guards */
    GuardConf off = cf(2, 0); off.genres = "Horror"; off.cats = 1 << PG_DRUGS;
    CHECK(verdict(&it, NULL, &off) == 0); }                          /* frightening scenes off: Horror says nothing */
  { Item it = mk("The Heist", "", "Crime"); GuardConf g = cf(2, 1); g.genres = "True crime";
    CHECK(verdict(&it, NULL, &g) == 0); }                            /* whole genre names: "Crime" is not "True crime" (its words may guard, here they are none) */
  { Item it = mk("Drawn Away", "", "Anime"); GuardConf g = cf(2, 1); g.genres = "Horror,Anime";
    CHECK(verdict(&it, NULL, &g) == 1); }                            /* Anime guards with the frightening ones */

  /* --- the verdict cache --- */
  { Item it = mk("Late Guide", "", NULL); ParGuide sev; memset(&sev, 0, sizeof sev); sev.n = 1; sev.cat[0] = PG_FRIGHT; sev.lvl[0] = PG_SEVERE;
    GuardConf b = cf(2, 1);
    CHECK(verdict(&it, NULL, &b) == 0);                              /* the card before its guide came */
    CHECK(verdict(&it, &sev, &b) == 1);                              /* the guide came: weighed again */
    CHECK(verdict(&it, NULL, &b) == 1);                              /* kept clear of the re-weigh: guarded stands */
    b.themes = 0;                                                   /* a setting moved... */
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* ...every verdict is made again, clear now */
  { Item it = mk("No Reason", "a killing", NULL); GuardConf b = cf(2, 1); b.why = 0;
    int cat = 5; CHECK(guard_check(&it, NULL, &b, &cat) == 1 && cat == -1); } /* guarded, but the reason is not kept */
  { Item empty; memset(&empty, 0, sizeof empty); GuardConf b = cf(2, 1);
    CHECK(guard_check(&empty, NULL, &b, NULL) == 0); }               /* no id: nothing to say */

  /* --- scores directly --- */
  { Item it = mk("Score", "drugs, a crime, guns, a bombing and blood", "Crime"); /* strong and hint words in one pack: three */
    GuardConf b = cf(1, 1); int out[PG_CATS], hi = guard_scores(&it, NULL, &b, out);
    CHECK(out[PG_DRUGS] == 3); CHECK(out[PG_VIOLENCE] == 3); CHECK(hi == 3); }

  /* --- shown clear on request (OK on a guarded card): kept by title, for the running app --- */
  sset("guardMode", "blur"); sset("guardLevel", "balanced");                    /* the store's words, as a person left them */
  { Item it = mk("The Wishing Grave", "a demon, a possession and a rite", NULL);
    GuardConf b = cf(1, 1);
    CHECK(verdict(&it, NULL, &b) == 1);                                         /* guarded: its card keeps the picture back */
    CHECK(guard_reveal_at(it.id) == 0);                                         /* never asked for */
    CHECK(guard_quiet(&it) == 1);                                               /* its trailer sleeps, its words are out of focus */
    CHECK(guard_ask_open(&it, NULL) == 1);                                      /* OK: the key stops there, the card is shown clear */
    CHECK(guard_reveal_at(it.id) > 0);
    CHECK(guard_quiet(&it) == 0);                                               /* its art, its words and its moving picture are its own again */
    CHECK(guard_ask_open(&it, NULL) == 0);                                      /* the next OK opens it, as any other title */
    clk += 300; CHECK(guard_reveal_at(it.id) > 0 && guard_quiet(&it) == 0); }    /* and it stays so across rows and screens */
  { Item plain = mk("Salem Rites", "a coven and a samhain", NULL);
    CHECK(guard_quiet(&plain) == 1);                                            /* another title is still kept back */
    sset("guardMode", "off");
    CHECK(guard_quiet(&plain) == 0 && guard_ask_open(&plain, NULL) == 0);        /* the rules off: nothing is kept back, and OK opens at once */
    sset("guardMode", "hide");
    CHECK(guard_quiet(&plain) == 1 && guard_reveal_at(plain.id) == 0); }         /* ...and on again, as the person left it (its cards: hide takes them, blur hides them) */

  printf("guard: ok\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
