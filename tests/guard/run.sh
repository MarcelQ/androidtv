#!/bin/bash
# tests/guard/run.sh : the content guard's weighing (src/core/guard.c)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/guard/test.c" "$ROOT/src/core/guard.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/guard_test"
"$ROOT/build/guard_test"
# and the theme pack asset itself loads, with the care the guard gives it
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -O1 -g \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/guard/test_asset.c" "$ROOT/src/core/guard.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/guard_asset"
GM_ASSETS="$ROOT/assets" "$ROOT/build/guard_asset"
echo "guard: both tests ok"
