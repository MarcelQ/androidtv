/* The parental guide of a title: IMDb's Parents Guide votes (nudity, violence, profanity, drugs and alcohol,
   frightening scenes), each category kept at the level most voted for unless "none" has as many votes; asked
   once per title, kept for the session. The player reads it as an age and its reasons as the film starts.
   The answer also says what its verdict is made of: how many people voted each level, and the sentences written under
   the category. Both are kept, because a level on its own does not say whether four people or four thousand agreed,
   and because the category names say nothing about what a title actually shows — only those sentences do. */
#ifndef SB_PARENTAL_H
#define SB_PARENTAL_H
#include <stddef.h>                                           /* size_t: a caller's own buffer is named by a couple of functions here, and this header used to get it by courtesy of another one */
#define PG_CATS 5
#define PG_VOTES 4                                    /* the report's own levels, in its own order: none, mild, moderate, severe */
#define PG_TXTB 1536                                  /* the sentences kept for one title. Measured over the corpus (tests/guard/corpus): 95 of 107 titles carry them, 744 bytes a title on average, 1396 the most a title holds and 690 the most one category does — so this is what the source writes, not a number picked out of the air */
enum { PG_NUDITY, PG_VIOLENCE, PG_PROFANITY, PG_DRUGS, PG_FRIGHT };
enum { PG_MILD = 1, PG_MODERATE, PG_SEVERE };
typedef struct { int n, cat[PG_CATS], lvl[PG_CATS];
                 int vote[PG_CATS][PG_VOTES], named;   /* in the categories' order; n 0 = nothing to say. vote: how many people voted each level, for every category the answer names (named: a bit per category, whatever it voted); all zeroes with the bit set is a category its voters say is empty, which is not the same fact as a page nobody wrote */ } ParGuide;
typedef void (*ParGuideCb)(const ParGuide *g, void *ud);

/* how sure the guide's own voters were about one category: 3 settled, 2 sound, 1 thin, 0 for a category the answer does
   not have. Cut on the counts — settled is 25 votes or more behind the level and twice its strongest rival (counting
   "none" as a rival, since that is the answer to "was there anything at all"), thin is under 10. Measured over the 336
   categories the corpus weighed: 163 settled, 122 sound, 51 thin. What they are allowed to *do* is a different question:
   29 of those 163 settled categories belong to titles the corpus labels call never, so the counts say how much weight a
   report carries and never which rule applies to it. */
#define PG_CONF_THIN 1
#define PG_CONF_SOUND 2
#define PG_CONF_SETTLED 3
static inline int parental_conf(const ParGuide *g, int cat) {
  if (!g || cat < 0 || cat >= PG_CATS || !(g->named & (1 << cat))) return 0;
  int hi = 0;
  for (int i = 0; i < g->n; i++) if (g->cat[i] == cat) { hi = g->lvl[i]; break; }
  if (!hi) return 0;
  int win = g->vote[cat][hi], rival = 0;
  for (int l = 0; l < PG_VOTES; l++) if (l != hi && g->vote[cat][l] > rival) rival = g->vote[cat][l];
  if (win < 10) return PG_CONF_THIN;
  return win >= 25 && win >= 2 * rival ? PG_CONF_SETTLED : PG_CONF_SOUND; }

/* id: an IMDb id ("tt..." , an episode's "tt..:s:e" is the show's); cb on the main thread, at once when known (in
   memory or on disk); cb NULL: only fetched and kept, ahead of need (the title page asks as it opens) */
void parental_get(const char *id, ParGuideCb cb, void *ud);
const char *parental_cat_name(int cat);   /* translated */

/* ---- the same title's age rating: IMDb's certificate cards (/titles/<tt>/certificates), which 105 of the 107 corpus
   titles have, including 12 of the 14 that have no Parents Guide answer at all. A certificate is a different kind of
   evidence from a report: it comes from a country's own board, it is authoritative about how grown-up a title is, and it
   says nothing about which category that is about — so it corroborates a report, contradicts one, or judges a title no
   report answers about, and never names a category of its own (tests/guard/corpus/README.md has the cross-tab). */
typedef struct { int age,        /* what the label says in years: 0 for all ages, -1 when nothing readable says anything. The country the app's language points at first (core/rating.c's rating_cc), then the countries whose cards this table can read, then the highest readable age anywhere — and within one country, its highest readable card, an entry's own kind said with weak rather than used to decide which card is believed: an age is asked for as a floor and shown as a fact, so the country's highest reading is the honest one. The same rule tests/guard/corpus/collect.py writes, so what is measured and what is weighed are the same number. */
                 weak,           /* 1: not what a country's board decided for its cinemas — a self-applied, streaming, home-video, edited or re-cut entry. Worth knowing beside the number: 35 of the 107 corpus titles, of which 3 by the entry's kind alone. */
                 nc,             /* how many countries IMDb lists cards for at all (0: IMDb has no certificates for this title, which is a fact rather than a parse failure — 2 of the 107) */
                 hi, lo;         /* the highest and lowest readable age over every card it lists (0 when none is readable) */
                 char cc[4], lab[24]; } ParCert;   /* cc/lab: the country and the label exactly as IMDb wrote it ("R", "16", "Tous publics", "M18") for the entry the age came from */
typedef void (*ParCertCb)(const ParCert *c, void *ud);
void certificates_get(const char *id, ParCertCb cb, void *ud);    /* the same id and cb rules as parental_get; kept 30 days */
/* the age kept in memory for a title right now, 0 when nothing is known of it (not asked, not kept, or a card for all
   ages). Reads memory only, because the guard asks it while weighing a card; certificates_get is what puts it there. */
int parental_cert_age(const char *id);

/* ---- read without asking: what this app already has for a title, memory then the disk once per title per run. The
   boards and the title page draw the report's words where titles are chosen (ui/report.c), and a card that only wants
   words to show asks the mirror nothing — a device that has gathered reports keeps showing them, and a title IMDb has no
   cards for is remembered as having none rather than having its missing file opened once a frame. NULL: nothing kept.
   The pointer is into this file's own table: copy what is wanted out of it, do not hold it over another title. */
const ParGuide *parental_known(const char *id);
const ParCert *parental_cert_known(const char *id);
/* the age as the country whose cards the app reads wrote it — IMDb's own label letter for letter ("12", "15", "18",
   "12A", "Tous publics"), its country's code in front when that card is not the country the app's language points at
   ("PL 12"), and the official rating the viewer notice uses (core/rating.c) when no card was kept. Never a number
   turned into another country's letters: a television in the United Kingdom shows 12/15/18 because that is the card it
   has. Returns the age (0: for all ages, -1: nothing known) and writes the words when `out` is given. */
int parental_age_label(const char *id, char *out, size_t cap);
/* the sentences the guide wrote under one category, as one run of words ("" when it wrote none). Read by id rather than
   carried in ParGuide: a title's sentences run to 1.5 kB and the reports ride in tables that are copied about, so the
   words stay where they were kept and the guard looks them up when it weighs a card */
const char *parental_text(const char *id, int cat);
#endif
