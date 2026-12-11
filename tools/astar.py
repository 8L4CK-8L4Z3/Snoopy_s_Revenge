import heapq
from solver_path import W,H,DX,DY,inside
def successors(sx,sy,g,p,blink_passable=True):
    for dr in range(4):
        tx,ty=sx+DX[dr],sy+DY[dr]
        if not inside(tx,ty): continue
        i=ty*W+tx; c=g[i]
        if c==1:
            ng=bytearray(g); ng[i]=0; yield (sx,sy,bytes(ng),p,'b%d'%dr); continue
        npush=p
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
            cx,cy=bx,by
            while True:
                nx,ny=cx+DX[dr],cy+DY[dr]
                if inside(nx,ny) and g[ny*W+nx]==0 and not (nx==tx and ny==ty): cx,cy=nx,ny
                else: break
            ng=bytearray(g); ng[i]=0; ng[cy*W+cx]=2; ng=bytes(ng)
        else: continue
        yield (tx,ty,ng,npush,'m%d'%dr)

def birds_of(g): return [(i%W,i//W) for i in range(W*H) if g[i]==9]
def heur(sx,sy,g):
    b=birds_of(g)
    if not b: return 0
    d=sorted(abs(x-sx)+abs(y-sy) for x,y in b)
    return d[0]+ 8*(len(b)-1)

def astar(grid,start,blink_passable=True,limit=1500000,weight=2.0):
    g0=bytes(sum(([c for c in row] for row in grid),[]))
    s0=(start[0],start[1],g0,bytes(W*H))
    seen={s0:None}; cnt=0
    pq=[(weight*heur(start[0],start[1],g0),0,cnt,s0)]
    while pq:
        f,gc,_,st=heapq.heappop(pq)
        sx,sy,g,p=st
        for tx,ty,ng,np_,act in successors(sx,sy,g,p,blink_passable):
            ns=(tx,ty,ng,np_)
            if ns in seen: continue
            seen[ns]=(st,act)
            if 9 not in ng:
                path=[]; cur=ns
                while seen[cur] is not None: path.append(seen[cur][1]); cur=seen[cur][0]
                return path[::-1]
            cnt+=1
            if cnt>limit: return None
            heapq.heappush(pq,(gc+1+weight*heur(tx,ty,ng),gc+1,cnt,ns))
    return None
