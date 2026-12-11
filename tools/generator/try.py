import sys,time
import os; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,os.path.join(HERE,'..'))
from defs2 import *
which=[int(a) for a in sys.argv[1:]] or range(1,11)
for n in which:
    g,st,nb,needs=LEVELS[n-1]()
    t=time.time()
    path=solve(g,st)
    balls=far_cells(g,st,nb,n)
    print(f"=== L{n}: solution {None if path is None else len(path)} actions ({time.time()-t:.1f}s)")
    show(g,st,balls)
    if path is not None and needs:
        ab=ablate(g,st,needs); print("mechanic required?",ab)
