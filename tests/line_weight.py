"""Ideal GE pixel-center model. No analog/video chain or GE rounding."""
from fractions import Fraction as F
from math import sqrt, gcd
def measure(src,dst):
    w=[F(0)]*src
    for j in range(dst):
        t=F((2*j+1)*src,dst)-F(1,2)
        i=int(t)
        for p,v in ((i,1-(t-i)),(i+1,t-i)):
            assert 0<=v<=1 and 0<=p<2*src
            w[p//2]+=v
    assert sum(w)==dst
    return sqrt(sum((x-F(dst,src))**2 for x in w)/src)
for src,limit,best in [(480,720,720),(272,480,476)]:
    choices=range(limit-16,limit+1,2)
    values={n:measure(src,n) for n in choices}
    assert min(values,key=values.get)==best
    for n,v in values.items():
        print(src,n,src//gcd(src,n),round(v,6))
# Ideal sample phase relative to both passes of each half.
for y in range(476):
    b,j=divmod(y,238)
    assert 270*b+2*b+F((2*j+1)*272,476)==F((2*y+1)*272,476)
