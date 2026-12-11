from defs import *
def L7():
    g=new(); corners(g,CRATE_GB,BLINK1,SLIDE_GB,BREAK2)
    block(g,6,3,1,3)
    block(g,9,2,2,1); block(g,9,7,2,1)
    cell(g,8,4,3); cell(g,11,5,3); cell(g,4,5,3); cell(g,15,4,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(10,5); return g,st,2,[1,6,2,5]
def L8():
    g=new(); corners(g,SLIDE_BREAK,CRATE_GBL,BLINK2,SLIDE_GB)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    block(g,3,4,1,1)
    cell(g,8,5,3); cell(g,11,4,3); cell(g,4,3,3); cell(g,15,6,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(9,4); return g,st,2,[1,6,2,5]
def L9():
    g=new(); corners(g,CBL_GB,SB_GB,SBL_GBL,CB_GB)
    block(g,6,4,1,2)
    block(g,9,3,2,1)
    cell(g,8,5,3); cell(g,11,4,3); cell(g,4,4,3); cell(g,15,5,3); cell(g,12,2,3); cell(g,7,7,3)
    cell(g,9,5,1); cell(g,10,4,1)
    st=(9,4); return g,st,2,[1,6,2,5]
def L10():
    g=new(); corners(g,SB_GB,CBL_GB,SBL_GBL,CB_GB)
    for x in range(7,13): g[3][x]=4; g[6][x]=4          # fortress around the start
    for y in (4,5): g[y][7]=4; g[y][12]=4
    g[3][9]=1; g[6][10]=6; g[4][12]=1; g[5][7]=1   # four doors: up, right, left (breakable), down (a decoy crate)
    block(g,4,4,1,2)
    cell(g,5,2,3); cell(g,14,2,3); cell(g,5,7,3); cell(g,14,7,3); cell(g,3,5,3); cell(g,16,4,3)
    st=(9,4); return g,st,2,[1,6,2,5]
LEVELS=LEVELS[:6]+[L7,L8,L9,L10]
