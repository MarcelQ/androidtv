/* The content guard: the rules that blur or hide a title's card on the Home, Discover and search
   boards. Not just the age rating: the parental guide's five categories (core/parental.c), the theme
   word packs read over a title's name and summary (assets/guard_themes.json), and whole genres the
   user blocks outright. The packs speak for one category each; a category guards when its score
   (parental level, word scan, blocked genre at once a 3) reaches the strictness' cut.
   Verdicts are kept per title id (the boards re-render constantly); a changed setting drops them. */
#ifndef SB_GUARD_H
#define SB_GUARD_H
#include "core/stremio.h"
#include "core/parental.h"

/* the theme packs, in the order assets/guard_themes.json keeps them (the store's lists follow it);
   each guards in one parental category (guard_theme_cat) */
#define GUARD_THEMES 7
enum { GT_ROMANCE, GT_VIOLENCE, GT_DRUGS, GT_HORROR, GT_WEAPONS, GT_GRIEF, GT_HOLIDAYS };
const char *guard_theme_id(int i);                    /* "" when out of range */
const char *guard_theme_name(int i);                  /* "Romance & sexuality" (the settings' label) */
int guard_theme_cat(int i);                           /* the PG_* category it guards */
int guard_theme_words(int i);                         /* how many words the pack holds (tests, logs) */

/* the genres the settings offer to block outright, named as the catalogs name them */
#define GUARD_GENRES 6
enum { GG_HORROR, GG_TRUECRIME, GG_CRIME, GG_WAR, GG_EROTIC, GG_ANIME };
const char *guard_genre_name(int i);
int guard_genre_cat(int i);                           /* the category blocking it guards */

typedef struct {
  int mode;                                           /* 0 off, 1 blur, 2 hide */
  int level;                                          /* 0 gentle (severe only), 1 balanced, 2 strict (a single hint) */
  int cats;                                           /* a bit per PG_*: the categories the user cares about */
  int themes;                                         /* a bit per GT_*: the packs the scan looks for */
  const char *genres;                                 /* blocked genres, comma-separated ("Horror,True crime"); NULL/"" none */
  int text;                                           /* 0: the packs' words are not read (ratings and genres only) */
  int why;                                            /* keep the reason's category (the card's tag) */
} GuardConf;
int guard_cut(int level);                             /* a category guards at this score (gentle 3, balanced 2, strict 1) */
int guard_def_cats(int level);                        /* what a level turns on when the profile chose nothing (the settings' defaults) */
int guard_def_themes(int level);
int guard_def_text(int level);

/* read assets/guard_themes.json once (the app calls it at start with plat_asset_dir()); NULL: only the
   words built in, which is what the tests lean on */
void guard_init(const char *assetDir);

/* the score of every category (out[PG_CATS], 0..3): the guide's levels, the packs over the name and
   the summary, a blocked genre an instant 3; returns the highest. pg NULL: the guide has not come yet */
int guard_scores(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS]);
/* the verdict for a card: 1 guard (blur or hide), and in *cat the category that said so (-1: clear),
   when cf->why. Kept per title: a card seen without its guide is weighed again when the guide comes */
int guard_check(const Item *it, const ParGuide *pg, const GuardConf *cf, int *cat);
#endif
