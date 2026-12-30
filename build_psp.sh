#!/bin/sh
set -eu
cd "$(dirname "$0")"
# A failed or interrupted build must not authorize packaging old binaries.
rm -f .fix27_built .fix27_inputs .fix23_built .fix23_inputs .fix22_built .fix22_inputs .fix21_built .fix21_inputs .fix20_built .fix20_inputs .fix19_built .fix19_inputs .fix18_built .fix18_inputs .fix17_built .fix17_inputs .fix16_built .fix16_inputs .fix15_built .fix15_inputs .fix13_built .fix14_built .fix14_inputs
if [ -z "${PSPDEV:-}" ] && [ -d "$HOME/pspdev/bin" ]; then
  PSPDEV="$HOME/pspdev"
fi
if [ -n "${PSPDEV:-}" ]; then
  export PSPDEV
  PATH="$PSPDEV/bin:$PATH"; export PATH
fi
if [ -z "${ARKROOT:-}" ] && [ -d "$HOME/ARK-4/common/include" ]; then
  ARKROOT="$HOME/ARK-4"
fi
if [ -n "${ARKROOT:-}" ] && [ -d "$ARKROOT/common/include" ]; then
  export ARKROOT
  C_INCLUDE_PATH="$ARKROOT/common/include${C_INCLUDE_PATH:+:$C_INCLUDE_PATH}"
  export C_INCLUDE_PATH
fi
if ! command -v psp-config >/dev/null || ! command -v psp-gcc >/dev/null; then
  echo 'PSPSDK not found. Set PSPDEV and PATH (see BUILD.md).' >&2
  exit 1
fi
before=$(mktemp)
after=$(mktemp)
receipt=$(mktemp .fix27_built.XXXXXX)
trap 'rm -f "$before" "$after" "$receipt"' EXIT HUP INT TERM
sh build_inputs.sh > "$before"
make clean
rm -f native.o
make
test -s PSPTVFullscreen.prx
sh build_boot.sh
test -s diag/PSPTVFullscreenBoot.prx
sh build_inputs.sh > "$after"
cmp -s "$before" "$after" || { echo 'Build inputs changed; rebuild.' >&2; exit 1; }
cp "$before" .fix27_inputs
sha256sum PSPTVFullscreen.prx diag/PSPTVFullscreenBoot.prx > "$receipt"
mv "$receipt" .fix27_built
cat .fix27_built
