#!/bin/sh
set -eu
cd "$(dirname "$0")"
f=$(mktemp)
trap 'rm -f "$f"' EXIT
cc -std=c11 -Wall -Wextra -Werror -O1 -no-pie -DHOST_TEST_LOG_DEFAULT -Ishims ${TEST_FLAGS:-} test.c -o "$f"
for i in $(seq 0 26) 27 28 29 30 31 32 33 35 36 38 40 41 44 47 55 56 57 59 60 61 62 68 $(seq 69 172); do "$f" "$i"; done
for board in 0 1; do
 for mode in 0 1; do
  for aspect in 0 1; do
   for filter in 0 1 2 3; do
    "$f" "$mode" "$board" "filter=$filter" "$aspect" 0
   done
  done
 done
done
for fault in 1 2 3 4 5 6 7; do "$f" 0 1 filter=0 0 "$fault"; done
for id in 69 70 142 143; do "$f" "$id" 1 filter=0 0 0; done
"$f" replay
"$f" format04
for cfg in 0 1 2; do "$f" 35 1 filter=$cfg 0 0; done
for id in 142 143; do
 for cfg in 0 1 2; do "$f" "$id" 1 filter=$cfg 0 8; done
done

RECOVER_ALLOC=1 "$f" 13

REJECT_ONCE=1 "$f" 0

DELAY_ONCE=1 "$f" 0

for board in 0 1; do
 for filter in 0 3; do
  "$f" 0 "$board" "$(printf 'filter=%s\nlog=0' "$filter")" 0 0
 done
done

for diag in 1 2 3 4; do "$f" diag "$diag"; done
