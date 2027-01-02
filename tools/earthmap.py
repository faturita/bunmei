#!/usr/bin/env python3
"""Write the Earth as a mapsize 2 map (144x96), in the .map format of src/mapio.cpp.

Land, lakes, rivers, mountain ranges and deserts come from Natural Earth (1:50m, public domain);
the other biomas from the climate boxes below. Always writes the same map for the same SEED.

Projection: 2.5 degrees of longitude and 1.625 of latitude per tile (right proportions around 50
degrees). From 84N to 72S: Antarctica is only a strip, because factions start on random land tiles.
The seam is at 170W, in the Bering Strait. The tile (0,0) is at 10E 6N.

Get the data (16 MB) first:
  mkdir -p tmp/earthdata; cd tmp/earthdata
  for f in land lakes rivers_lake_centerlines geography_regions_polys glaciated_areas; do
    curl -O https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_50m_$f.geojson; done

Usage:
  python3 tools/earthmap.py [earthmap.map] [--data tmp/earthdata]
  ./bunmei -mapsize 2 -loadmap earthmap.map -faction Vikings

Fails (exit 1) when a strait is closed, an isthmus is open or an island touches the mainland.
"""
import json
import random
import struct
import sys
from collections import deque

W, H, SUB = 144, 96, 8                          # Tiles, and samples per tile side.
WEST, DLON, NORTH, DLAT = -170.0, 2.5, 84.0, 1.625
SEED = 2027

OCEAN, LAND = 0, 1
ARCTIC, DESERT, FOREST, GRASS, HILLS, JUNGLE = 0x20, 0x30, 0x40, 0x50, 0x60, 0x70
MOUNTAINS, PLAINS, RIVER, SWAMP, TUNDRA, SEA, LAKE = 0x80, 0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0
MOUTH = {(0, -1): 2, (1, 0): 3, (0, 1): 4, (-1, 0): 5}     # Side where its river is: W, S, E, N.

# (west, east, south, north, bioma): the last box that contains the tile wins.
CLIMATE = [
    # North America
    (-170, -50, 7, 60, GRASS), (-170, -50, 60, 84, TUNDRA), (-162, -124, 60, 67, FOREST),
    (-125, -98, 53, 64, FOREST), (-98, -54, 46, 57, FOREST), (-140, -114, 42, 60, FOREST),
    (-114, -96, 30, 53, PLAINS), (-96, -81, 37, 46, GRASS), (-81, -66, 37, 47, FOREST),
    (-96, -75, 30, 37, GRASS), (-83, -79, 24, 30, SWAMP), (-119, -104, 24, 37, DESERT),
    (-124, -119, 32, 42, PLAINS), (-105, -96, 15, 25, PLAINS), (-95, -77, 7, 21.5, JUNGLE),
    (-85, -60, 17.5, 24, GRASS),
    # South America
    (-82, -34, -56, 13, GRASS), (-73, -62, 5, 11, PLAINS), (-78, -47, -12, 5, JUNGLE),
    (-62, -50, 1, 8, JUNGLE), (-60, -43, -20, -12, PLAINS), (-46, -34, -15, -3, PLAINS),
    (-42, -37, -22, -12, JUNGLE), (-64, -57, -28, -18, PLAINS), (-59, -55, -20, -16, SWAMP),
    (-72, -62, -52, -38, PLAINS), (-76, -71.5, -54, -37, FOREST), (-72, -67, -30, -17, DESERT),
    (-82, -76, -16, -5, DESERT), (-76, -62, -57, -52, TUNDRA),
    # Africa
    (-18, 52, -36, 38, PLAINS), (-18, 38, 17, 31.5, DESERT), (-18, 40, 7, 12, GRASS),
    (-14, 10, 4, 8, JUNGLE), (8, 30, -5, 5, JUNGLE), (29, 32, 6, 10, SWAMP), (41, 52, 1, 12, DESERT),
    (13, 35, -14, -6, GRASS), (11, 17, -30, -15, DESERT), (18, 25, -28, -20, DESERT),
    (25, 33, -35, -24, GRASS), (46.5, 51, -26, -12, JUNGLE),
    # Europe
    (-12, 60, 42, 60, GRASS), (-10, 3, 36, 43, PLAINS), (11, 25, 46, 53, FOREST), (4, 62, 56, 67, FOREST),
    (4, 62, 67, 72, TUNDRA), (24, 30, 51, 53.5, SWAMP), (32, 60, 44, 53, PLAINS), (13, 27, 36, 43, HILLS),
    (26, 46, 36, 42, PLAINS), (-8, -2, 56, 60, HILLS), (-25, -12, 62, 67, TUNDRA),
    # Asia
    (34, 60, 12, 33, DESERT), (42, 48, 30, 37, GRASS), (48, 63, 25, 37, DESERT), (50, 76, 37, 46, DESERT),
    (60, 90, 46, 55, PLAINS), (60, 142, 53, 67, FOREST), (68, 80, 58, 64, SWAMP), (60, 190, 67, 84, TUNDRA),
    (142, 190, 61, 72, TUNDRA), (135, 165, 48, 61, FOREST), (88, 118, 46, 51, PLAINS), (90, 112, 40, 46, DESERT),
    (118, 136, 41, 53, GRASS), (76, 100, 36, 43, DESERT), (78, 102, 28, 36, TUNDRA), (104, 123, 33, 41, PLAINS),
    (102, 123, 21, 33, GRASS), (124, 146, 31, 46, FOREST), (68, 90, 7, 31, PLAINS), (76, 90, 23, 29, GRASS),
    (69, 75, 24, 30, DESERT), (91, 110, 8, 24, JUNGLE), (94, 156, -11, 8, JUNGLE), (116, 128, 5, 20, JUNGLE),
    # Oceania
    (112, 154, -40, -11, DESERT), (122, 142, -18, -11, PLAINS), (142, 147, -19, -10, JUNGLE),
    (145, 154, -38, -20, GRASS), (138, 148, -39, -32, PLAINS), (114, 120, -35, -31, PLAINS),
    (143, 149, -44, -40, FOREST), (165, 180, -48, -34, GRASS),
    # Ice
    (-125, -60, 74, 84, ARCTIC), (-74, -10, 59.5, 84, ARCTIC), (-25, -12, 62, 67, TUNDRA), (10, 190, 76, 84, ARCTIC),
    (-170, 190, -90, -60, ARCTIC),
]

# Ranges that are hills, not mountains, in the game's scale.
LOW = {'Ural Mountains', 'Appalachian Mountains', 'Great Dividing Range', 'Western Ghats', 'Eastern Ghats',
       'Vindhya Range', 'Satpura Range', 'Serra do Mar', 'Serra Geral', 'Serra da Mantiquiera', 'Guiana Highlands',
       'Greater Khingan', 'Lesser Khingan', 'Wuyi Mountains', 'Nanling Mountains', 'Dabie Mountains',
       'Central Highlands', 'Annamite Range', 'Muchinga Mountains', 'Siwalik Hills', 'Sierra Morena', 'Khasi Hills',
       'Yablonoi Mountains', 'Torngat Mountains', 'Salt Range', 'Dângrêk Mountains', 'Dalou Mountains',
       'Taihang Mountains', 'Lüliang Mountains', 'Kuhrud Mountains'}
NOTDESERT = {'Punjab', 'Caatinga'}

# Small coasts the sampling gets wrong, as (lon, lat) points.
DIG = [(-6.2, 36.0), (-3.7, 35.8), (28.7, 40.6), (26.2, 40.0), (11.2, 56.5), (11.2, 58.0), (11.2, 54.9), (13.7, 55.0), (43.3, 12.6),
       (56.5, 26.6), (1.2, 50.8), (-1.2, 50.0), (3.7, 51.8), (-5.5, 53.9), (-5.5, 52.3), (101.2, 2.6), (103.8, 1.1), (105.9, -5.9),
       (142.3, -10.0), (-168.7, 65.8), (130.0, 34.5), (141.2, 45.8), (141.3, 51.6), (174.3, -41.2), (-66.0, 46.0),
       (1.2, 36.1), (26.2, 40.9), (43.7, 14.9), (58.7, 26.3), (-71.2, 63.7), (-66.2, 81.6), (-71.2, 78.3), (-68.7, 78.3), (1.2, 52.3), (-1.2, 49.1),
       (101.2, 5.2), (101.2, 3.6), (78.7, 8.4), (81.2, 8.4)]
FILL = [(32.4, 30.5), (34.2, 30.5), (-79.9, 9.0), (-81.2, 10.0), (-82.0, 8.6), (-83.9, 10.0), (-85.5, 12.0), (99.0, 9.5), (99.0, 11.0), (103.7, 5.2), (103.7, 3.6), (80.7, 7.3),
        (-77.3, 18.1), (-66.4, 18.3), (-155.6, 19.7), (14.2, 37.5), (9.0, 40.1), (9.1, 42.2), (33.2, 35.1), (24.9, 35.2),
        (121.0, 23.8), (110.0, 19.2), (-1.5, 52.5), (-1.5, 54.0), (-3.9, 57.0), (-3.9, 50.6), (-8.0, 53.0), (-8.0, 54.5), (178.0, -17.8),
        (165.6, -21.3), (55.5, -21.1), (-25.5, 37.8), (-15.6, 28.1), (-59.0, -51.7), (-91.0, -0.5), (125.0, -9.0), (9.2, 55.9),
        (-81.2, 23.1), (-76.2, 21.4), (171.3, -43.0), (168.8, -45.0), (173.8, -39.5)]
LAKES = [(-87.5, 47.6), (-90.0, 47.3), (-87.0, 43.9), (-87.0, 42.3), (-82.3, 44.8), (-81.2, 42.2), (-77.8, 43.6), (-98.0, 52.5),
         (-114.0, 61.7), (-121.0, 66.0), (33.0, -1.0), (29.6, -6.0), (34.5, -12.0), (107.9, 53.5), (109.0, 54.8), (60.0, 45.0),
         (74.5, 46.2), (31.4, 60.9), (-69.4, -15.8), (14.1, 13.1), (-85.5, 11.5)]
NOTLAKES = [(-85.5, 11.5)]                      # Lake Nicaragua would cut Central America.

# Names of the river's centerlines, where it reaches the sea (lon, lat), and a box that holds them.
RIVERS = [
    (['Nile', 'White Nile', 'Mountain Nile', 'Albert Nile', 'Victoria Nile'], (31, 32.3)),
    (['Blue Nile', 'Abay'], None),
    (['Congo', 'Lualaba'], (11.5, -6)), (['Niger'], (6, 3.5)), (['Zambezi'], (37.5, -18.9)),
    (['Orange'], (15.5, -28.6)),
    (['Amazonas', 'Ucayali'], (-48.8, 0.5)), (['Madeira', 'Mamoré'], None), (['Negro'], None),
    (['Orinoco'], (-60, 9.3)), (['São  Francisco'], (-35.5, -10.5)), (['Paraná'], (-56.8, -35.2)),
    (['Mississippi'], (-89, 28.5)), (['Missouri'], None), (['Ohio'], None), (['Rio Grande'], (-96.5, 25.9)),
    (['Colorado'], (-114, 30.5)), (['Columbia'], (-125.3, 46.2)), (['Yukon'], (-166, 62.6)),
    (['Mackenzie', 'Slave', 'Peace'], (-135, 70)), (['St. Lawrence'], (-65, 49.3)),
    (['Saskatchewan', 'North Saskatchewan', 'Nelson'], None),
    (['Danube'], (30.5, 44.8)), (['Rhine', 'Rhein'], (3.5, 52.3)), (['Volga'], (48.5, 44.8)),
    (['Dnieper', 'Dnepre'], (31.5, 45.8)), (['Loire'], (-3, 47)), (['Tagus', 'Tajo'], (-10, 38.7)), (['Vistula'], (19, 55)),
    (['Severnaya Dvina', 'Sukhona'], (39.5, 65.5)), (['Pechora'], (54, 69)),
    (['Ob'], (73, 69)), (['Irtysh', 'Ertis'], None), (['Yenisey', 'Verkhniy Yenisey'], (81, 72.5)),
    (['Lena'], (127, 73.5)), (['Aldan'], None), (['Kolyma'], (161, 70)), (['Amur', 'Ergun'], (141, 53)),
    (['Tigris', 'Dicle'], (48.8, 29.5)), (['Euphrates', 'Firat', 'Al Furat'], None), (['Indus'], (67, 23.5)),
    (['Ganges'], (90, 21)), (['Brahmaputra', 'Dihang', 'Damqogkanbab'], None), (['Ayeyarwady'], (95, 15)),
    (['Mekong'], (106.5, 9)), (['Yangtze', 'Tongtian'], (122.5, 31.5)), (['Huang', 'Yellow'], (119.5, 38)),
    (['Xi', 'Xun', 'Hongshui'], (113.5, 21.5)), (['Syr Darya'], (60.5, 46)), (['Amu  Darya'], (60, 43.8)),
    (['Murray', 'Darling', 'Barwon'], (138.7, -35.8)),
]

# The table of initResources() (tiles.cpp), with the ones that belong to a part of the world apart.
MARBLE, CARBON, IRON, COPPER, GOLD, DOE, FISH, GAME, GEMS, HORSE, CATTLE, OASIS, OIL, SEAL, GEOSHIELD = range(0x100, 0x10f)
SILVER, WHALES, ELEPHANTS, SILK, GRAPES, SPICES, GUNPOWDER, SUGAR, TOBACCO, COTTON, URANIUM, LITIUM, ALUMINIUM, HELIUM3 = range(0x10f, 0x11d)
BYBIOMA = {
    ARCTIC: [MARBLE, GEMS, OIL, SEAL], DESERT: [OASIS, LITIUM, OIL], FOREST: [GAME, GUNPOWDER, DOE],
    GRASS: [MARBLE, CARBON, IRON, COPPER, GOLD, DOE, GAME, HORSE, CATTLE, COTTON, TOBACCO, GEOSHIELD],
    HILLS: [MARBLE, CARBON, IRON, COPPER, GOLD, GEMS, OIL, GRAPES, GEOSHIELD],
    JUNGLE: [IRON, GOLD, GEMS, SILK, SPICES, GUNPOWDER, SUGAR, OIL],
    MOUNTAINS: [MARBLE, CARBON, IRON, COPPER, GOLD, SILVER, GEMS, OIL, URANIUM, ALUMINIUM, GEOSHIELD],
    PLAINS: [DOE, GAME, HORSE, OIL, GEOSHIELD, CATTLE, ELEPHANTS], RIVER: [FISH],
    SWAMP: [GOLD, GEMS, HELIUM3, OIL, GUNPOWDER], TUNDRA: [MARBLE, COPPER, GOLD, GEMS, OIL, SEAL],
    SEA: [FISH, WHALES, OIL],
}
# Only inside these boxes (west, east, south, north).
ONLY = {ELEPHANTS: [(-18, 52, -36, 17), (68, 110, 5, 30)], SILK: [(68, 130, 5, 42)],
        SPICES: [(68, 156, -11, 25), (38, 52, -26, 0)]}
# The places known for them: (lon, lat, resource).
FAMOUS = [
    (48, 27, OIL), (50, 24, OIL), (45, 31, OIL), (53, 30, OIL), (50, 29, OIL), (70, 61, OIL), (-148, 69, OIL), (-97, 32, OIL), (-92, 27.5, OIL),
    (-68, 9, OIL), (3, 58, OIL), (18, 28, OIL), (6, 30, OIL), (27, -26, GOLD), (29, -28, GEMS), (-120, 38, GOLD), (-140, 64, GOLD),
    (122, -30, GOLD), (-44, -20, GOLD), (-66, -20, SILVER), (-102, 23, SILVER), (-70, -24, COPPER), (-68, -22, LITIUM), (27, -12, COPPER),
    (119, -23, IRON), (20, 67.5, IRON), (-91, 48, IRON), (-50, -7, IRON), (7, 51, CARBON), (-80, 39, CARBON), (112, 38, CARBON),
    (38, 48, CARBON), (134, -24, URANIUM), (8, 18, URANIUM), (68, 46, URANIUM), (11, 44, MARBLE), (23, 39, MARBLE), (2, 45, GRAPES),
    (-4, 41, GRAPES), (12, 42, GRAPES), (-68, -34, GRAPES), (-121, 37, GRAPES), (110, 32, SILK), (115, 29, SILK), (128, -3, SPICES),
    (113, -1, SPICES), (77, 10, SPICES), (80.7, 7.3, SPICES), (36, -3, ELEPHANTS), (22, -18, ELEPHANTS), (78, 20, ELEPHANTS), (102, 16, ELEPHANTS),
    (105, 47, HORSE), (65, 50, HORSE), (45, 48, HORSE), (48, 22, HORSE), (-100, 42, HORSE), (-60, -36, CATTLE), (-98, 36, CATTLE),
    (-55, -30, CATTLE), (148, -28, CATTLE), (-77, 22, SUGAR), (-38, -9, SUGAR), (-78, 36, TOBACCO), (-80, 22, TOBACCO), (-88, 33, COTTON),
    (30.5, 27, COTTON), (74, 20, COTTON), (26, 27, OASIS), (4, 24, OASIS), (14, 21, OASIS), (-60, 50, WHALES), (-30, 62, WHALES),
    (-20, -55, WHALES), (160, -60, WHALES), (-50, 46, FISH), (140, 36.5, FISH), (-79, -12, FISH),
]


def name(feature):
    p = {k.lower(): v for k, v in feature['properties'].items()}
    return p.get('name_en') or p.get('name') or '', p.get('name') or '', p.get('featurecla')


def features(data, file):
    with open(f'{data}/ne_50m_{file}.geojson') as f:
        return json.load(f)['features']


def rings(geometry):
    polys = geometry['coordinates'] if geometry['type'] == 'MultiPolygon' else [geometry['coordinates']]
    return [r for poly in polys for r in poly]


def coverage(ringlist):
    """{(row, col): share of the tile inside the polygons}, by scanlines (even-odd)."""
    cover = {}
    for y in range(H*SUB):
        lat = NORTH - DLAT*(y + .5)/SUB
        cross = []
        for ring, lo, hi in ringlist:
            if not lo <= lat <= hi:
                continue
            for a, b in zip(ring, ring[1:]):
                if (a[1] > lat) != (b[1] > lat):
                    cross.append(a[0] + (lat - a[1])*(b[0] - a[0])/(b[1] - a[1]))
        cross.sort()
        for west, east in zip(cross[::2], cross[1::2]):
            k = int((west + 180)*SUB/DLON + .5)
            while (k + .5)*DLON/SUB - 180 < east:
                lon = (k + .5)*DLON/SUB - 180
                if lon >= west:
                    c = tile(lon, lat)
                    cover[c] = cover.get(c, 0) + 1/(SUB*SUB)
                k += 1
    return cover


def polygons(feats):
    return coverage([(r, min(p[1] for p in r), max(p[1] for p in r)) for f in feats for r in rings(f['geometry'])])


def tile(lon, lat):
    return max(0, min(H - 1, int((NORTH - lat)//DLAT))), int((lon - WEST)//DLON) % W


def place(c):
    """(lon, lat) of the centre of a tile, lon in -170..190 as in CLIMATE."""
    return WEST + DLON*(c[1] + .5), NORTH - DLAT*(c[0] + .5)


def step(c, d):
    """One tile away. Past a pole the longitude is mirrored, as MapSpheroid::worldStep()."""
    row, col = c[0] + d[0], (c[1] + d[1]) % W
    return (c[0], W - 1 - col) if not 0 <= row < H else (row, col)


SIDES = [(0, -1), (1, 0), (0, 1), (-1, 0)]


def body(code, start, sides=SIDES):
    seen, todo = {start}, deque([start])
    while todo:
        c = todo.popleft()
        for d in sides:
            n = step(c, d)
            if n not in seen and code[n] == code[start]:
                seen.add(n)
                todo.append(n)
    return seen


def inside(boxes, lon, lat):
    return any(w <= lon <= e and s <= lat <= n for w, e, s, n in boxes)


def main():
    args = sys.argv[1:]
    data = 'tmp/earthdata'
    if '--data' in args:
        i = args.index('--data')
        data = args[i + 1]
        del args[i:i + 2]
    out = args[0] if args else 'earthmap.map'
    rnd = random.Random(SEED)
    cells = [(r, c) for r in range(H) for c in range(W)]

    # ---- Land, sea and lakes ----
    cover = polygons(features(data, 'land'))
    code = {c: LAND if cover.get(c, 0) >= .45 else OCEAN for c in cells}
    for p in DIG:
        code[tile(*p)] = OCEAN
    for p in FILL:
        code[tile(*p)] = LAND
    lakes = {tile(*p) for p in LAKES} - {tile(*p) for p in NOTLAKES}
    for c in lakes:
        code[c] = OCEAN

    # ---- Biomas ----
    regions = features(data, 'geography_regions_polys')
    high = polygons([f for f in regions if name(f)[2] == 'Range/mtn' and name(f)[0] not in LOW])
    low = polygons([f for f in regions if name(f)[2] == 'Range/mtn' and name(f)[0] in LOW])
    dry = polygons([f for f in regions if name(f)[2] == 'Desert' and name(f)[0] not in NOTDESERT])
    ice = polygons(features(data, 'glaciated_areas'))
    bioma = {}
    for c in cells:
        if code[c] == OCEAN:
            bioma[c] = SEA
            continue
        lon, lat = place(c)
        jlon, jlat = lon + rnd.uniform(-1.5, 1.5), lat + rnd.uniform(-1, 1)     # No straight borders.
        b = GRASS
        for w, e, s, n, kind in CLIMATE:
            if w <= jlon <= e and s <= jlat <= n:
                b = kind
        if dry.get(c, 0) >= .5:
            b = DESERT
        if b in (GRASS, PLAINS, FOREST, JUNGLE, DESERT) and rnd.random() < .10:
            b = {GRASS: FOREST, PLAINS: GRASS, FOREST: HILLS, JUNGLE: GRASS, DESERT: HILLS}[b]
        if low.get(c, 0) >= .4:
            b = HILLS
        if high.get(c, 0) >= .4:
            b = MOUNTAINS if rnd.random() < .8 else HILLS
        if ice.get(c, 0) >= .5 or lat < -60:
            b = ARCTIC
        bioma[c] = b

    # ---- Rivers: the tiles their lines cross, joined side by side ----
    lines = {}
    for f in features(data, 'rivers_lake_centerlines'):
        g = f['geometry']
        if g is None:
            continue
        for n in set(name(f)[:2]):
            lines.setdefault(n, []).extend(g['coordinates'] if g['type'] == 'MultiLineString' else [g['coordinates']])
    river, mouths = set(), {}

    def route(start, goal, allowed):
        """Shortest way over land from start to the first tile that is a goal."""
        prev, todo = {start: None}, deque([start])
        while todo:
            c = todo.popleft()
            if goal(c):
                way = []
                while c is not None:
                    way.append(c)
                    c = prev[c]
                return way
            for d in SIDES:
                n = step(c, d)
                if n not in prev and (allowed(n) or goal(n)):
                    prev[n] = c
                    todo.append(n)
        return []

    for names, mouth in RIVERS:
        crossed = set()
        for n in names:
            assert n in lines, f'no river {n}'
            for line in lines[n]:
                # A mouth tells two rivers of the same name apart (Colorado, Negro, Murray..).
                for a, b in zip(line, line[1:]):
                    for k in range(5):
                        crossed.add(tile(a[0] + (b[0] - a[0])*k/4, a[1] + (b[1] - a[1])*k/4))
        crossed = {c for c in crossed if code[c] == LAND}
        # From the mouth (or the river it joins) upstream, tile by tile, through the crossed ones.
        if mouth:
            here = tile(*mouth)
            seas = [c for c in cells if code[c] == OCEAN and any(code[step(c, d)] == LAND for d in SIDES)]
            sea = min(seas, key=lambda c: (c[0] - here[0])**2 + (c[1] - here[1])**2)
            first = min((step(sea, d) for d in SIDES if code[step(sea, d)] == LAND),
                        key=lambda c: min((c[0] - x[0])**2 + (c[1] - x[1])**2 for x in crossed))
            if not any(step(first, d) in mouths for d in SIDES):
                mouths[sea] = first
            # The line can end short of the coast (the Amazon's estuary): the way over land to it.
            own = set(route(first, lambda c: c in crossed, lambda c: code[c] == LAND))
        else:
            own = set(river)
        # The farthest crossed tile reachable through crossed ones (one tile of gap allowed) is the source.
        near = lambda c: code[c] == LAND and (c in crossed or any(step(c, d) in crossed for d in SIDES))
        dist, todo = {c: 0 for c in own}, deque(own)
        while todo:
            c = todo.popleft()
            for d in SIDES:
                n = step(c, d)
                if n not in dist and near(n):
                    dist[n] = dist[c] + 1
                    todo.append(n)
        reach = [c for c in crossed if c in dist]
        if reach:
            source = max(reach, key=lambda c: (dist[c], c))
            # Cheapest way down: crossed tiles first.
            best, heap = {source: 0}, [(0, source, None)]
            import heapq
            prev = {}
            while heap:
                cost, c, p = heapq.heappop(heap)
                if c in prev:
                    continue
                prev[c] = p
                if c in own:
                    while c is not None:
                        river.add(c)
                        c = prev[c]
                    break
                for d in SIDES:
                    n = step(c, d)
                    if n not in prev and near(n):
                        heapq.heappush(heap, (cost + (1 if n in crossed else 3), n, c))
        river |= own

    # No 2x2 blocks: a corner that joins nothing else goes.
    for c in sorted(river):
        for dr, dc in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
            a, b, o = step(c, (dr, 0)), step(c, (0, dc)), step(step(c, (dr, 0)), (0, dc))
            if {a, b, o} <= river and c not in mouths.values() and sum(step(c, d) in river for d in SIDES) == 2:
                river.discard(c)
                break
    for c in river:
        bioma[c] = RIVER

    # ---- Special resources ----
    resource = {c: 0 for c in cells}
    for lon, lat, r in FAMOUS:
        r0, c0 = tile(lon, lat)
        wet = r in (FISH, WHALES)
        options = [c for c in cells if abs(c[0] - r0) <= 2 and abs(c[1] - c0) <= 2 and resource[c] == 0 and c not in lakes
                   and (bioma[c] == SEA if wet else bioma[c] != RIVER and (code[c] == LAND or r == OIL))]
        if options:
            resource[min(options, key=lambda c: ((c[0] - r0)**2 + (c[1] - c0)**2, c))] = r
    for c in cells:
        if resource[c] or c in lakes or rnd.random() > (.06 if code[c] == LAND else .012):
            continue
        lon, lat = place(c)
        options = [r for r in BYBIOMA[bioma[c]] if r not in ONLY or inside(ONLY[r], lon, lat)]
        if SEAL in options and not any(code[step(c, d)] == OCEAN for d in SIDES):
            options.remove(SEAL)
        resource[c] = rnd.choice(options)

    # ---- Each bioma turned towards its neighbours, as generateMap() does ----
    flat = {c: RIVER if c in mouths else bioma[c] for c in cells}
    final = {}
    for c in cells:
        if code[c] == LAND:
            final[c] = flat[c] | sum(1 << i for i, d in enumerate(SIDES) if flat[step(c, d)] == flat[c])
        elif c in mouths:
            final[c] = next(MOUTH[d] for d in SIDES if step(c, d) == mouths[c])
        else:
            final[c] = LAKE if c in lakes else SEA
    caspian = body(code, tile(50.5, 41.5))
    if len(caspian) <= 30:                       # LANDLOCKED_OCEAN_MAX_SIZE
        for c in caspian:
            if c not in mouths:
                final[c] = LAKE
                resource[c] = 0

    with open(out, 'wb') as f:
        for c in cells:
            f.write(struct.pack('<5iQ4iQ', c[0] - H//2, c[1] - W//2, code[c], final[c], resource[c], 0, -1, -1, 0, 0, 0))

    # ---- Is it the Earth? ----
    failed = []

    def check(ok, what):
        if not ok:
            failed.append(what)
    sea = body(code, tile(-30, 0))
    for what, p in {'Mediterranean': (18, 35), 'Black Sea': (34, 43.3), 'Baltic': (19.5, 57), 'Red Sea': (38, 20), 'Persian Gulf': (51, 27),
                    'Gulf of Mexico': (-90, 25), 'Hudson Bay': (-85, 59), 'Sea of Japan': (134, 39.5), 'Pacific': (-140, 0), 'Arctic': (0, 82),
                    'Indian Ocean': (80, -10), 'Java Sea': (111, -5), 'Irish Sea': (-5.5, 53.9), 'Gulf of Siam': (101.5, 10), 'Okhotsk': (150, 55)}.items():
        check(tile(*p) in sea, f'{what} is not connected to the Atlantic')
    check(tile(50.5, 41.5) not in sea and code[tile(50.5, 41.5)] == OCEAN, 'the Caspian must be closed')
    place_of = {'Eurasia': (60, 55), 'Africa': (20, 10), 'South America': (-60, -10), 'North America': (-100, 45), 'Australia': (134, -25),
                'Great Britain': (-1.5, 52.5), 'Ireland': (-8, 53), 'Japan': (138, 36), 'Madagascar': (47, -19), 'New Guinea': (142, -5.5),
                'Borneo': (114, 1), 'Sumatra': (102, -1), 'New Zealand': (176, -38.5), 'Greenland': (-40, 72), 'Iceland': (-18, 65),
                'Cuba': (-78, 21.5), 'Sri Lanka': (80.7, 7.3), 'Taiwan': (121, 23.8), 'Antarctica': (100, -70)}
    # Units walk diagonally too.
    lands = {k: body(code, tile(*p), SIDES + [(1, 1), (1, -1), (-1, 1), (-1, -1)]) for k, p in place_of.items()}
    for k, p in place_of.items():
        check(code[tile(*p)] == LAND, f'{k} is missing')
    joined = {('Eurasia', 'Africa'), ('South America', 'North America')}
    ks = list(place_of)
    for i, a in enumerate(ks):
        for b in ks[i + 1:]:
            check((tile(*place_of[b]) in lands[a]) == ((a, b) in joined), f'{a} and {b}: ' + ('must be joined' if (a, b) in joined else 'must be apart'))
    letter = {ARCTIC: '*', DESERT: ':', FOREST: 'f', GRASS: '"', HILLS: 'n', JUNGLE: 'j', MOUNTAINS: '^', PLAINS: '.', RIVER: '=', SWAMP: 's', TUNDRA: 't'}
    for r in range(H):
        print(''.join(letter[bioma[r, c]] if code[r, c] == LAND else 'L' if final[r, c] == LAKE else 'M' if (r, c) in mouths else ' ' for c in range(W)))
    land = sum(code.values())
    print(f'{out}: {land} land tiles ({100*land//(W*H)}%), {len(river)} river, {sum(v == LAKE for v in final.values())} lake, '
          f'{sum(v > 0 for v in resource.values())} special resources')
    for f in failed:
        print('FAILED:', f)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
