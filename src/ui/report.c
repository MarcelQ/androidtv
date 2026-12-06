/* The parental guide's words where titles are chosen: the age the title's own country wrote on it, and what the report
   says the title is about and how much of it there is. Words, so the content guard never keeps them back — it keeps
   pictures out of focus and never names anything, and these are the naming. Everything here reads what the app already
   kept (core/parental.c): showing these words asks the advisory mirror nothing it was not asked for anyway, and a card
   that only has words to draw asks nothing at all. */
#include "ui/report.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include "core/app.h"
#include "core/guard.h"
#include "core/i18n.h"
#include "core/parental.h"
#include <stdio.h>
#include <string.h>

/* A card's age: the same glass and fine edge the cards' own marks stand on, the country's own letters for the number,
   in the art's far top corner — the corner the eye reaches last after the title's name, and the one a Cinema card's
   logo and a channel's LIVE mark never take (the logo stands in the foot band, and a channel has no IMDb id). What the
   card already owns in that corner is handed in as `corner`: the width ui/widgets.c's card_marks takes for this title's
   watched and saved discs, 0 when the caller draws none. The chip steps inside them rather than over them: a disc is a
   fact about this person and this number a fact about the title, and neither covers the other. Drawn after the guard's
   shade, so the letters are never the thing that is out of focus. Home Studio ▸ Content guard turns it away altogether,
   for a person who does not want a number standing on every card: the discs keep the corner to themselves then, and the
   age is still on the title's page and on the hero's line. */
/* the age chip, when a person turns it away: Home Studio ▸ Content guard decides whether the title's own age stands on
   its card at all. Read with the store's serial, because a card asks this many times a frame. */
static int chip_on(void) { static unsigned ser = ~0u; static int on = 1;
  if (ser != store_serial()) { ser = store_serial(); on = strcmp(store_get("guardChip", "true"), "false") != 0; } return on; }
float report_chip(const Item *it, float x, float y, float w, float h, float corner) {
  if (!chip_on()) return 0;                                       /* turned away: the corner is the discs' own, and the age is on its page */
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
   settled, 122 sound, 51 thin). The strongest category first, because that is the one the words are there for.
   maxn: how many categories at most. measure: 1 to only answer how wide it would be and draw nothing — a line's whole
   width is needed before any of its parts can be placed, and drawing it twice to find that out leaves two of them. */
static float report_tags(const Item *it, float x, float y, int px, uint32_t col, int maxn, int measure, float *wout) {
  const ParGuide *g = it && it->id[0] ? parental_known(it->id) : NULL;
  if (!g || !g->n) { if (wout) *wout = 0; return 0; }
  int ord[PG_CATS], n = 0;
  for (int i = 0; i < g->n && n < PG_CATS; i++) ord[n++] = i;
  for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++)          /* strongest category first */
    if (g->lvl[ord[b]] > g->lvl[ord[a]]) { int t = ord[a]; ord[a] = ord[b]; ord[b] = t; }
  if (n > maxn) n = maxn;
  float dr = px * 0.16f, dsp = dr * 2.6f, gap = px * 0.34f, sep = px * 0.95f, nw[3], tot = 0;
  for (int i = 0; i < n; i++) { nw[i] = text_width(parental_cat_name(g->cat[ord[i]]), px, 600, 0);
    tot += nw[i] + gap + 3 * dsp + (i + 1 < n ? sep : 0); }
  if (wout) *wout = tot;
  if (measure) return tot;
  float pen = x, cy = y + text_line_height(px) / 2;
  for (int i = 0; i < n; i++) {
    int c = g->cat[ord[i]], lv = g->lvl[ord[i]], thin = parental_conf(g, c) == PG_CONF_THIN;
    uint32_t lit = lv == PG_SEVERE ? RGB(0xf0, 0xb9, 0x4a) : WHITE_A(225);
    text_draw(parental_cat_name(c), pen, y, px, 600, col, 0, 0, ALIGN_LEFT); pen += nw[i] + gap;
    for (int d = 0; d < 3; d++) { float dx = pen + dr + d * dsp;       /* three marks, the level's worth of them lit */
      if (d < lv) { if (thin) gfx_ring(dx - dr, cy - dr, dr * 2, dr * 2, dr, 1.2f, lit); else gfx_circle(dx, cy, dr, lit); }
      else gfx_circle(dx, cy, dr * 0.72f, WHITE_A(55)); }
    pen += 3 * dsp + (i + 1 < n ? sep : 0); }
  return tot; }

/* the guard's reasons for this title, named in full, strongest first: "Violence, Nudity, Pagan holidays". A category of
   the crowd's report, a theme pack by its own name (a pack that got a title kept back says what it is called, never the
   category its words stand in), a genre the person keeps away, the age its own country wrote when that is all there was.
   The word "Guarded" is not in it: the picture out of focus, and the crossed eye over it on a card, say that already, and
   a person reading reasons under a softened picture does not need telling which app softened it. maxn: how many to name
   (0: all of them), the weakest left out first. 0 when the title does not guard, when the person asked to see it (its art
   is back, so nothing needs explaining), or when they turned the reasons off (guardWhy) — the rules the card's tag keeps
   too (ui/spoil.c). Nothing new is weighed for it: the names come off the verdict's own sources (core/guard.c). */
int report_whys(const Item *it, const GuardConf *g, char *out, size_t cap, int maxn) {
  if (!it || !it->id[0] || !g || !g->mode || !g->why || !out || cap < 16) return 0;
  out[0] = 0;
  int cs[8], n = guard_reasons(it, NULL, g, cs, 8); if (n <= 0) return 0;
  if (maxn > 0 && maxn < n) n = maxn;                       /* the weakest left out first: what said the most is kept */
  int wrote = 0;
  for (int i = 0; i < n; i++) {
    const char *nm = guard_why_name(cs[i]); if (!nm || !*nm) continue;
    const char *t = T(nm);
    int dup = 0;                                            /* one source speaking for two categories is named once */
    for (int j = 0; j < i; j++) { const char *o = guard_why_name(cs[j]); if (o && !strcmp(T(o), t)) { dup = 1; break; } }
    if (dup) continue;
    size_t l = strlen(out);
    if (l + strlen(t) + 3 > cap) break;
    snprintf(out + l, cap - l, "%s%s", l ? ", " : "", t); wrote++; }
  return wrote; }

/* The one line a hero's or a face's info band carries under the year and length line: the age as the title's own country
   wrote it, what its report says it is about, and every reason the guard had for keeping its picture out of focus. Those
   places need those reasons most and have the least room to say them in: their art is the softened backdrop behind the
   words (core/app.c's bg_art_soft), with no card to put a crossed eye and a sentence on, so without this line the reasons
   would simply not exist there. The parts come out in that order — age, categories, reasons — and are given up in the
   other when the line runs out: the categories' names go first, then the age, and the guard's own names stay, because they
   are the answer to the question the softened picture just asked. Nothing is asked of the network here: every part reads
   what the app already kept. */
static float report_band_at(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW, int verdict) {
  char ag[40], nm[240]; nm[0] = 0;
  int known = parental_age_label(it ? it->id : NULL, ag, sizeof ag) >= 0 && ag[0];
  int gs = 0;
  if (verdict) { GuardConf gg; guard_conf(&gg); gs = report_whys(it, &gg, nm, sizeof nm, 0); }
  float sp = px * 0.9f, rw = gs ? text_width(nm, px, 700, 0.3f) : 0;
  float aw = known ? text_width(ag, px, 700, 0.5f) : 0, tw = 0;
  int nt = 3; for (;;) { tw = report_tags(it, 0, y, px, col, nt, 1, NULL);
    int np = (aw > 0) + (tw > 0) + (rw > 0); if (!np) break;
    if (maxW <= 0 || aw + tw + rw + sp * (np - 1) <= maxW) break;
    if (nt > 0) { nt--; continue; }                       /* the categories' names give up their place, three down to none */
    if (aw > 0) { aw = 0; continue; }                     /* then the number, which its card and its page both say */
    break; }
  int np = (aw > 0) + (tw > 0) + (rw > 0);
  float tot = aw + tw + rw + (np > 1 ? sp * (np - 1) : 0);
  if (maxW > 0 && tot > maxW) return 0;                   /* not even the verdict alone fits: the line is not drawn at all */
  float pen = align == ALIGN_RIGHT ? x - tot : align == ALIGN_CENTER ? x - tot / 2 : x;
  if (aw) { text_draw(ag, pen, y, px, 700, WHITE_A(235), 0.5f, 0, ALIGN_LEFT); pen += aw + (tw || rw ? sp : 0); }
  if (tw) { report_tags(it, pen, y, px, col, nt, 0, &tw); pen += tw + (rw ? sp : 0); }
  if (rw) text_draw(nm, pen, y, px, 700, RGB(0xf0, 0xb9, 0x4a), 0.3f, 0, ALIGN_LEFT);   /* the guard speaks in its mark's colour */
  return tot; }

/* Would that line have anything to say for this title? Its caller asks before laying its words out, so the line is
   reserved and nothing it says lands on the description or the Play pill afterwards. */
int report_band_need(const Item *it) {
  if (!it || !it->id[0]) return 0;
  const ParGuide *g = parental_known(it->id); if (g && g->n) return 1;
  char ag[40]; if (parental_age_label(it->id, ag, sizeof ag) >= 0 && ag[0]) return 1;
  GuardConf gg; guard_conf(&gg); char nm[240]; return report_whys(it, &gg, nm, sizeof nm, 0); }

float report_band(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW) {
  return report_band_at(it, x, y, px, col, align, maxW, 1); }

float report_line(const Item *it, float x, float y, int px, uint32_t col, int align, float maxW) {
  return report_band_at(it, x, y, px, col, align, maxW, 0); }   /* a title's own facts line: what is in it, not what was kept back */
