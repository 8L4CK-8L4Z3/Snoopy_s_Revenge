import random,sys,time
import os; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,os.path.join(HERE,'..'))
from solver_path import solve as exhaustive,W,H
from astar import astar as solve

# ---------- corner gadgets, written for the TOP-LEFT corner ----------
PLAIN  = [(0,0,9)]
BREAK1 = [(0,0,9),(1,0,1),(0,1,1),(1,1,4)]
BREAK2 = [(0,0,9),(1,0,1),(2,0,1),(0,1,4),(1,1,4),(2,1,4)]
CRATE  = [(0,0,9),(2,0,4),(1,1,6),(0,2,4),(1,2,4)]
SLIDE  = [(0,0,9),(5,0,4),(0,1,4),(1,1,4),(2,1,4),(4,1,4),(5,1,4),(3,2,2),(6,2,4)]
TRAP   = [(0,0,9),(0,1,3),(1,1,3),(2,1,3),(3,1,3)]
BLINK1 = [(0,0,9),(1,0,5),(0,1,5),(1,1,4)]
BLINK2 = [(0,0,9),(1,0,5),(2,0,5),(0,1,4),(1,1,4),(2,1,4)]
# compounds: two mechanics in a row to reach one bird
SLIDE_BREAK = [(0,0,9),(1,0,1),(5,0,4),(0,1,4),(1,1,4),(2,1,4),(4,1,4),(5,1,4),(3,2,2),(6,2,4)]
CRATE_BREAK = [(0,0,9),(1,0,1),(2,0,4),(1,1,6),(0,2,4),(1,2,4)]
CRATE_BLINK = [(0,0,9),(1,0,5),(2,0,4),(1,1,6),(0,2,4),(1,2,4)]
SLIDE_BLINK = [(0,0,9),(1,0,5),(5,0,4),(0,1,4),(1,1,4),(2,1,4),(4,1,4),(5,1,4),(3,2,2),(6,2,4)]

def new(): return [[0]*W for _ in range(H)]
def put(g,pts,mx=0,my=0):
    for x,y,v in pts:
        g[9-y if my else y][19-x if mx else x]=v
def corners(g,tl,tr,bl,br):
    put(g,tl); put(g,tr,mx=1); put(g,bl,my=1); put(g,br,mx=1,my=1)
def block(g,x,y,w=1,h=1,v=4,sym=True):
    for j in range(h):
        for i in range(w):
            for (a,b) in ({(x+i,y+j),(19-x-i,y+j),(x+i,9-y-j),(19-x-i,9-y-j)} if sym else {(x+i,y+j)}):
                if g[b][a]==0: g[b][a]=v
def cell(g,x,y,v,sym=False):
    for (a,b) in ({(x,y),(19-x,y),(x,9-y),(19-x,9-y)} if sym else {(x,y)}):
        g[b][a]=v

def far_cells(g,st,n,seed,mind=8):
    rng=random.Random(seed)
    cs=[(x,y) for y in range(H) for x in range(W) if g[y][x]==0 and abs(x-st[0])+abs(y-st[1])>=mind and 2<=x<=17 and 2<=y<=7]
    return rng.sample(cs,n)

def show(g,st,balls):
    sym={0:'.',1:'b',2:'>',3:'X',4:'#',5:'~',6:'C',9:'B'}
    for y in range(H):
        print(''.join('S' if (x,y)==st else 'o' if (x,y) in balls else sym[g[y][x]] for x in range(W)))

def ablate(g,st,needs):
    res={}
    for t in needs:
        if t==5: r=exhaustive(g,st,blink_passable=False,limit=300000)
        else: r=exhaustive([[4 if c==t else c for c in row] for row in g],st,limit=300000)
        res[t]= 'YES' if r is None else 'NO'
    return res

# ---------- guards: the approach to a gate is itself locked ----------
def guarded(base, add): return base+add
CRATE_GB   = guarded(CRATE,[(2,2,4),(3,1,1)])      # reach the crate only after breaking (3,1)
CRATE_GBL  = guarded(CRATE,[(2,2,4),(3,1,5)])      # ... or after a blinker opens
SLIDE_GB   = guarded(SLIDE,[(1,2,4),(2,3,1)])      # the push spot is walled off by a breakable
SLIDE_GBL  = guarded(SLIDE,[(1,2,4),(2,3,5)])
CB_GB      = guarded(CRATE_BREAK,[(2,2,4),(3,1,1)])
SB_GB      = guarded(SLIDE_BREAK,[(1,2,4),(2,3,1)])
CBL_GB     = guarded(CRATE_BLINK,[(2,2,4),(3,1,1)])
SBL_GBL    = guarded(SLIDE_BLINK,[(1,2,4),(2,3,5)])
