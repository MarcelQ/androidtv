/* What the age labels mean: the marks this app reads on a title's card, the board that writes each one, what that board
   says the mark covers, and the age THIS app takes it to mean — the number its age rule weighs, asked of core/rating.c as
   the page lays itself out, never copied into a second list. The strictness lines (what each of the three looks needs
   before a card is kept back, and the floors for titles the guide says nothing about) are asked of core/guard.c the same
   way. The words themselves live in core/agelabels.h; tests/labels weighs legend and engine against each other both ways,
   so a mark can never be explained on screen with an age the app does not weigh it at.
   Three columns, read left to right: the mark, the age this app weighs it at, the board's own words for it. The page's
   content stands taller than the card: UP/DOWN scroll it, OK steps a page down and wraps at the end, Back closes it. Long
   words shrink in place before they overflow, as in the studios, and agelabel_fit_check measures every language against
   these same rules (SB_AGELABEL_FIT runs it, like the other fit checks). */
#include "screens/agelabel.h"
#include "core/agelabels.h"
#include "core/app.h"
#include "core/guard.h"
#include "core/hit.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/rating.h"
#include "ui/gfx.h"
#include "ui/glass.h"
#include "ui/sound.h"
#include "ui/text.h"
#include "ui/widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CW 1120.0f /* the card's width; the region baked for the glass: CW x CH */
#define CH 1000.0f
#define LP 48.0f     /* the card's padding */
#define IW (CW - 2 * LP)
#define LABW 170.0f  /* the mark's column (TV-Y7-FV is the widest mark the legend names) */
#define AGEW 110.0f  /* the age's column after it (a bare number: the column head says what it is) */
#define OFF (LABW + AGEW) /* where the board's words begin, from the reading edge */
#define ROOM (IW - OFF)
#define SHB 1000.0f  /* the card always stands this tall: its words scroll inside it. The page under it never scrolls —
                        this is a card, not a sheet, and Settings is a page that changes as you watch it */
#define MAXSH 20     /* the smallest a paragraph's words may shrink to before that paragraph is said not to fit at all */

static struct { int open; double at, outAt; } G;
static SGlass glass;
static Tween scT; static float scl; /* where the words have come to, and where they should be */
static int notfit;                  /* paragraphs that did not come inside their box at any allowed size (the fit check's count) */
static char badwhat[150];           /* the first such paragraph, named for the fit check's report */

static int wordtok(const char *s, const char *e, float room, int px, int wt) { /* one word, NUL-copied, within the room */
  char b[192]; size_t n = (size_t)(e - s); if (n >= sizeof b) n = sizeof b - 1;
  memcpy(b, s, n); b[n] = 0; return text_width(b, px, wt, 0) <= room; }
static int word_fits(const char *s, float room, int px, int wt) { /* every word of it within the room (a wrap never cuts a word) */
  const char *p = s;
  while (*p) { const char *e = p; while (*e && *e != ' ') e++;
    if (e > p && !wordtok(p, e, room, px, wt)) return 0;
    p = (*e) ? e + 1 : e; }
  return 1; }
typedef struct { int px, nl; float h; } MPar;
static void mpar(MPar *m, const char *s, int px, int maxLines, int wt, float room) { /* measure, shrinking in twos as the studios do */
  m->px = px;
  for (;;) { int nl = text_wrap_count(s, room, 9, m->px, wt, 0);
    if (nl <= maxLines && word_fits(s, room, m->px, wt)) { m->nl = nl; break; }
    if (m->px - 2 < MAXSH) { m->nl = nl; notfit++;
      if (getenv("SB_LABELS_FIT_DBG")) fprintf(stderr, "[dbg] needs %d lines at %d px (room %.0f, asked %d): %.110s\n", nl, m->px, room, maxLines, s);
      if (!badwhat[0]) { size_t n = strlen(s); snprintf(badwhat, sizeof badwhat, "%.90s%s [needs %d lines at %d px, room %.0f]",
        s, n > 90 ? "…" : "", nl, m->px, room); } break; }
    m->px -= 2; }
  m->h = m->nl * (text_line_height(m->px) + 4.0f); }
static float pitch(const MPar *m) { return m->px * 1.35f; }

/* the page's rule, always in sight above the scroll: one string, measured here, drawn by the caller */
#define INTRO "These are the age marks this app reads on title cards. The age beside each is the one its guard weighs: " \
              "this page and the guard come from one reading, so they cannot tell you two different things."
static float intro_h(MPar *m) { mpar(m, T(INTRO), 24, 3, 400, IW); return m->h + 26; }

/* the whole page below the intro, in one walk every caller takes the same way through: draw=0 sums its height (x0 and sy
   are then uninteresting), draw=1 draws it at the card's own screen corner x0 — the same corner the title and the column
   heads are drawn from, so every row lines up under its head — clipped to the card's inside and scrolled by sy. The card
   is drawn at screen coordinates with no origin translate, so x0 must come in or the words land a card's width to the
   left of their own columns (it did, once, and the host that only weighs widths could not see it). Every age comes from
   rating_age at this moment, every cut and floor from guard_cut / guard_cert_floor — the engine answers, the page only
   repeats what it is told */
static float layout(float x0, float y, float sy, int draw) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT, ear = rtl ? ALIGN_LEFT : ALIGN_RIGHT;
  float sx = x0 + (rtl ? CW - LP : LP), top = y; /* the reading edge: everything sits off it in the reading direction */
  float wx = rtl ? sx - OFF : sx + OFF;          /* the board's words begin after the mark's and the age's columns */
  int gn = 0; const AgeGroup *gr = agelabel_groups(&gn); int bn = 0; const AgeBand *bd = agelabel_bands(&bn);
  MPar m;

  const char *slab[32]; int sage[32], sn = 0; /* the marks already named, and the age they were named at: a mark two boards writes says so */
  for (int g = 0; g < gn; g++) {
    const char *hs = T(gr[g].board);
    mpar(&m, hs, 28, 2, 700, IW);
    if (draw) text_draw_wrapped(hs, sx, y + sy, IW, 9, m.px, 700, WHITE_A(255), 0, al, m.px * 1.2f);
    y += m.h + 8;
    const char *ns = T(gr[g].note);
    mpar(&m, ns, 22, 3, 400, IW);
    if (draw) text_draw_wrapped(ns, sx, y + sy, IW, 9, m.px, 400, WHITE_A(180), 0, al, pitch(&m));
    y += m.h + 14;
    int bare = gr[g].n > 0 && !gr[g].labs[0].means; /* the marks that share one meaning: named together, not a row each */
    if (bare) {
      char ms[460]; size_t q = 0; ms[0] = 0;
      for (int k = 0; k < gr[g].n; k++) { if (q + strlen(gr[g].labs[k].lab) + 6 > sizeof ms) break;
        snprintf(ms + q, sizeof ms - q, "%s%s", q ? " \xc2\xb7 " : "", gr[g].labs[k].lab); q += strlen(ms + q); }
      mpar(&m, ms, 24, 3, 600, IW); /* (the names as their boards write them, never translated; their one meaning is the
                                        line above, and every one of them weighs as no age at all — rating_age says so,
                                        and tests/labels pins that for this whole group) */
      if (draw) text_draw_wrapped(ms, sx, y + sy, IW, 9, m.px, 600, WHITE_A(230), 0.3f, al, pitch(&m));
      y += m.h + 14;
      for (int k = 0; k < gr[g].n; k++) { /* a named-together mark still counts as named: a later board writing it says so */
        Rating r; memset(&r, 0, sizeof r); snprintf(r.rating, sizeof r.rating, "%s", gr[g].labs[k].lab);
        if (sn < 32) { slab[sn] = gr[g].labs[k].lab; sage[sn] = rating_age(&r); sn++; } }
      continue;
    }
    for (int k = 0; k < gr[g].n; k++) {
      const AgeLabel *L = &gr[g].labs[k];
      Rating r; memset(&r, 0, sizeof r); snprintf(r.rating, sizeof r.rating, "%s", L->lab);
      int age = rating_age(&r);                                  /* the age the app weighs: asked, never copied */
      /* a mark already named by an earlier board's rows — never the row's own mark against itself, which once made every
         line on the page end with the same boilerplate and the page read as a wall of repeated sentences */
      const char *dup = 0;
      for (int q = 0; q < sn; q++) if (slab[q] && !strcasecmp(slab[q], L->lab)) {
        dup = sage[q] == age ? "A mark another board writes too, at the same age."
                             : "Another board writes this mark at a different age: the app weighs it by the country whose card it is.";
        break; }
      char ms[900]; snprintf(ms, sizeof ms, "%s%s%s", L->means ? L->means : "", dup ? " " : "", dup ? dup : "");
      mpar(&m, T(ms), 23, 2, 400, ROOM);
      if (draw) {
        text_draw(L->lab, sx, y + sy, 27, 700, WHITE_A(255), 0.4f, LABW - 14, al); /* a mark, as its board writes it: never translated */
        char num[8]; snprintf(num, sizeof num, "%d", age);
        float ax = rtl ? sx - LABW : sx + LABW;
        text_draw(num, ax, y + sy + 1, 27, 600, WHITE_A(age >= 0 ? 225 : 150), 0, AGEW - 10, ear);
        text_draw_wrapped(T(ms), wx, y + sy, ROOM, 9, m.px, 400, WHITE_A(215), 0, al, pitch(&m));
      }
      /* the row is as tall as its tallest piece — the mark's line, or the whole note's wrapped height: a one-line
         advance here once drew every row of the page partly over its neighbour */
      float lh27 = text_line_height(27) + 4, rh = m.h > lh27 ? m.h : lh27;
      y += rh + 12;
      if (sn < 32) { slab[sn] = L->lab; sage[sn] = age; sn++; } /* only now named: this row cannot match its own mark */
    }
    y += 10;
  }

  /* the app's own three looks: what each needs before a card is kept back, in the engine's own level words at its own cut */
  { const char *hs = T("What this app's three looks keep back");
    mpar(&m, hs, 28, 2, 700, IW);
    if (draw) text_draw_wrapped(hs, sx, y + sy, IW, 9, m.px, 700, WHITE_A(255), 0, al, m.px * 1.2f);
    y += m.h + 8; }
  for (int b = 0; b < bn; b++) {
    const char *rd = T2("{name} keeps a card back when a shelf reaches {level}",
      "name", T(bd[b].name), "level", T(agelabel_level(guard_cut(b)))); /* (one call: its words are used at once, before the rotating buffer turns) */
    mpar(&m, rd, 24, 1, 600, IW);
    if (draw) text_draw(rd, sx, y + sy, m.px, 600, WHITE_A(235), 0, IW, al);
    y += text_line_height(m.px) + 6;
    const char *mn = T(bd[b].means);
    mpar(&m, mn, 22, 2, 400, ROOM);
    if (draw) text_draw_wrapped(mn, sx, y + sy, IW, 9, m.px, 400, WHITE_A(185), 0, al, pitch(&m));
    y += m.h + 16;
  }

  /* the guide-silent rule: each number asked of guard_cert_floor now, the very number the guard weighs with; the floors
     are one line, and the sentence under them says what the number is */
  { char a[8], b8[8], c8[8];
    snprintf(a, sizeof a, "%d", guard_cert_floor(0)); snprintf(b8, sizeof b8, "%d", guard_cert_floor(1));
    snprintf(c8, sizeof c8, "%d", guard_cert_floor(2));
    const char *fl = T2("A title the parents guide says nothing about is kept back at {g} years or over on a gentle look, "
                        "{b} on a balanced one.", "g", a, "b", b8);
    char l1[200]; snprintf(l1, sizeof l1, "%s", fl); /* (T2's buffer rotates: taken into hand before the next line turns it) */
    const char *st = T1("A strict look keeps it back at {s} years.", "s", c8);
    char l2[160]; snprintf(l2, sizeof l2, "%s", st);
    const char *why = T("That number is the title's own certificate: the age its own board wrote on it.");
    char ms[520]; snprintf(ms, sizeof ms, "%s %s %s", l1, l2, why); /* one space between the sentences: the dictionaries see one sentence each, the page reads them together */
    mpar(&m, ms, 23, 3, 400, IW);
    if (draw) text_draw_wrapped(ms, sx, y + sy, IW, 9, m.px, 400, WHITE_A(215), 0, al, pitch(&m));
    y += m.h + 20; }

  /* a board whose label is a number: the app reads the digits, so no board-by-board list is pretended */
  { const char *s = T("Where a board writes its age as a number (PEGI 12, FSK 16, boards across Asia and Latin America), "
                      "this app reads the digits as they stand: 12 means twelve, whatever language the card is in.");
    mpar(&m, s, 22, 3, 400, IW);
    if (draw) text_draw_wrapped(s, sx, y + sy, IW, 9, m.px, 400, WHITE_A(185), 0, al, pitch(&m));
    y += m.h + 20; }

  /* the honest close: where these numbers come from */
  { const char *s = T("Every age and every line here is what this app weighs with, read from the engine as it draws: the "
                      "same numbers its guard decides on.");
    mpar(&m, s, 22, 2, 400, IW);
    if (draw) text_draw_wrapped(s, sx, y + sy, IW, 9, m.px, 400, WHITE_A(160), 0, al, pitch(&m));
    y += m.h + 10; }
  return y - top; }

static float ease_q(float x) { return x <= 0 ? 0 : x >= 1 ? 1 : 1 - powf(1 - x, 4); } /* ~ cubic-bezier(.23,1,.32,1) */
static float scroll_max(void) { /* the body's height over the viewport left under the title and the intro */
  MPar m; float ih = intro_h(&m), body = layout(0, 0, 0, 0); /* (measuring: x0 and sy are uninteresting) */
  float vp = SHB - 2 * LP - (text_line_height(40) + 14 + ih + 46 + 20), mx = body - vp; /* (46: the column heads; 20: their air) */
  return mx < 0 ? 0 : mx; }
static void close_card(void) { if (!G.open) return; G.open = 0; G.outAt = app_now(); }
static void on_click(int a, int b) { (void)a; (void)b; close_card(); }
static int key(int k) {
  if (!G.open) { app_overlay = NULL; app_key(app_mirror_key(k), 1, 0); return 1; } /* on its way out: the key is Settings' */
  float mx = scroll_max();
  int moved = 1; float was = scl;
  if (k == K_BACK) { close_card(); return 1; }
  if (k == K_UP) scl -= 150;
  else if (k == K_DOWN) scl += 150;
  else if (k == K_OK || k == K_RIGHT) scl = scl >= mx - 1 ? 0 : scl + (SHB - 2 * LP) * 0.85f; /* OK: a page at a time, wrapping at the end */
  else if (k == K_LEFT) scl = 0;
  else moved = 0;
  if (moved) { if (scl < 0) scl = 0; if (scl > mx) scl = mx; if (scl != was) sound_focus(); }
  return 1; /* every key is the card's: a scroll or the way out, never a key into Settings under it */
}
static void tick(float dt) {
  sglass_tick(&glass, dt);
  if (!G.open) { if (app_now() - G.outAt >= 0.32 && app_overlay == &ageLabel) app_overlay = NULL; return; }
  float mx = scroll_max(); if (scl > mx) scl = mx; if (scl < 0) scl = 0; /* (the words change with the language: the floor keeps the last line in sight) */
  tween_tick(&scT, app_dt());
  if (scT.to != scl) tween_to(&scT, scl, 0.34f, EASE_SNAP);
  (void)dt;
}
static void draw(void) {
  float op, dy, sc;
  if (G.open) { float k = ease_q((float)(app_now() - G.at) / 0.3f); op = k; dy = 18 * (1 - k); sc = 0.97f + 0.03f * k; }
  else { float t = (float)(app_now() - G.outAt), k = ease_q(t / 0.22f), o = t / 0.18f; o = o > 1 ? 1 : o;
    op = 1 - (o < 0.5f ? 2 * o * o : 1 - powf(-2 * o + 2, 2) / 2); dy = 14 * k; sc = 1 - 0.03f * k; }
  if (op <= 0.001f) return;
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT, ear = rtl ? ALIGN_LEFT : ALIGN_RIGHT;
  float W = CW, H = SHB, x = SB_W / 2 - W / 2, y = SB_H / 2 - H / 2, cx = SB_W / 2;
  float sx = rtl ? x + W - LP : x + LP, wx = rtl ? sx - OFF : sx + OFF;
  if (G.open) { hit_act(0, 0, SB_W, SB_H, on_click, 0, 0); hit_shield(x, y, W, H); } /* a click anywhere closes it; the card's body absorbs them */
  gfx_opacity_push(op); gfx_offset_push(0, dy); gfx_scale_push(sc, sc, cx, y + H / 2);
  { float bx = SB_W / 2 - CW / 2, by = SB_H / 2 - CH / 2; /* (its home, as baked) */
    if (glass.ok && glass.a.v >= 0.999f) gfx_shadow_under(x, y + 30, W, H, 32, 80, BLACK_A(150), x, y, W, H, 32);
    else gfx_shadow(x, y + 30, W, H, 32, 80, BLACK_A(150));
    sglass_draw_in(&glass, bx, by, CW, CH, x, y, W, H, 32);
    gfx_ring(x, y, W, H, 32, 1, WHITE_A(22)); }
  float ty = y + LP;
  text_draw(T("What the age labels mean"), sx, ty, 40, 700, WHITE_A(255), -0.5f, IW, al);
  ty += text_line_height(40) + 14;
  { MPar m; float ih = intro_h(&m);
    text_draw_wrapped(T(INTRO), sx, ty, IW, 9, m.px, 400, WHITE_A(200), 0, al, pitch(&m));
    ty += ih; }
  /* the three columns, named once under the intro and then kept to all the way down the page */
  float hpx = ty;
  text_draw(T("The mark"), sx, hpx, 20, 600, WHITE_A(150), 0.6f, LABW - 14, al);
  text_draw(T("Age"), rtl ? sx - LABW : sx + LABW, hpx, 20, 600, WHITE_A(150), 0.6f, AGEW - 10, ear);
  text_draw(T("What it covers"), wx, hpx, 20, 600, WHITE_A(150), 0.6f, ROOM, al);
  ty = hpx + text_line_height(20) + 20;
  /* the scrolling words: clipped inside the card, drawn from ty with the page's own walk */
  float vp = H - (ty - y), h0 = layout(0, 0, 0, 0), mx = scroll_max();
  if (scl > mx) scl = mx; if (scl < 0) scl = 0;
  gfx_clip_push(x + LP * 0.5f, ty, W - LP, vp);
  layout(x, ty, -(scT.v < 0 ? 0 : scT.v), 1); /* (the card's own corner: the same one the title and the heads are drawn from) */
  gfx_clip_pop();
  if (mx > 1) { /* the page's height in a quiet line at the near edge: where you are in it */
    float thx = rtl ? x + LP * 0.5f : x + W - LP * 0.5f - 3, trk = vp - 12, k = scl / mx;
    gfx_rrect(thx, ty + 6, 3, trk, 1.5f, WHITE_A(26));
    float tn = trk * (vp / h0); if (tn < 26) tn = 26;
    gfx_rrect(thx, ty + 6 + k * (trk - tn), 3, tn, 1.5f, WHITE_A(120)); }
  key_hint(rtl ? x + W - LP : x + LP, y + H - 40, K_UP, T("Scroll"), WHITE_A(200), rtl);
  key_hint(rtl ? x + LP : x + W - LP, y + H - 40, K_BACK, T("Close"), WHITE_A(200), !rtl);
  gfx_scale_pop(); gfx_offset_pop(); gfx_opacity_pop();
}
Screen ageLabel = { NULL, NULL, key, tick, draw, NULL, NULL, NULL, NULL, NULL }; /* an overlay card: no focused item, nothing it opens, no typed text */
void agelabel_show(void) {
  G.at = app_now(); G.open = 1; scl = 0; tween_set(&scT, 0);
  sglass_bake(&glass, SB_W / 2 - CW / 2, SB_H / 2 - CH / 2, CW, CH);
  app_overlay = &ageLabel;
}

/* the legend's words in every language against this page's columns and lines (SB_AGELABEL_FIT): a paragraph may shrink
   only down to MAXSH, a word is never cut, and the card's height is fixed — so what is weighed is that no language pushes
   words past their line count or leaves a word too long to wrap, and that its page does not run away from English's own
   height (the page is made to scroll; a language that doubles it is a fault). The marks themselves are never translated,
   so their columns are weighed against the marks as their boards write them. */
int agelabel_fit_check(const char *assetDir) {
  int bad = 0, n = i18n_lang_count(); float worst = 0, en = 0;
  const char *lc = "en"; /* the language being weighed, kept where the report can name it from either side of the loop */
  #define FAIL(...) do { bad++; fprintf(stderr, "[fit] %s: ", lc); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } while (0)
  for (int i = -1; i < n; i++) {
    lc = i < 0 ? "en" : i18n_lang_code(i); if (i >= 0 && !strcmp(lc, "en")) continue;
    i18n_init(assetDir, lc);
    notfit = 0; badwhat[0] = 0;
    float h = layout(0, 0, 0, 0);
    if (notfit) FAIL("%d paragraph%s %s past their lines even shrunk to %d px — the first: \"%s\"",
      notfit, notfit == 1 ? "" : "s", notfit == 1 ? "stands" : "stand", MAXSH, badwhat);
    if (text_width(T("What the age labels mean"), 40, 700, -0.5f) > IW) FAIL("the title does not fit the card");
    if (!word_fits(T("What the age labels mean"), IW, 40, 700)) FAIL("the title holds a word too long to wrap");
    if (text_width(T("The mark"), 20, 600, 0.6f) > LABW - 14) FAIL("the column head \"%s\" does not fit the marks' column", T("The mark"));
    if (text_width(T("Age"), 20, 600, 0.6f) > AGEW - 10) FAIL("the column head \"%s\" does not fit the age's column", T("Age"));
    if (text_width(T("What it covers"), 20, 600, 0.6f) > ROOM) FAIL("the column head \"%s\" does not fit its column", T("What it covers"));
    int gn = 0; const AgeGroup *gr = agelabel_groups(&gn);
    for (int g = 0; g < gn; g++) {
      if (!word_fits(T(gr[g].board), IW, 28, 700)) FAIL("a board's name holds a word too long to wrap");
      int bare = gr[g].n > 0 && !gr[g].labs[0].means; /* a group named in one line: its marks flow, they hold no column */
      for (int k = 0; k < gr[g].n; k++) { /* the marks are not translated: their own width against their column, always */
        if (!bare && text_width(gr[g].labs[k].lab, 27, 700, 0.4f) > LABW - 14) FAIL("the mark \"%s\" does not fit the marks' column", gr[g].labs[k].lab);
        Rating r; memset(&r, 0, sizeof r); snprintf(r.rating, sizeof r.rating, "%s", gr[g].labs[k].lab);
        char num[8]; snprintf(num, sizeof num, "%d", rating_age(&r));
        if (text_width(num, 27, 600, 0) > AGEW - 10) FAIL("the age \"%s\" does not fit the age's column", num); }
    }
    if (i < 0) en = h; if (h > worst) worst = h;
    fprintf(stderr, "[fit] %s: the legend's words stand %.0f tall\n", lc, h);
  }
  float vp = SHB - 2 * LP - 250; /* the viewport left under the title, the intro and the column heads, at English's own sizes */
  fprintf(stderr, "[fit] the card is %.0f tall and shows about %.0f at a time: the legend scrolls %d page%s\n",
    SHB, vp, en > vp ? (int)((en + vp - 1) / vp) : 1, en > vp && (int)((en + vp - 1) / vp) != 1 ? "s" : "");
  lc = "every"; /* (this one is about all of them together, not one language) */
  if (en > 4.5 * vp) FAIL("the legend stands %.0f tall as it ships: more than five screens to scroll is too far to read", en);
  if (worst > en * 1.45f + 40) FAIL("a language's words stand %.0f tall against English's %.0f: the page would run away from itself", worst, en);
  #undef FAIL
  fprintf(stderr, "[fit] age labels: %d word%s do not fit\n", bad, bad == 1 ? "" : "s");
  return bad; }
