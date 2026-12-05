#!/bin/bash
# tests/guard/run.sh : the content guard's weighing (src/core/guard.c)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
CFLAGS="-std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -O1 -g"
cc $CFLAGS ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/guard/test.c" "$ROOT/src/core/guard.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/guard_test"
"$ROOT/build/guard_test"
# and the theme pack asset itself loads, with the care the guard gives it
cc $CFLAGS \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/guard/test_asset.c" "$ROOT/src/core/guard.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/guard_asset"
GM_ASSETS="$ROOT/assets" "$ROOT/build/guard_asset"
# and the labelled corpus weighed at every strictness: its numbers are printed, not judged (tests/guard/corpus/README.md)
cc $CFLAGS \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/guard/corpus.c" "$ROOT/src/core/guard.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/guard_corpus"
GM_ASSETS="$ROOT/assets" SB_CORPUS="$ROOT/tests/guard/corpus" "$ROOT/build/guard_corpus"
echo "guard: both tests ok"
