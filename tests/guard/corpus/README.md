# The content guard's corpus

107 real titles, each with what the guard would have been shown and what a parent would have wanted done with it.
`tests/guard/corpus.c` counts over them; nothing here is run by the app.

This is not a pass/fail fixture: the counting run prints its numbers and only fails if the corpus cannot be read. Its
purpose is that every change to the weighing has a number to move, quoted in its own commit message. The baseline is
in the commit that added this file (`git log --oneline -- tests/guard/corpus`).

## What one title's file holds

| field | what it is |
|---|---|
| `tt` | the IMDb id, which is the guard's key |
| `src` | `cache`: the report came out of the app's own `files/data/cache/pg` on the TV. `catalog+report`: a Cinemeta catalog card whose report was asked from the same advisory API the app uses |
| `name`, `genres`, `desc` | the card a person would have seen, as Cinemeta gives it — the summary is what the word packs are read over |
| `lv` | the report's five category levels in the guard's order (sexuality, violence, profanity, drugs, frightening), 0 none, 1 mild, 2 moderate, 3 severe — the same numbers the app weighed |
| `cert` | IMDb's own age rating for this title, read down to one estimate: `cc` the country it was taken from (the device's, then the English-speaking ones, then its neighbours), `lab` the label as written ("R", "16", "Tous publics"), `age` that label as an age, `weak` when the entry is a home-video, streaming or self-applied rating rather than the board's, or when that same country wrote several readable ages (the estimate is that country's **highest** readable age either way), `n` how many countries IMDb lists, `max` the highest age any of them wrote, `min` the lowest, and `alts` what the US and the UK said when neither of them is the estimate. Absent, or `age` -1, when no country's label could be read. |
| `pgv` | the report's own vote counts, five lists of four in the report's own order (`none, mild, moderate, severe`) — an empty list for a category the answer does not name. The level in `lv` is the plurality of one of these lists. |
| `pgt` | up to four of the guide's own sentences per category, cut inside 200 characters and 1500 bytes per title — the only description of *what is in a title* this source gives in words |
| `guard` | **the label**: the least strictness at which this title's art should be kept back. 0 gentle, 1 balanced, 2 strict, 3 never |
| `why` | one line saying what the label rests on |

## The label rule

A sensible parent with a nine and a fourteen year old asleep down the hall, at each strictness. Art only: this guard
softens posters, backdrops and trailer frames — names, summaries, logos and the player are never its business.

| label | meaning |
|---|---|
| `0` gentle | keep its art back even at the loosest look: the votes call it explicit somewhere in what a picture can show |
| `1` balanced | keep it from the middle look up: moderate in what a picture can shows, or adult in a way a poster still gives away |
| `2` strict | keep it only at the closest look: nothing in the art, but strong language or drugs |
| `3` never | its art may always stand |

As code in `collect.py`: with `pic = max(sexuality, violence, frightening)` and `words = max(profanity, drugs)`:

- `pic == 3` → **gentle** — severe nudity, severe gore, severe terror: at any look, that poster has no business in the room
- `pic == 2` → **balanced** — moderate is the middle look's business; the loosest look may still show it
- `words >= 3` → **balanced** — severe language or drugs makes an adult title even where its art is mild
- `words >= 2` → **strict** — moderate language only: nothing you can see, so the closest look only
- `pic == 1`, or words mild alone → **never** — *mild flags must not cost a title its poster at any strictness.* IMDb
  marks violence mild on Home Alone, Spider-Man and the Grinch: that is what the strict cut turns on

Two things follow from that, and both are deliberate disagreement with the guard as it stands today; they are the
largest part of the "guarded when it should not" column until the weighing is reworked:

- **moderate never guards at gentle.** The current code puts the whole weight on the strictness (`guard_def_cats`
  returns every category at every level) and its gentle cut is "any moderate or severe", so a moderately frightening
  film is hidden from someone who asked only for the explicit stuff to be kept back.
- **severe words never guard the art on their own.** Language and drugs are carried by sound, not by a poster. Severe
  language makes a title adult, so it belongs at balanced as corroboration — not at gentle, where a picture is the
  whole question.
- a title with **no report at all is labelled `3` (never)**: whatever a parent might know about it, the guard has
  nothing to weigh, so its card must stand. What happens to unknown titles anyway is counted separately: after this
  rework the guard reaches for 1 of these 14 (at the strict look, from its own words); before it, its own words alone
  took 7 of them at that same look. The certification is what should carry the rest: it is the one thing IMDb
  says about a title that has no parents guide at all.

Two labels come from `OVERRIDE` in `collect.py` rather than from the rule, because the votes under-read them — a
parent's own knowledge, which is exactly what an advisory-only guard cannot reach:

- `tt0066993` The Devils — cruelty is the point of it: no look should show its art
- `tt2926988` Blue Is the Warmest Colour — its sexuality runs long and explicit: balanced

## Where the titles come from

- **78 from the TV's own cache**, read out through `adb shell run-as app.stremioorigin.tv` — no request was made for
  them, so the levels in them are exactly what the app weighed for itself. Chosen by spread: all 14 titles the app has
  an *empty* answer for, all 34 whose worst category is only mild (the strict cut's battleground), and 16 moderate / 14
  severe, every fifth in id order rather than the first ones.
- **29 catalog cards**, six from each of seven Cinemeta top catalogs (Family, Animation, Comedy, Drama, Crime,
  Documentary, Horror): their names, summaries and genres are the material the theme word packs are read over, so the
  word packs' false positives are measured too. Their reports were asked once from the advisory API with the same
  plurality rule `core/parental.c` uses.

The empties were re-asked straight from the source when this was made: all 14 are genuinely empty there too, so the
app's "no report at all" cohort is real and not a parse failure.

## The certifications, and what they are for

Every one of the 107 was also asked for IMDb's own age rating (`/titles/<tt>/certificates`, the same mirror, the same
one-request-per-title politeness): 105 have a label this table can read a country from, and the two that do not
(`tt41492493`, `tt49112036`) are titles IMDb lists with no certificates at all.

A certification is a different kind of evidence from a report: authoritative about how grown-up a title is, and silent
about which category that is about. It can never be a score in a column of its own — it sets confidence, it corroborates
thin evidence, and above all it is the only thing IMDb says about a title whose Parents Guide is empty, which is 14 of
these 107 and a large share of what a catalog really offers. The rule built for that case is in the app behind the
settings row **Titles the guide says nothing about** (`guardUnknown`, `GuardConf.certfloor`): a title with no report at
all is kept back when the age of its own country's card reaches a floor — 15 at a gentle look, 13 at a balanced one,
12 at a strict one. It ships **off**, and the counting run prints the numbers that decided that, both over the cards as
they stand and over the app's own path (the certificate read out of `core/parental.c` rather than handed over, which the
run now checks gives the same verdicts card for card):

| the row | gentle | balanced | strict |
|---|---|---|---|
| off, as it ships | 28 / 5 / 0 | 57 / 5 / 0 | 63 / 6 / 0 |
| on | 33 / 10 / 0 | 65 / 13 / 0 | 70 / 13 / 0 |

So it adds 5, 8 and 7 cards, every one of them a card these labels say should stand clear (`wrong`), and it costs
nothing the labels want kept back (`missed` and `ownlvl` stay 0 and 0). Read the other way it is the only rule that
judges the 14 titles no report answers about, and of those 8 carry a card at 13 or over. The labels cannot settle that:
they were written from the same empty page the rule reads past, which is why the row is offered with this said out loud
and why the counting run keeps printing both sides of it.

Where both sources speak — 93 titles have a report, 105 a certificate — they fall out like this, over the strongest level
the report settled on against the age the title's own country wrote:

| the report's strongest level | 0-7 | 12 | 13 | 15-16 | 17 or more |
|---|---|---|---|---|---|
| no level at all | 4 | 0 | 3 | 2 | 3 |
| mild | 20 | 0 | 11 | 3 | 2 |
| moderate | 3 | 0 | 17 | 4 | 5 |
| severe | 0 | 1 | 1 | 19 | 7 |

(The columns add to 105, which is every title with a certificate. Read again on 2026-12-06, when the cards were asked a
second time and the estimate began to be read the way `core/parental.c` reads it — see the note under the table above.)

That table is the whole argument about what a certificate may do. A severe report sits at 15 or over 26 times out of 28 and
never at 7 or under: a grown-up certificate corroborates a report, and a certificate of that size is allowed to lift one to
settled. A certificate of 7 or under is the opposite signal: 23 of its 27 titles have a report of mild or moderate — the
crowd calling a children's film mild — and those are most of what the strict pass blurs today. A certificate of 13 is no
signal at all (11 mild, 17 moderate, 3 that settled nothing, 1 severe), so it must not be read as reassurance. **There is
not one certification threshold but three**: 15 or over corroborates, 7 or under contradicts, and in between it says
nothing about any category.

`collect.py`'s `cert_age` is deliberately the same table as `core/rating.c`'s `rating_age`, plus the few certificate-card
labels IMDb uses that TMDB never showed that program ("Tous publics", Australia's and New Zealand's `M`, Argentina's
`ATP`): when one table changes the other changes with it, and the certification columns of the counting run are the test
that it did. A country that wrote several entries — "most episodes 16", "some episodes 18", an edited print, an older
reading — is read at its **highest** age, and an entry marked self-applied, streaming, home-video, cut or edited is kept
but marked `weak`: a suggestion rather than what the board decided. `weak` also says **this country did not say one thing**:
several readable ages from one country is a title whose rating moved, and the number on the card is argued about.

**Both of those were re-read on 2026-12-06, and it is worth being exact about why.** The app's own picker had been written
the other way round — the country's *unqualified* entry first, and its highest age only among those — which contradicted
the sentence above and picked the politest number available. *A Christmas Story* carries a 1979 US card reading "PG" with
later US entries reading higher, so the old rule handed the guard a 7 for a title its own country later sent at 13, and
the age chip now draws that 7 out for anyone to see. `cert_best` (core/parental.c) and `api_cert`'s `best` (here) now
state one rule, the one written above; the 107 certifications were asked again through the same mirror with
`collect.py --certs-only --refresh-certs --cc US` so the stored estimates are read by that rule rather than the old one.
What moved: the readable count is still **105 of 107** with the same two titles holding no certificates at all, the
countries the estimates came from are now US, PL, AR and SG (they were US, GB, PL, SG), and `weak` is **35** where it was
3 — the new half of its meaning, not 32 new streaming ratings. What did not move is the point of doing it in the open:
the counting run's shipped verdicts are the same card for card at all three strictnesses (28 / 5 / 0, 57 / 5 / 0,
63 / 6 / 0), and so are the floor's with the row on (33 / 10 / 0, 65 / 13 / 0, 70 / 13 / 0) and the two rejected
`certyoung` settings (at 7: 55 / 5 / 2 at a balanced look, with 2 cards lost at their own level; at 12: a card missed at
the gentle look, which this test is never allowed to do). A certificate reading can be wrong about a title and still
change nothing: that is what the guard's ordering — report first, certificate as corroboration and as the floor only —
is for.

## What a report is made of: the votes and the sentences

Alongside the levels, the corpus keeps the two things a report is built from, because a level on its own says nothing about
how much it can be trusted, and because the guide's own sentences are the only place this source describes *what* is in a
title. `pgv` is the four vote counts behind each category, in the report's own order (`none, mild, moderate, severe`), an
empty list for a category the answer does not name at all. `pgt` is up to four of the guide's own sentences per category,
each cut at a word boundary inside 200 characters, and at most 1500 bytes of them for a title — the same ceiling the app
will keep, so what is measured here is what the guard will read.

Of the 107 titles, 98 carry counts and 95 carry sentences: 70 767 bytes of them in all, 744 bytes on average, the largest
1 396 — so the 1500-byte ceiling is not a guess, it is what the source actually writes. Reading the counts back to a level
by the app's own plurality rule gives the stored report for every one of the 107: **the mirror moved nobody's report since
the corpus was made**, which is what lets the counting run be compared from commit to commit.

Over the 336 categories the app weighed, the votes behind the level it settled on are: under 10 for 51 of them, 10-24 for
42, 25-99 for 83, 100-999 for 153, and 1000 or more for 7. That is the shape the guard's confidence has to be cut on: a
report with three votes behind it is not the same kind of statement as one with nine hundred. If confidence is read as
"settled" at 25 votes or more and twice the strongest rival — counting `none` as a rival — and "thin" under 10, the 336
fall out as 51 thin, 122 sound, 163 settled. And 29 of those 163 settled categories belong to titles the labels call
`never`: a crowd agreeing loudly is not the same as a crowd agreeing about the right thing, which is why counts may set how
much weight a report carries and never what the picture rule is.

**The sentences are not always about the title they are filed under, and that is measurable.** 9 of the 107 carry a
sentence that speaks of a season or an episode. Four of those are series, where that is normal. The other five are films,
where it cannot be: *25th Hour*'s Nudity notes are Attack on Titan's ("Season 2 episode 29 — Ymir asks Reiner…"), *Manoos*
carries Dexter's ("In season 2 episode 2 Dexter goes inside a…"), and *New Year's Concert 2006*, *Basquiat* and
*VisionQuest* carry notes from somebody else's episodes. The **votes** under those headings are the title's own (25th Hour's
vote counts line up with its certificate), so the mistake is in the review text only — but a sentence that describes another
title's fourth season is exactly the kind of evidence that blurs the wrong poster. It is measured here because it is the
reason the sentences are kept, shown and logged and not weighed against the picture by default (core/guard.h,
`GuardConf.gtext`); the weighing pass is still printed, and it costs cards and catches none: +5 wrongly guarded and nothing
newly caught at a gentle look, +4 and +4 at a balanced one, nothing at all at a strict one, and nothing missed anywhere.

The 14 titles the app calls "no report at all" are two different facts, and the app keeps the difference (`ParGuide.named`;
the counting run prints it). **Nine** have an answer that names no category at all. **Five** name all five and settle none
of them: three of those are voted **`none` in every category** — The Grinch (612 votes), A Dog's Perfect Christmas (59) and
The Magic Faraway Tree (27) — which is IMDb's own voters saying there is nothing to see; the other two name every category
with nobody having voted once (Being Heumann, The Man with the Bag: 10 categories in all with no vote behind them), which is
a page nobody has written yet. The first kind is evidence of innocence, the second is only silence, and a rule for titles
nobody knows anything about has to know which of the two it is acting on. A balanced floor of 13 would keep back 8 of these
14: six that name nothing at all (Almost Family, Through Central Africa, Cruzados, Internal Combustion, Taken: Natalee
Holloway, One Hour Less), one that was voted empty in every category (A Dog's Perfect Christmas at TV-14) and one that was
never voted (Being Heumann at R) — and every one of the eight is a title the labels call `never`, because the labels were
written from the same emptiness the floor is meant to look past. That is why the certification's value cannot be judged with these labels: it is measured by coverage of
the unknown, not by this corpus's agreement, and it is said plainly wherever the rule is written.

## The advisory API, and its limits

`https://api.tiffara.com/titles/<tt>/parentsGuide` — and the `/titles/<tt>/certificates` the certifications come from —
is an **unofficial mirror of IMDb** by a third party: no terms, no rate limits, no caching headers, no batch and no
search. One request per title, one at a time with a pause, and the app caches what it gets for 30 days (3 for an empty
answer) — that is what keeps it polite. It is a single point of dependence for both the corpus's reports and its
certifications: **if it goes away, the checked-in JSON files still stand, but nothing new can be added** — no title, and
no certification for one. IMDb's own interface has no public parental-guide API and does not permit scraping at volume,
which is the only alternative. Because of that, each endpoint's path is written exactly once — `REPORT_URL` and
`CERT_URL` in `collect.py`, `PG_URL` in `core/parental.c` — so that moving to another source is a one-line change and
not a hunt, and the client fails soft: a certificate request that never answers means a title with no certification,
not a crash and not a verdict.

## Regenerating

Needs the TV on the network, Cinemeta and that API. It asks about 260 requests and takes some minutes; the JSON files
are checked in so the tests never need any of that. A title is written as soon as it is made and the files that fell
away are only removed afterwards, so a run that dies partway keeps the corpus it had.

```
python3 tests/guard/corpus/collect.py                   # the whole thing, then: tests/guard/run.sh
python3 tests/guard/corpus/collect.py --certs-only      # only adds the certification to the files as they stand
```

## Counting over them

```
tests/guard/run.sh                               # prints the numbers, judged only on being readable
SB_CORPUS_LIST=1 SB_CORPUS=tests/guard/corpus GM_ASSETS=assets build/guard_corpus   # the offenders, named
```

Every category is left on and the strictness' own word packs and text are used, as the app configures them, and the
counting is done twice: with no genre blocked, and with all six offered genres blocked, because blocking the broad
genres is a thing a parent really does and it has to be measured.

The mistakes are attributed by **asking each source on its own**, not by reading the reason the guard prints: a blocked
genre reports itself as its category, and a word pack that reaches the line names itself over a report that was there
first, so the tag alone would tell the story wrong. `corpus.c`'s `alone()` re-weighs the same card three times — report
only, words only, genres only — each under its own id suffix, because the verdict cache keys on the id and a words-only
probe would otherwise hit the very entry the pass just made. A title therefore appears under more than one column when
more than one source could have done it on its own, and `SB_CORPUS_LIST=1` prints the same for every offender, and the
certifications of the titles that have no report — the cohort a certification floor is meant for, and the only place
where one could be judged before it is built.

## Their own hidden titles, and why: not counted yet

The person's hand is now in the guard two ways over a single title (`guardSkip`, `src/core/guard.c`): a title kept OUT of
the guard, and a title hidden with a reason they chose — the parents guide's five shelves, or their own "too scary for
us". For the title they chose it is a rule, not a weighing; for every other title their hidden shelves only corroborate a
shelf some source already spoke about (one step, never a verdict of their own), so the list cannot grow into a rule about
the whole catalog.

Counting that properly would want a file of personal labels beside these ones — `personal-labels.json`, the same 107
titles, with a handful of them hidden by hand and their shelves named — and `corpus.c` weighing each title twice: once
with that personal list in the store stub, once without. **That hook is not built.** Its absence changes nothing about
the numbers in this file: the counting run's `store_get` answers every key with its default and `store_set` is a no-op,
so `guardSkip` and `guardClear` are empty there, no title is hidden or watched, and the shipped rows are the same card
for card before and after the feature — 28 / 5 / 0, 57 / 5 / 0, 63 / 6 / 0; with every offered genre blocked 28 / 5 / 0,
58 / 6 / 0, 64 / 7 / 0; the guide-silent row as it ships 33 / 10 / 0, 65 / 13 / 0, 70 / 13 / 0. What is unmeasured is the
corroboration's worth: how many cards a person's own hidden shelves would carry over the line on a catalog they have
already been deciding about, which is exactly the number worth knowing before it is widened.
