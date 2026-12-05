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

## The advisory API, and its limits

`https://api.tiffara.com/titles/<tt>/parentsGuide` is an **unofficial mirror of IMDb's Parents Guide** by a third
party: no terms, no rate limits, no caching headers, no batch and no search. One request per title, one at a time with
a pause, and the app caches what it gets for 30 days (3 for an empty answer) — that is what keeps it polite. It is a
single point of dependence for the corpus's reports: if it goes away, the checked-in JSON files still stand, but new
titles cannot be added. IMDb's own interface has no public parental-guide API and does not permit scraping at volume,
which is the only alternative.

## Regenerating

Needs the TV on the network, Cinemeta and that API. It asks about 150 requests and takes a few minutes; the JSON files
are checked in so the tests never need any of that.

```
python3 tests/guard/corpus/collect.py            # then: tests/guard/run.sh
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
more than one source could have done it on its own, and `SB_CORPUS_LIST=1` prints the same for every offender.
