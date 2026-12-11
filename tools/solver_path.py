# Solver mirroring game.c rules (balls and time ignored; blink blocks are
# treated as passable because the player can wait for them to vanish).
from collections import deque
W,H=20,10
DX=[0,1,0,-1]; DY=[-1,0,1,0]
def inside(x,y): return 0<=x<W and 0<=y<H

def solve(grid, start, blink_passable=True, limit=900000):
    g0=bytes(sum(([c for c in row] for row in grid),[]))
    pushed0=bytes(W*H)
    s0=(start[0],start[1],g0,pushed0)
    seen={s0:None}; q=deque([(s0,0)])
    while q:
        (sx,sy,g,p),d=q.popleft()
        for dr in range(4):
            tx,ty=sx+DX[dr],sy+DY[dr]
            if not inside(tx,ty): continue
            i=ty*W+tx; c=g[i]
            ng=None; npush=p
            if c==1:   # break it (Snoopy stays where he is)
                ng=bytearray(g); ng[i]=0; ng=bytes(ng)
                st=(sx,sy,ng,p)
                if st not in seen:
                    seen[st]=((sx,sy,g,p),'b%d'%dr); q.append((st,d+1))
                continue
            if c==0: ng=g
            elif c==9:
                ng=bytearray(g); ng[i]=0; ng=bytes(ng)
            elif c==3: continue
            elif c==5:
                if not blink_passable: continue
                ng=g
            elif c==6:
                bx,by=tx+DX[dr],ty+DY[dr]
                if not inside(bx,by): continue
                bi=by*W+bx
                if g[bi]!=0 or (p[i]&(1<<dr)): continue
                ng=bytearray(g); ng[bi]=6; ng[i]=0; ng=bytes(ng)
                pp=bytearray(p); pp[bi]=p[i]|(1<<dr); pp[i]=0; npush=bytes(pp)
            elif c==2:
                bx,by=tx+DX[dr],ty+DY[dr]
                if not inside(bx,by) or g[by*W+bx]!=0: continue
                # slide to the end (Snoopy now stands at tx,ty)
                cx,cy=bx,by
                while True:
                    nx,ny=cx+DX[dr],cy+DY[dr]
                    if inside(nx,ny) and g[ny*W+nx]==0 and not (nx==tx and ny==ty): cx,cy=nx,ny
                    else: break
                ng=bytearray(g); ng[i]=0; ng[cy*W+cx]=2; ng=bytes(ng)
            else: continue
            st=(tx,ty,ng,npush)
            if st in seen: continue
            seen[st]=((sx,sy,g,p),'m%d'%dr)
            if 9 not in ng: 
                # reconstruct length
                path=[]; cur=st
                while seen[cur] is not None: path.append(seen[cur][1]); cur=seen[cur][0]
                return path[::-1]
            if len(seen)>limit: return None
            q.append((st,d+1))
    return None
