/* The content guard: the rules that blur or hide a title's card on the Home, Discover and search
   boards. Not just the age rating: the parental guide's five categories and the sentences its own writers put under
   each of them (core/parental.c), the theme word packs read over a title's name and summary
   (assets/guard_themes.json), and whole genres the user keeps away from. What each category stands on is weighed as
   evidence, never as a sum: the strongest source says the most, a weak one only corroborates, and a thin source on its
   own — one word dropped in a blurb, or a genre the person blocks — carries no verdict at all. The packs guard
   in one parental category each; a category guards when its score reaches the strictness' cut.
   Verdicts are kept per title id (the boards re-render constantly); a changed setting drops them. */
#ifndef SB_GUARD_H
#define SB_GUARD_H
#include <string.h>
#include "core/stremio.h"
#include "core/parental.h"
#include "core/store.h"

/* the theme packs, in the order assets/guard_themes.json keeps them (the store's lists follow it);
   each guards in one parental category (guard_theme_cat) */
#define GUARD_THEMES 7
enum { GT_ROMANCE, GT_VIOLENCE, GT_DRUGS, GT_HORROR, GT_WEAPONS, GT_GRIEF, GT_HOLIDAYS };
const char *guard_theme_id(int i);                    /* "" when out of range */
const char *guard_theme_name(int i);                  /* "Romance & sexuality" (the settings' label) */
int guard_theme_cat(int i);                           /* the PG_* category it guards */
int guard_theme_words(int i);                         /* how many words the pack holds (tests, logs) */
int guard_theme_phrases(int i);                       /* how many two-word phrases it holds (tests, logs) */

/* the genres the settings offer to keep away from, named as the catalogs name them: they agree with their category up
   to moderate, and on their own they never keep a card back (a documentary filed under Crime says nothing about it) */
#define GUARD_GENRES 6
enum { GG_HORROR, GG_TRUECRIME, GG_CRIME, GG_WAR, GG_EROTIC, GG_ANIME };
const char *guard_genre_name(int i);
int guard_genre_cat(int i);                           /* the category blocking it guards */

/* the store's lists (core/store.c: guardCat, guardThemes): comma-separated indexes ("0,1,3,4");
   the blocked genres ride as their names ("Horror,True crime"), as the catalogs name them */
int guard_list(const char *csv, int max);             /* -> bits; NULL csv: -1 (nothing kept: the caller takes the level's default) */
void guard_list_str(int bits, char *out, size_t cap);
int guard_genres_bits(const char *names);             /* the blocked genre list as bits over GUARD_GENRES */
void guard_genres_list(int bits, char *out, size_t cap);

typedef struct {
  int mode;                                           /* 0 off, 1 blur, 2 hide */
  int level;                                          /* 0 gentle (severe only), 1 balanced, 2 strict (a single hint) */
  int cats;                                           /* a bit per PG_*: the categories the user cares about */
  int themes;                                         /* a bit per GT_*: the packs the scan looks for */
  const char *genres;                                 /* blocked genres, comma-separated ("Horror,True crime"); NULL/"" none */
  int text;                                           /* 0: the packs' words are not read (ratings and genres only) */
  int gtext;                                          /* 0: the parental guide's own sentences are kept for the person to read, not weighed against the picture. 1: they are read, in the category they were written for, by the same packs. Measured off, and the number is in tests/guard/corpus.c: weighed as severity they guard only cards the labels want clear — +5 wrongly guarded and nothing caught at a gentle look, +4 at a balanced one, nothing at all at a strict one — and among them the family titles a balanced look is trusted to leave alone. A person who wants IMDb's own notes weighed can have that row; nothing offers it yet. */
  int strictmild;                                     /* 0 (what ships): at a strict look, one report calling a category mild does not carry the picture on its own — it takes something else pointing the same way. 1: the old rule, any reported category at all. Measured over the 107 labelled titles (tests/guard/corpus.c, p5_measure): the old rule keeps back 94 cards at a strict look and 37 of them are cards the labels want shown, 36 of them carried by the report alone; this rule keeps back 63 with 6 wrong and nothing the labels asked for lost, and leaves the gentle and balanced looks exactly as they were. The card's own words keep carrying on their own — every card a strict look guarded on those alone (9) is one the labels want guarded. */
  int certAge;                                        /* the age the title's own country wrote on it (core/parental.c's certificates), 0 when nothing says */
  int certyoung;                                      /* a certification at or under this age says the boards think this is a children's title: the crowd's report then corroborates and never carries (0: the certificate says nothing about the report). Measured, and left at 0: at 7 it costs 2 cards the labels want kept back and saves no wrong ones; at 12 it costs a card at the gentle look, which is the one thing this test is not allowed to do. */
  int certfloor;                                      /* a title with no report at all is kept back when its certification reaches this age (0: unknown titles are judged by the card alone). Turned on by the settings' "Titles the guide says nothing about" row (guardUnknown=age) at 15/13/12 by strictness, and left off as shipped: over the 107 that adds 5 cards at a gentle look, 8 at a balanced one and 7 at a strict one, every one of them a card the labels say should stand clear, while nothing the labels want kept back is missed without it (missed and ownlvl stay 0 at all three). The labels cannot settle the other side of it, because they were themselves written from the same empty report the floor looks past: 14 of the 107 have no report, 8 of those a card at 13 or over (tests/guard/corpus/README.md says both sides, and the row's help line says it to the person who turns it on). */
  int why;                                            /* keep the reason's category (the card's tag) */
} GuardConf;
int guard_cut(int level);                             /* a category guards at this score (gentle 3, balanced 2, strict 1) */
/* the age a title the Parents Guide says nothing about is kept back at when the person asked for the age rule (the
   "Titles the guide says nothing about" row, GuardConf.certfloor): 15 gentle, 13 balanced, 12 strict. Named where the age
   legend quotes the same numbers it weighs with (core/agelabels.h), and weighed by tests/labels */
int guard_cert_floor(int level);
int guard_def_cats(int level);                        /* what a level turns on when the profile chose nothing (the settings' defaults) */
int guard_def_themes(int level);                      /* a gentle look: the four packs that name a picture; a balanced look adds grief and weapons; the holiday pack looks by itself only at the strict look (the counting run's reason) */
int guard_def_text(int level);

/* what the person in use has set, read from their store keys (guardMode off|blur|hide, guardLevel
   gentle|balanced|strict, guardCat and guardThemes as index lists, guardGenres by name, guardText
   and guardWhy true/false). A list never written takes that level's defaults; written empty means
   none. The boards ask it per list, the settings per row: the store's read is a hash lookup */
static inline void guard_conf(GuardConf *g) {
  const char *m = store_get("guardMode", "off"), *lv = store_get("guardLevel", "balanced");
  memset(g, 0, sizeof *g);
  g->mode = !strcmp(m, "blur") ? 1 : !strcmp(m, "hide") ? 2 : 0;
  g->level = !strcmp(lv, "gentle") ? 0 : !strcmp(lv, "strict") ? 2 : 1;
  int b = guard_list(store_get("guardCat", NULL), PG_CATS); g->cats = b >= 0 ? b : guard_def_cats(g->level);
  b = guard_list(store_get("guardThemes", NULL), GUARD_THEMES); g->themes = b >= 0 ? b : guard_def_themes(g->level);
  g->genres = store_get("guardGenres", "");
  const char *t = store_get("guardText", NULL); g->text = t ? strcmp(t, "false") : guard_def_text(g->level);
  g->gtext = 0;                                       /* the guide's sentences are kept and shown, not weighed: measured off (GuardConf.gtext says what it costs, and tests/guard/corpus.c prints it) */
  g->strictmild = 0;                                  /* the strict look wants more than one mild claim on its own: measured in tests/guard/corpus.c (p5_measure) — 94 cards kept back and 37 wrong before, 63 and 6 after, with nothing the labels asked for lost */
  g->certAge = 0;                                       /* what is known about the title itself is read per card (core/guard.c asks core/parental.c for it), never set here */
  g->certyoung = 0;                                     /* a certificate saying "a children's title" does not contradict the crowd: measured in tests/guard/corpus.c (p5_measure) at 7 it costs 2 cards the labels want kept back and saves no wrong ones, at 12 it costs a card at the gentle look — the one thing that test is never allowed to do */
  const char *uk = store_get("guardUnknown", "off");    /* a title the Parents Guide says nothing about, judged by the age its own country wrote on it instead. Off, as measured: the floor of 15/13/12 by strictness adds 5 cards at a gentle look, 8 at a balanced one and 7 at a strict one, every one of them a card the 107 labels say should stand clear, and it misses nothing they want kept back. The labels cannot judge its other half, because for those 14 titles they were themselves written from the same empty report the floor looks past (tests/guard/corpus/README.md says so, and the row's own help line says it to the person who turns it on). */
  g->certfloor = strcmp(uk, "age") ? 0 : guard_cert_floor(g->level);
  g->why = strcmp(store_get("guardWhy", "true"), "false") != 0;
}

/* a guarded card the person asked to see (OK on it): a PEEK. It shows clear while the person is on that card and inside
   its page; leaving the card ends the peek and the picture is kept back again. A title that has been WATCHED is a
   different thing altogether: it stays clear wherever it comes — the boards, its search result, its trailer — and that
   is kept in the store, so it stands across restarts. Watching a title is the answer that outlives the moment. */
void guard_reveal(const char *id, int peek);           /* shown clear from now (its blur fading off, 0.55 s); peek: until the person moves to another title */
double guard_reveal_at(const char *id);                /* when it was shown clear, 0: never (so: still blurred) */
double guard_hide_at(const char *id);                  /* when a peek ended: the picture goes softly back under the guard from this moment (0: never) */
/* the peek is over: the person moved off that card. Only peeks end — a title that has been watched, or one they asked
   for in some other way, keeps its picture. 1 when a peek ended (so a caller can say so once, not every frame) */
int  guard_peek_end(const char *id);
/* the title the focus is on now (NULL when nothing of the sort has it): a peek belongs to the card it was taken from,
   so a focus that has moved on ends it. The boards say this every frame; a focus that has not moved does nothing. */
void guard_peek_here(const char *id);
/* a title is being watched (playback started) or has already been part watched (Continue Watching's own progress):
   from now it stands clear of the guard on its own history, and the store keeps that. nm: its name, for Settings, may
   be empty. Returns 1 when this is the first time this title was marked watched, 0 when it already was */
int  guard_watch(const char *id, const char *nm);
int  guard_watched(const char *id);                    /* this title has been watched: it keeps its picture, no peek needed */
int  guard_watched_names(char *out, size_t cap);       /* their names, for Settings; how many there are */
/* the boards' seed: Continue Watching already knows what this person has been watching. Once a page, its rows are
   looked at and anything part watched (or marked watched) is taken as watched here too, so a title they have clearly
   seen is not kept back on the very first card they meet. Only additions: a list is never trimmed by this */
void guard_seed_watched(const ItemList *items);
/* OK on a guarded card: 1 — the key stops there and the card is shown clear (its blur fading off, its eye going, as a
   hidden episode's still does); the next OK, and every later card of this title, opens it as any other. pg: the guide
   where the caller has it (NULL: the report already kept for this title, or weighed by its words and genres) */
int guard_ask_open(const Item *it, const ParGuide *pg);

/* a report that came for a title on screen (core/parental.c): kept here too, so the boards weighing a card every frame
   weigh it with the report, not only with its words. Its verdict is made again (a title that stood clear may guard now) */
void guard_guide(const char *id, const ParGuide *g);

/* the titles the person keeps out of the guard themselves, from their card's menu: "Never guard this title". Kept in
   the store (guardSkip: "imdb:tt0901451|Game of Thrones" apart on commas), so it stands across restarts, and a title
   kept out is never blurred nor taken away anywhere — its cards, its page, its search result. guard_skip_names fills
   out with their names for Settings and returns how many there are */
int  guard_never(const char *id);                         /* this title kept out: nothing of it is ever guarded */
void guard_skip_set(const char *id, const char *name, int on); /* out of the guard, or back in it */
int  guard_skip_names(char *out, size_t cap);

/* the titles the person HID with their own hand, and the shelf they chose for it (their ask, 2026-12-06: a card menu's
   "Hide this title" opening a small picker of the guide's five shelves plus "Other (too scary for us)"). It is kept in
   the same store list as the titles kept out, with the shelf on the end — "imdb:tt0901451|Game of Thrones|violence" —
   and an entry with no shelf on it is the old kind, kept OUT of the guard, so what was set before still reads.
   For THAT title the rule is theirs and it is absolute: guarded at full strength, whatever the strictness and the
   switches say, and it stands until they take it back — watching it does not undo it. For every OTHER title their
   hidden shelves are corroboration only: they add weight where another source has already spoken about that shelf, and
   never keep a title back by themselves (their judgement about one title is not allowed to become a rule about the
   whole catalog, which is how a small list would grow into a runaway one). */
#define GUARD_HIDE_OTHER PG_CATS                          /* "Other (too scary for us)": their words, no shelf of the guide's */
int  guard_hidden(const char *id);                        /* this title hidden by hand: its shelf (0..GUARD_HIDE_OTHER), -1 when it is not */
void guard_hide_set(const char *id, const char *name, int shelf); /* hidden under that shelf; shelf -1: back under the rules, its entry gone */
int  guard_hide_names(char *out, size_t cap);             /* their names with the reason each was hidden for, for Settings; how many */
int  guard_setaside_count(void);                          /* every title the person set aside by hand, either kind: what "Start again" lets go */
const char *guard_shelf_name(int shelf);                  /* the shelf's English label, or their own ("Too scary for us"); the drawer wraps it in T() */
int  guard_personal_shelves(void);                        /* the shelves their hidden titles speak for, as a bitmask (corroboration for other titles, never a verdict) */

/* "Start again": the person's own lists emptied — every title they showed clear (this run of the app keeps those), every
   one they have watched and so keep clear (the store keeps those), and every one they kept out of the guard by hand
   (the store keeps those too) — and every verdict weighed again. Nothing else is touched: the strictness, the
   categories, the word packs, the blocked genres and the age rule are rules, not answers, and they stay exactly as they
   are. guard_reset_counts asks how much there is to clear (any count may be NULL), so the row can say it before it
   happens: titles shown clear (which includes any peek still standing), titles watched, titles kept out.
   guard_start_again clears it and returns how many titles were let go. */
void guard_reset_counts(int *shownClear, int *watched, int *keptOut);
int  guard_start_again(void);

/* the content guard's packs, read once from the asset (assets/guard_themes.json), the built-in words
   beside them: the asset's list is fuller, and the app reads English labels and translates at the draw */
void guard_init(const char *assetDir);

/* the reason a card guards (guard_check's *why): a score's source, so the card's tag says what it was —
   a pack's own name, never folded into the category its words guard (a "Pagan holidays" guard reads
   "Pagan holidays", not "Frightening scenes") */
#define GUARD_W_CAT(c) (c)                          /* 0..PG_CATS-1: the guide's level or a kept-away genre in that category */
#define GUARD_W_THEME(t) (PG_CATS + (t))            /* the words of theme pack t */
#define GUARD_W_CERT (PG_CATS + GUARD_THEMES)       /* the title's certification said so: it names how grown-up a title is and never one category, so it only ever carries a title no report answers about at all, and only when the person asked for that (the "Titles the guide says nothing about" row, GuardConf.certfloor) */
#define GUARD_W_GTEXT(c) (PG_CATS + GUARD_THEMES + 1 + (c)) /* the sentences the guide wrote under category c, read as words about that category: the tag says the category's own name, because that is the heading they stand under */
#define GUARD_W_USER (PG_CATS + GUARD_THEMES + 1 + PG_CATS) /* the person hid this one themselves: it is their judgement being named on the card, not the engine's, so the tag says their words ("Too scary for us") and never a shelf the engine believes in */
#define GUARD_W_NONE (-1)
const char *guard_why_name(int w);                  /* English label (the drawer wraps it in T()); "" when unknown */

/* the level each category stands at (out[PG_CATS], 0..3) and the highest of them: the guide's levels, the packs' words
   and phrases over the name and the summary, and a genre the person keeps away from agreeing up to moderate. A thin
   source on its own — one word in a blurb, a kept-away genre — carries no level at all: out[] stays 0 for it */
int guard_scores(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS]);
/* every reason this title guards for, strongest first: one GUARD_W_* per source that spoke its part — a category of the
   report, a theme pack by its own name, the age its own country wrote when that is all there was. A card's tag and a
   hero's line name the strongest one; this names all of them, so "Guarded · Violence" never hides that its own blurb
   also said "Pagan holidays". cap: how many fit in out[]; returns how many the title has, which may be more (the ones
   past cap are the weakest). 0 when the title does not guard, or is kept out of the guard by hand, or was asked to be
   seen. Nothing new is weighed: this reads the same scores guard_check weighed to reach the verdict, and is answered
   from the same cache, so a verdict and its list of reasons cannot disagree. */
int guard_reasons(const Item *it, const ParGuide *pg, const GuardConf *cf, int *out, int cap);
/* the verdict for a card: 1 guard (blur or hide), and in *why what said so (a GUARD_W_* above,
   GUARD_W_NONE: clear or cf->why off). Kept per title: a card seen without its guide is weighed
   again when the guide comes */
int guard_check(const Item *it, const ParGuide *pg, const GuardConf *cf, int *why);
/* the cards kept quiet elsewhere (a background trailer's title, a search result): the person's rules read now, and the
   answer — 1: this title's art or words guard and it has not been asked to see it. A card the boards have weighed with
   its guide keeps that verdict; here it is made from the words and the genres the title carries */
static inline int guard_quiet(const Item *it) {
  if (!it || !it->id[0]) return 0;
  GuardConf g; guard_conf(&g); if (!g.mode) return 0;
  if (guard_hidden(it->id) < 0 && guard_watched(it->id)) return 0; /* they have watched it: its art is its own, not the guard's to keep — unless they hid it themselves, which outranks what they have seen */
  if (guard_reveal_at(it->id)) return 0;
  return guard_check(it, NULL, &g, NULL); }
#endif
