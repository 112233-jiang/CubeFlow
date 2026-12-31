# -*- coding: utf-8 -*-
import sys, math
from PIL import Image

CX, CY, S = 205.0, 201.0, 55.0
SQ2, SQ6 = math.sqrt(2), math.sqrt(6)
FACE_N = {'r':(1,0,0),'l':(-1,0,0),'u':(0,1,0),'d':(0,-1,0),'f':(0,0,1),'b':(0,0,-1)}
ROLES = {'t':((0,1,0),(1,0,0),(0,0,1)),'r':((1,0,0),(0,1,0),(0,0,1)),'l':((0,0,1),(1,0,0),(0,1,0))}
COLORS = {'r':(0xE2,0x3A,0x30),'l':(0xFF,0x8A,0x1C),'u':(0xF5,0xF4,0xEE),'d':(0xFF,0xD0,0x2B),'f':(0x22,0xAD,0x58),'b':(0x2B,0x7D,0xF0)}

def proj(x,y,z):
    return (CX + S*(x - z)/SQ2, CY + S*(x - 2*y + z)/SQ6)

def classify(rgb):
    best, bd = '?', 1e9
    for k,c in COLORS.items():
        d = sum((a-b)**2 for a,b in zip(rgb,c))
        if d < bd: bd, best = d, k
    return best if bd < 8000 else '?'

def decode(path):
    im = Image.open(path).convert('RGB')
    out = {}
    for rk,(n,u,v) in ROLES.items():
        grid = []
        for a in (-1,0,1):
            row = ''
            for b in (-1,0,1):
                p = [1.5*n[i] + a*u[i] + b*v[i] for i in range(3)]
                x,y = proj(*p)
                rgb = im.getpixel((int(round(x)), int(round(y))))
                row += classify(rgb)
            grid.append(row)
        out[rk] = grid
    return out

if __name__ == '__main__':
    for p in sys.argv[1:]:
        d = decode(p)
        print(p, '| top:', d['t'], '| right:', d['r'], '| left:', d['l'])
