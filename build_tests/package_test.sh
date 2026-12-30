#!/bin/sh
# Test only package plumbing with temporary synthetic header fixtures.
# No generated mock PRX is delivered, installed or represented as real.
set -eu
cd "$(dirname "$0")/.."
root=$(pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT HUP INT TERM
mkdir "$t/EXP21_FIX27"
cp -R "$root/." "$t/EXP21_FIX27/"
cd "$t/EXP21_FIX27"
rm -f .fix27_built .fix27_inputs PSPTVFullscreen.prx diag/PSPTVFullscreenBoot.prx
fail(){
  if "$@" > "$t/error.log" 2>&1; then
    echo "Unexpected success: $*" >&2; exit 1
  fi
}
fail sh package_release.sh
grep -q 'both FIX27 PRXs required' "$t/error.log"
echo 'PASS package rejects missing/currently unbuilt PRXs'
python3 - <<'PY'
from pathlib import Path
for i, name in enumerate(('PSPTVFullscreen.prx','diag/PSPTVFullscreenBoot.prx')):
    d=bytearray(336); d[:6]=b'\x7fELF\x01\x01';d[18:20]=(8).to_bytes(2,'little')
    d[-1]=i;Path(name).write_bytes(d)
PY
sh build_inputs.sh > .fix27_inputs
sha256sum PSPTVFullscreen.prx diag/PSPTVFullscreenBoot.prx > .fix27_built
# Deliberately leave a local declaration and old experiment marker in the
# test tree; the whitelist must keep both out of the distributed ZIP.
printf 'fixture-only\n' > PSPTVFullscreen_LOCAL_REPLAY.txt
touch PSPTVFullscreen_09G_EXPERIMENT.txt
sh package_release.sh > "$t/package.log"
python3 - <<'PY'
from zipfile import ZipFile
from hashlib import sha256
expected={'PSPTVFullscreen.prx','PSPTVFullscreen.cfg',
 'README_EN.txt','README_JA.txt','SHA256SUMS.txt'}
with ZipFile('../PSPTVFullscreen_v2.0.0.zip') as z:
    assert z.testzip() is None and set(z.namelist())==expected
    for line in z.read('SHA256SUMS.txt').decode().splitlines():
        d,n=line.split('  ',1);assert sha256(z.read(n)).hexdigest()==d
    assert not any('LOCAL_REPLAY' in n or 'EXPERIMENT' in n for n in z.namelist())
PY
echo 'PASS tester whitelist, all payload hashes, no local or old markers'
cp main.c "$t/main.orig"
printf '\n/* changed */\n' >> main.c
fail sh package_release.sh
grep -q 'Source/build input mismatch' "$t/error.log"
mv "$t/main.orig" main.c
echo 'PASS refuses changed source after build'
cp PSPTVFullscreen.prx "$t/prx.orig"
printf 'corruption' >> PSPTVFullscreen.prx
fail sh package_release.sh
grep -q 'Build receipt mismatch' "$t/error.log"
mv "$t/prx.orig" PSPTVFullscreen.prx
echo 'PASS refuses changed binary after build'
cp PSPTVFullscreen.prx "$t/prx.orig"
printf 'not a PRX' > PSPTVFullscreen.prx
sha256sum PSPTVFullscreen.prx diag/PSPTVFullscreenBoot.prx > .fix27_built
fail sh package_release.sh
grep -q 'Unexpected PRX header' "$t/error.log"
mv "$t/prx.orig" PSPTVFullscreen.prx
sha256sum PSPTVFullscreen.prx diag/PSPTVFullscreenBoot.prx > .fix27_built
echo 'PASS rejects invalid PRX header even when receipt matches'
cp PSPTVFullscreen.cfg "$t/cfg.orig"
printf 'filter=3\n' > PSPTVFullscreen.cfg
fail sh package_release.sh
grep -q 'default filter=0' "$t/error.log"
mv "$t/cfg.orig" PSPTVFullscreen.cfg
echo 'PASS tester configuration must be default'
mkdir "$t/bin" "$t/nohome"
ln -s "$(command -v dirname)" "$t/bin/dirname"
ln -s "$(command -v rm)" "$t/bin/rm"
fail env PATH="$t/bin" HOME="$t/nohome" PSPDEV= ARKROOT= /bin/sh build_psp.sh
grep -q 'PSPSDK not found' "$t/error.log"
test ! -e .fix27_built && test ! -e .fix27_inputs
fail sh package_release.sh
echo 'PASS interrupted/missing SDK build invalidates receipts'
