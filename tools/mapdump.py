#!/usr/bin/env python3
"""Print a saved map (.map, mapio.cpp format) as ASCII and measure its rivers.

The map generator is easier to judge by looking at it than by reading it: this reads the
file saveMap() writes (savegame() writes saves/<name>.map next to every save, and simulate
writes saves/initmatch.sav.map right after generating the world) and draws it in text.

  ~ ocean    . land    # river    M river mouth (estuary on the ocean)    L lake

Then it prints the numbers that tell a river NETWORK from a river GRID:
  river%     river tiles over land tiles
  junctions  river tiles with 3 or 4 river neighbours (a real river joins, a grid crosses)
  blocks     2x2 squares that are all river (a river never fills an area)

Usage:
  python3 tools/mapdump.py [saves/initmatch.sav.map] [--noascii]
"""
import struct
import sys

OCEAN, LAND = 0, 1
RIVER, LAKE = 0xa0, 0xe0
MOUTHS = (0x02, 0x03, 0x04, 0x05)


def readmap(path):
    """Return {(lat,lon): (code, bioma)} from a mapio.cpp file."""
    cells = {}
    with open(path, 'rb') as f:
        data = f.read()
    p = 0
    while p < len(data):
        lat, lon, code, bioma, resource = struct.unpack_from('<5i', data, p); p += 20
        nrates, = struct.unpack_from('<Q', data, p); p += 8
        p += 4 * nrates                                   # stale rates of old files, ignored
        p += 16                                           # c_id, f_id, owners, improvements
        nvis, = struct.unpack_from('<Q', data, p); p += 8
        p += nvis                                         # one byte per faction of fog
        cells[(lat, lon)] = (code, bioma)
    return cells


def isriver(cells, c):
    return c in cells and cells[c][0] == LAND and (cells[c][1] & 0xf0) == RIVER


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    path = args[0] if args else 'saves/initmatch.sav.map'
    cells = readmap(path)
    lats = sorted({c[0] for c in cells})
    lons = sorted({c[1] for c in cells})

    if '--noascii' not in sys.argv:
        for lat in lats:
            row = []
            for lon in lons:
                code, bioma = cells[(lat, lon)]
                if code == OCEAN:
                    row.append('M' if bioma in MOUTHS else 'L' if bioma == LAKE else '~')
                else:
                    row.append('#' if (bioma & 0xf0) == RIVER else '.')
            print(''.join(row))

    # Neighbours do not wrap across the seam: good enough for counting.
    land = sum(1 for v in cells.values() if v[0] == LAND)
    rivers = [c for c in cells if isriver(cells, c)]
    junctions = 0
    blocks = 0
    for (lat, lon) in rivers:
        n = sum(isriver(cells, (lat + a, lon + b)) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        if n >= 3:
            junctions += 1
        if isriver(cells, (lat + 1, lon)) and isriver(cells, (lat, lon + 1)) and isriver(cells, (lat + 1, lon + 1)):
            blocks += 1
    mouths = sum(1 for v in cells.values() if v[0] == OCEAN and v[1] in MOUTHS)
    print(f"map {len(lats)}x{len(lons)}  land {land}  river {len(rivers)} ({100.0*len(rivers)/max(land,1):.1f}%)"
          f"  junctions {junctions}  2x2blocks {blocks}  mouths {mouths}")


if __name__ == '__main__':
    main()
