#!/bin/sh
# All build-relevant source inputs, in deterministic order.
set -eu
cd "$(dirname "$0")"
LC_ALL=C
export LC_ALL
for f in Makefile exports.exp *.h *.inc main.c native.c *.S build_psp.sh build_boot.sh build_inputs.sh diag/Makefile diag/exports.exp diag/*.h diag/boot.c; do
  sha256sum "$f"
done
