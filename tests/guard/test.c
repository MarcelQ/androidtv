/* tests/guard: the content guard's weighing (src/core/guard.c).
   Built-in words (no asset): parental levels, the packs over name and summary, blocked genres,
   the strictness cuts, whole-word matching, and the verdict cache. And the two things a person sets by hand over a
   single title: a report that arrives while its card stands (guard_guide), and the titles kept out of the guard
   from their card's menu (guard_skip_set, kept in the store as guardSkip). */
#include <stdio.h>
#include <string.h>
#include "core/guard.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* guard.c keeps when a title was shown clear on the app's clock, and reads its rules and its kept-out titles from the
   store and writes the list back: all of that stands in here — a clock the test moves by hand, and the keys as a person
   left them, in their own bytes because the guard writes its list into them */
static double clk = 1000; double app_now(void); double app_now(void) { return clk; }
static struct { char k[24], v[1024]; } svals[12]; static int nsval;
const char *store_get(const char *key, const char *def);
const char *store_get(const char *key, const char *def) {
  for (int i = 0; i < nsval; i++) if (!strcmp(svals[i].k, key)) return svals[i].v;
  return def; }
void store_set(const char *key, const char *value);
void store_set(const char *key, const char *value) {
  for (int i = 0; i < nsval; i++) if (!strcmp(svals[i].k, key)) { snprintf(svals[i].v, sizeof svals[i].v, "%s", value ? value : ""); return; }
  if (nsval >= (int)(sizeof svals / sizeof *svals)) return;
  snprintf(svals[nsval].k, sizeof svals[nsval].k, "%s", key); snprintf(svals[nsval].v, sizeof svals[nsval].v, "%s", value ? value : ""); nsval++; }
static void sset(const char *k, const char *v) { store_set(k, v); }

static int ids;
static Item mk(const char *name, const char *desc, const char *genres) {
  Item it; memset(&it, 0, sizeof it);
  snprintf(it.id, sizeof it.id, "imdb:tt%04d", ++ids); /* each title its own (the verdict cache keys on the id) */
  snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.description, sizeof it.description, "%s", desc);
  snprintf(it.genres, sizeof it.genres, "%s", genres ? genres : ""); return it;
}
/* a card with a real IMDb id, as the catalogs give them: the reports and the kept-out titles are keyed on the tt inside
   the id (the boards' ids are bare, an episode's carries its season and episode after it), so these tests need those */
static Item mkid(const char *id, const char *name, const char *desc, const char *genres) {
  Item it; memset(&it, 0, sizeof it);
  snprintf(it.id, sizeof it.id, "%s", id);
  snprintf(it.name, sizeof it.name, "%s", name); snprintf(it.description, sizeof it.description, "%s", desc);
  snprintf(it.genres, sizeof it.genres, "%s", genres ? genres : ""); return it;
}
static ParGuide pgsevere(int cat, int lvl) { ParGuide g; memset(&g, 0, sizeof g); g.n = 1; g.cat[0] = cat; g.lvl[0] = lvl; return g; }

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

  /* --- the packs over name and summary: what a word says depends on where it stands and what stands next to it --- */
  { Item it = mk("A Death in the Family", "a quiet village story", NULL); /* one hint, in the title itself */
    GuardConf g = cf(2, 0), b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 1); }
  { Item it = mk("Vengeance", "a story of revenge and one bully", NULL); /* two hints in one thought: a moderate title, not an explicit one */
    GuardConf g = cf(2, 0), b = cf(2, 1);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 1); }
  { Item it = mk("The Killer", "", NULL);                            /* a title that calls itself that says it about itself */
    GuardConf g = cf(2, 0), b = cf(2, 1);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 1); }
  { Item it = mk("Office Life", "meetings, memos, a printer", NULL); /* nothing in it */
    CHECK(verdict(&it, NULL, &(GuardConf){0}) == 0);
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("The Sexist Hour", "a satire about sexism", NULL);  /* whole words: "sexist" is not "sex" */
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("Plain Film", "a man who kills", NULL);             /* one word dropped in a blurb: thin, and thin alone carries nothing */
    GuardConf b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("Uncut", "a KILLER and his knife", NULL);           /* no case; two words agreeing in one thought are a claim */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 1); }
  { Item it = mk("Lovers", "a romance, more romance, so much romance", NULL); /* the same word again is still one hint, and a thin one */
    GuardConf g = cf(2, 0), b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("The Affair", "", NULL);                            /* a hint in the title: not nothing, and not much */
    GuardConf b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 1); }
  { Item it = mk("Plain Talk", "there is no killing and no blood in it", NULL); /* the sentence takes the word back */
    GuardConf s = cf(2, 2); CHECK(verdict(&it, NULL, &s) == 0); }
  { Item it = mk("Words", "a murder plain", NULL); GuardConf b = cf(2, 1); b.text = 0;
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* the words are not read: the packs sleep */
  { Item it = mk("Tales", "guns and a war", NULL); GuardConf b = cf(2, 0); b.themes = 1 << GT_DRUGS;
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* only the packs the person turned on look */

  /* --- the asset's phrases: two words near each other say what neither says alone. The pair's words need not be in the
     pack — the pair is the thought — and how far apart they may sit is written with them ---- */
  { Item it = mk("Velvet Archive", "it contains graphic violence", NULL); /* "graphic violence": severe, from the words alone */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 1); }
  { Item it = mk("Velvet Archive II", "it contains graphic, long winded violence", NULL); /* too far apart: the pair is not there */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 0); }
  { Item it = mk("Graphic", "a long film about violence", NULL); /* the two words are in different texts: not one thought */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 0); }
  { Item it = mk("School Picture Day", "a film about a school shooting", NULL);   /* the pair says it, and the pair names the pack */
    int w = 9; GuardConf g = cf(2, 0); CHECK(guard_check(&it, NULL, &g, &w) == 1 && w == GUARD_W_THEME(GT_WEAPONS)); }
  { Item it = mk("Quiet Valley", "there was no sexual assault in it", NULL);      /* a phrase the sentence takes back */
    GuardConf g = cf(2, 0); CHECK(verdict(&it, NULL, &g) == 0); }

  /* --- the holiday pack (Christmas, Halloween and their like): it names a celebration, not what it shows, so its
     words are hints; they keep a title out of sight at a strict look, and at a balanced one only when they agree --- */
  { Item it = mk("A Christmas Tale", "", NULL);                      /* one holiday word in the title: the strict look only */
    GuardConf b = cf(2, 1), s = cf(2, 2);
    CHECK(verdict(&it, NULL, &b) == 0); CHECK(verdict(&it, NULL, &s) == 1); }
  { Item it = mk("Santa's Sleigh Ride", "santa and his sleigh", NULL); /* the pack agreeing with itself: a balanced look keeps it */
    GuardConf g = cf(2, 0), b = cf(2, 1);
    CHECK(verdict(&it, NULL, &g) == 0); CHECK(verdict(&it, NULL, &b) == 1);
    GuardConf off = cf(2, 1); off.themes &= ~(1 << GT_HOLIDAYS);
    CHECK(verdict(&it, NULL, &off) == 0); }                          /* the pack switched off: the words sleep */
  { Item it = mk("Yule Log Fires", "a yule and solstice tale", NULL); /* and when it guards, it names itself: never folded into "Frightening scenes" */
    int w = 9; GuardConf b = cf(1, 1);
    CHECK(guard_check(&it, NULL, &b, &w) == 1 && w == GUARD_W_THEME(GT_HOLIDAYS));
    CHECK(!strcmp(guard_why_name(w), "Pagan holidays"));
    CHECK(!strcmp(guard_why_name(GUARD_W_CAT(PG_FRIGHT)), "Frightening scenes"));
    CHECK(!strcmp(guard_why_name(GUARD_W_CERT), "Its age rating")); }  /* (said by nothing yet: the name a certification will have) */
  { Item it = mk("The Haunted Heath", "a witch and her ghost", NULL); /* these words guard even without the holiday pack: the horror pack has them */
    GuardConf off = cf(2, 1); off.themes &= ~(1 << GT_HOLIDAYS);
    CHECK(verdict(&it, NULL, &off) == 1); }
  CHECK(guard_def_themes(2) & (1 << GT_HOLIDAYS));                    /* the holiday pack looks by itself only at the strict look... */
  CHECK(!(guard_def_themes(1) & (1 << GT_HOLIDAYS)));                 /* ...at a balanced one it is off, and off at a gentle one: counted over 107 labelled titles, its words were the whole of what a balanced look got wrong in its words alone (3 wrongs of 3), and a person who wants Christmas kept away switches it on */
  CHECK(!(guard_def_themes(0) & (1 << GT_HOLIDAYS)));

  /* --- the genres the person keeps away from: they agree with their category up to moderate, and on their own they
     carry no verdict at all — a film filed under Crime is not a film this guard knows anything about ---- */
  { Item it = mk("The Haunting", "", "Horror,Thriller");
    GuardConf g = cf(2, 0), b = cf(2, 1), s = cf(2, 2); g.genres = b.genres = s.genres = "Horror";
    CHECK(verdict(&it, NULL, &g) == 0);                              /* nothing else to go on: not at a gentle look... */
    CHECK(verdict(&it, NULL, &b) == 0);                              /* ...not at a balanced one... */
    CHECK(verdict(&it, NULL, &s) == 0); }                            /* ...and not at a strict one: a genre alone says nothing */
  { Item it = mk("The Heist", "", "Crime"); GuardConf g = cf(2, 1); g.genres = "True crime";
    CHECK(verdict(&it, NULL, &g) == 0); }                            /* whole genre names: "Crime" is not "True crime" */
  { Item it = mk("The Creaking Door", "", "Horror,Anime"); ParGuide mild = pgsevere(PG_FRIGHT, PG_MILD);
    GuardConf b = cf(2, 1), g = cf(2, 0); b.genres = g.genres = "Horror,Anime";
    CHECK(verdict(&it, &mild, &b) == 1);                             /* the guide says mild fright, the genres agree up to moderate: a balanced look keeps it */
    CHECK(verdict(&it, &mild, &g) == 0); }                           /* and never past moderate: a gentle look still wants severe */
  { Item it = mk("Drawn Away", "", "Anime"); GuardConf s = cf(2, 2); s.genres = "Horror,Anime"; s.text = 0;
    CHECK(verdict(&it, NULL, &s) == 0); }                            /* the words asleep and no report: two genres kept away still carry no verdict, not even at a strict look */
  { Item it = mk("The Precinct", "", "Horror,Crime"); GuardConf b = cf(2, 1); b.text = 0; b.genres = "Horror,Crime";
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* two of them agree with each other and nothing else: still nothing. Thin evidence only counts beside something that stands */

  /* --- the verdict cache --- */
  { Item it = mk("Late Guide", "", NULL); ParGuide sev; memset(&sev, 0, sizeof sev); sev.n = 1; sev.cat[0] = PG_FRIGHT; sev.lvl[0] = PG_SEVERE;
    GuardConf b = cf(2, 1);
    CHECK(verdict(&it, NULL, &b) == 0);                              /* the card before its guide came */
    CHECK(verdict(&it, &sev, &b) == 1);                              /* the guide came: weighed again */
    CHECK(verdict(&it, NULL, &b) == 1);                              /* kept clear of the re-weigh: guarded stands */
    b.themes = 0;                                                   /* a setting moved... */
    CHECK(verdict(&it, NULL, &b) == 0); }                            /* ...every verdict is made again, clear now */
  { Item it = mk("The Killing", "", NULL); GuardConf b = cf(2, 1); b.why = 0;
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
  { Item plain = mk("Salem Rites", "the town's witches and a devil", NULL); /* the horror pack, which looks at every strictness: the holiday pack is not one of a balanced look's own */
    CHECK(guard_quiet(&plain) == 1);                                            /* another title is still kept back */
    sset("guardMode", "off");
    CHECK(guard_quiet(&plain) == 0 && guard_ask_open(&plain, NULL) == 0);        /* the rules off: nothing is kept back, and OK opens at once */
    sset("guardMode", "hide");
    CHECK(guard_quiet(&plain) == 1 && guard_reveal_at(plain.id) == 0); }         /* ...and on again, as the person left it (its cards: hide takes them, blur hides them) */

  /* --- a report that arrives while its card stands: the guard keeps it and weighs the card again with it. (This is what
     the boards used to get wrong: the drawer weighs a card every frame with nothing in hand, and the verdict made
    before the report came stood for the rest of the run, so a title with a severe report stayed clear) --- */
  sset("guardMode", "blur"); sset("guardLevel", "strict");
  { Item got = mkid("imdb:tt0944947", "Game of Thrones", "Nine noble families vie for the Iron Throne.", "Drama,Fantasy");
    ParGuide sev = pgsevere(PG_NUDITY, PG_SEVERE);
    CHECK(guard_quiet(&got) == 0);                                            /* no report yet, and nothing in its own words: clear */
    guard_guide(got.id, &sev);                                                /* the report the app asked for, answered */
    CHECK(guard_quiet(&got) == 1);                                            /* the same card, weighed again with it */
    Item bare = mkid("tt0944947", "Game of Thrones", "Nine noble families vie for the Iron Throne.", "Drama,Fantasy");
    CHECK(guard_quiet(&bare) == 1);                                           /* another card of it, its id bare, no "imdb:" */
    Item ep = mkid("tt0944947:1:1", "Winter Is Coming", "Lord Ned Stark.", "Drama");
    CHECK(guard_quiet(&ep) == 1);                                                /* an episode card is weighed with its show's report:
                                                                                    parental.c answers an episode id with the show's */
    CHECK(guard_never(ep.id) == 0); }
  { Item late = mkid("tt1234567", "The Wishing Grave", "a demon, a possession and a rite", "Horror");
    CHECK(guard_ask_open(&late, NULL) == 1);                                  /* shown clear first, as a hidden episode's still is */
    ParGuide sev = pgsevere(PG_FRIGHT, PG_SEVERE); guard_guide(late.id, &sev);
    CHECK(guard_quiet(&late) == 0 && guard_reveal_at(late.id) > 0); }         /* a report does not take back what was asked to see */

  /* --- "Never guard this title": one title kept out of the guard by hand, from its card's menu, and back in it. Kept in
     the store (guardSkip), so it stands across restarts, and Settings lists it (guard_skip_names) --- */
  { Item bb = mkid("tt0903747", "Breaking Bad", "A chemistry teacher turns to making methamphetamine.", "Crime,Drama");
    ParGuide sev = pgsevere(PG_DRUGS, PG_SEVERE); guard_guide(bb.id, &sev);
    CHECK(guard_quiet(&bb) == 1);                                             /* guards with its report, strict or not */
    CHECK(guard_never(bb.id) == 0);
    guard_skip_set(bb.id, "Breaking Bad", 1);
    CHECK(guard_never(bb.id) == 1);
    CHECK(guard_quiet(&bb) == 0);                                             /* not its art, not its words, not its trailer */
    int why = GUARD_W_NONE; GuardConf b = cf(2, 2);
    CHECK(guard_check(&bb, &sev, &b, &why) == 0 && why == GUARD_W_NONE);      /* not even weighed with its report */
    CHECK(guard_ask_open(&bb, NULL) == 0);                                    /* OK opens at once: there is nothing to show first */
    char sv[1024]; snprintf(sv, sizeof sv, "%s", store_get("guardSkip", ""));
    CHECK(strstr(sv, "tt0903747|Breaking Bad") != 0);                         /* written where it is kept, with its name for Settings */
    char nm[200]; CHECK(guard_skip_names(nm, sizeof nm) == 1 && strstr(nm, "Breaking Bad"));
    Item ep = mkid("tt0903747:3:5", "I See You", "Heisenberg.", "Crime");
    CHECK(guard_never(ep.id) == 1 && guard_quiet(&ep) == 0);                  /* its episode cards and its page: one title, one answer */
    clk += 1; guard_skip_set("imdb:tt0903747", "Breaking Bad", 0);            /* back in it, asked from another card of it */
    CHECK(guard_never(bb.id) == 0 && guard_never(ep.id) == 0);
    CHECK(guard_quiet(&bb) == 1);                                             /* and it guards again, the report still in hand */
    CHECK(store_get("guardSkip", "")[0] == 0);
    CHECK(guard_skip_names(nm, sizeof nm) == 0); }
  { Item got = mkid("tt0944947", "Game of Thrones", "Nine noble families vie for the Iron Throne.", "Drama,Fantasy");
    ParGuide sev = pgsevere(PG_VIOLENCE, PG_SEVERE); guard_guide(got.id, &sev);
    CHECK(guard_ask_open(&got, NULL) == 1);                                   /* shown clear: its picture came back */
    guard_skip_set(got.id, "Game of Thrones", 1);                             /* kept out: the reveal is beside the point now */
    CHECK(guard_never(got.id) == 1);
    clk += 1; guard_skip_set(got.id, "Game of Thrones", 0);                   /* back in it */
    CHECK(guard_never(got.id) == 0);
    CHECK(guard_reveal_at(got.id) == 0);                                      /* its "shown clear" let go with it: the card keeps the
                                                                                 picture back again, as it did before it was asked for */
    CHECK(guard_quiet(&got) == 1); }

  printf("guard: ok\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
