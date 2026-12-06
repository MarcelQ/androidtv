/* Spoilers: the stills and words of a series' episodes not watched yet, blurred (and their descriptions hidden) when
   the setting says so. The episode in progress and the next one to watch stay clear; films, posters and season art are
   never touched. A hidden episode is shown clear once asked (OK on it) until its page is left. */
#ifndef SB_SPOIL_H
#define SB_SPOIL_H
#include <stdint.h>
#include "core/stremio.h"
int  spoil_mode(void);                                 /* 0 off, 1 pictures blurred, 2 pictures blurred and descriptions hidden */
/* whether episode vid of a series is hidden: not watched, not the series' place, not nextVid (the next to watch, when
   the caller knows it), not shown clear on request */
int  spoil_hidden(const char *seriesId, const char *vid, int watched, const char *nextVid);
void spoil_reveal(const char *vid);                    /* OK on a hidden one: that one shown clear until spoil_forget (its blur fading off) */
void spoil_reveal_wait(const char *vid);               /* its clear still not in yet: the blur stays till it is */
void spoil_reveal_over(const char *vid, const char *src, float x, float y, float w, float h, float r, float mcx, float mcy, float d); /* over a still just shown clear: the blur fading off, the eye going */
void spoil_forget(void);                               /* the page is left: every episode hidden again */
/* a hidden still: a blurred copy of the picture (made once as it decodes) drawn up, soft and a little darker; the
   waiting glass while it comes. r: its corners */
int  spoil_blurable(const char *src);                  /* a still there to blur (else never shown hidden) */
void spoil_picture(const char *src, float x, float y, float w, float h, float r);
/* its mark: the crossed eye in a round glass of diameter d centred there; hint 0..1 opens it into OK to show and where the
   setting is, nudge 0..1 a small peek of the eye */
void spoil_mark(float cx, float cy, float d, float hint, float nudge);
/* ---- the content guard (core/guard.c) drawn in this same language: a guarded card's art with the very shade a hidden
   episode's still takes, the crossed eye, and what guarded it named under it — its words and its page are left alone,
   the guard keeps pictures out of focus, never sentences. Guarded and not asked for: whole; shown clear (OK on it, kept
   per title): the shade fading off in the same 0.55 s and the eye going as it grows, exactly as spoil_reveal_over does.
   src: the art the card stands on, r its corners, d the eye's size; 1: some shade was drawn.
   keep: the y where a band the *caller* owns begins — a Cinema card's foot, where the title's own logo and name stand
   (board.c's cine_words). The crossed eye sits in the middle of the art that is the guard's: the whole card, or the card
   down to where that band starts, so it is never in the middle of a title's name. Its words about why, under the eye,
   are drawn only in the room left there and otherwise go: a sentence that does not fit is not worth the mark out of the
   centre of the picture, and what guarded a title is also said on its own page. The soft art itself is what says a card
   is guarded, so a mark that will not fit at all shrinks rather than pushing anything aside (0: the whole card is the guard's). */
int  spoil_guard(const Item *it, const char *src, float x, float y, float w, float h, float r, float d, float keep);
/* the soft copy of a page's backdrop, at the shape the backdrop is drawn in: the picture keeps its place, its shading
   and the glass over it, and only its detail goes (a guarded title's art, on Home and its pages) */
unsigned spoil_soft_tex(const char *src);
int spoil_soft_ready(const char *src);                             /* 1: its soft copy is in hand, or can never come (the fetch itself failed, so there is no sharp picture to keep back either) — a guarded page waits for its backdrop's copy rather than fading in sharp art (core/app.c's backdrop) */
/* "Blur pictures and text": a hidden episode's words drawn out of focus, as wide and as many lines as they would be: the
   text made at a seventh of its size and drawn up (one soft quad a line, four faint passes a hair apart), so its shape reads and
   its words don't. Same arguments as text_draw_wrapped; returns its lines */
int  spoil_text(const char *t, float x, float y, float maxW, int maxLines, int px, int weight, uint32_t color, int align, float lineH);
#endif
