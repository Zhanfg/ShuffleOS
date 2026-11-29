"""Compare generated tone decodes against FFmpeg, allowing encoder delay."""
import array
import math
import sys

def load(path):
    a=array.array("h")
    with open(path,"rb") as f: a.frombytes(f.read())
    if sys.byteorder!="little": a.byteswap()
    return a

a,b=map(load,sys.argv[1:3])
rate,channels=map(int,sys.argv[3:])
assert abs(len(a)-len(b))<=3000*channels
# Interior, steady 997 Hz tone. Fit lag over one period and compare amplitude.
for c in range(channels):
    start=rate//3
    n=rate//8
    x=[a[(start+i)*channels+c] for i in range(n)]
    xx=sum(v*v for v in x)
    assert xx>1000*n
    best=0
    ratio=0
    for lag in range(-rate//997-2,rate//997+3):
        y=[b[(start+i+lag)*channels+c] for i in range(n)]
        yy=sum(v*v for v in y)
        if yy:
            corr=sum(u*v for u,v in zip(x,y))/math.sqrt(xx*yy)
            if corr>best: best,ratio=corr,math.sqrt(xx/yy)
    print(f"channel {c}: correlation {best:.6f}, amplitude ratio {ratio:.4f}")
    assert best>0.99 and 0.95<ratio<1.05
