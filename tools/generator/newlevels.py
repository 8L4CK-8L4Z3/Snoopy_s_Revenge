#!/usr/bin/env python3
"""newlevels.py - builds levels 11 and up from corner "gadgets".

A gadget is a little picture anchored in the top-left corner of the board
(the bird is at 0,0).  It is stamped into the four corners, mirrored.  '.'
means "leave this cell alone".  The result is written to levels/levelN.txt
and then checked with the C solver (make check).

Usage:  python3 tools/generator/newlevels.py        (rewrites levels 11+)
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
GAME = os.path.join(ROOT, 'snoopy')
W, H = 20, 10

SWAPX = str.maketrans('LR', 'RL')      # lasers turn when mirrored
SWAPY = str.maketrans('UD', 'DU')

def blank():
    return [['0'] * W for _ in range(H)]

def stamp(g, rows, corner):
    """corner: 'tl' 'tr' 'bl' 'br'"""
    fx = corner in ('tr', 'br')
    fy = corner in ('bl', 'br')
    for r, row in enumerate(rows):
        for c, ch in enumerate(row):
            if ch == '.':
                continue
            if fx: ch = ch.translate(SWAPX)
            if fy: ch = ch.translate(SWAPY)
            x = W - 1 - c if fx else c
            y = H - 1 - r if fy else r
            g[y][x] = ch

def overlay(g, rows):
    """rows: list of 20-char strings (fewer than 10 allowed, from the top);
    '.' leaves the cell alone"""
    for y, row in enumerate(rows):
        for x, ch in enumerate(row[:W]):
            if ch != '.':
                g[y][x] = ch

def put(g, x, y, ch, sym=False):
    g[y][x] = ch
    if sym:
        g[y][W - 1 - x] = ch.translate(SWAPX)
        g[H - 1 - y][x] = ch.translate(SWAPY)
        g[H - 1 - y][W - 1 - x] = ch.translate(SWAPX).translate(SWAPY)

def block(g, x, y, w, h, ch='4', sym=True):
    for j in range(h):
        for i in range(w):
            put(g, x + i, y + j, ch, sym)

# ---------------------------------------------------------------- gadgets
G = {
    'plain':      ["9"],
    'break':      ["91.", "44."],
    'tough':      ["9a.", "44."],
    'pit':        ["9p0.", "446."],               # crate at 2,1: push up, then left
    'lock':       ["9l.", "44."],
    'key_break':  ["k1.", "44."],
    'key_tough':  ["ka.", "44."],
    'door':       ["9d.", "44."],
    'plate_crate': ["w6.", "44."],                # push the crate left onto the plate
    'ice_doom':   ["94", "i4", "i0", "i4", "34"], # slide in: this bird must come last
    'crumb_loop': ["9fff.", "0fff.", "44444"],
    'tele_A':     ["9A4", "444"],
    'tele_B':     ["9B4", "444"],
    'tele_C':     ["9C4", "444"],
    'crumb_clock': ["cfff.", "0fff.", "44444"],   # a power-up at the end of a one-way loop
    'laser':      ["90000L", "444044"],            # run along the beam between flashes
    'patrol':     ["900004", "000004", "444044"],
}
PATROL_AT = {'patrol': [(2, 0)]}

def corners(g, tl, tr, bl, br):
    for name, c in ((tl, 'tl'), (tr, 'tr'), (bl, 'bl'), (br, 'br')):
        stamp(g, G[name], c)
        if name in PATROL_AT:                   # enemies are placed separately
            pass

def write(n, password, title, g, mods=None, comment=''):
    mods = mods or {}
    path = os.path.join(GAME, 'levels', f'level{n}.txt')
    with open(path, 'w') as f:
        f.write(f'# Level {n}: {title}  {comment}\n{password}\n{title}\n')
        for k, v in mods.items():
            f.write(f'@{k} {v}\n')
        for row in g:
            f.write(''.join(row) + '\n')

LEVELS = {}
def level(n):
    def deco(fn):
        LEVELS[n] = fn
        return fn
    return deco

# ----------------------------------------------------------------- levels
import random, subprocess, re

def base(sx=9, sy=4):
    g = blank()
    put(g, sx, sy, '7')
    return g

def pillars(g):
    block(g, 4, 2, 2, 2)
    block(g, 7, 4, 1, 2, '4', True)

def balls(g, *cells):
    for x, y in cells:
        put(g, x, y, '8')

@level(11)
def l11():
    g = base(); pillars(g); put(g, 9, 5, '6'); balls(g, (3, 3), (16, 6))
    corners(g, 'tough', 'tough', 'break', 'tough')
    return g, 'SHERMY', 'Tough Love', {}

@level(12)
def l12():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 11, 3, '2'); balls(g, (3, 3), (16, 6))
    corners(g, 'pit', 'tough', 'pit', 'break')
    return g, 'PIGPEN', 'Watch Your Step', {}

@level(13)
def l13():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 9, 0, '9'); put(g, 10, 9, '9')
    balls(g, (3, 3), (16, 6))
    corners(g, 'lock', 'key_break', 'key_tough', 'lock')
    return g, 'RERUN', 'Lock and Key', {}

@level(14)
def l14():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 9, 0, '9')
    balls(g, (3, 3), (16, 6))
    corners(g, 'door', 'plate_crate', 'tough', 'door')
    return g, 'FRIEDA', 'Pressure', {}

@level(15)
def l15():
    g = base(9, 6); pillars(g)
    for x in range(6, 14): put(g, x, 4, 'i')
    put(g, 9, 7, '6'); balls(g, (3, 3), (16, 6))
    corners(g, 'ice_doom', 'tough', 'break', 'pit')
    return g, 'VIOLET', 'Slippery Slope', {}

@level(16)
def l16():
    g = base(); pillars(g)
    for x in range(8, 13): put(g, x, 5, 'f')
    put(g, 9, 3, '6'); balls(g, (3, 3), (16, 6))
    corners(g, 'crumb_loop', 'tough', 'ice_doom', 'pit')
    return g, 'EUDORA', 'Thin Floor', {}

@level(17)
def l17():
    g = base(); pillars(g); put(g, 9, 5, '6')
    put(g, 12, 2, 'A'); put(g, 7, 6, 'B'); put(g, 13, 7, 'C')
    balls(g, (3, 3), (16, 6))
    corners(g, 'tele_A', 'tele_B', 'tele_C', 'tough')
    return g, 'SPIKE', 'Beam Me Up', {}

@level(18)
def l18():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 6, 7, 'k')
    balls(g, (3, 3), (16, 6)); put(g, 10, 2, 's')
    corners(g, 'break', 'tough', 'pit', 'lock')
    return g, 'OLAF', 'Bounce House', {}

@level(19)
def l19():
    g = base(); pillars(g); put(g, 9, 5, '6'); balls(g, (3, 3), (16, 6))
    corners(g, 'patrol', 'tough', 'patrol', 'pit')
    put(g, 2, 0, 'j'); put(g, 2, 9, 'j'); put(g, 9, 7, 'q')
    return g, 'ANDY', 'Red Baron', {}

@level(20)
def l20():
    g = base(); pillars(g); put(g, 9, 5, '6'); balls(g, (3, 3), (16, 6))
    put(g, 14, 0, 'D'); put(g, 5, 9, 'U')
    corners(g, 'laser', 'laser', 'tough', 'pit')
    return g, 'MOLLY', 'Laser Tag', {}

@level(21)
def l21():
    g = base(); pillars(g); put(g, 9, 5, '6'); balls(g, (3, 3), (16, 6))
    put(g, 9, 1, 'm'); put(g, 9, 8, 'n')
    corners(g, 'tough', 'pit', 'lock', 'key_break')
    return g, 'TRUFFLES', 'Hide and Seek', {}

@level(22)
def l22():
    g = base(); pillars(g); put(g, 9, 5, '6'); balls(g, (3, 3), (16, 6))
    put(g, 9, 9, '9')
    # shield inside a ring of traps, heart the same, both in laser lanes
    put(g, 9, 7, 'S')
    for x, y in ((8, 7), (10, 7), (9, 8)): put(g, x, y, '3')
    put(g, 15, 5, 'H')
    for x, y in ((14, 5), (16, 5), (15, 6)): put(g, x, y, '3')
    put(g, 6, 0, 'D'); put(g, 13, 9, 'U')
    corners(g, 'crumb_clock', 'laser', 'patrol', 'pit')
    put(g, 2, 9, 'j')
    return g, 'ROY', 'Risky Business', {}

@level(23)
def l23():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 9, 0, '9')
    put(g, 13, 5, 'A'); put(g, 10, 6, 's'); balls(g, (3, 3), (16, 6))
    corners(g, 'tele_A', 'key_tough', 'lock', 'pit')
    return g, 'LILA', 'Lights Out', {'fog': 3}

@level(24)
def l24():
    g = base(); pillars(g)
    for x in range(8, 12): put(g, x, 6, '5')
    balls(g, (3, 3), (16, 6)); put(g, 6, 5, 'j')
    corners(g, 'tough', 'pit', 'tough', 'break')
    return g, 'RAYMOND', 'Speed Run', {'time': 75, 'ballspeed': 160, 'blink': 1200, 'patrol': 250}

@level(25)
def l25():
    g = base(); pillars(g); put(g, 9, 5, '6')
    for x in range(6, 14): put(g, x, 6, 'i')
    balls(g, (3, 3), (16, 6))
    corners(g, 'ice_doom', 'tough', 'crumb_loop', 'pit')
    return g, 'PATTY', 'Upside Down', {'reverse': 1, 'time': 150}

@level(26)
def l26():
    g = base(); pillars(g); put(g, 9, 5, '6'); put(g, 11, 5, 'A')
    put(g, 6, 4, 'k'); put(g, 12, 4, 'a')
    put(g, 10, 7, 's'); balls(g, (3, 3), (16, 6)); put(g, 14, 0, 'D'); put(g, 5, 9, 'U')
    corners(g, 'tele_A', 'laser', 'patrol', 'ice_doom')
    put(g, 2, 9, 'j')
    return g, 'SNOOPY', "Snoopy's Revenge", {'fog': 4, 'time': 150, 'patrol': 300}

# ----------------------------------------------------------------- tuning
TARGET = {11: 105, 12: 110, 13: 115, 14: 120, 15: 125, 16: 130, 17: 135, 18: 140,
          19: 145, 20: 150, 21: 155, 22: 160, 23: 165, 24: 85, 25: 130, 26: 170}

def solve_len(n):
    """run the C solver; RETURN the solution length or None"""
    out = subprocess.run([os.path.join(ROOT, 'tools', 'solve_bin'), str(n)],
                         cwd=GAME, capture_output=True, text=True).stdout
    m = re.search(r'solved in\s+(\d+)', out)
    return int(m.group(1)) if m else None

def protected(g, n):
    """cells the tuner must leave alone: the corners, and anything special"""
    keep = set()
    for y in range(H):
        for x in range(W):
            near = [(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]
            if g[y][x] != '0':
                keep.update(p for p in near)
    for cx, cy, w, h in ((0, 0, 7, 6), (W - 7, 0, 7, 6), (0, H - 6, 7, 6), (W - 7, H - 6, 7, 6)):
        for y in range(cy, cy + h):
            for x in range(cx, cx + w):
                keep.add((x, y))
    return keep

def tune(n, g, pw, title, mods, seed=1):
    random.seed(seed + n)
    target = TARGET[n]
    write(n, pw, title, g, mods)
    best = solve_len(n)
    if best is None:
        print(f'level {n}: NOT SOLVABLE before tuning'); return False
    keep = protected(g, n)
    free = [(x, y) for y in range(H) for x in range(W) if g[y][x] == '0' and (x, y) not in keep]
    for _ in range(160):
        if best >= target:
            break
        x, y = random.choice(free)
        cells = [(x, y)]
        if random.random() < 0.6:                      # a short wall, not a single dot
            dx, dy = random.choice(((1, 0), (0, 1)))
            for k in range(1, random.randint(2, 3)):
                nx, ny = x + dx * k, y + dy * k
                if 0 <= nx < W and 0 <= ny < H and g[ny][nx] == '0' and (nx, ny) not in keep:
                    cells.append((nx, ny))
        old = [(cx, cy, g[cy][cx]) for cx, cy in cells]
        for cx, cy in cells: g[cy][cx] = '4'
        write(n, pw, title, g, mods)
        got = solve_len(n)
        if got is not None and got > best and got <= target + 12:
            best = got
        else:
            for cx, cy, ch in old: g[cy][cx] = ch
    write(n, pw, title, g, mods)
    print(f'level {n}: {title}: {best} actions (target {target})')
    return True

if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    only = [int(a) for a in args]
    do_tune = '--tune' in sys.argv
    for n, fn in sorted(LEVELS.items()):
        if only and n not in only:
            continue
        g, pw, title, mods = fn()
        if do_tune:
            tune(n, g, pw, title, mods)
        else:
            write(n, pw, title, g, mods)
            print(f'wrote level {n}: {title}')
