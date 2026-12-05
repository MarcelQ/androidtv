#include "core/guard.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "cJSON.h"

/* the app's clock, for the moment a title was shown clear (core/app.c): named here rather than taking core/app.h and
   its whole animation and player world into a module the tests build on its own */
double app_now(void);

/* the packs, in their order; the ids are what guard_themes.json and (later) the store use */
static const struct { const char *id, *name; int cat; } TH[GUARD_THEMES] = {
  { "romance",  "Romance & sexuality",  PG_NUDITY    },
  { "violence", "Violence & gore",      PG_VIOLENCE  },
  { "drugs",    "Drugs & crime",        PG_DRUGS     },
  { "horror",   "Horror & the occult",  PG_FRIGHT    },
  { "weapons",  "Weapons & war",        PG_VIOLENCE  },
  { "grief",    "Family & grief",       PG_FRIGHT    },
  { "holidays", "Pagan holidays",       PG_FRIGHT    }, /* Christmas, Halloween and their like: not an advisory, but some parents guard the celebrations themselves */
};
const char *guard_theme_id(int i) { return i >= 0 && i < GUARD_THEMES ? TH[i].id : ""; }
const char *guard_theme_name(int i) { return i >= 0 && i < GUARD_THEMES ? TH[i].name : ""; }
int guard_theme_cat(int i) { return i >= 0 && i < GUARD_THEMES ? TH[i].cat : -1; }

/* the genres the settings offer, named as the catalogs name them; Anime guards as frightening: a
   block of the genre is usually about what shows draw, and its advisories sit there (an open choice) */
static const struct { const char *name; int cat; } GG[GUARD_GENRES] = {
  { "Horror", PG_FRIGHT }, { "True crime", PG_VIOLENCE }, { "Crime", PG_VIOLENCE },
  { "War", PG_VIOLENCE }, { "Erotic", PG_NUDITY }, { "Anime", PG_FRIGHT },
};
const char *guard_genre_name(int i) { return i >= 0 && i < GUARD_GENRES ? GG[i].name : ""; }
int guard_genre_cat(int i) { return i >= 0 && i < GUARD_GENRES ? GG[i].cat : -1; }

int guard_cut(int level) { return level == 0 ? 3 : level == 2 ? 1 : 2; }
int guard_def_cats(int level) { (void)level; return (1 << PG_CATS) - 1; }   /* every category, at every level: the strictness does the moderating */
int guard_def_themes(int level) { return level == 0 ? (1 << GT_ROMANCE) | (1 << GT_VIOLENCE) | (1 << GT_DRUGS) | (1 << GT_HORROR) : (1 << GUARD_THEMES) - 1; } /* a gentle look keeps the grief and weapons packs off: their words turn up in plain dramas */
int guard_def_text(int level) { (void)level; return 1; } /* the words are read at every level: the cut does the moderating, and the packs a gentle look leaves out (guard_def_themes) keep the ordinary dramas clear */

/* ---- the packs' words ---- */
#define GTW 96                                                          /* words a pack holds (the asset fits with room) */
static struct { char w[28]; int wt; } PW[GUARD_THEMES][GTW];
static int PN[GUARD_THEMES];
int guard_theme_words(int i) { return i >= 0 && i < GUARD_THEMES ? PN[i] : 0; }

/* the words built in, for a development run without the asset (the asset is the full list): a word
   and its weight (1 a hint, 2 strong), "word:2" apart on spaces */
static const char *const BUILTIN[GUARD_THEMES] = {
  "sex:2 sexy:1 sexual:2 sexuality:2 nude:2 nudity:2 naked:1 topless:2 erotic:2 porn:2 pornography:2 orgy:2 "
  "threesome:2 swingers:2 prostitute:2 brothel:2 seduce:2 seduction:2 affair:1 romance:1 romantic:1 mistress:1",
  "kill:2 kills:2 killed:2 killing:2 killer:2 killers:2 murder:2 murders:2 murdered:2 murderer:2 massacre:2 "
  "gore:2 gory:2 bloody:1 blood:1 brutal:1 torture:2 tortured:2 rape:2 rapist:2 assault:1 stab:2 stabbing:2 "
  "knife:1 carnage:2 revenge:1 bully:1 abuse:1",
  "drug:2 drugs:2 cocaine:2 heroin:2 cannabis:2 marijuana:2 opioid:2 addict:1 addiction:2 rehab:1 drunk:1 "
  "alcohol:1 alcoholic:2 cartel:2 gang:1 mafia:1 crime:1 criminal:1 overdose:2 weed:1",
  "horror:2 scary:1 nightmare:1 demon:2 demons:2 possessed:2 possession:2 exorcism:2 haunted:1 ghost:1 "
  "witch:1 witches:1 occult:2 satan:2 devil:1 vampire:1 werewolf:1 zombie:1 zombies:1 slasher:2 creepy:1 "
  "monster:1 cursed:1 asylum:1",
  "gun:2 guns:2 firearm:2 shooting:2 shootout:2 shooter:2 sniper:2 bomb:2 bombing:2 weapon:1 weapons:1 "
  "armed:1 war:1 battle:1 soldier:1 soldiers:1 military:1 combat:1 assassin:1 assassination:2",
  "death:1 dead:1 dying:1 funeral:1 grief:1 grieving:1 mourning:1 orphan:1 suicide:2 suicidal:2 tragedy:1 "
  "tragic:1 terminal:1 cancer:1 widow:1",
  "halloween:2 christmas:2 xmas:2 santa:2 sleigh:2 reindeer:2 rudolf:1 elf:1 elves:1 yule:2 solstice:1 "
  "pagan:2 wicca:2 coven:2 samhain:2 druid:1 nativity:1 advent:1 carol:1",
};
static void add_word(int t, const char *w, int wt) {
  if (wt < 1) wt = 1;
  if (wt > 2) wt = 2;
  for (int i = 0; i < PN[t]; i++) if (!strcmp(PW[t][i].w, w)) { if (PW[t][i].wt < wt) PW[t][i].wt = wt; return; } /* a word twice: the stronger weight */
  if (PN[t] >= GTW || !*w || strlen(w) >= sizeof PW[0][0].w) return;
  size_t i = 0; for (; w[i]; i++) PW[t][PN[t]].w[i] = (char)tolower((unsigned char)w[i]); PW[t][PN[t]].w[i] = 0;
  PW[t][PN[t]].wt = wt; PN[t]++;
}
static void load_builtin(void) {
  for (int t = 0; t < GUARD_THEMES; t++) { PN[t] = 0;
    const char *s = BUILTIN[t];
    while (*s) { const char *e = s; while (*e && *e != ' ') e++;
      char b[32]; size_t n = (size_t)(e - s); if (n < sizeof b) { memcpy(b, s, n); b[n] = 0;
        char *c = strchr(b, ':'); int wt = 1; if (c) { *c = 0; wt = atoi(c + 1); }
        if (*b) add_word(t, b, wt); }
      s = *e ? e + 1 : e; } }
}

/* guard_themes.json: { "themes": [ { "id": "romance", "words": [ ["sex",2], ["romance",1], "plain" ] } ] };
   read once and for all (the boards only weigh cards afterwards) */
static int load_file(const char *assetDir) {
  char path[1024]; snprintf(path, sizeof path, "%s/guard_themes.json", assetDir);
  FILE *f = fopen(path, "rb"); if (!f) return 0;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > 262144) { fclose(f); return 0; }
  char *b = malloc((size_t)sz + 1); if (!b) { fclose(f); return 0; }
  size_t got = fread(b, 1, (size_t)sz, f); fclose(f); b[got] = 0;
  cJSON *root = cJSON_Parse(b); free(b); if (!root) return 0;
  int seen = 0;
  for (int t = 0; t < GUARD_THEMES; t++) {
    cJSON *th = NULL, *e = NULL;
    cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(root, "themes"))
      { cJSON *id = cJSON_GetObjectItemCaseSensitive(e, "id"); if (cJSON_IsString(id) && !strcmp(id->valuestring, TH[t].id)) { th = e; break; } }
    if (!th) continue;
    PN[t] = 0;
    const cJSON *ws = cJSON_GetObjectItemCaseSensitive(th, "words"), *w = NULL;
    cJSON_ArrayForEach(w, ws)
      if (cJSON_IsString(w)) add_word(t, w->valuestring, 1);
      else if (cJSON_IsArray(w)) { const cJSON *a0 = cJSON_GetArrayItem(w, 0), *a1 = cJSON_GetArrayItem(w, 1);
        if (cJSON_IsString(a0)) add_word(t, a0->valuestring, cJSON_IsNumber(a1) ? (int)a1->valuedouble : 1); }
    if (PN[t]) seen++;
  }
  cJSON_Delete(root);
  return seen == GUARD_THEMES;
}
void guard_init(const char *assetDir) {
  load_builtin();
  if (assetDir && !load_file(assetDir)) fprintf(stderr, "[guard] guard_themes.json not read, the built-in words stand\n");
}

/* ---- the word scan: whole words only, no case ("sex" is not in "sexist"; an apostrophe or a dash
   ends a word, so "killer's" and "self-harm" read as their parts; foreign letters are kept as parts
   of theirs, so no English word cuts inside one) ---- */
typedef struct { int maxw, first, dist; } Scan;                            /* dist stops at 2: two distinct words set the score anyway */
static void scan_pack(int t, const char *s, Scan *sc) {
  if (!s) return;
  const unsigned char *p = (const unsigned char *)s; char tok[40];
  while (*p) {
    if (*p < 0x80 && !isalnum(*p)) { p++; continue; }
    int n = 0;
    while (*p && (*p >= 0x80 || isalnum(*p))) { if (n < (int)sizeof tok - 1) tok[n++] = (char)tolower(*p); p++; }
    tok[n] = 0;
    for (int k = 0; k < PN[t]; k++) if (!strcmp(tok, PW[t][k].w)) {
      if (PW[t][k].wt > sc->maxw) sc->maxw = PW[t][k].wt;
      if (!sc->dist) { sc->first = k; sc->dist = 1; } else if (k != sc->first) sc->dist = 2; /* the same word twice is one hint */
      break; }
  }
}
static int pack_score(int t, const Item *it) {                            /* the name and the summary weighed together */
  Scan sc = { 0, 0, 0 }; scan_pack(t, it->name, &sc); scan_pack(t, it->description, &sc);
  if (!sc.dist) return 0;
  int s = sc.maxw + (sc.dist >= 2 ? 2 : 0);
  return s > 3 ? 3 : s;
}

/* is this genre in the item's comma list (whole names, no case) */
static int has_genre(const char *list, const char *g) {
  if (!list || !*list) return 0;
  size_t gl = strlen(g);
  for (const char *p = list; *p;) {
    while (*p == ' ' || *p == ',') p++;
    const char *e = p; while (*e && *e != ',') e++;
    const char *q = e; while (q > p && (q[-1] == ' ' || q[-1] == '\t')) q--;
    if ((size_t)(q - p) == gl && !strncasecmp(p, g, gl)) return 1;
    p = *e ? e + 1 : e;
  }
  return 0;
}

static const char *const CAT_EN[PG_CATS] = { "Nudity", "Violence", "Profanity", "Drugs and alcohol", "Frightening scenes" }; /* the guide's own words, as parental.c names them (the reviews' translations) */
const char *guard_why_name(int w) {
  if (w < 0) return "";
  if (w < PG_CATS) return CAT_EN[w]; /* (the guide's own words, the reviews' keys: the drawer wraps all of this in T()) */
  if (w < PG_CATS + GUARD_THEMES) return guard_theme_name(w - PG_CATS); /* a pack says its own name: a holiday guard reads "Pagan holidays", never "Frightening scenes" */
  return "";
}

/* src[PG_CATS] (which guard_check asks for): what gave each category its score, as a GUARD_W_* —
   the last one to speak at the height it stands (a pack that reaches the line names itself) */
static int guard_scores_w(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS], int src[PG_CATS]) {
  for (int i = 0; i < PG_CATS; i++) { out[i] = 0; if (src) src[i] = GUARD_W_NONE; }
  if (!cf || !cf->mode) return 0;
  if (pg) for (int k = 0; k < pg->n; k++)
    if (pg->cat[k] >= 0 && pg->cat[k] < PG_CATS && (cf->cats & (1 << pg->cat[k]))) { out[pg->cat[k]] = pg->lvl[k]; if (src) src[pg->cat[k]] = GUARD_W_CAT(pg->cat[k]); } /* mild 1, moderate 2, severe 3, as the guide gives them */
  if (cf->text) for (int t = 0; t < GUARD_THEMES; t++) {
    if (!(cf->themes & (1 << t)) || !(cf->cats & (1 << TH[t].cat))) continue;
    int c = TH[t].cat, s = pack_score(t, it);
    if (s > out[c]) out[c] = s;
    if (src && s && s >= out[c]) src[c] = GUARD_W_THEME(t); /* at the height the score stands, the pack may name itself: a holiday guard reads "Pagan holidays" even where the guide has a moderate too */
  }
  if (cf->genres && *cf->genres) for (int g = 0; g < GUARD_GENRES; g++)
    if ((cf->cats & (1 << GG[g].cat)) && has_genre(cf->genres, GG[g].name) && has_genre(it->genres, GG[g].name)) { out[GG[g].cat] = 3; if (src) src[GG[g].cat] = GUARD_W_CAT(GG[g].cat); } /* a blocked genre: no scoring about it */
  int hi = 0;
  for (int c = 0; c < PG_CATS; c++) if ((cf->cats & (1 << c)) && out[c] > hi) hi = out[c];
  return hi;
}
int guard_list(const char *csv, int max) {
  if (!csv) return -1;
  int bits = 0; const char *p = csv;
  while (*p) { char *e; long v = strtol(p, &e, 10); if (e == p) { p++; continue; } if (v >= 0 && v < max) bits |= 1 << (int)v; p = e; }
  return bits;
}
void guard_list_str(int bits, char *out, size_t cap) {
  out[0] = 0;
  for (int i = 0; bits; i++, bits >>= 1) if (bits & 1) { size_t l = strlen(out); if (l + 8 > cap) break; snprintf(out + l, cap - l, "%s%d", l ? "," : "", i); }
}
int guard_genres_bits(const char *names) { int b = 0; for (int g = 0; g < GUARD_GENRES; g++) if (has_genre(names, GG[g].name)) b |= 1 << g; return b; }
void guard_genres_list(int bits, char *out, size_t cap) {
  out[0] = 0;
  for (int g = 0; g < GUARD_GENRES; g++) if (bits & (1 << g)) { size_t l = strlen(out); if (l + strlen(GG[g].name) + 2 > cap) break; snprintf(out + l, cap - l, "%s%s", l ? "," : "", GG[g].name); }
}

int guard_scores(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS]) { return guard_scores_w(it, pg, cf, out, NULL); }

/* ---- the verdict, kept per title (the boards re-draw a row every frame; a card seen before its
   guide comes is weighed again when it does) ---- */
#define GC_N 512
typedef struct { char id[SB_ID]; int guarded, why, haspg; } Gc;
static Gc GC[GC_N]; static int GCn, GCpos;
static struct { int mode, level, cats, themes, text, why, gs; char genres[256]; } cur; static int have;
/* the IMDb id inside a card's id ("imdb:tt0903747", an episode "tt0903747:3:5"): the show's own, what a report exists for */
static int guard_tt(const char *id, char *out, size_t cap) {
  if (!id) return 0;
  const char *p = strstr(id, "tt"); if (!p || p[2] < '0' || p[2] > '9') return 0;
  size_t n = 2; while (n < 12 && p[n] >= '0' && p[n] <= '9') n++;
  if (n < 8 || n >= cap) return 0;
  memcpy(out, p, n); out[n] = 0; return 1; }
static void gc_forget(const char *tt) { /* every card of this title: its verdict is made again */
  for (int i = 0; i < GCn; i++) { char o[16]; if (GC[i].id[0] && guard_tt(GC[i].id, o, sizeof o) && !strcmp(o, tt)) { GC[i].id[0] = 0; GC[i].guarded = GC[i].haspg = 0; GC[i].why = GUARD_W_NONE; } } }

/* ---- the reports the app has in hand (core/parental.c asks for the cards on screen). They are kept here as well as
   on the boards, because the drawer weighs a card again every frame and comes with no report of its own: a title whose
   report arrived after its card must be weighed with it, at Home as in a search result ---- */
#define GP_N 128
typedef struct { char tt[16]; ParGuide g; int have; } Gp;
static Gp GP[GP_N]; static int GPn, GPpos;
static Gp *gp_find(const char *tt) { for (int i = 0; i < GPn; i++) if (GP[i].tt[0] && !strcmp(GP[i].tt, tt)) return &GP[i]; return NULL; }
static const ParGuide *guard_pg_have(const char *id) { char tt[16]; if (!guard_tt(id, tt, sizeof tt)) return NULL; const Gp *e = gp_find(tt); return e && e->have ? &e->g : NULL; }
void guard_guide(const char *id, const ParGuide *g) {
  char tt[16]; if (!g || !guard_tt(id, tt, sizeof tt)) return;
  Gp *e = gp_find(tt); if (!e) { e = &GP[GPpos]; GPpos = (GPpos + 1) % GP_N; if (GPn < GP_N) GPn++; memset(e, 0, sizeof *e); snprintf(e->tt, sizeof e->tt, "%s", tt); } /* (an empty report of its own: weighed again with nothing in it, so its words and genres alone decide) */
  e->g = *g; e->have = 1; gc_forget(tt); } /* its verdict is made again, this time with the report */

/* ---- the titles kept out of the guard by hand (their card's menu says so): guardSkip, "imdb:tt..|Name" apart on
   commas. The name rides along only so Settings can say what is kept out; nothing else reads it, and a title with a
   comma in its name keeps its place — only the rest of its name is not shown there ---- */
#define GS_N 40
typedef struct { char id[SB_ID]; char nm[72]; } Gs;
static Gs GS[GS_N]; static int GSn; static char GSR[900]; static double gsAt; static int gsGen;
static void gr_forget(const char *id);   /* its "shown clear" is let go (with the reveal table, below) */
static void gs_sync(void) {
  if (gsAt && app_now() - gsAt < 0.5) return;
  gsAt = app_now();
  const char *s = store_get("guardSkip", ""); if (!strcmp(s, GSR)) return;
  snprintf(GSR, sizeof GSR, "%s", s); GSn = 0;
  const char *p = s;
  while (*p && GSn < GS_N) {
    while (*p == ' ' || *p == ',') p++;
    if (!*p) break;
    const char *e = strchr(p, ','), *end = e ? e : p + strlen(p), *bar = NULL;
    for (const char *q = p; q < end; q++) if (*q == '|') { bar = q; break; } /* (its name ends where the next entry begins) */
    size_t idn = (size_t)((bar ? bar : end) - p);
    if (idn && idn < sizeof GS[0].id) { snprintf(GS[GSn].id, sizeof GS[GSn].id, "%.*s", (int)idn, p); GS[GSn].nm[0] = 0;
      if (bar) { size_t nn = (size_t)(end - bar - 1); if (nn >= sizeof GS[0].nm) nn = sizeof GS[0].nm - 1; memcpy(GS[GSn].nm, bar + 1, nn); GS[GSn].nm[nn] = 0; }
      GSn++; }
    p = e ? e + 1 : end; } }
int guard_never(const char *id) {
  if (!id || !*id) return 0;
  gs_sync();
  for (int i = 0; i < GSn; i++) if (!strcmp(GS[i].id, id)) return 1;
  char tt[16]; if (!guard_tt(id, tt, sizeof tt)) return 0;
  for (int i = 0; i < GSn; i++) { char o[16]; if (guard_tt(GS[i].id, o, sizeof o) && !strcmp(o, tt)) return 1; } /* (its page and its cards: one title, one answer) */
  return 0; }
int guard_skip_save(char *out, size_t cap) { /* what is kept out, as the store holds it; how many */
  out[0] = 0;
  for (int i = 0; i < GSn; i++) { size_t l = strlen(out); char nm[80]; snprintf(nm, sizeof nm, "%s%s", GS[i].nm[0] ? "|" : "", GS[i].nm);
    if (l + strlen(GS[i].id) + strlen(nm) + 2 > cap) break;
    snprintf(out + l, cap - l, "%s%s%s", l ? "," : "", GS[i].id, nm); }
  return GSn; }
int guard_skip_names(char *out, size_t cap) { /* their names, for Settings: how many, those without room counted too */
  gs_sync(); out[0] = 0;
  for (int i = 0; i < GSn; i++) { const char *nm = GS[i].nm[0] ? GS[i].nm : GS[i].id; size_t l = strlen(out);
    if (l + strlen(nm) + 3 > cap) break;
    snprintf(out + l, cap - l, "%s%s", l ? ", " : "", nm); }
  return GSn; }
void guard_skip_set(const char *id, const char *name, int on) { /* this title out of the guard, or back in it */
  if (!id || !*id) return;
  gs_sync();
  Gs keep[GS_N], add; int n = 0; memset(&add, 0, sizeof add); memset(keep, 0, sizeof keep);
  if (on) { snprintf(add.id, sizeof add.id, "%s", id); if (name) snprintf(add.nm, sizeof add.nm, "%s", name); }
  for (int i = 0; i < GSn && n < GS_N; i++) { char tt[16], o[16];
    int same = !strcmp(GS[i].id, id) || (guard_tt(id, tt, sizeof tt) && guard_tt(GS[i].id, o, sizeof o) && !strcmp(tt, o));
    if (same) { if (on && add.id[0]) { keep[n++] = add; add.id[0] = 0; } continue; } /* the one it was: its place in the list, its new name */
    keep[n++] = GS[i]; }
  if (on && add.id[0] && n < GS_N) keep[n++] = add;
  GSn = 0; for (int i = 0; i < n; i++) GS[GSn++] = keep[i];
  gsAt = 0; char s[900]; guard_skip_save(s, sizeof s); store_set("guardSkip", s); gsGen++;
  snprintf(GSR, sizeof GSR, "%s", s); /* the store's own words, taken as they were just written */
  if (!on) gr_forget(id); /* back into the guard: what it was shown clear once does not keep it clear now */
  memset(GC, 0, sizeof GC); GCn = GCpos = 0; } /* every verdict is made again: one title left the guard, another came back */

int guard_check(const Item *it, const ParGuide *pg, const GuardConf *cf, int *why) {
  if (why) *why = GUARD_W_NONE;
  if (!it || !it->id[0] || !cf || !cf->mode) return 0;
  if (guard_never(it->id)) return 0; /* the person keeps this one out of it: no card of it is ever blurred or taken away */
  if (!pg) pg = guard_pg_have(it->id); /* the report the app already has for it: the drawer asks with nothing in hand */
  const char *gn = cf->genres ? cf->genres : ""; /* (the blocked genres are compared, never copied: a card weighed many times a frame) */
  if (have && (cur.mode != cf->mode || cur.level != cf->level || cur.cats != cf->cats || cur.gs != gsGen ||
      cur.themes != cf->themes || cur.text != cf->text || cur.why != cf->why || strcmp(cur.genres, gn))) { memset(GC, 0, sizeof GC); GCn = GCpos = 0; } /* a setting or a kept-out title moved: every verdict is made again */
  Gc *e = NULL; for (int i = 0; i < GCn; i++) if (!strcmp(GC[i].id, it->id)) { e = &GC[i]; break; }
  if (e && (e->haspg || !pg)) { if (why) *why = e->why; return e->guarded; } /* its verdict stands: nothing copied, nothing weighed */
  have = 1; cur.mode = cf->mode; cur.level = cf->level; cur.cats = cf->cats; cur.themes = cf->themes;
  cur.text = cf->text; cur.why = cf->why; cur.gs = gsGen; snprintf(cur.genres, sizeof cur.genres, "%s", gn);
  int sc[PG_CATS], src[PG_CATS], hi = guard_scores_w(it, pg, cf, sc, src), cut = guard_cut(cur.level), w = GUARD_W_NONE;
  for (int c = 0; c < PG_CATS && hi >= cut; c++) if ((cur.cats & (1 << c)) && sc[c] >= cut) { w = src[c]; break; } /* the first category over the line names itself; a pack that got it there says its own name */
  if (!e) { e = &GC[GCpos]; GCpos = (GCpos + 1) % GC_N; if (GCn < GC_N) GCn++; snprintf(e->id, sizeof e->id, "%s", it->id); }
  e->guarded = hi >= cut, e->why = e->guarded && cur.why ? w : GUARD_W_NONE, e->haspg = pg != NULL;
  if (why) *why = e->why;
  return e->guarded;
}

/* ---- shown clear on request (OK on a guarded card): by id, for the running app. Its blur fades off over 0.55 s,
   the same breath a hidden episode's still takes (ui/spoil.c draws it) ---- */
#define GR_N 128
static struct { char id[SB_ID]; double at; } GR[GR_N]; static int GRn, GRpos;

void guard_reveal(const char *id) {
  if (!id || !*id) return;
  for (int i = 0; i < GRn; i++) if (!strcmp(GR[i].id, id)) { GR[i].at = app_now(); return; }
  int k = GRn < GR_N ? GRn++ : GRpos; GRpos = (GRpos + 1) % GR_N;
  snprintf(GR[k].id, sizeof GR[k].id, "%s", id); GR[k].at = app_now(); }

double guard_reveal_at(const char *id) {
  if (!id) return 0;
  for (int i = 0; i < GRn; i++) if (!strcmp(GR[i].id, id)) return GR[i].at;
  return 0; }

/* one title's "shown clear" let go (it came back into the guard): its card keeps the picture back again */
static void gr_forget(const char *id) {
  if (!id || !*id) return;
  char me[16], other[16]; int has = guard_tt(id, me, sizeof me);
  for (int i = 0; i < GRn; i++) if (GR[i].id[0] && (!strcmp(GR[i].id, id) || (has && guard_tt(GR[i].id, other, sizeof other) && !strcmp(me, other)))) { GR[i].id[0] = 0; GR[i].at = 0; } }

/* OK on a guarded card: the key stops there and the card is shown clear, as a hidden episode's still is on its page.
   What guarded it is logged, for this is where the person says they want the title after all */
int guard_ask_open(const Item *it, const ParGuide *pg) {
  if (!it || !it->id[0]) return 0;
  GuardConf g; guard_conf(&g); if (!g.mode) return 0;
  if (guard_reveal_at(it->id)) return 0;
  int w = GUARD_W_NONE; if (!guard_check(it, pg, &g, &w)) return 0;
  guard_reveal(it->id);
  fprintf(stderr, "[guard] %s — %s — shown clear: it opens as any other\n", it->id, w == GUARD_W_NONE ? "the rules" : guard_why_name(w));
  return 1; }
