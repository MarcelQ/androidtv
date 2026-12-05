/* tests/profmask: the words shield's rude-word finder (src/core/profmask.c).
   What counts, what doesn't (whole words, no case, accents, censor forms), redaction,
   the hush windows, and the list loading. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/profmask.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static PmTable *EN; /* the built-in list (assetDir NULL) */

static int has(const char *line) { return profmask_line(EN, line); }
static const char *red(const char *line) { /* redacted copy, for exact comparisons */
  static char b[512]; snprintf(b, sizeof b, "%s", line); profmask_redact(EN, b); return b;
}

int main(void) {
  EN = profmask_lang(NULL, "eng");
  CHECK(EN && profmask_count(EN) > 20);
  if (!EN) { printf("no built-in english list\n"); return 1; }
  CHECK(profmask_lang(NULL, "eng") == EN);            /* kept: the same table again */
  CHECK(profmask_lang(NULL, "spa") == NULL);          /* a language with no list: none */

  /* --- what counts --- */
  CHECK(has("What the fuck was that?"));
  CHECK(has("He said FUCKING to her"));               /* no case */
  CHECK(has("the f*ck and the f--- and the f**k"));   /* censor forms the subtitle itself hides */
  CHECK(has("sh!t and sh*t and s-h-i-t? no"));        /* '!' and '*' and the censor runs */
  CHECK(has("you motherfucking bastard"));
  CHECK(has("he's a wanker, the bellend"));
  CHECK(has("don't be a dumbass!"));
  CHECK(has("n#gger and n*gger"));                    /* slurs too */
  CHECK(has("sh1t and 4sshole and c0ck"));            /* the number-for-letter swaps */
  CHECK(has("fùck you"));                             /* accents fold (é→e as well) */
  CHECK(has("a–hole"));                               /* an en dash in an a-hole */
  CHECK(has("shite"));

  /* --- what doesn't --- */
  CHECK(!has("classy bass in a classic class"));      /* ass needs the whole word */
  CHECK(!has("an assassin's cocktail"));              /* cocktail, assassin */
  CHECK(!has("Scunthorpe-upon-Trent"));
  CHECK(!has("the old Dickson family ran the precinct of old York")); /* Dickson, precinct: the letters run on */
  CHECK(!has("I need to dispatch this"));             /* ass inside dispatch */
  CHECK(!has("grass hit"));                           /* the censor run may not span a space */
  CHECK(!has("a scumbag's cocker spaniel"));          /* cocker: no (the letters run on) */
  CHECK(!has("F-16 jet"));                            /* a word that merely starts like one */

  /* --- redaction in place --- */
  CHECK(!strcmp(red("you dumbass!"), "you *******!"));
  CHECK(!strcmp(red("What the f*ck was that?"), "What the **** was that?"));
  CHECK(!strcmp(red("classy bass"), "classy bass"));
  CHECK(!strcmp(red("shit, and SHITTY, and a-shite?"), "****, and ******, and a-*****?"));
  CHECK(profmask_redact(EN, "cocktail") == 0);
  { char b[16]; snprintf(b, sizeof b, "%s", "fùck"); CHECK(profmask_redact(EN, b) == 1); CHECK(!strcmp(b, "*****")); } /* the accent's two bytes become two stars */

  /* --- the rude words and their place (the hush sits where the word sits in its line) --- */
  { int b[8], e[8];
    int n = profmask_words(EN, "What the fuck was that?", b, e, 8);
    CHECK(n == 1 && b[0] == 9 && e[0] == 13);                                  /* the f at byte 9, one past its k at 13 */
    n = profmask_words(EN, "shit at the start, and SHITTY at the end", b, e, 8);
    CHECK(n == 2 && b[0] == 0 && e[0] == 4 && b[1] == 23 && e[1] == 29);
    CHECK(profmask_words(EN, "classy bass", b, e, 8) == 0);                    /* not one word of it */
    n = profmask_words(EN, "a fùck", b, e, 8); CHECK(n == 1 && b[0] == 2 && e[0] == 7); /* the two accent bytes sit inside */
    n = profmask_words(EN, "you motherfucking bastard", b, e, 8);
    CHECK(n == 2 && b[1] == 18 && e[1] == 25);
    n = profmask_words(EN, "fuck shit bitch cunt", b, e, 2);
    CHECK(n == 2 && b[0] == 0 && b[1] == 5); }                                 /* over max: the first max kept */

  /* --- the hush windows --- */
  static double w[16][2]; int n = 0, full = 0;
  n = profmask_add(w, n, 10, 12, 4, 16, &full);      /* one word */
  n = profmask_add(w, n, 30, 31, 4, 16, &full);      /* another */
  n = profmask_add(w, n, 11, 13, 4, 16, &full);      /* touching the first: they become one */
  CHECK(n == 2); CHECK(w[0][0] == 10 && w[0][1] == 13); CHECK(w[1][0] == 30 && w[1][1] == 31);
  n = profmask_add(w, n, 12.5, 30.5, 25, 16, &full); /* bridging both (its cap is a wide one): one long window — the rude words run through it */
  CHECK(n == 1); CHECK(w[0][0] == 10 && w[0][1] == 31);
  n = profmask_add(w, n, 60, 70, 4, 16, &full);      /* too long: capped at its start */
  CHECK(n == 2); CHECK(w[1][0] == 60 && w[1][1] == 64);
  n = profmask_add(w, n, 5, 6, 4, 16, &full);        /* before everything */
  CHECK(n == 3); CHECK(w[0][0] == 5 && w[0][1] == 6 && w[1][0] == 10);
  CHECK(profmask_at(w, n, 5.5)); CHECK(!profmask_at(w, n, 7)); CHECK(profmask_at(w, n, 12)); CHECK(profmask_at(w, n, 62)); CHECK(!profmask_at(w, n, 65));
  { static double wf[3][2]; int f = 0, k = 0;
    k = profmask_add(wf, k, 1, 2, 4, 2, &f); k = profmask_add(wf, k, 3, 4, 4, 2, &f);
    k = profmask_add(wf, k, 5, 6, 4, 2, &f);
    CHECK(k == 2 && f); }
  CHECK(profmask_add(w, n, 9, 8, 4, 16, &full) == n); /* an empty window: let go */

  /* --- the list file: comments, blank lines, capitals, wildcards --- */
  { PmTable *t = profmask_load_text("# comment\n\nBANANA\n  bannana  \n");
    CHECK(t && profmask_count(t) == 2);
    CHECK(profmask_line(t, "a banana split"));
    CHECK(profmask_line(t, "BANANAS? no, BANANA!"));
    CHECK(!profmask_line(t, "bananas the fruit"));    /* bananas: the letters run on */
    profmask_free(t); }
  { PmTable *t = profmask_load_text("b#nana\n");
    CHECK(t && profmask_count(t) == 1);
    CHECK(profmask_line(t, "you b*nana")); CHECK(profmask_line(t, "b&%nana")); CHECK(!profmask_line(t, "banana")); /* the file's own pattern says censor forms only */
    profmask_free(t); }
  { PmTable *t = profmask_load_text("test\n"); if (t) profmask_free(t); }

  /* the language names the app meets: 639-2/B and two-letter alike */
  CHECK(profmask_lang(NULL, "en") == profmask_lang(NULL, "eng"));
  CHECK(profmask_lang(NULL, "ENG") == EN);

  printf(profmask_lang(NULL, "eng") ? "profmask: ok\n" : "profmask: gone wrong\n");
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}
