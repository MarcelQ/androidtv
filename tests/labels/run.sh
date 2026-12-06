#!/bin/bash
# tests/labels/run.sh : the age legend's promise weighed against the engine it explains
#   (core/agelabels.c against core/rating.c and core/guard.c). -Wno-misleading-indentation for core/json.h, as the
#   certificates harness has long needed; shim.h says what strcasestr is, and test.c defines it for the host.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
CFLAGS="-std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -Wno-misleading-indentation -O1 -g"
cc $CFLAGS ${SB_ASAN:+-fsanitize=address,undefined} -include "$ROOT/tests/labels/shim.h" \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/labels/test.c" "$ROOT/src/core/agelabels.c" "$ROOT/src/core/rating.c" "$ROOT/src/core/guard.c" \
  "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/labels_test"
"$ROOT/build/labels_test"
