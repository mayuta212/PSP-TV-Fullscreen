"""Print cumulative counter differences for EXP21 PSP log archives."""
import csv,sys,zipfile
from collections import defaultdict
from pathlib import PurePosixPath

def parse(raw):
    header,data=raw.decode('ascii').splitlines()
    if not header.startswith(('EXP21_FIX5 HEX ', 'EXP21_FIX6 HEX ', 'EXP21_FIX12 HEX ', 'EXP21_FIX13 HEX ', 'EXP21_FIX14 HEX ', 'EXP21_FIX15 HEX ', 'EXP21_FIX16 HEX ', 'EXP21_FIX17 HEX ', 'EXP21_FIX18 HEX ', 'EXP21_FIX19 HEX ', 'EXP21_FIX20 HEX ', 'EXP21_FIX21 HEX ', 'EXP21_FIX22 HEX ', 'EXP21_FIX23 HEX ', 'EXP21_FIX24 HEX ', 'EXP21_FIX25 HEX ', 'EXP21_FIX26 HEX ', 'EXP21_FIX27 HEX ')):raise ValueError('wrong version')
    keys=header.split()[2:];values=[int(x,16) for x in data.split()]
    if len(keys)!=len(values):raise ValueError('partial snapshot')
    d=dict(zip(keys,values))
    for k in ['queueSum','geSum','req','show','delay']:
        d[k]=(d[k+'Hi']<<32)+d[k+'Lo']
    d['clock']=(d['epoch']<<32)+d['us']
    return d

def intervals(rows):
    rows.sort(key=lambda d:d['seq'])
    for a,b in zip(rows,rows[1:]):
        sec=(b['clock']-a['clock'])/1e6
        if sec<=0:continue
        d={k:b[k]-a[k] for k in b}
        d['noQueueN']=d['timed']-d['queued']
        d['noQueueSum']=d['geSum']-d['queueSum']
        mixed=not (a['held'] and b['held']) or any(d[k] for k in ('entries','restores','fallback'))
        def mean(k,n):return round(d[k]/d[n]/1000,3) if d[n]>0 else ''
        mode='nearest' if b['cfg']==2 else 'hsharp' if b['sharp'] else 'bilinear'
        yield [b['seq'],mode,'transition' if mixed else 'active',round(sec,3),
               round(d['requests']/sec,2),round(d['confirms']/sec,2),
               mean('req','reqN'),mean('show','showN'),mean('geSum','timed'),mean('delay','confirms'),
               mean('queueSum','queued'),mean('noQueueSum','noQueueN'),d['overReuse'],d['overSlow'],
               *[d[k] for k in ('req38','show38','req55','show55','skipped','late','reused','geOver16','geOver33')]]

if __name__=='__main__':
    out=csv.writer(sys.stdout)
    out.writerow('archive run seq mode state seconds reqHz showHz reqMs showMs geMs delayMs queueObservedMs noQueueObservedMs overReuse overSlow req38 show38 req55 show55 skipped late reused geOver16 geOver33'.split())
    for file in sys.argv[1:]:
        groups=defaultdict(list)
        with zipfile.ZipFile(file) as z:
            for name in z.namelist():
                p=PurePosixPath(name)
                if not p.match('status??.txt'):continue
                try:groups[p.parent].append(parse(z.read(name)))
                except ValueError as e:print(name,e,file=sys.stderr)
        for run,rows in groups.items():
            for row in intervals(rows):out.writerow([file,run,*row])
