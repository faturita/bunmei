#!/usr/bin/env python3
"""pngdump.py -- print an 8-bit RGBA, non-interlaced PNG as a character grid (one char per colour)."""
import sys, zlib, struct

def readpng(path):
    data = open(path, 'rb').read()
    pos, idat, w, h = 8, b'', 0, 0
    while pos < len(data):
        n, typ = struct.unpack('>I4s', data[pos:pos+8])
        body = data[pos+8:pos+8+n]
        if typ == b'IHDR':
            w, h, depth, ctype = struct.unpack('>IIBB', body[:10])
            assert depth == 8 and ctype == 6, 'only 8-bit RGBA'
        elif typ == b'IDAT':
            idat += body
        pos += 12 + n
    raw, stride, rows, prev = zlib.decompress(idat), w*4, [], bytearray(w*4)
    for y in range(h):
        f, line = raw[y*(stride+1)], bytearray(raw[y*(stride+1)+1:(y+1)*(stride+1)])
        for i in range(stride):
            a = line[i-4] if i >= 4 else 0
            b = prev[i]
            c = prev[i-4] if i >= 4 else 0
            if f == 1: line[i] = (line[i]+a) & 255
            elif f == 2: line[i] = (line[i]+b) & 255
            elif f == 3: line[i] = (line[i]+(a+b)//2) & 255
            elif f == 4:
                p = a+b-c; pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
                line[i] = (line[i]+(a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([tuple(line[x*4:x*4+4]) for x in range(w)])
        prev = line
    return w, h, rows

if __name__ == '__main__':
    w, h, rows = readpng(sys.argv[1])
    palette = {}
    for r in rows:
        print(''.join(palette.setdefault(p, '.#o+*x=%'[len(palette)] if len(palette) < 8 else '?') for p in r))
    for p, ch in palette.items(): print(ch, p)
