/* What the age labels on a title's card mean, in this app's own words: the boards whose cards it reads, the labels each
   board writes, and the age the app takes each one to mean. Nothing here is a second list of ages — the screen asks
   core/rating.c for every label's age as it draws, and the strictness numbers come from core/guard.c, so what a person is
   told a label means and what the guard weighs it as are the same fact. tests/labels weighs that promise: every label the
   legend names must be one the app can read, every label the app reads by letter must be named by the legend, and the cuts
   it quotes must be the ones the engine uses.
   The boards are named where the app is sure which board writes a label; the labels it cannot place are grouped plainly
   under what they all mean. */
#ifndef SB_AGELABELS_H
#define SB_AGELABELS_H

/* one label, shown exactly as its board writes it (it is a mark on a poster, not a word to translate), with the words this
   app uses for what that board says the label covers. means NULL: the group's own line says it already, and its labels are
   named together in one line */
typedef struct { const char *lab, *means; } AgeLabel;
/* one board, or one kind of board, and what the app makes of its cards */
typedef struct { const char *board, *note; const AgeLabel *labs; int n; } AgeGroup;
const AgeGroup *agelabel_groups(int *n);

/* the app's own three looks: the words the settings use for them, and what each one needs before a card is kept back.
   The cut itself is never written here: the page asks guard_cut (core/guard.c) as it draws */
typedef struct { const char *name, *means; } AgeBand;
const AgeBand *agelabel_bands(int *n);

/* the app's words for the guide's level of one category (PG_MILD..PG_SEVERE; anything else: its word for nothing said) */
const char *agelabel_level(int level);
#endif
