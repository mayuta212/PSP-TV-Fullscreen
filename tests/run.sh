#!/bin/sh
set -eu
cd "$(dirname "$0")"
f=$(mktemp)
trap 'rm -f "$f"' EXIT
cc -std=c11 -Wall -Wextra -Werror -O1 -no-pie -Ishims ${TEST_FLAGS:-} test.c -o "$f"
"$f" package_cfg
"$f" early09
"$f" status24 | PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=.. python3 -c 'import sys; from compare import parse; raw=sys.stdin.buffer.read(); d=parse(raw); assert raw.startswith(b"EXP21_FIX27 HEX ") and d["confirms"]==17 and d["obsSamples"]==6 and d["obsResumed"]==2 and d["obsTimeout"]==1 and d["obsDeferredDraw"]==3 and d["obsLastReason"]==9 and d["clock"]==(2<<32)+123456 and d["widenN"]==2 and d["widenFail"]==1 and d["widenLastUs"]==230 and d["widenMaxUs"]==400 and d["verifyLastUs"]==120 and d["geomMode"]==0x2d2; print("PASS FIX27 actual status snapshot parser")'
"$f" timing_ram | PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=.. python3 -c 'import sys; from compare import parse; d=parse(sys.stdin.buffer.read()); assert d["widenMaxUs"]==987 and d["widenFail"]==1 and d["restoreMaxUs"]==654 and d["verifyMaxUs"]==321; print("PASS timing telemetry in RAM fallback status")'
for m in 0 2 3 4 8 10; do
 for c in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22; do
  "$f" recworker "$m" "$c"
 done
done
for i in $(seq 0 31); do "$f" observer "$i"; done
for fault in 1 2 3 4; do
 echo "GE preparation transient fault $fault"
 GE_PREP_FAULT="$fault" "$f" observer 29
done
for fault in 1 2 3 4 5 6; do
 GE_BUFFER_FAULT="$fault" "$f" observer 29
done
for fault in 1 2 3 4; do
 GE_RESTORE_FAULT="$fault" GE_LIVE_SAMPLE_FAULT=3 "$f" observer 29
done
for period in 200000 500000; do
 GE_NATIVE_PACE="$period" "$f" observer 26
done
GE_NATIVE_PACE=4294967295 "$f" observer 29
for fault in 1 2 3 4 5; do
 GE_LIVE_SAMPLE_FAULT="$fault" "$f" observer 29
done
for fault in 1 2; do
 GE_FORMAT_FAULT="$fault" "$f" observer 29
 GE_FORMAT_FAULT="$fault" "$f" observer 26
done
for fault in 1 2; do
 GE_RETRY_FAULT="$fault" "$f" observer 29
done
for fault in 1 2 4 5; do
 GE_LOG_FAULT="$fault" "$f" observer 29
done
GE_LOG_FAULT=3 "$f" observer 26
# Composite end-to-end: format + read failure + restore retry + log outage, then
# variable format + low-rate game + trace cap + slow VBlank transitions.
GE_FORMAT_FAULT=2 GE_LIVE_SAMPLE_FAULT=3 GE_RESTORE_FAULT=1 GE_LOG_FAULT=1 "$f" observer 29
GE_FORMAT_FAULT=1 GE_NATIVE_PACE=200000 GE_LOG_FAULT=3 GE_COMMIT_COST=1 "$f" observer 26
GE_COMMIT_COST=1 "$f" observer 29
GE_WIDEN_FAULT=1 "$f" observer 29
GE_WIDEN_FAULT=2 "$f" observer 29
GE_WIDEN_FAULT=3 "$f" observer 29
GE_WIDEN_FAULT=4 "$f" observer 29
GE_WIDEN_FAULT=5 "$f" observer 29
GE_WIDEN_FAULT=6 "$f" observer 29
GE_WIDEN_FAULT=7 "$f" observer 29
GE_CLAIM_FAULT=1 "$f" observer 29
GE_STALL_FAULT=1 "$f" observer 29
GE_P0_ZERO=1 "$f" observer 29
GE_P0_ZERO=1 GE_WIDEN_FAULT=1 "$f" observer 29
GE_P0_ZERO=1 GE_WIDEN_FAULT=3 "$f" observer 29
GE_P0_ZERO=1 "$f" observer 26
# Composite timing assumptions: HOME bursts, TV mode gap, changing source
# format and a 2/5 fps native submission rate. Not measured PSP timings.
for params in '0 0 1100 200000' '6 10 1100 200000' '10 15 1100 200000' '15 20 1100 500000' '6 10 750 500000'; do
 set -- $params
 GE_AUDIT_TIMING=1 GE_AUDIT_FULL_FRAME=1 GE_AUDIT_STRESS=1 GE_AUDIT_MMIO_US=$1 GE_AUDIT_API_US=$2 GE_AUDIT_BLANK_US=$3 GE_NATIVE_PACE=$4 GE_AUDIT_CLOCK_US=1 GE_FORMAT_FAULT=1 "$f" observer 29
done
GE_COMMIT_COST=1 "$f" observer 26
"$f" success_baseline
"$f" legacy_prepare
for i in $(seq 0 5); do "$f" flat_storage "$i"; done
for i in $(seq 0 9); do "$f" legacy_worker "$i"; done
"$f" recognition
"$f" abi_scope
"$f" ge_recognized
"$f" ge-lifetime-window
"$f" ram_journal
for i in $(seq 0 16); do "$f" "startup$i"; done
for i in 0 1; do "$f" "startnative$i"; done
for i in 1 2 3 4; do "$f" "native_rec$i"; done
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

"$f" api05
"$f" api09
"$f" ge09

for fault in 0 1 2 3 4 5 6 7 8; do "$f" "storage$fault"; done

for id in 0 1 2 3 4 5; do "$f" "boot$id"; done
for id in 0 1 2 3 4 5 6; do "$f" "bootcommon$id"; done

for id in 1 2 3 4 5 6 7; do "$f" "logio$id"; done

for id in 0 1 2 3 4 5 6 7; do "$f" "hw$id"; done
for id in 0 1; do "$f" "resolver$id"; done

for id in 0 1 2 3 4 5; do "$f" "apitrace$id"; done

for id in 0 1 2 3 4 5 6 7; do "$f" "lcdc09$id"; done
for id in $(seq 0 9); do "$f" "caps$id"; done
"$f" replay09
for id in $(seq 0 13); do "$f" "profile27$id"; done
for id in $(seq 0 8); do "$f" "ge27$id"; done
"$f" ge27atomic

for id in 0 1 2 3 4 5 6; do "$f" "gecheck$id"; done

for id in 0 1 2 3 4 5 6; do "$f" "gefull$id"; done

for id in $(seq 0 5); do "$f" "segment$id"; done
"$f" nativepolicy
for id in $(seq 0 10); do "$f" "fallback$id"; done
for id in 0 1 2 3 4 5 6; do "$f" "native09$id"; done

for id in $(seq 0 16); do "$f" "nativetry$id"; done

for id in $(seq 0 7); do "$f" "lcdc05$id"; done

for id in $(seq 0 8); do "$f" "ge05$id"; done
"$f" ge09rearm

for id in 1 2 3 4 5; do "$f" "rearm$id"; done

for id in $(seq 1 10); do "$f" "cleanup$id"; done

for id in 0 1 2; do "$f" "cost$id"; done

sh compact.sh "$f"
