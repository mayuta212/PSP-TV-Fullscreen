#!/bin/sh
set -eu
cd "$(dirname "$0")"
[ -s .fix27_built ] && [ -s .fix27_inputs ] && [ -s PSPTVFullscreen.prx ] && [ -s diag/PSPTVFullscreenBoot.prx ] || {
  echo 'Run sh build_psp.sh successfully first (both FIX27 PRXs required).' >&2
  exit 1
}
inputs=$(mktemp)
trap 'rm -f "$inputs"' EXIT HUP INT TERM
sh build_inputs.sh > "$inputs"
cmp -s "$inputs" .fix27_inputs || { echo 'Source/build input mismatch; rebuild.' >&2; exit 1; }
python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib, os, tempfile

def digest(data):
    return hashlib.sha256(data).hexdigest()

prxs={'PSPTVFullscreen.prx':Path('PSPTVFullscreen.prx'),
      'PSPTVFullscreenBoot.prx':Path('diag/PSPTVFullscreenBoot.prx')}
receipt=Path('.fix27_built').read_text().splitlines()
expected=[f'{digest(p.read_bytes())}  {p.as_posix()}' for p in prxs.values()]
if receipt!=expected:
    raise SystemExit('Build receipt mismatch; run sh build_psp.sh again.')
payload={}
for name,p in prxs.items():
    data=p.read_bytes()
    # Basic header sanity only; not PSP runtime or authenticity verification.
    elf=(len(data)>=52 and data[:6]==b'\x7fELF\x01\x01' and
         int.from_bytes(data[18:20],'little')==8)
    wrapped=len(data)>=336 and data[:4]==b'~PSP'
    if not (elf or wrapped):
        raise SystemExit(f'Unexpected PRX header: {p}')
    if name=='PSPTVFullscreen.prx':payload[p.as_posix()]=data
for name in ['PSPTVFullscreen.cfg','README_EN.txt','README_JA.txt']:
    payload[name]=Path(name).read_bytes()
if [l.strip() for l in payload['PSPTVFullscreen.cfg'].splitlines() if l.strip() and not l.lstrip().startswith(b'#')]!=[b'filter=0',b'log=0']:
    raise SystemExit('Release requires default filter=0 and log=0.')
# Release whitelist.
# No local-replay declaration, no old experimental markers, no model-based grants.
payload['SHA256SUMS.txt']=''.join(f'{digest(data)}  {name}\n' for name,data in payload.items()).encode()
output=Path('../PSPTVFullscreen_v2.0.0.zip').resolve()
fd,temp=tempfile.mkstemp(prefix='.tester-',suffix='.zip',dir=output.parent)
os.close(fd)
try:
    with ZipFile(temp,'w',ZIP_DEFLATED) as z:
        for name,data in sorted(payload.items()):z.writestr(name,data)
    with ZipFile(temp) as z:
        if z.testzip() is not None or set(z.namelist())!=set(payload):
            raise SystemExit('Tester ZIP validation failed')
        for name,data in payload.items():
            if z.read(name)!=data:raise SystemExit(f'Archive mismatch: {name}')
    os.replace(temp,output)
finally:
    if os.path.exists(temp):os.unlink(temp)
print(output)
PY
