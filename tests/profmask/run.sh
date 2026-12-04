#!/bin/bash
# tests/profmask/run.sh : the words shield's finder (src/core/profmask.c)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/profmask/test.c" "$ROOT/src/core/profmask.c" -lm -o "$ROOT/build/profmask_test"
"$ROOT/build/profmask_test"
# and the asset's list itself loads, with the same care the player gives it
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations -O1 -g \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" -DPM_LIST_DIR="\"$ROOT/assets\"" \
  "$ROOT/tests/profmask/test_asset.c" "$ROOT/src/core/profmask.c" -lm -o "$ROOT/build/profmask_asset"
"$ROOT/build/profmask_asset"
