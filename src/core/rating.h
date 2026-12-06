/* A title's official age rating (the viewer notice's age when the Parents Guide has nothing). With a TMDB key: the certification for the
   country of the app's language (else the US one) with its descriptors; without one, films only, from
   Wikidata (FSK, CNC, ClassInd or MPA by language). Kept in memory for the session. */
#ifndef SB_RATING_H
#define SB_RATING_H
#include <stddef.h>

typedef struct { char rating[32]; char desc[4][64]; int ndesc; } Rating;  /* rating "" = none known */
/* cb on the main thread (straight away when it is known already); ud is handed back as given, so a caller
   that may be gone by then passes something it can check (a session number) */
typedef void (*RatingCb)(const Rating *r, void *ud);
void rating_get(const char *type, const char *id, RatingCb cb, void *ud);
/* the country whose certification the app shows: its own language's (the full code first, since pt-BR is Brazil's and
   pt Portugal's), US when the language names none. core/parental.c reads IMDb's own certificates by the same country,
   so the age on a card and the age a parent chose a language for are the same number */
const char *rating_cc(void);
/* what is kept for a title in this language already, without asking: NULL when nothing is. The boards read this while
   they draw a card, where asking would mean one request for every poster on the screen. */
const Rating *rating_known(const char *id);
/* a certification as an age: 0 all ages, 7, 12, 13, 16, 18...; -1 when it says none we can read */
int rating_age(const Rating *r);
/* the letter labels rating_age reads, with the age each one means — the same table rating_age weighs with, kept where
   it can be shown: Settings > General > Content guard > "What the age labels mean" prints these words to the person, so
   what they are told a label means and what the guard's age rule takes it to mean are the same rows, not two lists that
   can drift apart (tests/labels weighs every row both ways) */
typedef struct { const char *lab; int age; } RateLab;
const RateLab *rating_labs(int *n);
/* a board whose label is a number (PEGI, FSK, CNC, ClassInd, most of Asia and Latin America): rating_age reads the
   digits, so no table entry is needed and the legend says so in one line instead of pretending to know which board
   wrote the card. 1 when the label is only digits */
int rating_lab_numeric(const char *lab);
#endif
