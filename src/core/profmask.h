/* The words shield: the rude words in the subtitle lines the app reads anyway, found by pattern.
   The player keeps them as time windows its own sound goes quiet through (video_set_volume), and can
   dot the words over in the lines it draws (profmask_redact, done in place). No audio is heard and
   nothing leaves the app: what counts as rude is read from assets/profanity_<lang>.txt, one pattern
   a line (# comments): a letter stands for itself, '*' any one character, '#' one or more censor
   characters (the *, &, dashes and dots a subtitle uses when it hides a word itself), '^' exactly
   one censor character, '~' an optional single space or dash (so "f u ck" counts too). Matching
   minds no case, folds accents (é becomes e), the usual number-for-letter swaps (1 for i, 3 for e,
   0 for o, 5 for s, @ for a, $ for s) and typographic dashes to plain ones. */
#ifndef SB_PROFMASK_H
#define SB_PROFMASK_H
#include "core/subs.h"                                    /* the lines come as the app read them (Cue) */
typedef struct PmTable PmTable;
/* the table for a subtitle's language (any code the app meets: eng, fre, spa, en...); NULL when this
   language has no list (its asset is absent, and it is not one built in). assetDir: plat_asset_dir()
   while the app runs, NULL to only know the built-in English one. Tables are kept for the app's run */
PmTable *profmask_lang(const char *assetDir, const char *lang);
/* a table made from the list text itself (one pattern a line): the asset loader's and the tests' */
PmTable *profmask_load_text(const char *text);
void profmask_free(PmTable *t);                            /* the cached tables are never freed by the player */
int profmask_count(PmTable *t);                            /* how many patterns a table holds (the tests', the logs') */
/* does this line hold a rude word */
int profmask_line(PmTable *t, const char *line);
/* the rude words of the line with their place: up to max of them, the k-th at bytes b[k]..e[k]
   (end one past its last byte); says how many it kept, never more than max. The player places
   each word's hush inside its line's time by that byte place */
int profmask_words(PmTable *t, const char *line, int b[], int e[], int max);
/* every rude word in the line put over with stars, in place (a word's bytes each become a star);
   says how many words were hidden (0: the line untouched) */
int profmask_redact(PmTable *t, char *line);
/* the windows of the sound to hush: added one by one (start, end in seconds, already padded); they
   merge as they touch and no one grows past capSec. Returns the new count; full when max is reached,
   further ones are let go */
int profmask_add(double w[][2], int n, double s, double e, double capSec, int max, int *full);
/* 1 when t falls in one of the windows (they are kept in order; a plain binary search) */
int profmask_at(const double w[][2], int n, double t);
#endif
