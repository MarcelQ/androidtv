/* the shipped list (assets/profanity_en.txt) loads through profmask_lang, and catches what
   the built-in list's own tests catch on a smaller scale: a handful of the same checks */
#include <stdio.h>
#include <string.h>
#include "core/profmask.h"

#ifndef PM_LIST_DIR
#define PM_LIST_DIR "assets"
#endif

int main(void) {
  PmTable *t = profmask_lang(PM_LIST_DIR, "eng");
  if (!t) { printf("the shipped english list did not load from %s\n", PM_LIST_DIR); return 1; }
  int fails = 0;
  #define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
  CHECK(profmask_count(t) > 50);
  CHECK(profmask_line(t, "what the f*ck?")); CHECK(profmask_line(t, "bullshit"));
  CHECK(profmask_line(t, "you bastard")); CHECK(profmask_line(t, "piss off"));
  CHECK(!profmask_line(t, "classy assassination of the cockerels"));
  CHECK(!profmask_line(t, "Scunthorpe"));
  CHECK(profmask_lang(PM_LIST_DIR, "eng") == t);
  printf("asset list: %d patterns, %d failure(s)\n", profmask_count(t), fails);
  return fails ? 1 : 0;
}
