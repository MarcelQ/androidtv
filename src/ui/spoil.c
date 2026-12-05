#include "ui/spoil.h"
#include "ui/img.h"
#include "ui/gfx.h"
#include "ui/widgets.h"
#include "ui/icon.h"
#include "ui/text.h"
#include "core/app.h"
#include "core/i18n.h"
#include <math.h>
#include "core/store.h"
#include "core/stremio.h"
#include "core/guard.h"
#include "core/json.h"
#include <string.h>
#include <stdio.h>

int spoil_mode(void) { const char *m = store_get("spoilers", "off"); return !strcmp(m, "hide") ? 2 : !strcmp(m, "blur") ? 1 : 0; }

/* the episodes shown clear on request (OK on one), each with when: its blur fades off and its eye goes */
static struct { char vid[SB_VID]; double at; } shown[32]; static int nshown;
void spoil_reveal(const char *vid) { if (!vid || !*vid) return; for (int i = 0; i < nshown; i++) if (!strcmp(shown[i].vid, vid)) return; int k = nshown < 32 ? nshown++ : 31; snprintf(shown[k].vid, sizeof shown[k].vid, "%s", vid); shown[k].at = app_now(); }
void spoil_forget(void) { nshown = 0; }
void spoil_reveal_wait(const char *vid) { if (!vid) return; for (int i = 0; i < nshown; i++) if (!strcmp(shown[i].vid, vid) && app_now() - shown[i].at < 0.55) shown[i].at = app_now(); } /* (its clear still not in yet: the blur holds) */
static float reveal_k(const char *vid) { if (!vid) return 1; for (int i = 0; i < nshown; i++) if (!strcmp(shown[i].vid, vid)) { float t = (float)((app_now() - shown[i].at) / 0.55); return t < 0 ? 0 : t > 1 ? 1 : t; } return 1; }

int spoil_hidden(const char *seriesId, const char *vid, int watched, const char *nextVid) {
  if (!vid || !*vid || watched || !spoil_mode()) return 0;
  if (nextVid && !strcmp(nextVid, vid)) return 0;
  for (int i = 0; i < nshown; i++) if (!strcmp(shown[i].vid, vid)) return 0;
  if (seriesId) { cJSON *l = lib_get(seriesId); const char *place = js_str(js_obj(l, "state"), "video_id", ""); if (!strcmp(place, vid)) return 0; } /* the one in progress, or the next once one ended */
  return 1;
}

#define BW 160
#define BH 90
/* a still that cannot be blurred (none, or it never loads): never drawn as hidden, its plain placeholder instead */
int spoil_blurable(const char *src) { return src && *src && !img_shaped_failed(src, BW, BH, 0, 11); }
void spoil_picture(const char *src, float x, float y, float w, float h, float r) {
  GLuint t = src && *src ? img_get_shaped(src, BW, BH, 0, 11) : 0; /* blurred once as it decodes: drawn up, soft as a lens out of focus, a little darker */
  if (t) { gfx_image(t, x, y, w, h, r, RGB(178, 178, 186), 0, 0, 1, 1); return; }
  if (src && *src && !img_shaped_failed(src, BW, BH, 0, 11)) ph_picture(0, x, y, w, h, r, WHITE_A(255)); /* on its way: the waiting glass */
  else ph_surface(x, y, w, h, r);
}

/* the mark on a hidden still: a thin crossed eye, white, a soft shade under it so it reads on any blur; nudge (0..1) a
   small peek of it as the focus rests. (hint: no longer drawn) */
void spoil_mark(float cx, float cy, float d, float hint, float nudge) {
  (void)hint; float s = 1 + 0.12f * sinf(3.14159f * (nudge < 0 ? 0 : nudge > 1 ? 1 : nudge)), is = d * 0.62f;
  gfx_scale_push(s, s, cx, cy);
  icon_draw("spoilEye", cx - is / 2 + 1, cy - is / 2 + 2, is, BLACK_A(90)); /* (its shade) */
  icon_draw("spoilEye", cx - is / 2, cy - is / 2, is, WHITE_A(245));
  gfx_scale_pop();
}

/* an episode just shown clear (drawn over its clear still): the blurred copy fading off and the eye growing a little as
   it goes; nothing once done */
void spoil_reveal_over(const char *vid, const char *src, float x, float y, float w, float h, float r, float mcx, float mcy, float d) {
  float k = reveal_k(vid); if (k >= 1) return; float e = 1 - (1 - k) * (1 - k) * (1 - k);
  if (spoil_blurable(src)) { gfx_opacity_push(1 - e); spoil_picture(src, x, y, w, h, r); gfx_opacity_pop(); }
  float s = 1 + 0.35f * e; gfx_opacity_push(1 - e); gfx_scale_push(s, s, mcx, mcy); spoil_mark(mcx, mcy, d, 0, 0); gfx_scale_pop(); gfx_opacity_pop();
}

/* the content guard (core/guard.c) drawn in this same language: the very shade a hidden episode's still takes, the same
   crossed eye, and under it what guarded the title — a category of the guide's, a theme pack by its own name, a blocked
   genre. Shown clear on OK (kept per title, guard_reveal) the shade fades off and the eye grows a little as it goes,
   exactly as spoil_reveal_over does for an episode. src: the art the card stands on, r its corners, d the eye's size */
/* the person's rules, read once a breath rather than once a card (a board draws some forty of them, every frame) */
static GuardConf gc_frame; static double gcAt; static int gcHave;
static const GuardConf *guard_rules(void) { double n = app_now(); if (!gcHave || n - gcAt > 0.05) { guard_conf(&gc_frame); gcAt = n; gcHave = 1; } return &gc_frame; }
int spoil_guard(const Item *it, const char *src, float x, float y, float w, float h, float r, float d) {
  if (!it || !it->id[0]) return 0;
  const GuardConf *g = guard_rules(); if (!g->mode) return 0;
  int why = GUARD_W_NONE; if (!guard_check(it, NULL, g, &why)) return 0; /* the title is clear: nothing drawn over it */
  double at = guard_reveal_at(it->id); float k = at ? (float)((app_now() - at) / 0.55) : 0; if (k < 0) k = 0; if (k > 1) k = 1;
  if (k >= 1) return 0; float e = 1 - (1 - k) * (1 - k) * (1 - k), a = 1 - e; /* the spoilers' own fade-off, 0.55 s */
  float mcx = x + w / 2, mcy = y + h / 2 - 6;
  if (spoil_blurable(src)) { gfx_opacity_push(a); spoil_picture(src, x, y, w, h, r); gfx_opacity_pop(); }
  gfx_opacity_push(a);
  gfx_scale_push(1 + 0.35f * e, 1 + 0.35f * e, mcx, mcy); spoil_mark(mcx, mcy, d, 0, 0); gfx_scale_pop();
  if (g->why && why != GUARD_W_NONE && w > 150) { int px = (int)(w * 0.075f); if (px < 15) px = 15; if (px > 26) px = 26;
    char tg[190]; snprintf(tg, sizeof tg, "%s \xc2\xb7 %s", T("Guarded"), T(guard_why_name(why))); /* (a pack says its own name: "Guarded · Pagan holidays") */
    text_draw(tg, mcx, mcy + d * 0.5f + 14 + text_line_height(px) / 2.0f, px, 700, WHITE_A(228), -0.2f, w - 12, ALIGN_CENTER); }
  gfx_opacity_pop(); return 1; }
/* a guarded card's words, out of focus while it guards and whole once it is shown clear, as a hidden episode's are:
   draws them and returns 1 when it blurred them, 0 when the caller draws them as it normally would */
int spoil_guard_text(const Item *it, const char *t, float x, float y, float maxW, int maxLines, int px, int weight, uint32_t color, int align, float lineH) {
  if (!it || !it->id[0] || !t || !*t) return 0;
  const GuardConf *g = guard_rules(); if (!g->mode) return 0;
  if (!guard_check(it, NULL, g, NULL)) return 0; /* its words are the title's own */
  if (guard_reveal_at(it->id)) return 0;
  spoil_text(t, x, y, maxW, maxLines, px, weight, color, align, lineH); return 1; }

int spoil_text(const char *t, float x, float y, float maxW, int maxLines, int px, int weight, uint32_t color, int align, float lineH) {
  /* made at a quarter of its size (sharp enough to be smooth when drawn up, too small to read once spread) and drawn up
     in eight faint passes on a ring round it, so it reads as one soft, even blur, not blocks */
  if (!t || !*t) return 0; int sp = (int)(px / 4.0f + 0.5f); if (sp < 5) sp = 5; float k = px / (sp * 1.0f), lh = (lineH > 0 ? lineH : text_line_height(px)) / k, dy = (text_line_height(px) / k - text_line_height(sp)) / 2;
  uint32_t c = col_alpha(color, 0.17f); int n = 0; static const float O[8][2] = { { 1.1f, 0 }, { 0.78f, 0.78f }, { 0, 1.1f }, { -0.78f, 0.78f }, { -1.1f, 0 }, { -0.78f, -0.78f }, { 0, -1.1f }, { 0.78f, -0.78f } };
  gfx_scale_push(k, k, x, y);
  for (int p = 0; p < 8; p++) n = text_draw_wrapped(t, x + O[p][0], y + dy + O[p][1] * 0.8f, maxW / k, maxLines, sp, weight, c, 0, align, lh);
  gfx_scale_pop(); return n; }
