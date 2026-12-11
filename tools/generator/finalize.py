import sys,json,random
import os; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,os.path.join(HERE,'..'))
ROOT=os.path.abspath(os.path.join(HERE,'..','..'))
GAME=os.path.join(ROOT,'snoopy')
from defs2 import *
META=[("WOODSTOCK","Warm Up"),("LUCY","Break Time"),("LINUS","Crate Escape"),("SCHROEDER","Ice Slide"),
      ("PEPPERMINT","Danger Zone"),("BEAGLE","Now You See Me"),("MARCIE","Double Trouble"),
      ("SALLY","Chain Reaction"),("FRANKLIN","Locked Doors"),("CHARLIE","The Fortress")]
import glob,os
for f in glob.glob(GAME+'/levels/level*.txt'): os.remove(f)
for n,fn in enumerate(LEVELS,1):
    g,st,nb,needs=fn()
    if n>=4: g=json.load(open(HERE+f'/tuned/tuned_{n}.json'))
    r=solve(g,st); assert r, f"L{n} unsolvable"
    balls=far_cells(g,st,nb,n*7)
    rows=[]
    for y in range(H):
        row=''
        for x in range(W):
            c=g[y][x]
            if (x,y)==st: c=7
            elif (x,y) in balls: c=8
            row+=str(c)
        rows.append(row)
    pw,title=META[n-1]
    with open(GAME+f'/levels/level{n}.txt','w') as f:
        f.write(f"# Level {n}: {title}  (balls: {nb})\n{pw}\n{title}\n"+"\n".join(rows)+"\n")
    print(f"L{n} {pw:10s} {title:16s} balls={nb} solution={len(r)} actions")
    if n in (1,4,7,10): show(g,st,balls)
