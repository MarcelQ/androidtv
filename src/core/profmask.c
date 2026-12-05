#include "core/profmask.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* the list: patterns of letters and the few wildcards the header describes */
#define PM_MAXP 256
struct PmTable { char p[PM_MAXP][32]; int n; };

PmTable *profmask_load_text(const char *text) {
  PmTable *t = calloc(1, sizeof *t); if (!t) return NULL;
  char b[64];
  for (const char *s = text; s;) {
    const char *e = strchr(s, '\n'); size_t n = e ? (size_t)(e - s) : strlen(s); if (n >= sizeof b) n = sizeof b - 1;
    memcpy(b, s, n); b[n] = 0; s = e ? e + 1 : NULL;
    char *p = b; while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    size_t l = strlen(p); while (l && (p[l - 1] == ' ' || p[l - 1] == '\t' || p[l - 1] == '\r')) p[--l] = 0;
    if (!l || p[0] == '#') continue;
    int bad = 0; for (size_t i = 0; i < l; i++) { if ((unsigned char)p[i] >= 0x80) { bad = 1; break; } p[i] = (char)tolower((unsigned char)p[i]); } /* (lists are ASCII for now: their letters, '*' '#' '^' '~') */
    if (bad || l >= 32) continue;
    if (t->n < PM_MAXP) { memcpy(t->p[t->n], p, l); t->p[t->n][l] = 0; t->n++; }
  }
  return t;
}

void profmask_free(PmTable *t) { free(t); }
int profmask_count(PmTable *t) { return t ? t->n : 0; }

/* the built-in English list, the one assets/profanity_en.txt is kept beside; soft words (damn,
   hell, bloody) stay out on purpose: a parent who wants those adds them to the file */
static const char *const EN_BUILTIN =
  "fuck\nfucks\nfucked\nfucker\nfuckers\nfuckin\nfucking\nfuckhead\nfuckheads\nfuckwit\nfuckwits\n"
  "motherfuck\nmotherfucker\nmotherfuckers\nmotherfucking\nclusterfuck\nf#ck\nf#k\nf#\n"
  "shit\nshits\nshite\nshitty\nshithead\nshitheads\ns#it\nsh#t\ndipshit\nbullshit\nbullsh#t\n"
  "bitch\nbitches\nbitched\nbitching\nb#tch\n"
  "cunt\ncunts\nc#nt\n"
  "ass\nasses\nasshole\nassholes\na##hole\na-hole\nasswipe\nasswipes\nbastard\nbastards\n"
  "jackass\njackasses\ndumbass\narse\narses\nbollocks\n"
  "piss\npissed\npissing\nprick\npricks\np#ick\ndick\ndicks\nd#ck\ndickhead\n"
  "twat\ntwats\ntw#t\nwanker\nwankers\nbellend\nbellends\n"
  "cock\ncocks\nc#ck\ncocksucker\ncocksuckers\ndouche\ndouchebag\n"
  "pussy\npussies\np#ssy\ncrap\ncraps\ncrappy\nbugger\n"
  "retard\nretards\nretarded\nfag\nfags\nfaggot\nfaggots\n"
  "nigger\nniggers\nnigga\nniggas\nn#gger\n";

/* one character of a line as matching sees it: folded to one ASCII letter when one stands for it
   (accents, and the number-for-letter swaps the lists use), 0 for a letter of any other script;
   b / len say where it sits in the bytes (redaction replaces those bytes) */
typedef struct { int c; int b; int len; } Ch;
static int is_letter(int c) { return c == 0 || (c >= 'a' && c <= 'z'); }
static int is_censor(int c) { return c == '*' || c == '&' || c == '%' || c == '!' || c == '?' || c == '_' || c == '-' || c == '(' || c == ')' || c == '[' || c == ']' || c == '|' || c == '+'; }
/* a codepoint folded to one ASCII char (0 for a letter that stands as it is;
   -2 for a combining accent, which joins the letter before it) */
static int fold_cp(unsigned cp) {
  if (cp < 0x80) {
    switch (cp) { case '0': return 'o'; case '1': return 'i'; case '3': return 'e'; case '5': return 's';
                  case '7': return 't'; case '@': return 'a'; case '$': return 's'; default: return tolower((int)cp); }
  }
  if (cp >= 0x300 && cp <= 0x36f) return -2;                /* a combining accent: part of the letter before it */
  switch (cp) {
    case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5:
    case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5:
    case 0x100: case 0x101: case 0x102: case 0x103: case 0x104: case 0x105: return 'a';
    case 0xc7: case 0xe7:
    case 0x106: case 0x107: case 0x108: case 0x109: case 0x10a: case 0x10b: case 0x10c: case 0x10d: return 'c';
    case 0x10e: case 0x10f: case 0x110: case 0x111: return 'd';
    case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xe8: case 0xe9: case 0xea: case 0xeb:
    case 0x112: case 0x113: case 0x114: case 0x115: case 0x116: case 0x117: case 0x118: case 0x119: case 0x11a: case 0x11b: return 'e';
    case 0x11c: case 0x11d: case 0x11e: case 0x11f: case 0x120: case 0x121: case 0x122: case 0x123: return 'g';
    case 0x124: case 0x125: case 0x126: case 0x127: return 'h';
    case 0xcc: case 0xcd: case 0xce: case 0xcf: case 0xec: case 0xed: case 0xee: case 0xef:
    case 0x128: case 0x129: case 0x12a: case 0x12b: case 0x12c: case 0x12d: case 0x12e: case 0x12f: case 0x130: case 0x131: return 'i';
    case 0x134: case 0x135: return 'j';
    case 0x136: case 0x137: case 0x138: return 'k';
    case 0x139: case 0x13a: case 0x13b: case 0x13c: case 0x13d: case 0x13e: case 0x13f: case 0x140: case 0x141: case 0x142: return 'l';
    case 0xd1: case 0xf1:
    case 0x143: case 0x144: case 0x145: case 0x146: case 0x147: case 0x148: case 0x149: case 0x14a: case 0x14b: return 'n';
    case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6:
    case 0xd8: case 0xf8:
    case 0x14c: case 0x14d: case 0x14e: case 0x14f: case 0x150: case 0x151: return 'o';
    case 0x154: case 0x155: case 0x156: case 0x157: case 0x158: case 0x159: return 'r';
    case 0x15a: case 0x15b: case 0x15c: case 0x15d: case 0x15e: case 0x15f: case 0x160: case 0x161:
    case 0x17f: return 's';
    case 0x162: case 0x163: case 0x164: case 0x165: case 0x166: case 0x167: return 't';
    case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xf9: case 0xfa: case 0xfb: case 0xfc:
    case 0x168: case 0x169: case 0x16a: case 0x16b: case 0x16c: case 0x16d: case 0x16e: case 0x16f: case 0x170: case 0x171:
    case 0x172: case 0x173: return 'u';
    case 0x174: case 0x175: return 'w';
    case 0xdd: case 0xfd: case 0xff: case 0x176: case 0x177: case 0x178: return 'y';
    case 0x179: case 0x17a: case 0x17b: case 0x17c: case 0x17d: case 0x17e: return 'z';
    case 0xb7: case 0x2022: return '*';                     /* a middle dot / a bullet: a censor character */
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: return '-'; /* the typographic dashes: the plain one */
    case 0xc6: case 0xe6: case 0xd0: case 0xf0: case 0xde: case 0xfe: case 0xdf:
    case 0x152: case 0x153: case 0x132: case 0x133: return 0; /* ligatures and the like: letters, just not ours */
    default: return 0;
  }
}
static int fold_utf8(const char *s, Ch *out, int max) {
  int n = 0, b = 0; const unsigned char *p = (const unsigned char *)s;
  while (*p) {
    unsigned cp; int len = 1;
    if (*p < 0x80) cp = *p;
    else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) { cp = (unsigned)((*p & 0x1F) << 6 | (p[1] & 0x3F)); len = 2; }
    else if ((*p & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) { cp = (unsigned)((*p & 0x0F) << 12 | (p[1] & 0x3F) << 6 | (p[2] & 0x3F)); len = 3; }
    else if ((*p & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) { cp = (unsigned)((*p & 0x07) << 18 | (p[1] & 0x3F) << 12 | (p[2] & 0x3F) << 6 | (p[3] & 0x3F)); len = 4; }
    else { cp = *p; }                                        /* (broken bytes: one each, taken as letters: never a match across them) */
    int f = fold_cp(cp); p += len;
    if (f == -2) { if (n) out[n - 1].len += len; else b += len; continue; } /* the accent joins its letter's bytes */
    if (n < max) { out[n].c = f; out[n].b = b; out[n].len = len; n++; }
    b += len;
  }
  return n;
}
/* does pat match at character i (word ends, both sides); *e: one past its last character */
static int match_at(const char *pat, const Ch *cx, int nc, int i, int *e) {
  const unsigned char *q = (const unsigned char *)pat; int j = i;
  while (*q) {
    switch (*q) {
      case '~': while (*q == '~') q++; if (j < nc && (cx[j].c == ' ' || cx[j].c == '-' || cx[j].c == '.' || cx[j].c == '_')) j++; continue;
      case '#': { int k = j; while (k < nc && is_censor(cx[k].c)) k++; if (k == j) return 0; j = k; q++; continue; }
      case '^': if (j >= nc || !is_censor(cx[j].c)) return 0; j++; q++; continue;
      case '*': if (j >= nc) return 0; j++; q++; continue;
      default: if (j >= nc || cx[j].c != (int)*q) return 0; j++; q++; continue;
    }
  }
  if (j == i) return 0;
  if (i > 0 && is_letter(cx[i - 1].c)) return 0;
  if (j < nc && is_letter(cx[j].c)) return 0;
  *e = j; return 1;
}
static Ch pmCh[2048];                                        /* the line being looked at: the main thread only (the app draws and scans on it) */
static int pm_scan_line(PmTable *t, const char *line, int redact, int *bs, int *be, int max) {
  if (!t || !t->n || !line || !*line) return 0;
  int nc = fold_utf8(line, pmCh, (int)(sizeof pmCh / sizeof *pmCh)), hits = 0;
  for (int i = 0; i < nc; i++) {
    if (!is_letter(pmCh[i].c) && !is_censor(pmCh[i].c)) continue; /* every pattern starts with a letter */
    for (int p = 0; p < t->n; p++) { int e;
      if (match_at(t->p[p], pmCh, nc, i, &e)) { hits++;
        if (bs && hits <= max) { bs[hits - 1] = pmCh[i].b; be[hits - 1] = pmCh[e - 1].b + pmCh[e - 1].len; }
        if (redact) for (int k = i; k < e; k++) memset((char *)line + pmCh[k].b, '*', (size_t)pmCh[k].len);
        i = e - 1; break; } }
  }
  return hits;
}
int profmask_line(PmTable *t, const char *line) { return pm_scan_line(t, line, 0, NULL, NULL, 0); }
int profmask_redact(PmTable *t, char *line) { return pm_scan_line(t, line, 1, NULL, NULL, 0); }
int profmask_words(PmTable *t, const char *line, int b[], int e[], int max) {
  if (!b || !e || max <= 0) return 0;
  int n = pm_scan_line(t, line, 0, b, e, max); return n > max ? max : n; }

int profmask_add(double w[][2], int n, double s, double e, double capSec, int max, int *full) {
  if (!(e > s) || (full && *full)) return n;
  if (n >= max) { if (full) *full = 1; return n; }
  if (capSec > 0 && e - s > capSec) e = s + capSec;
  int i = 0; while (i < n && w[i][0] < s) i++;
  if (i > 0 && s <= w[i - 1][1]) {                          /* it opens inside the window before: that one swallows it */
    if (e > w[i - 1][1]) {
      w[i - 1][1] = e;
      while (i < n && w[i][0] <= w[i - 1][1]) { if (w[i][1] > w[i - 1][1]) w[i - 1][1] = w[i][1];
        for (int q = i; q + 1 < n; q++) { w[q][0] = w[q + 1][0]; w[q][1] = w[q + 1][1]; } n--; } }
    return n; }
  if (i < n && e >= w[i][0]) {                              /* it touches the window after */
    w[i][0] = s; if (e > w[i][1]) w[i][1] = e;
    if (i > 0 && w[i - 1][1] >= w[i][0]) { if (w[i][1] > w[i - 1][1]) w[i - 1][1] = w[i][1];
      for (int q = i; q + 1 < n; q++) { w[q][0] = w[q + 1][0]; w[q][1] = w[q + 1][1]; } n--; }
    return n; }
  for (int q = n; q > i; q--) { w[q][0] = w[q - 1][0]; w[q][1] = w[q - 1][1]; }
  w[i][0] = s; w[i][1] = e; return n + 1;
}
int profmask_at(const double w[][2], int n, double t) {
  int lo = 0, hi = n - 1, k = -1;
  while (lo <= hi) { int m = (lo + hi) / 2; if (w[m][0] <= t) { k = m; lo = m + 1; } else hi = m - 1; }
  return k >= 0 && t <= w[k][1];
}

/* the list of a language: assets/profanity_<code>.txt beside the rest; English, which every build
   can shield, also has the list built into the code (the asset may be missing from a development
   run). Tables live as long as the app does (the player only borrows a pointer) */
static PmTable *pm_try_file(const char *assetDir, const char *code) {
  char path[1024]; snprintf(path, sizeof path, "%s/profanity_%s.txt", assetDir, code);
  FILE *f = fopen(path, "rb"); if (!f) return NULL;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > 65536) { fclose(f); return NULL; }
  char *b = malloc((size_t)sz + 1); if (!b) { fclose(f); return NULL; }
  size_t got = fread(b, 1, (size_t)sz, f); fclose(f); b[got] = 0;
  PmTable *t = profmask_load_text(b); free(b);
  if (t && !t->n) { profmask_free(t); return NULL; }
  return t;
}
/* the app's language codes (639-2/B/T) and the plain two-letter ones, to the asset name */
static const char *pm_code2(const char *lang) {
  static const struct { const char *from, *to; } M[] = { { "eng", "en" }, { "en", "en" }, { "fre", "fr" }, { "fra", "fr" }, { "fr", "fr" },
    { "spa", "es" }, { "es", "es" }, { "ger", "de" }, { "deu", "de" }, { "de", "de" }, { "por", "pt" }, { "pt", "pt" }, { "ita", "it" }, { "it", "it" },
    { "nld", "nl" }, { "dut", "nl" }, { "nl", "nl" }, { "pol", "pl" }, { "pl", "pl" }, { "rus", "ru" }, { "ru", "ru" }, { "ukr", "uk" }, { "uk", "uk" },
    { "ara", "ar" }, { "ar", "ar" }, { "per", "fa" }, { "fas", "fa" }, { "fa", "fa" }, { "tur", "tr" }, { "tr", "tr" }, { "swe", "sv" }, { "sv", "sv" },
    { "dan", "da" }, { "da", "da" }, { "nor", "no" }, { "nob", "no" }, { "no", "no" }, { "fin", "fi" }, { "fi", "fi" }, { "ell", "el" }, { "el", "el" },
    { "ces", "cs" }, { "cze", "cs" }, { "cs", "cs" }, { "slk", "sk" }, { "slo", "sk" }, { "sk", "sk" }, { "hun", "hu" }, { "hu", "hu" },
    { "ron", "ro" }, { "rum", "ro" }, { "ro", "ro" }, { "bul", "bg" }, { "bg", "bg" }, { "hrv", "hr" }, { "scr", "hr" }, { "hr", "hr" },
    { "srp", "sr" }, { "spe", "sr" }, { "sr", "sr" }, { "cat", "ca" }, { "ca", "ca" }, { "ind", "id" }, { "id", "id" }, { "vie", "vi" }, { "vi", "vi" },
    { "jpn", "ja" }, { "ja", "ja" }, { "kor", "ko" }, { "ko", "ko" }, { "chi", "zh" }, { "zho", "zh" }, { "zh", "zh" }, { "tha", "th" }, { "th", "th" },
    { "ben", "bn" }, { "bn", "bn" }, { "urd", "ur" }, { "ur", "ur" }, { "heb", "he" }, { "he", "he" }, { "hin", "hi" }, { "hi", "hi" }, { "tam", "ta" }, { "ta", "ta" },
    { "est", "et" }, { "et", "et" }, { "lav", "lv" }, { "lav", "lv" }, { "lit", "lt" }, { "lt", "lt" }, { "slv", "sl" }, { "slv", "sl" }, { "sqi", "sq" }, { "alb", "sq" }, { "sq", "sq" } };
  char lo[16]; size_t i = 0; for (; lang && lang[i] && i + 1 < sizeof lo; i++) lo[i] = (char)tolower((unsigned char)lang[i]); lo[i] = 0;
  for (size_t k = 0; k < sizeof M / sizeof *M; k++) if (!strcmp(lo, M[k].from)) return M[k].to;
  if (i == 2) { static char keep[16]; snprintf(keep, sizeof keep, "%s", lo); return keep; } /* (two-letter codes stand as they are: a list named for them counts) */
  return NULL;
}
PmTable *profmask_lang(const char *assetDir, const char *lang) {
  static struct { char code[16]; int tried; PmTable *t; } CT[16];
  static int nCT;
  const char *c2 = pm_code2(lang); if (!c2) return NULL;
  for (int i = 0; i < nCT; i++) if (!strcmp(CT[i].code, c2)) return CT[i].t;
  if (nCT >= (int)(sizeof CT / sizeof *CT)) return NULL;
  PmTable *t = assetDir ? pm_try_file(assetDir, c2) : NULL;
  if (!t && !strcmp(c2, "en")) t = profmask_load_text(EN_BUILTIN);
  snprintf(CT[nCT].code, sizeof CT[nCT].code, "%s", c2); CT[nCT].tried = 1; CT[nCT++].t = t;
  fprintf(stderr, "[profmask] %s: %s\n", c2, t ? "rude-word list loaded" : "no list for this language");
  return t;
}
