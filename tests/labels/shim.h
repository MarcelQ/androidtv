/* tests/labels/shim.h : built with -include. strcasestr is in the Android build's libc and this MinGW's headers do not
   declare it, while core/rating.c calls it — say what it is here, and tests/labels/test.c defines it for the host. */
#ifndef SB_TESTS_LABELS_SHIM_H
#define SB_TESTS_LABELS_SHIM_H
#include <string.h>
char *strcasestr(const char *haystack, const char *needle);
#endif
