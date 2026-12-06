/* The parental guide's words where titles are chosen: the age the title's own country wrote on it, and what the report
   says the title is about and how much of it there is. Words, so the content guard never keeps them back — it keeps
   pictures out of focus and never names anything, and these are the naming. Everything here reads what the app already
   kept (core/parental.c): showing these words asks the advisory mirror nothing it was not asked for anyway, and a card
   that only has words to draw asks nothing at all. */
#ifndef SB_REPORT_H
#define SB_REPORT_H
#include <stdint.h>
#include "core/guard.h"
#include "core/stremio.h"

/* every reason the guard has for keeping this title's picture out of focus, in the guard's own names, strongest first,
   apart on ", ": "Violence, Nudity, Pagan holidays". No word for the guard in it — the softened picture and the crossed
   eye say that — because a reason list under a blurred picture does not need announcing. maxn: how many to name (0: all),
   the weakest left out first, so a caller with a narrow card can ask for two, then one. g: the person's rules as they
   stand (the boards read them once a breath, not once a card). How many names it wrote; 0 when there is nothing to say
   for this title: it does not guard, it was asked to be seen, or the reasons were turned off. */
int report_whys(const Item *it, const GuardConf *g, char *out, size_t cap, int maxn);

/* the age in a small glass pill, in the art's far top corner (the corner the eye reaches after the title's name): the
   watched and saved discs are kept clear of it by `corner`, the width the caller's own marks take in that corner
   (ui/widgets.c's card_marks_w; 0 when it draws none). Drawn after the guard's shade, so the letters are never the
   thing out of focus. 0 when nothing is known of this title, or the room left beside the discs is not enough for the
   word — its own page says it then; its width else. The store's guardChip (Home Studio ▸ Content guard) turns it away for every card, in which case nothing is
    drawn and nothing else moves: the discs have the corner to themselves. */
float report_chip(const Item *it, float x, float y, float w, float h, float corner);

/* the age, then what the report says it is about: the categories' own names with three marks for their level, the very
   make of the notice the player shows as the film starts, the strongest category first, the marks standing hollow when
   that category's own voters were too few for its level to be settled (up to three categories). One line, for the facts
   lines of the title's own page and of a hero card; it says nothing about the title's picture, only what is in it.
   Returns the width it came out at, 0 when nothing is kept for this title or none of it fits maxW. */
float report_line(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW);

/* the same line with one more part: every reason the guard had for this title's picture, in its own names and strongest
   first ("Violence, Nudity, Pagan holidays"). For the places whose picture is the softened page backdrop rather than a
   card — Home's hero and Discover's face — where there is no crossed eye to write the reasons under, and reasons nobody
   says are reasons lost. The parts come out age, categories, reasons, and are given up in the other order when the line
   runs out: the categories' names first, then the age, the guard's own names last. Nothing is asked of the network to
   draw it, and no part is drawn when it does not fit; the whole line is left out when even the reasons would not fit.
   report_band_need answers, before the caller lays its words out, whether the line would say anything at all — so the
   line can be reserved rather than dropped onto what stands under it. */
float report_band(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW);
int report_band_need(const Item *it);
#endif
