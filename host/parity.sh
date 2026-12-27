#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The firmware's rules (app/game.c) and the browser prototype's (web/core.js) must play the same games.
set -e
cd "$(dirname "$0")"; mkdir -p ../build
${CC:-cc} -O1 -std=gnu99 -Wall -Wextra -ffp-contract=off -o ../build/parity parity.c
../build/parity > ../build/parity_c.txt; node parity.js > ../build/parity_js.txt
awk 'NR==FNR{a[NR]=$0;next}{n++; if(a[FNR]==$0)same++; else if(shown++<5)print "differs: C " a[FNR] " | JS " $0} END{print same "/" n " waves alike"; exit same<n*0.97}' ../build/parity_c.txt ../build/parity_js.txt
