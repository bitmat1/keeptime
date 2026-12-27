#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Every check that needs no FM-1: the rules against the browser's, the sounds, and the whole app in fm1-base's
# simulator (screenshots and WAVs in build/). Needs cc, node, python3 with Pillow and numpy.
set -e
cd "$(dirname "$0")/.."; . ./base.sh; mkdir -p build
host/parity.sh
${CC:-cc} -DSOUND_TEST -O2 -std=gnu99 -ffp-contract=off -Wall -Wextra -o build/sound host/sound.c -lm
build/sound build/sound.f32; "$PYTHON" host/sound_check.py build/sound.f32
"$PYTHON" "$BASE/tools/build.py" app --host >build/host.log 2>&1 || { cat build/host.log; exit 1; }
bad=0
for t in play themes hits keys bank solo clock jam towers; do echo "== $t"; mkdir -p build/$t; app/build/host/keeptime_host host/tests/$t.txt build/$t || bad=1; done
[ $bad = 0 ]
echo "all checks passed"
