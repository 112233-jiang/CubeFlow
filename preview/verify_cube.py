# -*- coding: utf-8 -*-
"""Compare decoded simulator screenshots against the reference cube model."""
import sys, json, subprocess, time
from decode_cube import decode

FACE_N = [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)]
AX = [0,0,1,1,2,2,0,1,2]; LAYER = [1,-1,1,-1,1,-1,0,0,0]
SIGN = [1,-1,-1,1,-1,1,-1,1,-1]
COL = ['r','l','u','d','f','b']

def build():
    st = []
    for f,(nx,ny,nz) in enumerate(FACE_N):
        if nx != 0: u,v = (0,1,0),(0,0,1)
        elif ny != 0: u,v = (1,0,0),(0,0,1)
        else: u,v = (1,0,0),(0,1,0)
        for a in (-1,0,1):
            for c in (-1,0,1):
                p = [nx+a*u[0]+c*v[0], ny+a*u[1]+c*v[1], nz+a*u[2]+c*v[2]]
                st.append([p, [nx,ny,nz], COL[f]])
    return st

def rot90(vec, ax, sign):
    x,y,z = vec
    if ax == 0:
        return [x, -z if sign>0 else z, y if sign>0 else -y]
    if ax == 1:
        return [z if sign>0 else -z, y, -x if sign>0 else x]
    return [-y if sign>0 else y, x if sign>0 else -x, z]

def move(st, col_idx, prime):
    ax, layer, sign = AX[col_idx], LAYER[col_idx], SIGN[col_idx] * (-1 if prime else 1)
    for s in st:
        if s[0][ax] == layer:
            s[0] = rot90(s[0], ax, sign)
            s[1] = rot90(s[1], ax, sign)

def visible(st):
    grid = {}
    for p,n,c in st:
        if n[0]+n[1]+n[2] <= 0.5:  # view 0
            continue
        if n[1] > 0.5: role,a,b = 't', p[0], p[2]
        elif n[0] > 0.5: role,a,b = 'r', p[1], p[2]
        else: role,a,b = 'l', p[0], p[1]
        grid.setdefault(role, {})[(a,b)] = c
    out = {}
    for role in 'trl':
        rows = []
        for a in (-1,0,1):
            rows.append(''.join(grid[role][(a,b)] for b in (-1,0,1)))
        out[role] = rows
    return out

def sim(*args):
    py = sys.executable
    r = subprocess.run([py, 'scripts/sim_http.py'] + [str(a) for a in args], capture_output=True, text=True)
    return r.stdout

def snap(name):
    sim('shot', 'preview/%s.png' % name)
    return decode('preview/%s.png' % name)

if __name__ == '__main__':
    seq = sys.argv[1:]  # button indexes U R F D L B M E S
    st = build()
    # bring view back to 0 via 4 right drags (each +1 quarter turn)
    sim('tap', 'cv_rst_hit'); sim('wait', 300)
    base = snap('v_base')
    print('base', base)
    ok = True
    for i, tok in enumerate(seq):
        idx = int(tok)
        # buttons U R F D L B M E S -> colour order R L U D F B
        col = [2, 0, 4, 3, 1, 5, 6, 7, 8][idx]
        sim('tap', 'cv_mv%d_hit' % idx); sim('wait', 350)
        move(st, col, False)
        exp = visible(st)
        got = snap('v_%02d' % i)
        good = (exp == got)
        ok = ok and good
        print('step %d move %s' % (i+1, 'URFDLBMES'[idx]), 'OK' if good else 'MISMATCH')
        if not good:
            print('  exp', exp)
            print('  got', got)
    print('ALL OK' if ok else 'FAILED')
