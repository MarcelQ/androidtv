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
static struct { char k[24], v[1024]; } svals[16]; static int nsval; /* (the guard writes two lists of its own into the store: the titles kept out, and the titles kept clear by having been watched) */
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

/* the guide's own sentences: core/parental.c keeps them with the report and hands them to the guard by the IMDb id in a
   card's id. Here they are given by hand — this test weighs what the guard does with the sentences, not how they
   arrive — one title at a time, and taken away again when the block is done, so no other card can pick them up */
static const char *gtId; static const char *gt[PG_CATS];
const char *parental_text(const char *id, int cat) {
  if (!gtId || !id || cat < 0 || cat >= PG_CATS || strncmp(id, gtId, strlen(gtId))) return "";
  return gt[cat] ? gt[cat] : ""; }
static void gtext(const char *id, const char *nudity, const char *violence, const char *prof, const char *drugs,
                  const char *fright) {
  gtId = id; gt[PG_NUDITY] = nudity; gt[PG_VIOLENCE] = violence; gt[PG_PROFANITY] = prof; gt[PG_DRUGS] = drugs;
  gt[PG_FRIGHT] = fright; }

static int ids;
/* the age rating kept for a title (core/parental.c's certificates): given by hand here, one id at a time. The guard asks
   for it only when the person asked it to judge titles the guide says nothing about by their age (GuardConf.certfloor). */
static const char *certId; static int certAge;
/* the IMDb id inside an id, as core/parental.c's own tt_of takes it: an episode's "tt0944947:3:5" is its show's id */
static int stt(const char *id, char *out, size_t cap) {
  const char *p = strstr(id, "tt"); if (!p) return 0; size_t i = 0;
  while (p[i] && p[i] != ':' && i + 1 < cap) { out[i] = p[i]; i++; } out[i] = 0; return i > 2; }
int parental_cert_age(const char *id) {
  char a[20], b[20];
  if (!certId || !id || !stt(id, a, sizeof a) || !stt(certId, b, sizeof b)) return 0;
  return !strcmp(a, b) ? certAge : 0; }
static void certfor(const char *id, int age) { certId = id; certAge = age; }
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
  c.text = 1; c.why = 1; c.strictmild = 1;                            /* the tests below weigh the rules as they stood before P5 moved the strictness cut; the new cut is tested with strictmild = 0, next to where the old one is named */
  return c;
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
    CHECK(verdict(&it3, &pgMild, &s) == 1);                          /* ...and with the old cut (GuardConf.strictmild) a strict look guards on anything reported at all — the rule P5 measured against, kept testable here */
    Item it4 = mk("Another Drama", "", NULL); GuardConf onlyNud = cf(2, 0); onlyNud.cats = 1 << PG_NUDITY;
    CHECK(verdict(&it4, &pgMod, &onlyNud) == 0); }                   /* violence off: its guide says nothing to the guard */

  /* --- P5's cut at a strict look, measured in tests/guard/corpus.c (p5_measure): a strictness that keeps a picture back
     for any category the crowd reported at all guards 94 of the 107 labelled cards, and 37 of them are cards the labels
     want shown — the crowd's mild is what carries them. So one mild claim no longer carries on its own. The card's own
     words keep carrying, because every card a strict look guarded on those words alone (9 of them) is one the labels want
     guarded: it is the report's mild that is the unreliable statement, not the blurb's words. --- */
  { ParGuide mild = pgsevere(PG_VIOLENCE, PG_MILD);
    Item it = mk("Rowdy Comedy", "", NULL);
    GuardConf s = cf(2, 2); s.strictmild = 0;
    CHECK(verdict(&it, &mild, &s) == 0); }                            /* violence a crowd called mild, and nothing else: the picture stands */
  { ParGuide mod = pgsevere(PG_VIOLENCE, PG_MODERATE);
    Item it = mk("Rowdy Comedy II", "", NULL);
    GuardConf s = cf(2, 2); s.strictmild = 0;
    CHECK(verdict(&it, &mod, &s) == 1); }                             /* moderate or worse still carries on its own at this cut, as it did before it */
  { Item it = mk("A Death in the Family", "a quiet village story", NULL);
    GuardConf s = cf(2, 2); s.strictmild = 0;
    CHECK(verdict(&it, NULL, &s) == 1); }                             /* and the words alone still carry, at this cut as at the old one */

  /* --- P5's certification, read the way the corpus's cross-tab says to read it (tests/guard/corpus/README.md): a small
     age the boards wrote contradicts the crowd, a grown-up one corroborates, and in between it says nothing. --- */
  { ParGuide sev = pgsevere(PG_VIOLENCE, PG_SEVERE);
    Item it = mk("A Quiet Film", "", NULL);
    GuardConf s = cf(2, 0); s.certAge = 7; s.certyoung = 13;
    CHECK(verdict(&it, &sev, &s) == 0); }                             /* "7" over the crowd's severe: none of the 29 corpus titles at that age has a severe report, and the boards win */
  { ParGuide sev = pgsevere(PG_VIOLENCE, PG_SEVERE);
    Item it = mk("A Quiet Film II", "", NULL);
    GuardConf s = cf(2, 0); s.certAge = 13; s.certyoung = 7;
    CHECK(verdict(&it, &sev, &s) == 1); }                             /* 13, with the young cut at 7: no signal about any category, so the report stands as it was */
  { Item it = mk("Nobody Knows This", "", NULL);
    GuardConf s = cf(2, 0); s.certAge = 18; s.certfloor = 15;
    CHECK(verdict(&it, NULL, &s) == 1); }                             /* a title the guide says nothing about at all, judged by what its own country wrote */
  { Item it = mk("Family Film", "", NULL);
    GuardConf s = cf(2, 0); s.certAge = 7; s.certfloor = 15;
    CHECK(verdict(&it, NULL, &s) == 0); }                             /* a young age does not make an unknown title suspicious */
  { Item it = mk("Reported Once", "", NULL); ParGuide mild = pgsevere(PG_VIOLENCE, PG_MILD);
    GuardConf s = cf(2, 0); s.certAge = 18; s.certfloor = 15;
    CHECK(verdict(&it, &mild, &s) == 0); }                            /* and the floor never speaks over a title the report did answer about */

  /* --- P6: the certificate the app already has for the title. The floor reads core/parental.c's kept age rather than
     anything the caller passes, because a board weighs some forty cards a frame and only the app's own cache knows each
     title's country and card. Off as shipped; the "Titles the guide says nothing about" row turns it on. --- */
  { Item it = mkid("imdb:tt6000001", "A Title Nobody Answers", "", NULL); certfor("imdb:tt6000001", 16);
    GuardConf s = cf(2, 0); s.certfloor = 15; int w = GUARD_W_NONE;
    CHECK(guard_check(&it, NULL, &s, &w) == 1); CHECK(w == GUARD_W_CERT); }   /* the age its own country wrote, and nothing else: the person asked for that to be enough */
  { Item it = mkid("imdb:tt6000002", "Another Unknown Title", "", NULL); certfor("imdb:tt6000002", 16);
    GuardConf s = cf(2, 0);
    CHECK(verdict(&it, NULL, &s) == 0); }                             /* the row off, as shipped: an unknown title is judged by its card alone */
  { Item it = mkid("imdb:tt6000003", "Unknown, and Young", "", NULL); certfor("imdb:tt6000003", 7);
    GuardConf s = cf(2, 2); s.certfloor = 12;
    CHECK(verdict(&it, NULL, &s) == 0); }                             /* the certificate under the floor says nothing is wrong with it */
  { Item it = mkid("imdb:tt6000004", "Unknown, Its Card Arrives Later", "", NULL);
    certfor("imdb:tt6000004", 0);
    GuardConf s = cf(2, 1); s.certfloor = 13; int w = GUARD_W_NONE;
    CHECK(guard_check(&it, NULL, &s, &w) == 0);                       /* nothing known of the title yet: the card stands */
    certfor("imdb:tt6000004", 16);
    CHECK(guard_check(&it, NULL, &s, &w) == 1); CHECK(w == GUARD_W_CERT); } /* its certificate landed: the verdict is made again rather than kept (core/guard.c stores the age it weighed) */
  { Item it = mkid("imdb:tt0944947:3:5", "An Episode Nobody Answers", "", NULL);
    certfor("imdb:tt0944947", 16);
    GuardConf s = cf(2, 0); s.certfloor = 15;
    CHECK(verdict(&it, NULL, &s) == 1); }                             /* an episode is judged by its show's cards, as its guide is */
  CHECK(strcmp(guard_why_name(GUARD_W_CERT), "Its age rating") == 0); /* what such a card's tag says */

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

  /* --- how sure the guide's own voters were: the counts decide it, never the level. This is the rule guard.c reads
     (core/parental.h), tried against counts on their own. "none" is a rival like any other, because it is the voters'
     own answer to "was there anything at all" --- */
  { ParGuide g; memset(&g, 0, sizeof g); g.n = 1; g.cat[0] = PG_VIOLENCE; g.lvl[0] = PG_SEVERE;
    CHECK(parental_conf(&g, PG_VIOLENCE) == 0);                          /* not one count kept, as in a cache file written before counts were kept: the rule says nothing about how sure the voters were, and the guard still weighs the level as it always did */
    g.named = 1 << PG_VIOLENCE;
    g.vote[PG_VIOLENCE][0] = 1; g.vote[PG_VIOLENCE][3] = 4;
    CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_THIN);               /* four votes behind a severe report */
    g.vote[PG_VIOLENCE][3] = 9; CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_THIN);   /* under ten is thin, and no more */
    g.vote[PG_VIOLENCE][3] = 30; g.vote[PG_VIOLENCE][2] = 12;
    CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_SETTLED);            /* 30 with its strongest rival at 12: twice over, and 25 votes or more */
    g.vote[PG_VIOLENCE][3] = 24; CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_SOUND); /* 24 is not 25: sound, not settled */
    g.vote[PG_VIOLENCE][3] = 25; g.vote[PG_VIOLENCE][2] = 13;
    CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_SOUND);              /* 25 is not twice 13 */
    g.lvl[0] = PG_MILD; g.vote[PG_VIOLENCE][3] = 0; g.vote[PG_VIOLENCE][0] = 20; g.vote[PG_VIOLENCE][1] = 25;
    CHECK(parental_conf(&g, PG_VIOLENCE) == PG_CONF_SOUND);              /* and "none" at 20 stands as its rival: 25 is not twice 20 */
    CHECK(parental_conf(&g, PG_DRUGS) == 0); }                           /* a category the answer does not have */

  /* --- the guide's own sentences, read under the category they were written for (GuardConf.gtext, which the app leaves
     off: the numbers that decided that are in core/guard.h and tests/guard/corpus.c). The votes say how much a category
     holds; the sentences say what is in it, and they are the only place this source describes a picture in words. They
     agree with a category its own voters put a level on, they never open one of their own, and one word by itself stays
     a thin hint: weighed exactly as a word dropped in a blurb is --- */
  gtext("tt9000001", NULL, "it contains graphic violence", NULL, NULL, NULL);
  { ParGuide mod; memset(&mod, 0, sizeof mod); mod.n = 1; mod.cat[0] = PG_VIOLENCE; mod.lvl[0] = PG_MODERATE;
    Item it = mkid("imdb:tt9000001", "A Quiet Hour", "two neighbours talk over a fence", "Drama");
    GuardConf g = cf(2, 0); g.gtext = 1; int w = 9;
    CHECK(guard_check(&it, &mod, &g, &w) == 1 && w == GUARD_W_GTEXT(PG_VIOLENCE)); /* the voters settled on moderate violence; the guide's own note says what it looked like, and a gentle look takes that seriously */
    CHECK(!strcmp(guard_why_name(w), "Violence"));                      /* the tag names the category: that is the heading the sentence stands under */
    Item off = mkid("imdb:tt9000007", "A Quiet Hour III", "two neighbours talk over a fence", "Drama");
    GuardConf d = cf(2, 0);
    CHECK(verdict(&off, &mod, &d) == 0); }                              /* and off, as the app ships it, the very same card stands clear: the sentences are kept and shown, not weighed */
  { GuardConf d; guard_conf(&d); CHECK(d.gtext == 0); CHECK(d.strictmild == 0); CHECK(d.certyoung == 0 && d.certfloor == 0); }
      /* read from the store as a person leaves it: the sentences are not weighed, the strict look has the new cut, and
         the certification rules that measured worse are off — all four are the shipped defaults, with no key to move them */
  gtext("tt9000002", NULL, "it contains graphic violence", NULL, NULL, NULL);
  { ParGuide mod; memset(&mod, 0, sizeof mod); mod.n = 1; mod.cat[0] = PG_VIOLENCE; mod.lvl[0] = PG_MODERATE;
    Item it = mkid("imdb:tt9000002", "A Quiet Hour II", "two neighbours talk over a fence", "Drama");
    GuardConf g = cf(2, 0); g.text = 0; g.gtext = 1;
    CHECK(verdict(&it, &mod, &g) == 0); }                               /* the words not read at all: neither the card's nor the guide's, and moderate on its own is not a gentle look's */
  gtext("tt9000003", NULL, NULL, NULL, NULL, "a child is haunted");
  { ParGuide mild; memset(&mild, 0, sizeof mild); mild.n = 1; mild.cat[0] = PG_VIOLENCE; mild.lvl[0] = PG_MILD;
    Item it = mkid("imdb:tt9000003", "The Old House", "a family moves to the coast", "Drama");
    GuardConf b = cf(2, 1); b.gtext = 1;
    CHECK(verdict(&it, &mild, &b) == 0); }                              /* and the sentences never open a category: its own voters put nothing under Frightening scenes, so what was written there is not read at all */
  gtext("tt9000004", NULL, NULL, NULL, NULL, "a child is haunted");
  { ParGuide mild; memset(&mild, 0, sizeof mild); mild.n = 2; mild.cat[0] = PG_VIOLENCE; mild.lvl[0] = PG_MILD;
    mild.cat[1] = PG_FRIGHT; mild.lvl[1] = PG_MILD;
    Item it = mkid("imdb:tt9000004", "The Old House II", "a family moves to the coast", "Drama");
    GuardConf b = cf(2, 1), g = cf(2, 0); b.gtext = g.gtext = 1; int w = 9;
    CHECK(guard_check(&it, &mild, &b, &w) == 1 && w == GUARD_W_GTEXT(PG_FRIGHT)); /* where the voters did put a level, the note says how far it goes: a mild category, and the guide writes of a haunted child */
    CHECK(!strcmp(guard_why_name(w), "Frightening scenes"));
    CHECK(verdict(&it, &mild, &g) == 0); }                              /* and no further than the words say: a gentle look still wants severe */
  gtext("tt9000005", NULL, "there is some blood", NULL, NULL, NULL);
  { ParGuide mild; memset(&mild, 0, sizeof mild); mild.n = 1; mild.cat[0] = PG_VIOLENCE; mild.lvl[0] = PG_MILD;
    Item it = mkid("imdb:tt9000005", "Town Meeting", "a council fights over a car park", "Drama");
    GuardConf b = cf(2, 1); b.gtext = 1;
    CHECK(verdict(&it, &mild, &b) == 0); }                              /* one of the pack's words, on its own, is a thin hint wherever it stands: even under its own heading it does not lift a mild category */
  gtext("tt9000006", NULL, NULL, NULL, NULL, "it is a christmas story with santa");
  { ParGuide mild; memset(&mild, 0, sizeof mild); mild.n = 1; mild.cat[0] = PG_FRIGHT; mild.lvl[0] = PG_MILD;
    Item it = mkid("imdb:tt9000006", "Long Nights", "a village keeps its own calendar", "Family");
    GuardConf b = cf(2, 1), on = cf(2, 1); b.gtext = on.gtext = 1;
    b.themes = guard_def_themes(1);                                       /* a balanced look's own packs: the holiday pack is not one of them */
    on.themes = b.themes | (1 << GT_HOLIDAYS);
    CHECK(verdict(&it, &mild, &b) == 0);                                  /* so its words are not read here, in the guide's sentences or anywhere else */
    CHECK(verdict(&it, &mild, &on) == 1); }                               /* and a person who switched it on gets the sentences read by it too */
  { ParGuide sev; memset(&sev, 0, sizeof sev); sev.n = 1; sev.cat[0] = PG_FRIGHT; sev.lvl[0] = PG_SEVERE;
    Item it = mk("An Old Answer", "a documentary about the sea", NULL);
    GuardConf g = cf(2, 0);
    CHECK(verdict(&it, &sev, &g) == 1); }                               /* a report with no counts at all — read out of a cache file from before they were kept — weighs exactly as it used to: the counts say how sure the voters were, never whether they count */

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

  /* --- a peek, and what outlives it (their ask, 2026-12-06: "Clicking ok on it unhides it but if I don't watch it and go
     to the next titles then it should rehide. Only if it's watched then it should stay unhidden."). OK is a look taken at
     one card; the boards say which card the focus is on (guard_peek_here), and a focus that has moved on ends the look.
     What makes a title stand clear for good is that it has been WATCHED: guardClear, in the store, its own list. --- */
  sset("guardMode", "blur"); sset("guardLevel", "balanced");
  { Item it = mkid("tt5575226", "The Wishing Grave", "a demon, a possession and a rite", "Horror");
    Item nx = mkid("tt3205016", "Salem Rites", "the town's witches and a devil", "Horror");
    GuardConf b = cf(1, 1);
    CHECK(verdict(&it, NULL, &b) == 1);                                      /* guarded: its card keeps the picture back */
    CHECK(guard_ask_open(&it, NULL) == 1);                                   /* OK: the key stops there, and it is shown clear */
    CHECK(guard_reveal_at(it.id) > 0 && guard_hide_at(it.id) == 0);           /* a look, not yet given back */
    guard_peek_here(it.id);                                                 /* the boards, saying the focus has not moved */
    CHECK(guard_reveal_at(it.id) > 0 && guard_quiet(&it) == 0);               /* the look holds while they are on it */
    guard_peek_here(nx.id);                                                 /* and now the focus is on the next title */
    CHECK(guard_reveal_at(it.id) == 0 && guard_hide_at(it.id) > 0);           /* its picture goes back under the guard, over the same 0.55 s */
    clk += 1; CHECK(guard_quiet(&it) == 1);                                   /* so the card, its words and its trailer are kept back again */
    CHECK(guard_ask_open(&it, NULL) == 1);                                    /* OK on it once more is another look, as it was the first time */
    /* now they watch it: that is the answer that outlives the moment */
    CHECK(guard_watch(it.id, "The Wishing Grave") == 1);                      /* playback started (core/app.c says so, whatever screen it started from) */
    CHECK(guard_watch(it.id, "The Wishing Grave") == 0);                      /* said twice: nothing new is written, nothing new is logged */
    clk += 1;
    CHECK(guard_watched(it.id) == 1 && guard_watched("imdb:tt5575226") == 1);  /* one title, however its card is named */
    CHECK(guard_reveal_at(it.id) == 0);                                        /* its peek was let go: being watched is the better answer, and the draw does not need a reveal standing to keep the card clear */
    CHECK(guard_ask_open(&it, NULL) == 0);                                     /* OK opens it at once: there is nothing left to show first */
    CHECK(guard_quiet(&it) == 0);                                              /* and it stands clear with no peek standing at all */
    CHECK(guard_watched(nx.id) == 0);                                           /* another title is untouched by any of this */
    char sv[400]; snprintf(sv, sizeof sv, "%s", store_get("guardClear", ""));   /* written where it is kept, with its name for Settings */
    CHECK(strstr(sv, "tt5575226|The Wishing Grave") != 0);
    char wn[400]; CHECK(guard_watched_names(wn, sizeof wn) >= 1 && strstr(wn, "The Wishing Grave")); }
  /* --- watched from the library alone, before its card is ever met: Continue Watching already knows what this person has
     been watching, so its answer seeds the guard's own list (board.c's row build, guard_seed_watched) --- */
  { Item arr[3], *l = arr; ItemList ls; memset(&ls, 0, sizeof ls); ls.items = l; ls.n = 3;
    l[0] = mkid("tt1111111", "Part Watched", "a demon, a possession and a rite", "Horror"); l[0].progress = 0.3f;
    l[1] = mkid("tt2222222", "Never Watched", "a demon, a possession and a rite", "Horror");
    l[2] = mkid("tt3333333", "Already Watched", "a demon, a possession and a rite", "Horror"); l[2].cw = 1;
    guard_seed_watched(&ls); clk += 1;
    CHECK(guard_watched(l[0].id) && !guard_watched(l[1].id) && guard_watched(l[2].id));
    GuardConf b = cf(2, 2);
    CHECK(guard_check(&l[0], NULL, &b, NULL) == 0);                    /* its card in a catalog row stands clear, because they have been into it */
    CHECK(guard_check(&l[1], NULL, &b, NULL) == 1);                    /* its twin, never watched, is kept back by the same words */
    clk += 1; guard_watch(l[1].id, "Never Watched"); clk += 1;
    CHECK(guard_watched(l[1].id) == 1);
    char wn[900]; CHECK(guard_watched_names(wn, sizeof wn) >= 4 && strstr(wn, "Part Watched") && strstr(wn, "Never Watched")); }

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

  /* --- their own hiding (their ask, 2026-12-06: the card's menu's "Hide this title", with the reason they choose for
     it). One title, kept back always and at full strength, whatever the rules and the switches say; and for every other
     title their hidden shelves are corroboration only, never a verdict of their own --- */
  sset("guardMode", "blur"); sset("guardLevel", "balanced");
  { Item bb = mkid("tt6276914", "Walking Tall", "A former sheriff takes back his town.", "Action,Crime");
    GuardConf bare = cf(1, 0); bare.cats = 0; bare.themes = 0; bare.text = 0;   /* the engine watching nothing: no shelf, no pack, no words */
    CHECK(guard_check(&bb, NULL, &bare, NULL) == 0);                         /* clear, as anything with nothing to weigh is */
    guard_hide_set(bb.id, "Walking Tall", PG_FRIGHT); clk += 1;             /* they hid it, for the fifth of the guide's five reasons */
    int why = GUARD_W_NONE;
    CHECK(guard_check(&bb, NULL, &bare, &why) == 1 && why == GUARD_W_USER);  /* and it is kept back: their rule, at full strength, with nothing else switched on */
    CHECK(guard_never(bb.id) == 0 && guard_hidden(bb.id) == PG_FRIGHT);      /* the other kind of entry in the same list: this is the hiding kind */
    CHECK(guard_personal_shelves() == (1 << PG_FRIGHT));
    char sv[512]; snprintf(sv, sizeof sv, "%s", store_get("guardSkip", ""));
    CHECK(strstr(sv, "tt6276914|Walking Tall|fright") != 0);                 /* the reason on the end, where the store keeps it */
    int rw[4]; CHECK(guard_reasons(&bb, NULL, &bare, rw, 4) == 1 && rw[0] == GUARD_W_USER);   /* its card names the reason, and the reason is theirs */
    CHECK(!strcmp(guard_why_name(GUARD_W_USER), "Too scary for us"));
    Item ep = mkid("tt6276914:1:2", "The Town", "He takes back his town.", "Action");
    CHECK(guard_hidden(ep.id) == PG_FRIGHT && guard_check(&ep, NULL, &bare, NULL) == 1);      /* its episode cards and its page: one title, one rule */
    clk += 1; guard_watch(bb.id, "Walking Tall"); clk += 1;
    CHECK(guard_watched(bb.id) == 1 && guard_check(&bb, NULL, &bare, NULL) == 1);             /* watching it does not undo a hiding: only they can, and only from the same menu */
    char hn[300]; CHECK(guard_hide_names(hn, sizeof hn) == 1 && strstr(hn, "Walking Tall") && strstr(hn, "Frightening scenes"));
    CHECK(guard_skip_names(hn, sizeof hn) == 0);                                             /* and it is not one of the titles kept OUT: the two kinds are listed apart */
    clk += 1; guard_hide_set(bb.id, "Walking Tall", -1); clk += 1;                           /* shown again: the same row, pressed again */
    CHECK(guard_hidden(bb.id) == -1 && guard_personal_shelves() == 0 && guard_check(&bb, NULL, &bare, NULL) == 0); }
  /* the whole guard switched off is the one thing that outranks their own hiding: with the rules down nothing on this app
     keeps any card back, so a title they hid is shown until the guard is switched on again — and it is still hidden,
     which is what its Settings row and its card's menu say. (The alternative, a card staying blurred on a page where the
     guard is off, reads as a bug rather than as a rule.) */
  { Item hh = mkid("tt7010001", "The Quiet House", "A family moves into an old house.", "Drama");
    GuardConf on = cf(1, 1), off = cf(0, 1);
    guard_hide_set(hh.id, "The Quiet House", PG_FRIGHT); clk += 1;
    sset("guardMode", "blur");
    CHECK(guard_check(&hh, NULL, &on, NULL) == 1);
    sset("guardMode", "off"); clk += 1;
    CHECK(guard_check(&hh, NULL, &off, NULL) == 0 && guard_hidden(hh.id) == PG_FRIGHT);
    sset("guardMode", "blur"); clk += 1;
    CHECK(guard_check(&hh, NULL, &on, NULL) == 1 && guard_hidden(hh.id) == PG_FRIGHT);
    clk += 1; guard_hide_set(hh.id, "The Quiet House", -1); clk += 1; }
  { Item thin = mk("The Long Ride", "An accident leaves him angry: blood on his shirt, and a knife in his hand.", "Drama");
    GuardConf bal = cf(1, 1); int sc[PG_CATS];
    CHECK(guard_scores(&thin, NULL, &bal, sc) == 1 && sc[PG_VIOLENCE] == 1);   /* two words a plain drama says ("blood", "knife"), agreeing thinly: one step on the scale, no more */
    CHECK(guard_check(&thin, NULL, &bal, NULL) == 0);                          /* and on its own it is no verdict, as it has always been */
    guard_hide_set("tt6276914", "Walking Tall", PG_VIOLENCE); clk += 1;        /* they hid a different title, for Violence */
    CHECK(guard_scores(&thin, NULL, &bal, sc) == 2 && sc[PG_VIOLENCE] == 2);   /* their concern lifts a shelf that had already spoken, one step and no further */
    CHECK(guard_check(&thin, NULL, &bal, NULL) == 1);                          /* corroboration: that step is what a balanced look keeps back on */
    Item quiet = mk("A Quiet Sunday", "Two neighbours share tea and talk about the garden.", "Drama");
    CHECK(guard_check(&quiet, NULL, &bal, NULL) == 0);                         /* nothing spoke about any shelf: their list never guards a title by itself, which is what keeps a short list from running away */
    clk += 1; guard_hide_set("tt6276914", "Walking Tall", -1); clk += 1;       /* and taking their hiding back takes this with it: the title stands as it did before */
    CHECK(guard_check(&thin, NULL, &bal, NULL) == 0); }
  /* the store's own bytes, read as they were written before this existed: an entry with no reason on it is the kind that
     keeps a title OUT, and a name that happens to hold a bar is still its name */
  { store_set("guardSkip", "imdb:tt0090001|Hidden For Other|other,imdb:tt0090002|Kept Out,imdb:tt0090003|A Name With | A Bar"); clk += 1;
    CHECK(guard_hidden("imdb:tt0090001") == GUARD_HIDE_OTHER && guard_never("imdb:tt0090001") == 0);
    CHECK(guard_never("imdb:tt0090002") == 1 && guard_hidden("imdb:tt0090002") == -1);
    CHECK(guard_never("imdb:tt0090003") == 1 && guard_hidden("imdb:tt0090003") == -1);
    char nm[200]; CHECK(guard_skip_names(nm, sizeof nm) == 2 && strstr(nm, "A Name With | A Bar") && strstr(nm, "Kept Out"));
    char hn[200]; CHECK(guard_hide_names(hn, sizeof hn) == 1 && strstr(hn, "Hidden For Other") && strstr(hn, "Too scary for us"));
    CHECK(guard_setaside_count() == 3);
    CHECK(guard_start_again() >= 3);                                            /* Start again lets both kinds go, and says so in its count */
    CHECK(guard_setaside_count() == 0 && store_get("guardSkip", "?")[0] == 0); }

  /* --- every reason, named: the verdict keeps the sources that carried it, strongest first, so the hero's line and a
         card's caption can say all of them instead of the loudest one (core/guard.c's guard_reasons, ui/report.c) --- */
  { ParGuide two; memset(&two, 0, sizeof two); two.n = 2;
    two.cat[0] = PG_VIOLENCE; two.lvl[0] = PG_SEVERE; two.cat[1] = PG_PROFANITY; two.lvl[1] = PG_SEVERE;
    Item it = mk("Heat Week", "Two crews race their trucks through the city.", "Drama");
    GuardConf g = cf(1, 0); int w = GUARD_W_NONE;
    CHECK(guard_check(&it, &two, &g, &w) == 1);
    int why[8], n = guard_reasons(&it, &two, &g, why, 8);
    CHECK(n == 2);                                                          /* both categories that got it over the line, not one */
    CHECK(why[0] == w);                                                     /* and the one the tag names is the strongest of them */
    int sawV = 0, sawP = 0; for (int i = 0; i < n && i < 8; i++) { if (why[i] == PG_VIOLENCE) sawV = 1; if (why[i] == PG_PROFANITY) sawP = 1; }
    CHECK(sawV && sawP);
    Item clear = mk("A Quiet Sunday", "Two neighbours share tea and talk about the garden.", "Drama");
    CHECK(guard_reasons(&clear, NULL, &g, why, 8) == 0);                    /* a clear title has no reasons to name */
    g.why = 0;                                                              /* the person asked for no reasons: none are named anywhere */
    Item it2 = mk("Heat Week II", "Two crews race their trucks through the city.", "Drama");
    CHECK(guard_check(&it2, &two, &g, NULL) == 1);
    CHECK(guard_reasons(&it2, &two, &g, why, 8) == 0); g.why = 1;
    Item it3 = mk("Heat Week III", "Two crews race their trucks through the city.", "Drama");
    CHECK(guard_check(&it3, &two, &g, NULL) == 1); guard_reveal(it3.id, 1);    /* asked to see this one: its art is back, so nothing needs explaining */
    CHECK(guard_reasons(&it3, &two, &g, why, 8) == 0); }
  /* --- start again: the person's own lists emptied — what they showed clear, what they watched, what they kept out — and
         every rule left exactly where it was (core/guard.c's guard_start_again, Settings > General > Content guard's row).
         The tables are the running app's, so what the tests above left in them is counted too: the counts are read before
         and after, not hard-coded. --- */
  { ParGuide sev = pgsevere(PG_VIOLENCE, PG_SEVERE);
    GuardConf g = cf(1, 0);
    char lvl0[64], md0[64], th0[64]; snprintf(lvl0, sizeof lvl0, "%s", store_get("guardLevel", "?"));
    snprintf(md0, sizeof md0, "%s", store_get("guardMode", "?")); snprintf(th0, sizeof th0, "%s", store_get("guardThemes", "?"));
    int bsc = 0, bw = 0, bko = 0; guard_reset_counts(&bsc, &bw, &bko);
    Item out1 = mk("Red Circuit", "Two crews race their trucks through the city.", "Drama");
    CHECK(verdict(&out1, &sev, &g) == 1);
    guard_skip_set(out1.id, "Red Circuit", 1);
    CHECK(verdict(&out1, &sev, &g) == 0);                                   /* kept out by hand: no card of it is ever kept back */
    Item clear1 = mk("Blue Rally", "Two crews race their trucks through the city.", "Drama");
    CHECK(guard_check(&clear1, &sev, &g, NULL) == 1); guard_reveal(clear1.id, 1);
    CHECK(guard_reveal_at(clear1.id) != 0);                                 /* shown clear: its card draws its picture again */
    Item seen = mk("Green Convoy", "Two crews race their trucks through the city.", "Drama");
    CHECK(verdict(&seen, &sev, &g) == 1);                                   /* guarded, like the others, until it is watched */
    clk += 1; guard_watch(seen.id, "Green Convoy"); clk += 1;
    CHECK(verdict(&seen, &sev, &g) == 0 && guard_watched(seen.id));           /* watched: its cards stand clear of their own right */
    int sc = -1, w = -1, ko = -1; guard_reset_counts(&sc, &w, &ko);
    CHECK(sc == bsc + 1 && w == bw + 1 && ko == bko + 1);                   /* its row says, before anyone presses it, what pressing it clears */
    CHECK(guard_start_again() == sc + w + ko);                              /* all three lists let go */
    guard_reset_counts(&sc, &w, &ko); CHECK(sc == 0 && w == 0 && ko == 0);
    CHECK(verdict(&out1, &sev, &g) == 1);                                   /* back inside the guard: the rules speak for it again */
    CHECK(guard_reveal_at(clear1.id) == 0);                                 /* its shown clear is gone: the card keeps its picture back */
    CHECK(guard_check(&clear1, &sev, &g, NULL) == 1);
    CHECK(verdict(&seen, &sev, &g) == 1);                                   /* the watched title is under the guard again: which is what the row is for */
    CHECK(!strcmp(store_get("guardSkip", "?"), "") && !strcmp(store_get("guardClear", "?"), "")); /* both its lists emptied where they are kept */
    CHECK(!strcmp(store_get("guardLevel", "?"), lvl0) && !strcmp(store_get("guardMode", "?"), md0)
        && !strcmp(store_get("guardThemes", "?"), th0));                    /* and no rule moved: strictness, mode and packs are left as the person left them */
    CHECK(guard_start_again() == 0); }                                      /* pressed again: nothing left to clear, and nothing to say about it */
  printf("guard: ok\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
