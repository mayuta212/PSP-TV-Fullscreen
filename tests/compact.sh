set -eu
export FIX27_COMPACT=1
NO_LOG=1 "$1" legacy_worker 0
NO_LOG=1 "$1" legacy_worker 1
NO_LOG=1 "$1" observer 29
"$1" legacy_worker 0
"$1" legacy_worker 1
"$1" observer 29
MISS_TITLE=1 "$1" observer 29
GE_LOG_FAULT=4 "$1" observer 29
GE_AUDIT_TIMING=1 GE_AUDIT_FULL_FRAME=1 GE_AUDIT_STRESS=1 GE_AUDIT_MMIO_US=6 GE_AUDIT_API_US=10 GE_AUDIT_BLANK_US=1100 GE_NATIVE_PACE=500000 GE_AUDIT_CLOCK_US=1 GE_FORMAT_FAULT=1 "$1" observer 29
