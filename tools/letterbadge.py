#!/usr/bin/env python3
"""letterbadge.py -- write a 15x15 work-overlay badge (assets/assets/map/*.png style): a blue
square with a letter cut out (transparent), same colour and box as mining.png/planting.png.

usage: tools/letterbadge.py <out.png> <letter>
"""
import sys, zlib, struct

BLUE = (85, 85, 139, 255)
# 5x7 glyphs, cut out at cols 5..9, rows 4..10 of the 11x11 square (rows/cols 2..12).
GLYPHS = {
    'L': ["#    ", "#    ", "#    ", "#    ", "#    ", "#    ", "#####"],
}

def badge(letter):
    px = [[(0, 0, 0, 0)] * 15 for _ in range(15)]
    for y in range(2, 13):
        for x in range(2, 13):
            px[y][x] = BLUE
    for gy, row in enumerate(GLYPHS[letter]):
        for gx, ch in enumerate(row):
            if ch == '#':
                px[4 + gy][5 + gx] = (0, 0, 0, 0)
    return px

def writepng(path, px):
    raw = b''.join(b'\x00' + bytes(c for p in row for c in p) for row in px)
    def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    ihdr = struct.pack('>IIBBBBB', len(px[0]), len(px), 8, 6, 0, 0, 0)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))

if __name__ == '__main__':
    writepng(sys.argv[1], badge(sys.argv[2]))
