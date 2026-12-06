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
/* the age a title the Parents Guide says nothing about is kept back at, when the person asked for the age rule (Settings'
   "Titles the guide says nothing about", GuardConf.certfloor): 15 gentle, 13 balanced, 12 strict. Named where the age
   legend can quote the same number it weighs with (core/agelabels.h), and weighed by tests/labels */
int guard_cert_floor(int level) { return level == 0 ? 15 : level == 2 ? 12 : 13; }
int guard_def_cats(int level) { (void)level; return (1 << PG_CATS) - 1; }   /* every category, at every level: the strictness does the moderating */
int guard_def_themes(int level) {                                      /* which packs look by themselves; the person may switch any of them on or off */
  int core = (1 << GT_ROMANCE) | (1 << GT_VIOLENCE) | (1 << GT_DRUGS) | (1 << GT_HORROR);
  if (level == 0) return core;                                         /* a gentle look keeps the grief and weapons packs off: their words turn up in plain dramas */
  if (level == 1) return core | (1 << GT_GRIEF) | (1 << GT_WEAPONS);   /* ...and the holiday pack is off until the strict look, or until someone asks for it: counting the 107 labelled titles, the Christmas and Halloween words were the whole of what a balanced look got wrong in its own words (3 of 3), while the other packs got nothing wrong */
  return (1 << GUARD_THEMES) - 1;
}
int guard_def_text(int level) { (void)level; return 1; } /* the words are read at every level: the cut does the moderating, and the packs a gentle look leaves out (guard_def_themes) keep the ordinary dramas clear */

/* ---- the packs' words, and the phrases they make together ---- */
#define GTW 96                                                          /* words a pack holds (the asset fits with room) */
#define GTP 12                                                          /* phrases a pack holds */
static struct { char w[28]; int wt; } PW[GUARD_THEMES][GTW];
static int PN[GUARD_THEMES];
/* a phrase is two words near each other: ["torture","child",2,2] — the two words, how many words may sit between them,
   and the level that pair says on its own (1 mild, 2 moderate, 3 severe). It says what neither word says alone:
   "graphic" and "violence" are nothing much apart, and together they are a severe picture. A flat table in the asset,
   matched as whole words without case: no stemming, no grammar, nothing that has to work out what a sentence means.
   The words are matched as written, so the asset lists the forms it wants to find ("self harm" and "self harmed") */
static struct { char a[20], b[20]; unsigned char gap, d; } PP[GUARD_THEMES][GTP];
static int PPN[GUARD_THEMES];
int guard_theme_words(int i) { return i >= 0 && i < GUARD_THEMES ? PN[i] : 0; }
int guard_theme_phrases(int i) { return i >= 0 && i < GUARD_THEMES ? PPN[i] : 0; }

/* the words that deny what follows them: "no violence", "not bloody", "free of gore". Crude on purpose — it only has
   to stop the packs guarding a title over a word the sentence takes back */
static const char *const NEG[] = { "no", "not", "none", "never", "nor", "without", "devoid", "lacks", "lacking", "free" };
#define NEGN ((int)(sizeof NEG / sizeof NEG[0]))
#define NEGFAR 3                                                        /* the denial stands this many words before the word */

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
  "halloween:1 christmas:1 xmas:1 santa:1 sleigh:1 reindeer:1 rudolf:1 elf:1 elves:1 yule:1 solstice:1 "
  "pagan:2 wicca:2 coven:2 samhain:2 druid:1 nativity:1 advent:1 carol:1",
};
/* the phrases built in, in the same shape as the asset's pairs: "word word how-far-apart the-level", one pair apart on ';' */
static const char *const BUILTIN_P[GUARD_THEMES] = {
  "child sex 2 3; graphic nudity 1 3",
  "graphic violence 1 3; sexual assault 1 3; child kill 2 3; domestic abuse 1 3",
  "heroin addict 1 3; spiked drink 1 3; underage drinking 1 2",
  "demonic possession 1 3; jump scares 1 2; child haunted 2 2",
  "school shooting 1 3; mass shooting 1 3; active shooter 1 3; suicide bomb 1 3",
  "self harm 1 3; graphic suicide 1 3; suicide note 1 2",
  "black mass 1 3; satanic ritual 1 3; ghost hunting 1 2",
};
static void add_word(int t, const char *w, int wt) {
  if (wt < 1) wt = 1;
  if (wt > 2) wt = 2;
  for (int i = 0; i < PN[t]; i++) if (!strcmp(PW[t][i].w, w)) { if (PW[t][i].wt < wt) PW[t][i].wt = wt; return; } /* a word twice: the stronger weight */
  if (PN[t] >= GTW || !*w || strlen(w) >= sizeof PW[0][0].w) return;
  size_t i = 0; for (; w[i]; i++) PW[t][PN[t]].w[i] = (char)tolower((unsigned char)w[i]); PW[t][PN[t]].w[i] = 0;
  PW[t][PN[t]].wt = wt; PN[t]++;
}
static void add_phrase(int t, const char *a, const char *b, int gap, int d) {
  if (!a || !b || !*a || !*b || PPN[t] >= GTP) return;
  if (strlen(a) >= sizeof PP[0][0].a || strlen(b) >= sizeof PP[0][0].b) return;
  if (gap < 0) gap = 0;
  if (gap > 8) gap = 8;
  if (d < 1) d = 1;
  if (d > 3) d = 3;
  char la[20], lb[20];
  size_t i = 0; for (; a[i]; i++) la[i] = (char)tolower((unsigned char)a[i]); la[i] = 0;
  i = 0; for (; b[i]; i++) lb[i] = (char)tolower((unsigned char)b[i]); lb[i] = 0;
  for (int k = 0; k < PPN[t]; k++) if (!strcmp(PP[t][k].a, la) && !strcmp(PP[t][k].b, lb)) { if (PP[t][k].d < d) PP[t][k].d = (unsigned char)d; return; } /* the pair twice: the stronger reading */
  snprintf(PP[t][PPN[t]].a, sizeof PP[0][0].a, "%s", la);
  snprintf(PP[t][PPN[t]].b, sizeof PP[0][0].b, "%s", lb);
  PP[t][PPN[t]].gap = (unsigned char)gap; PP[t][PPN[t]].d = (unsigned char)d; PPN[t]++;
}
static void load_builtin(void) {
  for (int t = 0; t < GUARD_THEMES; t++) { PN[t] = 0; PPN[t] = 0;
    const char *s = BUILTIN[t];
    while (*s) { const char *e = s; while (*e && *e != ' ') e++;
      char b[32]; size_t n = (size_t)(e - s); if (n < sizeof b) { memcpy(b, s, n); b[n] = 0;
        char *c = strchr(b, ':'); int wt = 1; if (c) { *c = 0; wt = atoi(c + 1); }
        if (*b) add_word(t, b, wt); }
      s = *e ? e + 1 : e; }
    s = BUILTIN_P[t];                                                              /* the pack's phrases, in the same shape as the asset's */
    while (*s) { const char *e = s; while (*e && *e != ';') e++;
      char b[64]; size_t n = (size_t)(e - s); if (n < sizeof b) { memcpy(b, s, n); b[n] = 0;
        char wa[32], wb[32]; int gap = 0, d = 1;
        if (sscanf(b, "%31s %31s %d %d", wa, wb, &gap, &d) >= 2) add_phrase(t, wa, wb, gap, d); }
      s = *e ? e + 1 : e; } }
}

/* guard_themes.json: { "themes": [ { "id": "romance", "words": [ ["sex",2], ["romance",1] ],
   "pairs": [ ["child","sex",2,3] ] } ] }; read once and for all (the boards only weigh cards afterwards) */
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
    PN[t] = 0; PPN[t] = 0;
    const cJSON *ws = cJSON_GetObjectItemCaseSensitive(th, "words"), *w = NULL;
    cJSON_ArrayForEach(w, ws)
      if (cJSON_IsString(w)) add_word(t, w->valuestring, 1);
      else if (cJSON_IsArray(w)) { const cJSON *a0 = cJSON_GetArrayItem(w, 0), *a1 = cJSON_GetArrayItem(w, 1);
        if (cJSON_IsString(a0)) add_word(t, a0->valuestring, cJSON_IsNumber(a1) ? (int)a1->valuedouble : 1); }
    const cJSON *ps = cJSON_GetObjectItemCaseSensitive(th, "pairs"), *p = NULL;
    cJSON_ArrayForEach(p, ps) if (cJSON_IsArray(p)) {
      const cJSON *p0 = cJSON_GetArrayItem(p, 0), *p1 = cJSON_GetArrayItem(p, 1);
      const cJSON *p2 = cJSON_GetArrayItem(p, 2), *p3 = cJSON_GetArrayItem(p, 3);
      if (cJSON_IsString(p0) && cJSON_IsString(p1))
        add_phrase(t, p0->valuestring, p1->valuestring, cJSON_IsNumber(p2) ? (int)p2->valuedouble : 0, cJSON_IsNumber(p3) ? (int)p3->valuedouble : 1); }
    if (PN[t]) seen++;
  }
  cJSON_Delete(root);
  return seen == GUARD_THEMES;
}
void guard_init(const char *assetDir) {
  load_builtin();
  if (assetDir && !load_file(assetDir)) fprintf(stderr, "[guard] guard_themes.json not read, the built-in words stand\n");
}

/* ---- the words a card carries, as the packs read them: whole words, no case ("sex" is not in "sexist"; an apostrophe
   or a dash ends a word, so "killer's" and "self-harm" read as their parts; foreign letters are kept as parts of theirs,
   so no English word cuts inside one). Where a word stands is part of what it says: a title that calls itself "Killer"
   is a claim about itself, a blurb that mentions killing once is a thing blurbs do about every film ---- */
#define TMAX 160                                                        /* the words read at one go: a card's title and summary together (the longest in the corpus is 58 words), or one category of the guide's sentences (690 bytes, 120 words, the most any one category holds). Past this the rest of the text is not read */
#define TLEN 28
#define PROX 4                                                          /* two of a pack's words this close are one thought, not two hints */
#define NEGFAR 3                                                        /* a denial this many words before a word denies it */
static char TW[TMAX][TLEN];
static unsigned char TAT[TMAX];                                         /* 0: the title, 1: the summary (and anything the guard did not write about itself) */
static int TN;
static void tok_run(const unsigned char *p, int at) {
  while (*p && TN < TMAX) {
    if (*p < 0x80 && !isalnum(*p)) { p++; continue; }
    int n = 0;
    while (*p && (*p >= 0x80 || isalnum(*p))) { if (n < TLEN - 1) TW[TN][n++] = (char)tolower(*p); p++; }
    TW[TN][n] = 0; TAT[TN] = (unsigned char)at; TN++; } }
static void tokenize(const Item *it) {
  TN = 0; if (!it) return;
  tok_run((const unsigned char *)it->name, 0); tok_run((const unsigned char *)it->description, 1); }
/* one category of the guide's sentences, read on its own: none of them is the title calling itself something, so every
   word in them is read as a word in a summary is — a hint until something agrees with it */
static void tok_text(const char *s) { TN = 0; tok_run((const unsigned char *)(s ? s : ""), 1); }
static int word_of(int t, int i) {                                      /* which word of the pack, -1 for none */
  for (int q = 0; q < PN[t]; q++) if (!strcmp(TW[i], PW[t][q].w)) return q;
  return -1;
}
static int denied(int i) {                                              /* the sentence takes the word back: "no violence" */
  for (int j = i - 1, k = 0; j >= 0 && k < NEGFAR && TAT[j] == TAT[i]; j--, k++)
    for (int q = 0; q < NEGN; q++) if (!strcmp(TW[j], NEG[q])) return 1;
  return 0;
}
static int near_words(const char *a, const char *b, int gap) {          /* a in one text, b within gap words of it in the same one;
                                                                           a sentence that takes either word back takes the pair back too */
  for (int i = 0; i < TN; i++) {
    if (strcmp(TW[i], a) || denied(i)) continue;
    for (int j = i + 1; j <= i + gap + 1 && j < TN; j++)
      if (TAT[j] == TAT[i] && !strcmp(TW[j], b) && !denied(j)) return 1;
  }
  return 0;
}
static int phrase_level(int t) {                                        /* the pack's phrases: the strongest pair it found */
  int best = 0;
  for (int k = 0; k < PPN[t]; k++)
    if ((near_words(PP[t][k].a, PP[t][k].b, PP[t][k].gap) || near_words(PP[t][k].b, PP[t][k].a, PP[t][k].gap)) && PP[t][k].d > best)
      best = PP[t][k].d;
  return best;
}
typedef struct { int sev, conf; } Ws;                                   /* what one pack says about its category: the level, and how sure of it the card alone can be */
/* The strongest word sets the height, and where it stands is part of what it says: a title that calls itself "Killer"
   claims it about itself, a blurb that mentions killing once is a thing blurbs do about every film and says little on
   its own. Two of the pack's words in one thought agree with each other, and then the words are weighed at their own
   weight and one more for the agreement; a phrase from the asset says what it says. And how sure the card alone may be
   of it: 2 when the title says it, or when the words agree (near each other, or in a phrase), 1 — thin — when a single
   word dropped in a blurb is all there is, which is not evidence about a picture. */
static void pack_scan(int t, Ws *o) {
  int wt = 0, best = 0, named = 0, near = 0, prev = -1, prevk = -1, seen[8], ns = 0;
  for (int i = 0; i < TN; i++) {
    int k = word_of(t, i);
    if (k < 0 || denied(i)) continue;
    int w = PW[t][k].wt;
    if (w > best) best = w;
    if (!TAT[i] && w > wt) wt = w;
    if (!TAT[i]) named = 1;
    int dupe = 0;
    for (int q = 0; q < ns; q++) if (seen[q] == k) { dupe = 1; break; }  /* the same word again is one signal, not two */
    if (!dupe && ns < (int)(sizeof seen / sizeof seen[0])) seen[ns++] = k;
    if (prev >= 0 && k != prevk && TAT[i] == TAT[prev] && i - prev <= PROX) near = 1;
    prev = i; prevk = k;
  }
  int pair = phrase_level(t);
  int base = wt ? wt : (best ? 1 : 0);                                  /* the blurb alone: a hint, until something agrees */
  int s = (near || pair) ? (wt ? wt : best) + 1 : base;
  if (pair > s) s = pair;
  if (s > 3) s = 3;
  o->sev = s;
  o->conf = (!s) ? 0 : (named || pair || near || ns >= 2) ? 2 : 1;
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
  if (w == GUARD_W_CERT) return "Its age rating";                      /* (said by nothing yet: what a certification will name on the card's tag) */
  if (w == GUARD_W_USER) return "Too scary for us";                    /* their own hand named this one: the card says so in their words, and never makes it look like the engine's judgement */
  if (w >= GUARD_W_GTEXT(0) && w < GUARD_W_GTEXT(PG_CATS)) return CAT_EN[w - GUARD_W_GTEXT(0)]; /* the guide's sentences about this category: they say the category, because that is the heading they were written under */
  return "";
}

/* ---- what a category stands on: the level its sources support, and how sure of it the guard may be. Sources are
   never summed: the strongest says the most, and the weak ones only ever corroborate. A thin source — one word dropped
   in a blurb, or a whole genre the person keeps away from — never keeps a card back on its own, which is what stopped a
   Christmas film being guarded for the word "Christmas" and a documentary for being filed under Crime. ---- */
enum { EV_THIN = 1, EV_SOUND = 2, EV_SETTLED = 3 };
typedef struct {
  unsigned char hi, snd, conf, n, snd_n;        /* the strongest level named; the strongest named on sound evidence; how sure the category is; how many sources spoke, and how many of them sound */
  signed char hisrc, sndsrc;                    /* and which of them named each (a GUARD_W_*, -1 for none) */
} Ev;
/* `carry` is the level a source is allowed to reach on its own; `conf` says how sure it is, which is what decides whether
   it carries anything at all or only agrees with something else. A source that names a level *below* what its own
   confidence would allow (a certification saying a title is for children, so the crowd's "mild" talk is about a cartoon)
   is kept to corroborating: it cannot carry a category, and it cannot lift another thin source past moderate. */
static void ev_add_as(Ev *e, int sev, int conf, int carry, int src) {
  if (sev <= 0) return;
  if (e->n < 63) e->n++;
  if (conf >= EV_SOUND && e->snd_n < 63) e->snd_n++;
  if (conf > e->conf) e->conf = (unsigned char)conf;                    /* the surest source to speak, whatever its level */
  if (sev > e->hi) { e->hi = (unsigned char)sev; e->hisrc = (signed char)src; }
  int s = sev > carry ? carry : sev;                                    /* what it may say on its own */
  if (s <= 0) return;
  if (conf >= EV_SOUND && s > e->snd) { e->snd = (unsigned char)s; e->sndsrc = (unsigned char)src; }
}
static void ev_add(Ev *e, int sev, int conf, int src) { ev_add_as(e, sev, conf, 3, src); }
static int ev_score(const Ev *e) {
  int s = e->snd;
  if (e->hi > s && e->hi <= 2 && e->n >= 2 && e->snd_n >= 1) s = e->hi; /* thin evidence agrees with something that stands: up to moderate, never past it — and on its own, with nothing sound beside it, it says nothing at all */
  return s;
}
static int ev_src(const Ev *e, int carried) {
  if (carried > e->snd) return e->hisrc;                                /* what carried it was the thin source agreeing */
  return e->sndsrc; }
static int guard_tt(const char *id, char *out, size_t cap);             /* the IMDb id inside a card's id (with the verdict cache, below) */

/* src[PG_CATS] (which guard_check asks for): what gave each category its score, as a GUARD_W_* — the source that
   carried it, so the card's tag says what it really was (a pack that got it there says its own name) */
static int guard_scores_w(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS], int src[PG_CATS], int sn[PG_CATS]) {
  Ev e[PG_CATS];
  int plv[PG_CATS];                                                     /* the guide's own level per category: what its sentences may agree with, and nothing more */
  for (int i = 0; i < PG_CATS; i++) { memset(&e[i], 0, sizeof e[i]); e[i].hisrc = e[i].sndsrc = GUARD_W_NONE; out[i] = 0; plv[i] = 0; if (src) src[i] = GUARD_W_NONE; if (sn) sn[i] = 0; }
  if (!cf || !cf->mode) return 0;
  if (pg) for (int k = 0; k < pg->n; k++) {
    if (pg->cat[k] < 0 || pg->cat[k] >= PG_CATS) continue;
    plv[pg->cat[k]] = pg->lvl[k];
    if (!(cf->cats & (1 << pg->cat[k]))) continue;
    /* mild 1, moderate 2, severe 3, as the guide gives them, and how sure its own voters were about it: settled when the
       level stands on 25 votes or more and twice its strongest rival (core/parental.h). A report is never weighed below
       sound however few votes it stands on, and that is a choice, not an oversight: over the 107 labelled titles the
       counting run says how many cards a gentle look would let stand if a thin count pulled its report down to thin
       evidence (pg_thin_out there) — a title whose only other source is one word in a blurb would then guard at nothing at all.
       What a thin count is worth is cut together with the level rule, not apart from it. */
    /* The country's own certification (GuardConf.certAge) then has its say: IMDb's boards wrote that number, and a small
       one says they think this is a children's title — over the corpus a certificate of 7 or under sits under 25 titles
       whose crowd report says mild or moderate and under none that says severe, so at that age the report corroborates
       and never carries; a certificate of 13, in between, says nothing about any category and must not be read as
       reassurance (tests/guard/corpus/README.md has the cross-tab). */
    int carry = 3, conf = parental_conf(pg, pg->cat[k]) >= PG_CONF_SETTLED ? EV_SETTLED : EV_SOUND;
    if (cf->certyoung && cf->certAge > 0 && cf->certAge <= cf->certyoung) carry = 0;
    if (conf > carry + 1) conf = carry + 1;                             /* a contradicted report cannot claim to be sure of itself either: it agrees, that is all */
    ev_add_as(&e[pg->cat[k]], pg->lvl[k], conf, carry, GUARD_W_CAT(pg->cat[k])); }
  if (cf->text) {
    tokenize(it);
    for (int t = 0; t < GUARD_THEMES; t++) {
      if (!(cf->themes & (1 << t)) || !(cf->cats & (1 << TH[t].cat))) continue;
      Ws w; pack_scan(t, &w);
      if (w.sev) ev_add(&e[TH[t].cat], w.sev, w.conf == 1 ? EV_THIN : EV_SOUND, GUARD_W_THEME(t)); }
    /* the guide's own sentences, read under the category they were written for, when the person asks for that too
       (GuardConf.gtext). The votes say how much a category holds; these say what is in it, and they are the only place
       this source describes a picture in words. They agree with a category its own voters already put a level on and
       never open one of their own — a page voted empty in every category keeps its title clear whatever its reviews talk
       about — and they are weighed exactly like the card's own words are: a phrase out of the pack says what it says, one
       word on its own stays a thin hint. Over the 107 labelled titles that is worth nothing and costs something: every
       card it newly keeps back is one the labels want shown (+5 wrongly guarded at a gentle look, +4 at a balanced one,
       nothing at all at a strict one, nothing missed anywhere), and the family titles it drags in are the ones a balanced
       look is trusted to leave alone — IMDb writes these notes from what people report having seen, and a comedy's notes
       are full of the words its characters say. So the sentences are kept, shown and logged, and not weighed: the
       counting run still reads them and prints that pass, so the choice can be argued with numbers and turned back on. */
    if (cf->gtext) {
      char tt[16];
      if (guard_tt(it->id, tt, sizeof tt)) for (int c = 0; c < PG_CATS; c++) {
        if (!plv[c] || !(cf->cats & (1 << c))) continue;
        const char *tx = parental_text(tt, c);
        if (!tx || !*tx) continue;
        tok_text(tx);
        for (int t = 0; t < GUARD_THEMES; t++) {
          if (TH[t].cat != c || !(cf->themes & (1 << t))) continue;
          Ws w; pack_scan(t, &w);
          if (w.sev) ev_add(&e[c], w.sev, w.conf == 1 ? EV_THIN : EV_SOUND, GUARD_W_GTEXT(c)); } } } }
  if (cf->genres && *cf->genres) for (int g = 0; g < GUARD_GENRES; g++)
    if ((cf->cats & (1 << GG[g].cat)) && has_genre(cf->genres, GG[g].name) && has_genre(it->genres, GG[g].name))
      ev_add(&e[GG[g].cat], 2, EV_THIN, GUARD_W_CAT(GG[g].cat));        /* a genre the person keeps away: it agrees up to moderate, and never guards alone */
  /* their hidden titles speak for the shelves they were hidden under — but for a title they did NOT hide, that is one
     person's worry, not a source of evidence. So it only ever lifts a shelf something else has already spoken about, and
     never opens one: no other title is kept back because they hid this one. Corroboration, one step of the scale and no
     further, and the reason named on the card stays the engine's own — their list is a rule for that title and evidence
     for the rest, never a standalone auto-guard, which is what keeps a short list from running away. (A title they hid
     themselves is answered before it is ever weighed, and is weighed on its own sources.) */
  int ps = guard_hidden(it->id) >= 0 ? 0 : guard_personal_shelves();
  int hi = 0;
  for (int c = 0; c < PG_CATS; c++) {
    out[c] = ev_score(&e[c]);
    if (src) src[c] = out[c] ? ev_src(&e[c], out[c]) : GUARD_W_NONE;
    if (sn) sn[c] = e[c].snd_n;                                         /* how many sources were sure of something here: the strict look asks whether anything agrees */
    if (ps && (ps & (1 << c)) && out[c] > 0 && (cf->cats & (1 << c))) { /* their concern joins a shelf that had already spoken: it says a little more, and is one voice more agreeing */
      if (sn) sn[c]++;
      if (out[c] < 3) out[c]++; }
    if ((cf->cats & (1 << c)) && out[c] > hi) hi = out[c];
  }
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

int guard_scores(const Item *it, const ParGuide *pg, const GuardConf *cf, int out[PG_CATS]) { return guard_scores_w(it, pg, cf, out, NULL, NULL); }

/* ---- the verdict, kept per title (the boards re-draw a row every frame; a card seen before its
   guide comes is weighed again when it does) ---- */
#define GC_N 512
#define GC_WHY 5                                            /* a title's guard rarely rests on more than this many sources */
typedef struct { char id[SB_ID]; int guarded, why, haspg, age; int whys[GC_WHY]; int nwhy; } Gc;   /* age: the certification the verdict was weighed with, so a certificate that arrives later is not hidden behind an old answer. whys: every source that spoke its part, strongest first, so the reasons can be named in full (guard_reasons) without weighing the title a second time */
static Gc GC[GC_N]; static int GCn, GCpos;
static Gc *gc_find(const char *id) { for (int i = 0; i < GCn; i++) if (!strcmp(GC[i].id, id)) return &GC[i]; return NULL; }
static struct { int mode, level, cats, themes, text, gtext, why, gs, strictmild, certyoung, certfloor; char genres[256]; } cur; static int have;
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

/* ---- the titles the person set aside by hand, from their own card's menu. Two kinds, in one list, because it is one
    list of titles they decided about (guardSkip, "imdb:tt..|Name" apart on commas — and for the second kind, with the
    shelf they chose for it on the end: "imdb:tt..|Name|violence"). KEPT OUT carries no shelf: "never guard this title",
    and its picture and words are its own everywhere. HID carries one of the guide's five shelves or "other": the person
    wants that title kept back, always, at full strength, whatever the rules and the strictness say — their rule about
    their own title, not the engine's judgement about everybody's. The name rides along only so Settings can say what is
    there; nothing else reads it, and a title with a comma in its name keeps its place — only the rest of its name is not
    shown there. An entry with no shelf on it is the old kind, so what was set before this is still read. ---- */
#define GS_N 40
typedef struct { char id[SB_ID]; char nm[72]; int sh; } Gs; /* sh: -1 kept out of the guard, 0..PG_CATS-1 hidden under that shelf of the guide's, GUARD_HIDE_OTHER hidden for their own reason */
static Gs GS[GS_N]; static int GSn; static char GSR[900]; static double gsAt; static int gsGen;
static const char *const GSHELF_TOK[PG_CATS + 1] = { "nudity", "violence", "language", "drugs", "fright", "other" }; /* the store's own words for a shelf, never translated: they are a key, not a label */
static int gs_tok_shelf(const char *p, size_t n) { /* the shelf a stored entry names, -1 when it names none (the old kind of entry, and any word that is not one of these) */
  for (int i = 0; i <= PG_CATS; i++) if (n == strlen(GSHELF_TOK[i]) && !strncmp(p, GSHELF_TOK[i], n)) return i;
  return -1; }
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
    const char *e = strchr(p, ','), *end = e ? e : p + strlen(p), *bar = NULL, *bar2 = NULL;
    for (const char *q = p; q < end; q++) if (*q == '|') { if (!bar) bar = q; bar2 = q; } /* (its name ends where the next entry begins; a second bar is the shelf it hides for) */
    size_t idn = (size_t)((bar ? bar : end) - p), nn;
    if (idn && idn < sizeof GS[0].id) { snprintf(GS[GSn].id, sizeof GS[GSn].id, "%.*s", (int)idn, p); GS[GSn].nm[0] = 0; GS[GSn].sh = -1;
      const char *ne = end;                                       /* its name runs to the entry's end, unless a shelf's word stands at the end of it */
      if (bar2 && bar2 != bar) { int sh = gs_tok_shelf(bar2 + 1, (size_t)(end - bar2 - 1));
        if (sh >= 0) { ne = bar2; GS[GSn].sh = sh; } }            /* (a third field that is no shelf's word is part of the name after all: an old entry, read exactly as it was) */
      if (bar) { nn = (size_t)(ne - (bar + 1)); if (nn >= sizeof GS[0].nm) nn = sizeof GS[0].nm - 1;
        memcpy(GS[GSn].nm, bar + 1, nn); GS[GSn].nm[nn] = 0; }
      GSn++; }
    p = e ? e + 1 : end; } }
static int gs_find(const char *id) { /* its place in the list, -1 when it is not in it (a card and its page: one title) */
  for (int i = 0; i < GSn; i++) if (!strcmp(GS[i].id, id)) return i;
  char tt[16]; if (!guard_tt(id, tt, sizeof tt)) return -1;
  for (int i = 0; i < GSn; i++) { char o[16]; if (guard_tt(GS[i].id, o, sizeof o) && !strcmp(o, tt)) return i; }
  return -1; }
int guard_never(const char *id) {
  if (!id || !*id) return 0;
  gs_sync();
  int i = gs_find(id);
  return i >= 0 && GS[i].sh < 0; }
int guard_hidden(const char *id) {  /* this title hidden by their own hand: the shelf they chose for it, -1 when it is not hidden (or is kept out, which is the other kind of the same list) */
  if (!id || !*id) return 0;
  gs_sync();
  int i = gs_find(id);
  return i >= 0 && GS[i].sh >= 0 ? GS[i].sh : -1; }
int guard_personal_shelves(void) {  /* which shelves their hidden titles speak for, as a bitmask: for other titles this is corroboration and nothing more */
  gs_sync(); int m = 0;
  for (int i = 0; i < GSn; i++) if (GS[i].sh >= 0 && GS[i].sh < PG_CATS) m |= 1 << GS[i].sh;
  return m; }
int guard_skip_save(char *out, size_t cap) { /* what is there, as the store holds it; how many. Its shape, apart on
      commas: "id|Name" for a title kept OUT of the guard, and "id|Name|shelf" for one hidden, their reason on the end */
  out[0] = 0;
  for (int i = 0; i < GSn; i++) { size_t l = strlen(out); char nm[112];
    snprintf(nm, sizeof nm, "%s%s%s%s", GS[i].nm[0] ? "|" : "", GS[i].nm[0] ? GS[i].nm : "",
             GS[i].sh >= 0 ? "|" : "", GS[i].sh >= 0 ? GSHELF_TOK[GS[i].sh > PG_CATS ? PG_CATS : GS[i].sh] : "");
    if (l + strlen(GS[i].id) + strlen(nm) + 2 > cap) break;
    snprintf(out + l, cap - l, "%s%s%s", l ? "," : "", GS[i].id, nm); }
  return GSn; }
int guard_skip_names(char *out, size_t cap) { /* the titles kept OUT by hand, for Settings: how many of that kind, those without room counted too (the hidden ones are the other kind, and the row under it names them) */
  gs_sync(); int n = 0; out[0] = 0;
  for (int i = 0; i < GSn; i++) { if (GS[i].sh >= 0) continue; n++; const char *nm = GS[i].nm[0] ? GS[i].nm : GS[i].id; size_t l = strlen(out);
    if (l + strlen(nm) + 3 > cap) continue;
    snprintf(out + l, cap - l, "%s%s", l ? ", " : "", nm); }
  return n; }
int guard_setaside_count(void) { /* everything the person set aside by hand over a single title, either kind: what "Start again" lets go */
  gs_sync(); return GSn; }
int guard_hide_names(char *out, size_t cap) { /* the titles hidden by hand, each with the reason it was hidden for: how many, those without room counted too */
  gs_sync(); int n = 0; out[0] = 0;
  for (int i = 0; i < GSn; i++) { if (GS[i].sh < 0) continue; n++;
    const char *nm = GS[i].nm[0] ? GS[i].nm : GS[i].id; char why[48]; snprintf(why, sizeof why, " (%s)", guard_shelf_name(GS[i].sh));
    size_t l = strlen(out);
    if (l + strlen(nm) + strlen(why) + 3 > cap) continue;
    snprintf(out + l, cap - l, "%s%s%s", l ? ", " : "", nm, why); }
  return n; }
const char *guard_shelf_name(int shelf) { /* what the person called it: their own words for their own reason, the guide's words for a shelf of the guide's (T() at the draw). The picker says "Other (too scary for us)"; the card says it shorter, because it is a tag on a picture */
  if (shelf == GUARD_HIDE_OTHER) return "Too scary for us";
  if (shelf < 0 || shelf >= PG_CATS) return "";
  return CAT_EN[shelf]; }
void guard_skip_set(const char *id, const char *name, int on) { /* this title out of the guard, or back in it. One list, two
   kinds: pressing this on a title they had hidden replaces that hide, and hiding a title they had kept out replaces that
   — the last thing they chose about their own title is what stands, and the card's menu says which of the two it is */
  if (!id || !*id) return;
  gs_sync();
  Gs keep[GS_N], add; int n = 0; memset(&add, 0, sizeof add); memset(keep, 0, sizeof keep);
  if (on) { snprintf(add.id, sizeof add.id, "%s", id); if (name) snprintf(add.nm, sizeof add.nm, "%s", name); add.sh = -1; }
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
void guard_hide_set(const char *id, const char *name, int shelf) { /* this title hidden for that shelf, or (shelf -1) back under the engine's rules alone */
  if (!id || !*id) return;
  gs_sync();
  Gs keep[GS_N], add; int n = 0; memset(&add, 0, sizeof add); memset(keep, 0, sizeof keep);
  if (shelf >= 0) { snprintf(add.id, sizeof add.id, "%s", id); if (name) snprintf(add.nm, sizeof add.nm, "%s", name); add.sh = shelf; }
  for (int i = 0; i < GSn && n < GS_N; i++) { char tt[16], o[16];
    int same = !strcmp(GS[i].id, id) || (guard_tt(id, tt, sizeof tt) && guard_tt(GS[i].id, o, sizeof o) && !strcmp(tt, o));
    if (same) { if (shelf >= 0 && add.id[0]) { keep[n++] = add; add.id[0] = 0; } continue; } /* the one it was: its place in the list, its new reason */
    keep[n++] = GS[i]; }
  if (shelf >= 0 && add.id[0] && n < GS_N) keep[n++] = add;
  GSn = 0; for (int i = 0; i < n; i++) GS[GSn++] = keep[i];
  gsAt = 0; char s[900]; guard_skip_save(s, sizeof s); store_set("guardSkip", s); gsGen++;
  snprintf(GSR, sizeof GSR, "%s", s);
  if (shelf < 0) gr_forget(id); /* back under the rules: what it was shown clear once does not keep it clear now */
  memset(GC, 0, sizeof GC); GCn = GCpos = 0; } /* every verdict is made again: this one title's rule came or went, and the shelves their other titles are weighed with moved */

/* ---- the titles kept CLEAR because this person has WATCHED them (their ask, 2026-12-06: "Only if it's watched then it
   should stay unhidden"). A guard that keeps back the picture of a title they have already sat through is not protecting
   them from anything — it is hiding their own viewing, and it makes a title they chose look like one they should avoid.
   Two ways in: a stream actually starting (core/app.c says so as it hands it to the player), and Continue Watching,
   which already knows what this person has been watching and says so before a card of it is ever drawn.
   Kept in the store, guardClear, in the same shape as guardSkip ("imdb:tt..|Name" apart on commas), so it comes back
   with the account; the guard's "Start again" row lets it go. This is NOT the same as a title kept OUT by hand: that
   one is a rule the person wrote about a title, this one is a fact about what they have seen. ---- */
#define GCW_N 64
#define GCW_CAP (GCW_N * (SB_ID + 82))   /* its own worst case, so the compiler can see the list always fits the buffer it is written into: an id, its name and their marks, 210 bytes at most an entry */
static Gs GCW[GCW_N]; static int GCWn; static char GCWR[GCW_CAP]; static double gcwAt;
static void gcw_sync(void) { /* the store's list, read again at most twice a second (the drawer asks every frame) */
  if (gcwAt && app_now() - gcwAt < 0.5) return;
  gcwAt = app_now();
  const char *s = store_get("guardClear", ""); if (!strcmp(s, GCWR)) return;
  snprintf(GCWR, sizeof GCWR, "%s", s); GCWn = 0;
  const char *p = s;
  while (*p && GCWn < GCW_N) {
    while (*p == ' ' || *p == ',') p++;
    if (!*p) break;
    const char *e = strchr(p, ','), *end = e ? e : p + strlen(p), *bar = NULL;
    for (const char *q = p; q < end; q++) if (*q == '|') { bar = q; break; }
    size_t idn = (size_t)((bar ? bar : end) - p);
    if (idn && idn < sizeof GCW[0].id) { snprintf(GCW[GCWn].id, sizeof GCW[GCWn].id, "%.*s", (int)idn, p); GCW[GCWn].nm[0] = 0;
      if (bar) { size_t nn = (size_t)(end - bar - 1); if (nn >= sizeof GCW[0].nm) nn = sizeof GCW[0].nm - 1; memcpy(GCW[GCWn].nm, bar + 1, nn); GCW[GCWn].nm[nn] = 0; }
      GCWn++; }
    p = e ? e + 1 : end; } }
static int gcw_find(const char *id) { /* its place in the list, -1 when it is not in it (a card and its page: one title) */
  for (int i = 0; i < GCWn; i++) if (!strcmp(GCW[i].id, id)) return i;
  char tt[16]; if (!guard_tt(id, tt, sizeof tt)) return -1;
  for (int i = 0; i < GCWn; i++) { char o[16]; if (guard_tt(GCW[i].id, o, sizeof o) && !strcmp(o, tt)) return i; }
  return -1; }
static int gcw_into(char *out, size_t cap) { /* the store's own shape made again: "imdb:tt..|Name" apart on commas. A name
                                may still be empty for a title learned from playback alone; Settings falls back to its id then */
  out[0] = 0;
  for (int i = 0; i < GCWn; i++) { size_t l = strlen(out); char nm[80]; snprintf(nm, sizeof nm, "%s%s", GCW[i].nm[0] ? "|" : "", GCW[i].nm);
    if (l + strlen(GCW[i].id) + strlen(nm) + 2 > cap) break;
    snprintf(out + l, cap - l, "%s%s%s", l ? "," : "", GCW[i].id, nm); }
  return GCWn; }
static void gcw_save(void) { static char out[GCW_CAP]; gcw_into(out, sizeof out); /* (its own buffer, big enough for every title the list can hold: the app is single-threaded, as it is for the kept-out list's copy) */
  snprintf(GCWR, sizeof GCWR, "%s", out); store_set("guardClear", out); } /* (the store's words taken as they were just written, so the next reading of them is not taken as somebody else's change) */
int guard_watched(const char *id) { if (!id || !*id) return 0; gcw_sync(); return gcw_find(id) >= 0; }
int guard_watch(const char *id, const char *nm) {
  if (!id || !*id) return 0;
  gcw_sync();
  int i = gcw_find(id);
  if (i >= 0) { if (nm && *nm && !GCW[i].nm[0]) { snprintf(GCW[i].nm, sizeof GCW[i].nm, "%s", nm); gcw_save(); } return 0; } /* already watched: never said twice */
  if (GCWn >= GCW_N) return 0; /* (a long library: the list holds the first ones met, and the guard's work is the cards on screen) */
  snprintf(GCW[GCWn].id, sizeof GCW[GCWn].id, "%s", id); snprintf(GCW[GCWn].nm, sizeof GCW[GCWn].nm, "%s", nm ? nm : ""); GCWn++;
  gcw_save();
  gr_forget(id);                                  /* its peek is done with: being watched is a better answer than that */
  memset(GC, 0, sizeof GC); GCn = GCpos = 0;      /* and every verdict is made again, this title now standing clear */
  fprintf(stderr, "[guard] %s — clear: watched, so it stands clear wherever it comes\n", id);
  return 1; }
int guard_watched_names(char *out, size_t cap) { /* their names, for Settings: how many, those without room counted too */
  gcw_sync(); out[0] = 0;
  for (int i = 0; i < GCWn; i++) { const char *nm = GCW[i].nm[0] ? GCW[i].nm : GCW[i].id; size_t l = strlen(out);
    if (l + strlen(nm) + 3 > cap) break;
    snprintf(out + l, cap - l, "%s%s", l ? ", " : "", nm); }
  return GCWn; }
void guard_seed_watched(const ItemList *items) { /* Continue Watching's own answer taken as watched: a title they have
                                                    plainly sat into is not one the guard should be keeping back */
  if (!items) return;
  for (int i = 0; i < items->n; i++) { const Item *it = &items->items[i];
    if (!it->id[0]) continue;
    if (it->cw || it->progress > 0.001f) guard_watch(it->id, it->name); } }

int guard_check(const Item *it, const ParGuide *pg, const GuardConf *cf, int *why) {
  if (why) *why = GUARD_W_NONE;
  if (!it || !it->id[0] || !cf || !cf->mode) return 0;
  if (guard_never(it->id)) return 0; /* the person keeps this one out of it: no card of it is ever blurred or taken away */
  /* the person HID this one themselves, from its own card's menu (their ask, 2026-12-06: a "Hide this title" with the
     shelf they choose for it). For that title this is not a weighing at all: it is their rule about their own title,
     always on and at full strength, whatever the strictness is set to and whatever its report says — and watching it,
     or asking to see it at the card, does not undo it. Only they can, the same way they set it. Its reason is named as
     theirs on the card, so a card they hid is never mistaken for one the engine worked out. */
  int hid = guard_hidden(it->id);
  if (hid >= 0) {
    Gc *h = gc_find(it->id);
    if (!h) { h = &GC[GCpos]; GCpos = (GCpos + 1) % GC_N; if (GCn < GC_N) GCn++; snprintf(h->id, sizeof h->id, "%s", it->id); }
    h->guarded = 1; h->why = cf->why ? GUARD_W_USER : GUARD_W_NONE; h->nwhy = cf->why ? 1 : 0; if (h->nwhy) h->whys[0] = GUARD_W_USER;
    h->haspg = pg != NULL; h->age = -2;                  /* (never weighed with a certificate: this verdict is nobody's engineering, so none belongs to it) */
    if (why) *why = h->why;
    return 1; }
  if (guard_watched(it->id)) return 0; /* they have watched it: keeping its picture back would hide their own viewing, not protect them */
  if (!pg) pg = guard_pg_have(it->id); /* the report the app already has for it: the drawer asks with nothing in hand */
  const char *gn = cf->genres ? cf->genres : ""; /* (the blocked genres are compared, never copied: a card weighed many times a frame) */
  if (have && (cur.mode != cf->mode || cur.level != cf->level || cur.cats != cf->cats || cur.gs != gsGen ||
      cur.themes != cf->themes || cur.text != cf->text || cur.gtext != cf->gtext || cur.why != cf->why ||
      cur.strictmild != cf->strictmild || cur.certyoung != cf->certyoung || cur.certfloor != cf->certfloor ||
      strcmp(cur.genres, gn))) { memset(GC, 0, sizeof GC); GCn = GCpos = 0; } /* a setting or a kept-out title moved: every verdict is made again */
  Gc *e = gc_find(it->id);
  /* the age its own country wrote on it, as far as it is known: -1 when the rules say not to consult it at all (so a
     verdict weighed without it stands), otherwise the age in memory, 0 when nothing is known of this title yet. Asked
     from memory only: the boards ask for the cards ahead (core/parental.c's certificates_get), and when one arrives the
     verdict is made again, because this number is part of the verdict's key. */
  int cage = cf->certAge > 0 ? cf->certAge
    : (cf->certfloor || cf->certyoung) ? parental_cert_age(it->id) : -1;
  GuardConf c2 = *cf; if (cage >= 0) c2.certAge = cage;
  if (e && (e->haspg || !pg) && e->age == cage) { if (why) *why = e->why; return e->guarded; } /* its verdict stands: nothing copied, nothing weighed */
  have = 1; cur.mode = cf->mode; cur.level = cf->level; cur.cats = cf->cats; cur.themes = cf->themes;
  cur.text = cf->text; cur.gtext = cf->gtext; cur.why = cf->why; cur.gs = gsGen;
  cur.strictmild = cf->strictmild; cur.certyoung = cf->certyoung; cur.certfloor = cf->certfloor;
  snprintf(cur.genres, sizeof cur.genres, "%s", gn);
  int sc[PG_CATS], src[PG_CATS], sn[PG_CATS], hi = guard_scores_w(it, pg, &c2, sc, src, sn), cut = guard_cut(cur.level), w = GUARD_W_NONE;
  int over = 0, wl[GC_WHY], ws[GC_WHY], wn = 0;      /* every source that got it over the line, and the score it came in at */
  /* the first category over the line names itself; a pack that got it there says its own name. P5 asks one more question
     of a strict look: if what put it over the line is a single mild claim and nothing else was sure of that category, the
     picture stays. "One set of voters called this mild" is the shakiest statement the guide makes, and the strict pass is
     where it shows — measured in tests/guard/corpus.c, printed there as the look is changed. */
  for (int c = 0; c < PG_CATS && hi >= cut; c++)
    if ((cur.cats & (1 << c)) && sc[c] >= cut &&
        (cf->strictmild || sc[c] > 1 || sn[c] >= 2 || src[c] >= PG_CATS)) {
      over = 1;
      if (w == GUARD_W_NONE) w = src[c];                     /* what named the tag before still names it: nothing here moves a verdict */
      int s = src[c], dup = 0;
      for (int i = 0; i < wn; i++) if (wl[i] == s) { dup = 1; break; }   /* one source spoke for two categories: it is named once */
      if (!dup && wn < GC_WHY) { int i = wn++;              /* the reason that said the most leads the list */
        while (i > 0 && ws[i - 1] < sc[c]) { wl[i] = wl[i - 1]; ws[i] = ws[i - 1]; i--; }
        wl[i] = s; ws[i] = sc[c]; } }
      /* the exception that the corpus says belongs here: a word pack that found something explicit in the title's own
         name or blurb keeps carrying at a strict look, because over the 107 labelled titles every card a strict look
         guarded on the card's words alone is one the labels want guarded (9 of them, none wrongly), while every strictness
         mistake the report drives alone (36 of the 37) rests on the crowd calling a category mild. It is the report's mild
         that is the unreliable statement, not the blurb's words. */
  if (!over && c2.certfloor && c2.certAge >= c2.certfloor && (!pg || !pg->n)) { over = 1, w = GUARD_W_CERT;
    if (wn < GC_WHY) { wl[wn] = GUARD_W_CERT; ws[wn] = cut; wn++; } }
      /* nothing is known about this title except the age its own country wrote on it, and the person asked for unknown
         titles to be judged by that: the only source left is the one IMDb's boards wrote, and it says no category — which
         is why it acts on its own only here, where there is nothing to corroborate, and never over a title the report has
         already spoken about (measured: doing that costs 15 cards at a gentle look and 22 at a balanced one, all of them
         titles the labels want shown). */
  if (!e) { e = &GC[GCpos]; GCpos = (GCpos + 1) % GC_N; if (GCn < GC_N) GCn++; snprintf(e->id, sizeof e->id, "%s", it->id); }
  e->guarded = over, e->why = over && cur.why ? w : GUARD_W_NONE, e->haspg = pg != NULL, e->age = cage;
  e->nwhy = over && cur.why ? wn : 0;                       /* the reasons off (guardWhy) means none named anywhere, not one fewer */
  for (int i = 0; i < e->nwhy; i++) e->whys[i] = wl[i];
  if (why) *why = e->why;
  return e->guarded;
}

int guard_reasons(const Item *it, const ParGuide *pg, const GuardConf *cf, int *out, int cap) {
  if (!it || !it->id[0] || !cf || !cf->mode || !out || cap <= 0) return 0;
  if (guard_reveal_at(it->id)) return 0;                    /* the person asked to see this one: its picture is back, so there is nothing left to explain */
  int w = GUARD_W_NONE;
  if (!guard_check(it, pg, cf, &w)) return 0;               /* the verdict, and with it everything that carried it */
  Gc *e = gc_find(it->id); if (!e || !e->nwhy) return 0;
  int n = e->nwhy < cap ? e->nwhy : cap;
  for (int i = 0; i < n; i++) out[i] = e->whys[i];
  return e->nwhy;
}

/* ---- shown clear on request (OK on a guarded card): by id, for the running app. Its blur fades off over 0.55 s, the
   same breath a hidden episode's still takes (ui/spoil.c draws it). Two kinds, and the person's own words say why they
   must differ: "Clicking ok on it unhides it but if I don't watch it and go to the next titles then it should rehide.
   Only if it's watched then it should stay unhidden."
   A PEEK (peek 1) is a look taken at a card: it stands while that card is the one under the focus, and ends when the
   person moves to another title — the picture then goes softly back under the guard over the same 0.55 s it came off.
   A title they have WATCHED (guardClear, below) is a different thing: no peek logic touches it.
   at: when it was shown clear, 0 once a peek ended (so the card reads as guarded again). hd: when a peek ended — the
   draw fades the shade back in from that moment, so a card never snaps back to blurred in one frame. ---- */
#define GR_N 128
static struct { char id[SB_ID]; double at, hd; int pk; } GR[GR_N]; static int GRn, GRpos;
static char GPK[SB_ID];                              /* the title a peek is standing on, empty when none is (one at a time: only one card has the focus) */

static int gr_same(const char *a, const char *b) {   /* one title, however its card is named ("imdb:tt..", "tt..:3:5") */
  if (!strcmp(a, b)) return 1;
  char x[16], y[16]; return guard_tt(a, x, sizeof x) && guard_tt(b, y, sizeof y) && !strcmp(x, y); }

void guard_reveal(const char *id, int peek) {
  if (!id || !*id) return;
  int i; for (i = 0; i < GRn; i++) if (GR[i].id[0] && gr_same(GR[i].id, id)) break;
  if (i >= GRn) { if (GRn < GR_N) { i = GRn++; } else { i = GRpos; GRpos = (GRpos + 1) % GR_N; }
    snprintf(GR[i].id, sizeof GR[i].id, "%s", id); }
  GR[i].at = app_now(); GR[i].hd = 0; GR[i].pk = peek;
  if (peek) snprintf(GPK, sizeof GPK, "%s", id); }

double guard_reveal_at(const char *id) {
  if (!id) return 0;
  for (int i = 0; i < GRn; i++) if (GR[i].id[0] && gr_same(GR[i].id, id)) return GR[i].at;
  return 0; }
double guard_hide_at(const char *id) {
  if (!id) return 0;
  for (int i = 0; i < GRn; i++) if (GR[i].id[0] && gr_same(GR[i].id, id)) return GR[i].hd;
  return 0; }

/* the peek is over: this title's card is put back under the guard. Only a peek ends — a watched title's clear, and a
   clear asked for in any other way, is not this function's to take away. */
int guard_peek_end(const char *id) {
  if (!id || !*id) return 0;
  int ended = 0;
  for (int i = 0; i < GRn; i++) if (GR[i].id[0] && GR[i].pk && gr_same(GR[i].id, id)) {
    GR[i].at = 0; GR[i].hd = app_now(); GR[i].pk = 0; ended = 1; }
  if (GPK[0] && gr_same(GPK, id)) GPK[0] = 0;
  if (ended) fprintf(stderr, "[guard] %s — peeked from its card, then moved on: re-hidden\n", id);
  return ended; }

/* the card the focus is on now (NULL when nothing of the sort has it): the guard's peek belongs to one title, so a
   focus that has moved on ends it. Called from the boards each frame, cheap: a focus that has not moved does nothing.
   The peeked title's own page is not a new focus (the boards stop drawing while it is open), so the look a person took
   holds while they are in it — which is what they asked for: it re-hides when they go to the next titles. */
void guard_peek_here(const char *id) {
  if (!GPK[0]) return;
  if (id && gr_same(GPK, id)) return;
  char was[SB_ID]; snprintf(was, sizeof was, "%s", GPK); /* (its own copy: ending the peek is what clears the remembered title, and the log still has to say which one it was) */
  guard_peek_end(was); }

/* one title's "shown clear" let go (it came back into the guard): its card keeps the picture back again */
static void gr_forget(const char *id) {
  if (!id || !*id) return;
  for (int i = 0; i < GRn; i++) if (GR[i].id[0] && gr_same(GR[i].id, id)) { GR[i].id[0] = 0; GR[i].at = GR[i].hd = 0; GR[i].pk = 0; }
  if (GPK[0] && gr_same(GPK, id)) GPK[0] = 0; }

/* OK on a guarded card: the key stops there and the card is shown clear, as a hidden episode's still is on its page.
   What guarded it is logged, for this is where the person says they want the title after all — and it is logged as a
   peek, because that is what it is: the next OK opens it, but moving off the card puts its picture back under the guard
   (guard_peek_here, above), while watching it keeps it clear by its own right (guardClear, below) */
int guard_ask_open(const Item *it, const ParGuide *pg) {
  if (!it || !it->id[0]) return 0;
  GuardConf g; guard_conf(&g); if (!g.mode) return 0;
  if (guard_hidden(it->id) < 0 && guard_watched(it->id)) return 0; /* they have watched it: there is nothing to show them first. A title they hid themselves is the exception: their hiding stands, and the card is shown clear before it opens */
  if (guard_reveal_at(it->id)) return 0;
  int w = GUARD_W_NONE; if (!guard_check(it, pg, &g, &w)) return 0;
  guard_reveal(it->id, 1);
  fprintf(stderr, "[guard] %s — %s — peeked: it opens as any other while you are on it\n", it->id, w == GUARD_W_NONE ? "the rules" : guard_why_name(w));
  return 1; }

/* ---- start again: the person's own lists, empty again ----
   A guard that has been running for a while collects a person's answers: every card they pressed through to see clearly,
   every title they have watched and so keep clear of their own right, and every title they kept out of it from that
   title's own menu. Those lists are theirs, not the guard's, and they are the only thing this clears — the strictness,
   the categories, the word packs, the genres and the age rule are written by their hand somewhere else and are not
   touched here. Afterwards the guard says what it said the day it was switched on: every title's picture is kept back
   again by the rules alone, and every verdict is weighed again with nothing set aside. Shown-clear lives in this run of
   the app (a card pressed through is a thing you did on this sofa); watched and kept-out are kept in the store and come
   back with the account, which is exactly why the row is worth having. */
static int gr_count(void) { int n = 0; for (int i = 0; i < GRn; i++) if (GR[i].id[0]) n++; return n; }

void guard_reset_counts(int *shownClear, int *watched, int *keptOut) { /* what the row is about to clear, so it can say so first */
  gs_sync(); gcw_sync();
  if (shownClear) *shownClear = gr_count();
  if (watched) *watched = GCWn;
  if (keptOut) *keptOut = GSn; }

int guard_start_again(void) {
  gs_sync(); gcw_sync();
  int shown = gr_count(), watched = GCWn, kept = GSn;
  memset(GR, 0, sizeof GR); GRn = GRpos = 0;                          /* every card pressed through, pressed through no longer */
  GSn = 0; gsAt = 0; GSR[0] = 0; store_set("guardSkip", ""); gsGen++; /* every title kept out by hand is back inside the guard */
  GCWn = 0; gcwAt = 0; GCWR[0] = 0; store_set("guardClear", "");      /* and every title watched clear of its history is back under it */
  memset(GC, 0, sizeof GC); GCn = GCpos = 0;                          /* and every verdict is made again, with nothing set aside */
  fprintf(stderr, "[guard] start again: %d shown clear, %d watched and %d set aside let go; its rules are untouched\n", shown, watched, kept);
  return shown + watched + kept; }
