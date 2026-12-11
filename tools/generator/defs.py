from curve import *

def L1():
    g=new(); corners(g,PLAIN,PLAIN,PLAIN,PLAIN)
    block(g,3,2,2,2)          # four pillars
    block(g,7,3,1,1)
    st=(9,4); return g,st,1,[]
def L2():
    g=new(); corners(g,BREAK1,BREAK1,BREAK1,BREAK1)
    block(g,4,3,2,1)
    block(g,8,2,2,1)
    block(g,6,4,1,2,v=1)      # a wall of breakable blocks beside the start
    st=(9,4); return g,st,1,[1]
def L3():
    g=new(); corners(g,CRATE,BREAK1,BREAK2,CRATE)
    block(g,5,3,2,1)
    block(g,9,2,2,1)
    block(g,7,4,1,2,v=1)
    st=(9,4); return g,st,1,[1,6]
def L4():
    g=new(); corners(g,SLIDE,CRATE,BREAK2,SLIDE)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    cell(g,4,5,1,sym=False); cell(g,15,4,1,sym=False)
    st=(9,5); return g,st,1,[1,6,2]
def L5():
    g=new(); corners(g,SLIDE,CRATE,TRAP,BREAK2)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    cell(g,9,6,3); cell(g,10,6,3)          # first traps, in plain sight
    cell(g,14,4,3); cell(g,5,5,3)
    st=(9,4); return g,st,1,[1,6,2]
def L6():
    g=new(); corners(g,BLINK2,SLIDE,CRATE,BREAK1)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    cell(g,8,5,3); cell(g,11,5,3); cell(g,4,4,3); cell(g,15,5,3)
    st=(9,4); return g,st,1,[1,6,2,5]
def L7():
    g=new(); corners(g,CRATE,BLINK1,SLIDE,BREAK2)
    block(g,6,3,1,3)
    block(g,9,2,2,1)
    block(g,9,7,2,1)
    cell(g,8,4,3); cell(g,11,5,3); cell(g,4,5,3); cell(g,15,4,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(10,5); return g,st,2,[1,6,2,5]
def L8():
    g=new(); corners(g,SLIDE_BREAK,CRATE_BREAK,BLINK2,SLIDE)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    block(g,3,4,1,1)
    cell(g,8,5,3); cell(g,11,4,3); cell(g,4,3,3); cell(g,15,6,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(9,4); return g,st,2,[1,6,2,5]
def L9():
    g=new(); corners(g,CRATE_BLINK,SLIDE_BREAK,SLIDE_BLINK,CRATE_BREAK)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    cell(g,8,5,3); cell(g,11,4,3); cell(g,4,4,3); cell(g,15,5,3); cell(g,12,2,3); cell(g,7,7,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(9,4); return g,st,2,[1,6,2,5]
def L10():
    g=new(); corners(g,SLIDE_BREAK,CRATE_BLINK,SLIDE_BLINK,CRATE_BREAK)
    # a fortress around the start: Snoopy must get out first
    for x in range(7,13): g[3][x]=4; g[6][x]=4
    for y in (4,5): g[y][7]=4; g[y][12]=4
    g[3][9]=1; g[6][10]=6; g[4][12]=1
    block(g,4,4,1,2)
    cell(g,5,2,3); cell(g,14,2,3); cell(g,5,7,3); cell(g,14,7,3); cell(g,3,5,3); cell(g,16,4,3)
    st=(9,4); return g,st,2,[1,6,2,5]
LEVELS=[L1,L2,L3,L4,L5,L6,L7,L8,L9,L10]
