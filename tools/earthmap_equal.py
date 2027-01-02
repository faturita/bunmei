#!/usr/bin/env python3
"""The Earth of tools/earthmap.py in the Equal Earth projection (Savric, Patterson, Jenny 2018).

Every tile covers the same area of the Earth, so Greenland has its real size next to Africa. Equal
Earth is 2.05 times wider than high and the map only 1.5, so it is stretched from north to south
until it fills the map: a stretch keeps the areas equal. Same crop (84N to 72S), same seam (170W).
The world gets narrower towards the poles: what is left at both sides is ocean.

Usage (the data is the one of tools/earthmap.py, see there):
  python3 tools/earthmap_equal.py [earthmap_equal.map] [--data tmp/earthdata]
  ./bunmei -mapsize 2 -loadmap earthmap_equal.map -faction Vikings
"""
import math
import sys
from bisect import bisect

import earthmap as e

A1, A2, A3, A4 = 1.340264, -0.081106, 0.000893, 0.003796
CENTER = 10.0                                   # The meridian in the middle: the seam is opposite.


def theta(lat):
    return math.asin(math.sqrt(3)/2*math.sin(math.radians(lat)))


def height(lat):
    t = theta(lat)
    return A1*t + A2*t**3 + A3*t**7 + A4*t**9


def halfwidth(lat):
    """Half the width of the world at this latitude, 1 at the equator."""
    t = theta(lat)
    return math.cos(t)*A1/(A1 + 3*A2*t**2 + 7*A3*t**6 + 9*A4*t**8)


TOP, BOTTOM = height(e.NORTH), height(e.NORTH - e.DLAT*e.H)


def latitude(row):
    """Of a (fractional) row, by bisection: height() only grows."""
    y = TOP - (TOP - BOTTOM)*row/e.H
    lo, hi = -90.0, 90.0
    for _ in range(40):
        mid = (lo + hi)/2
        lo, hi = (mid, hi) if height(mid) < y else (lo, mid)
    return lo


def tile(lon, lat):
    x = ((lon - CENTER + 180) % 360 - 180)/180*halfwidth(lat)
    row = int((TOP - height(lat))/(TOP - BOTTOM)*e.H)
    return max(0, min(e.H - 1, row)), min(e.W - 1, int((x + 1)/2*e.W))


def place(c):
    lat = latitude(c[0] + .5)
    return CENTER + 180*((c[1] + .5)/e.W*2 - 1)/halfwidth(lat), lat


def coverage(ringlist):
    """As earthmap.coverage(), the samples evenly spread on the map. Nothing outside of the world."""
    cover = {}
    for y in range(e.H*e.SUB):
        lat = latitude((y + .5)/e.SUB)
        wide = halfwidth(lat)
        cross = sorted(a[0] + (lat - a[1])*(b[0] - a[0])/(b[1] - a[1])
                       for ring, lo, hi in ringlist if lo <= lat <= hi
                       for a, b in zip(ring, ring[1:]) if (a[1] > lat) != (b[1] > lat))
        if not cross:
            continue
        for k in range(e.W*e.SUB):
            x = ((k + .5)/(e.W*e.SUB)*2 - 1)/wide
            if abs(x) < 1 and bisect(cross, (CENTER + 180*x + 180) % 360 - 180) % 2:
                c = (y//e.SUB, k//e.SUB)
                cover[c] = cover.get(c, 0) + 1/(e.SUB*e.SUB)
    return cover


# The coasts the sampling gets wrong in THIS projection, see earthmap.py.
DIG = e.DIG + [(37.0, 19.8), (-4.0, 52.3), (-7.3, 54.0), (-3.7, 50.6), (-76.5, 21.1), (118.6, 25.2), (-63.0, 76.8)]
FILL = [p for p in e.FILL if p not in ((-3.9, 50.6), (-8.0, 54.5), (-76.2, 21.4))] + [(-10.4, 54.0), (-79.1, 21.1)]

if __name__ == '__main__':
    e.tile, e.place, e.coverage, e.DIG, e.FILL = tile, place, coverage, DIG, FILL
    if len(sys.argv) == 1 or sys.argv[1].startswith('--'):
        sys.argv.insert(1, 'earthmap_equal.map')
    e.main()
