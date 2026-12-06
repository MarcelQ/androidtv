/* The parental guide's words where titles are chosen: the age the title's own country wrote on it, and what the report
   says the title is about and how much of it there is. Words, so the content guard never keeps them back — it keeps
   pictures out of focus and never names anything, and these are the naming. Everything here reads what the app already
   kept (core/parental.c): showing these words asks the advisory mirror nothing it was not asked for anyway, and a card
   that only has words to draw asks nothing at all. */
#include "ui/report.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "core/app.h"
#include "core/parental.h"
#include <stdio.h>
#include <string.h>

/* A card's age: the same glass and fine edge the cards' own marks stand on, the country's own letters for the number,
   in the art's far top corner — the corner the eye reaches last after the title's name, and the one a Cinema card's
   logo and a channel's LIVE mark never take (the logo stands in the foot band, and a channel has no IMDb id). What the
   card already owns in that corner is handed in as `corner`: the width ui/widgets.c's card_marks takes for this title's
   watched and saved discs, 0 when the caller draws none. The chip steps inside them rather than over them: a disc is a
   fact about this person and this number a fact about the title, and neither covers the other. Drawn after the guard's
   shade, so the letters are never the thing that is out of focus. */
float report_chip(const Item *it, float x, float y, float w, float h, float corner) {
  if (!it || !it->id[0] || w < 130) return 0;                       /* a card too small for these words: its page says them */
  char ag[40]; if (parental_age_label(it->id, ag, sizeof ag) < 0 || !ag[0]) return 0;
  int px = (int)(w * 0.072f); if (px < 15) px = 15; if (px > 24) px = 24;
  float th = 8 + text_line_height(px), cw = text_width(ag, px, 800, 0.6f) + 24;
  float pad = 12 + (corner > 0 ? corner + 8 : 0);                   /* inside the discs, with a gap between them */
  if (cw > w - 2 * pad || th > h * 0.24f) return 0;                 /* no room beside them: its age is on its page */
  float cx = app_rtl() ? x + pad : x + w - pad - cw, by = y + 12;   /* the far corner, at the art's own top */
  gfx_rrect(cx, by, cw, th, th / 2, RGBA(12, 11, 17, 205));
  gfx_ring(cx, by, cw, th, th / 2, 1, WHITE_A(26));
  text_draw(ag, cx + cw / 2, by + 4, px, 800, WHITE_A(245), 0.6f, 0, ALIGN_CENTER);
  return cw; }

/* What the report says, in the player's own make (src/screens/player.c's notice as the film starts): the category's name,
   then three marks for how much of it its voters agreed on — full when they settled it, hollow when there were too few of
   them to say much (core/parental.c's parental_conf, whose cuts were measured over the corpus's 336 categories: 163
   settled, 122 sound, 51 thin). The strongest category first, because that is the one the words are there for. */
static float report_tags(const Item *it, float x, float y, int px, uint32_t col, float maxW, float *wout) {
  const ParGuide *g = it && it->id[0] ? parental_known(it->id) : NULL;
  if (!g || !g->n) { if (wout) *wout = 0; return 0; }
  int ord[PG_CATS], n = 0;
  for (int i = 0; i < g->n && n < PG_CATS; i++) ord[n++] = i;
  for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++)          /* strongest category first */
    if (g->lvl[ord[b]] > g->lvl[ord[a]]) { int t = ord[a]; ord[a] = ord[b]; ord[b] = t; }
  if (n > 3) n = 3;
  float dr = px * 0.16f, dsp = dr * 2.6f, gap = px * 0.34f, sep = px * 0.95f, nw[3], tot = 0;
  for (int i = 0; i < n; i++) { nw[i] = text_width(parental_cat_name(g->cat[ord[i]]), px, 600, 0);
    tot += nw[i] + gap + 3 * dsp + (i + 1 < n ? sep : 0); }
  if (maxW > 0 && tot > maxW) { if (wout) *wout = tot; return 0; }     /* would not fit: the caller decides what to drop */
  float pen = x, cy = y + text_line_height(px) / 2;
  for (int i = 0; i < n; i++) {
    int c = g->cat[ord[i]], lv = g->lvl[ord[i]], thin = parental_conf(g, c) == PG_CONF_THIN;
    uint32_t lit = lv == PG_SEVERE ? RGB(0xf0, 0xb9, 0x4a) : WHITE_A(225);
    text_draw(parental_cat_name(c), pen, y, px, 600, col, 0, 0, ALIGN_LEFT); pen += nw[i] + gap;
    for (int d = 0; d < 3; d++) { float dx = pen + dr + d * dsp;       /* three marks, the level's worth of them lit */
      if (d < lv) { if (thin) gfx_ring(dx - dr, cy - dr, dr * 2, dr * 2, dr, 1.2f, lit); else gfx_circle(dx, cy, dr, lit); }
      else gfx_circle(dx, cy, dr * 0.72f, WHITE_A(55)); }
    pen += 3 * dsp + sep; }
  if (wout) *wout = tot;
  return tot; }

float report_line(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW) {
  char ag[40]; int known = parental_age_label(it ? it->id : NULL, ag, sizeof ag) >= 0 && ag[0];
  float tw = 0; report_tags(it, 0, y, px, col, 0, &tw);              /* measured first: the line's whole width is needed to place it */
  float aw = known ? text_width(ag, px, 700, 0.5f) : 0;
  float gap = tw && aw ? px * 0.9f : 0, tot = aw + gap + tw;
  if (maxW > 0 && tot > maxW) { known = 0; aw = gap = 0;            /* the age goes first: the report's words are the news */
    if (maxW > 0 && tw > maxW) return 0; tot = tw; }
  float pen = align == ALIGN_RIGHT ? x - tot : align == ALIGN_CENTER ? x - tot / 2 : x;
  if (aw) { text_draw(ag, pen, y, px, 700, WHITE_A(235), 0.5f, 0, ALIGN_LEFT); pen += aw + gap; }
  if (tw) report_tags(it, pen, y, px, col, maxW, &tw);
  return tot; }
