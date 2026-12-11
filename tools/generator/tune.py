import sys,random,copy,json
import os; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,os.path.join(HERE,'..'))
from defs2 import *
TARGET={4:76,5:80,6:86,7:90,8:100,9:110,10:124}
def tune(n):
    g0,st,nb,needs=LEVELS[n-1]()
    import os
    if os.path.exists(HERE+f'/tuned/tuned_{n}.json') and n>=7: g0=json.load(open(HERE+f'/tuned/tuned_{n}.json'))
    base=len(solve(g0,st))
    best=(abs(base-TARGET[n]),g0,base)
    rng=random.Random(100+n)
    for attempt in range(400):
        g=copy.deepcopy(best[1]) if rng.random()<0.5 else copy.deepcopy(g0)
        for _ in range(rng.choice([1,2])):
            x=rng.randint(3,9); y=rng.randint(2,4); w=rng.choice([1,2]); h=rng.choice([1,2])
            if rng.random()<0.5: w,h=h,w
            # never touch gadget corners, the start, or its neighbours
            ok=all(not (abs(x+i-st[0])<=1 and abs(y+j-st[1])<=1) for i in range(w) for j in range(h))
            if not ok: continue
            block(g,x,y,w,h)
        r=solve(g,st)
        if r is None: continue
        d=abs(len(r)-TARGET[n])
        if d<best[0]: best=(d,g,len(r))
        if d<=2: break
    return best
n=int(sys.argv[1]); d,g,l=tune(n)
json.dump(g,open(HERE+f'/tuned/tuned_{n}.json','w')); print(f"L{n}: tuned to {l} actions (target {TARGET[n]})")
