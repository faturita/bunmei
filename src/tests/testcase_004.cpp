//  testcase_004.cpp
//  bunmei2
//
//  Fog of war, land ownership and the per-faction map offset, through the game's real path:
//  init() builds a world as initUnits() does, then the game main's setupWorldModelling() runs
//  updateFogOfWar() (and the renderer draws with it); the game loop puts the watching faction's
//  Faction::mapoffset into the map every frame (setMapCenter()).

#include <stdio.h>
#include <vector>
#include <set>
#include <unordered_map>

#include "testcase_004.h"
#include "../mapgen.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../units/Unit.h"
#include "../units/Scout.h"

extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;

#define TC004_CIVS 4
#define TC004_OFFSET 7

TestCase_004::TestCase_004()
{

}

TestCase_004::~TestCase_004()
{

}

int TestCase_004::number()
{
    return 4;
}

std::string TestCase_004::title()
{
    return std::string("Fog of war, land ownership of the start tiles, per-faction map offset");
}

void TestCase_004::init()
{
    generateMap(1);

    for (int d = 0; d < TC004_CIVS; d++)
        factions.push_back(createFaction(d));
    initDiplomacy(diplomacy, factions.size());     // As initWorldModelling(): every pair at NO_CONTACT.

    // Same loop as gamekernel.cpp:initUnits().
    std::vector<coordinate> starts = pickFactionStartTiles((int)factions.size());
    int fi = 0;
    for (auto& f: factions)
    {
        coordinate c = fi < (int)starts.size() ? starts[fi] : coordinate(0,0);
        fi++;
        placeFactionUnits(f, c);
    }

    coordinator.a_f_id = factions.first();
    coordinator.v_f_id = factions.first();
    coordinator.a_u_id = nextUnitId(coordinator.a_f_id);

    // The watching faction's own offset: the game must show the map shifted by it.
    factions[coordinator.v_f_id]->mapoffset = TC004_OFFSET;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; return 0; }

int TestCase_004::check(int year)
{
    if (year < 10)
        return 0;

    isdone = true;

    // ---- 1) Fog of war after setupWorldModelling(): each faction sees the 3x3 around its start ----
    for (auto& f: factions)
    {
        Unit *u = units[nextUnitId(f->id)];
        for (int dlat=-1; dlat<=1; dlat++)
            for (int dlon=-1; dlon<=1; dlon++)
                REQUIRE(map.cell(map.worldStep(u->latitude, u->longitude, dlat, dlon)).isVisible(f->id), "a faction must see the tiles around its starting units");
        REQUIRE(!map.cell(map.worldStep(u->latitude, u->longitude, 3, 0)).isVisible(f->id) || !map.cell(map.worldStep(u->latitude, u->longitude, 0, 3)).isVisible(f->id) ||
                !map.cell(map.worldStep(u->latitude, u->longitude, -3, 0)).isVisible(f->id), "a faction must not see far from its units at the start");
    }

    // Exactly the 3x3 around the start is explored (no -nofog in a testcase).  Compared as cells,
    // so a start at the map edge wraps the same way revealAround() does.
    Unit *vu = units[nextUnitId(coordinator.v_f_id)];
    std::set<mapcell*> around;
    for (int dlat=-1; dlat<=1; dlat++)
        for (int dlon=-1; dlon<=1; dlon++)
            around.insert(&map.cell(map.worldStep(vu->latitude, vu->longitude, dlat, dlon)));
    int explored = 0;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            bool sees = map.cell(lat,lon).isVisible(coordinator.v_f_id);
            explored += sees;
            REQUIRE(sees == (around.count(&map.cell(lat,lon)) == 1), "the watching faction must have explored exactly the 3x3 around its start");
        }
    REQUIRE(explored == 9, "the watching faction must start with 9 explored tiles");
    REQUIRE(!map.cell(0,0).isVisible(-1) && !map.cell(0,0).isVisible(TC004_CIVS+5), "unknown factions see nothing");

    // revealAround uses the unit's vision range: a Scout sees 2 tiles away.
    Scout *scout = new Scout();
    scout->latitude = 0; scout->longitude = 0; scout->faction = TC004_CIVS+1;
    revealAround(scout);
    int seen = 0;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            seen += map.cell(lat,lon).isVisible(scout->faction);
    REQUIRE(seen == 25 && map.cell(2,-2).isVisible(scout->faction) && !map.cell(3,0).isVisible(scout->faction), "a Scout reveals the 5x5 around it");

    // ---- 2) Land ownership: each start tile is owned by its faction, by its 3 units ----
    for (auto& f: factions)
    {
        Unit *u = units[nextUnitId(f->id)];
        mapcell &cell = map.cell(u->latitude, u->longitude);
        REQUIRE(cell.isOwnedBy(f->id) && !cell.isFreeLand() && cell.owners == 3, "the start tile is owned by its faction, once per unit on it");
        REQUIRE(map.cell(map.worldStep(u->latitude, u->longitude, 1, 1)).getOwnedBy() != f->id || map.cell(map.worldStep(u->latitude, u->longitude, 1, 1)).owners > 0, "only tiles with units are owned");
    }
    int owned = 0;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            owned += !map.cell(lat,lon).isFreeLand();
    REQUIRE(owned == TC004_CIVS, "only the start tiles are owned at the start");

    // A unit leaving releases its share; the tile frees itself when the last one leaves (bunmei's moveForward()).
    Unit *u0 = units[nextUnitId(coordinator.v_f_id)];
    mapcell &start = map.cell(u0->latitude, u0->longitude);
    start.releaseOwner(); start.releaseOwner();
    REQUIRE(start.isOwnedBy(coordinator.v_f_id) && start.owners == 1, "the tile stays owned while one unit remains");
    start.releaseOwner();
    REQUIRE(start.isFreeLand(), "the tile is free land when its last unit leaves");
    start.setOwnedBy(coordinator.v_f_id); start.setOwnedBy(coordinator.v_f_id); start.setOwnedBy(coordinator.v_f_id);

    // ---- 3) The map offset is the watching faction's, applied by the game every frame ----
    REQUIRE(map.offsetlon == TC004_OFFSET && map.offsetlat == 0, "the game must put the watching faction's mapoffset into the map");
    for (auto& f: factions)
        if (f->id != coordinator.v_f_id)
            REQUIRE(f->mapoffset == 0, "the other factions keep their own map offset");
    // MAP SCREEN vs WORLD with the offset on: the Map Screen (lat,lon) is the World cell at lon+offset.
    REQUIRE(&map.mapCell(MapScreenCoordinate(3, 5)) == &map.cell(map.worldStep(3, 5, 0, TC004_OFFSET)), "mapCell(lat,lon) must be the World (lat, lon+mapoffset)");
    MapScreenCoordinate sc = map.worldToMap(coordinate(3, 5+TC004_OFFSET));
    REQUIRE(sc.lat == 3 && sc.lon == 5, "worldToMap must undo the faction's offset");

    printf("TC004: fog (9 tiles explored by %s, Scout 25), %d owned start tiles, map offset %d.\n",
           factions[coordinator.v_f_id]->name, owned, map.offsetlon);
    haspassed = true;
    return 1;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_004();
}
