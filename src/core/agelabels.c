/* What the age labels mean, in this app's words (core/agelabels.h). The numbers a person is shown are never written here:
   the page asks core/rating.c for each mark's age and core/guard.c for each strictness' cut and floor, so the legend
   cannot tell someone one thing while the guard weighs another. tests/labels weighs the two ways round: every mark named
   here must be one the app can read, every mark the app reads by letter must be named here, and the cuts and floors quoted
   must be the engine's own.
   The words are written short on purpose: the page is read on a television from three metres away and scrolled with a
   remote, so each line says one thing (agelabel_fit_check measures every language against those lines). */
#include "core/agelabels.h"

/* the US film board. "R" sits at 16 here because 16 is one of the ages this app compares a strictness against
   (0, 7, 12, 13, 16, 18): the board says a viewer under 17 needs a parent with them, and the app answers with its own
   nearest age. The legend says so plainly rather than pretending the board wrote 16. */
static const AgeLabel L_FILM[] = {
  { "G", "Nothing most parents would think about." },
  { "PG", "Some scenes may suit young children badly." },
  { "PG-13", "Not for children under 13." },
  { "R", "Adult material; under 17 needs a parent with them." },
  { "NC-17", "No viewer under 17 admitted." },
  { "X", "The mark that came before NC-17, still on older cards." } };
static const AgeLabel L_TV[] = {
  { "TV-Y", "Made for children of every age." },
  { "TV-Y7", "From about seven: pretend danger, mild comedy." },
  { "TV-Y7-FV", "From about seven; its violence is in fantasy." },
  { "TV-G", "General: nothing most parents would mind." },
  { "TV-PG", "Parents may want to look first." },
  { "TV-14", "Not for children under 14." },
  { "TV-MA", "For adults alone." } };
static const AgeLabel L_UK[] = {
  { "U", "For all ages." },
  { "PG", "Some scenes may unsettle younger children." },
  { "12A", "From 12 at the cinema; younger with an adult." } };
/* the boards whose word for "all ages" IMDb writes out; the app reads every one as no age at all, so nothing is kept
   back for it. Named together, in one line: their meaning is the group's own line, and guessing countries for them is
   not this app's business */
static const AgeLabel L_ALL[] = {
  { "ALL", 0 }, { "AL", 0 }, { "TP", 0 }, { "A", 0 }, { "T", 0 }, { "KN", 0 }, { "S", 0 }, { "L", 0 },
  { "AA", 0 }, { "ATP", 0 }, { "APT", 0 }, { "LIVRE", 0 }, { "BTL", 0 }, { "Tous publics", 0 } };
#define NLL(a) (int)(sizeof a / sizeof a[0])
static const AgeGroup G[] = {
  { "The US film board",
    "On a card from the United States IMDb writes this board's letter, and this app reads it as the nearest age it acts "
    "on. The age is the app's arithmetic, not the board's; the words are the board's.",
    L_FILM, NLL(L_FILM) },
  { "US television",
    "A series wears its broadcast board's mark. It is the show's, not one episode's: an episode can be gentler or harsher.",
    L_TV, NLL(L_TV) },
  { "The United Kingdom's board",
    "British cards. Where this board writes a number (12, 15, 18) the number is the age, and this app reads its digits as "
    "they stand.",
    L_UK, NLL(L_UK) },
  { "A board's own word for all ages",
    "IMDb writes these in the board's own language, from boards in Europe and Latin America among others. They are a word "
    "for all ages, not an age, so nothing is kept back for a card wearing one.",
    L_ALL, NLL(L_ALL) } };
const AgeGroup *agelabel_groups(int *n) { if (n) *n = (int)(sizeof G / sizeof G[0]); return G; }

/* the app's own three looks, named as the settings name them. The cut beside each is never written here: the page asks
   guard_cut (core/guard.c) as it draws, and says it in the report's own level words */
static const AgeBand B[] = {
  { "Gentle", "Only something sure that a shelf is severe keeps a card back: the report's own voters, or the card's words." },
  { "Balanced", "What this app ships with, and what its 107 measured titles were weighed against: moderate or more keeps a card back." },
  { "Strict", "Anything the report names. One measured exception: a lone report calling a shelf mild keeps nothing back by itself." } };
const AgeBand *agelabel_bands(int *n) { if (n) *n = (int)(sizeof B / sizeof B[0]); return B; }

const char *agelabel_level(int level) { /* the report's own steps, the ones a score moves in */
  switch (level) { case 1: return "mild"; case 2: return "moderate"; case 3: return "severe"; default: return "nothing said"; } }
