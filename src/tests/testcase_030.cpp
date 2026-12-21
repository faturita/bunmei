//  testcase_030.cpp
//  bunmei
//
//  The World Model (mapmodel.h), from saves/spanish1: a Spanish Warrior stepped east across the
//  seam with the 'd' key, got lon 36, 37, ... 45 (never wrapped) and walked onto a Greek Settler at
//  war without a battle, because getDefender() compared lon 45 with -27.  Mapsize 1: lat -24..23,
//  lon -36..35.  An island across the seam (lat -3..3, lon 33..35 and -36..-34).
//    A: worldStep() is the spheroid arithmetic: across the seam it wraps, past a pole it mirrors.
//    B: the Warrior at (0,35) presses 'd': a battle with the Settler at (0,-36), which dies, and the
//       Warrior stands on (0,-36), inside the World Model.
//    C: a MoveUnitTo order to (0,45) is refused at the door: the Warrior does not move.

#include <stdio.h>
#include <string>
#include <unordered_map>

#include "testcase_030.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;

static int spanish = -1, greeks = -1, warrior = -1, settler = -1;
static int phase = 0, mark = 0;

TestCase_030::TestCase_030()
{

}

TestCase_030::~TestCase_030()
{

}

int TestCase_030::number()
{
    return 30;
}

std::string TestCase_030::title()
{
    return std::string("World Model: spheroid steps, a key move across the seam attacks, orders outside the world are refused");
}

template <class T> static int placeUnit(int faction, int lat, int lon)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    map.cell(lat,lon).setOwnedBy(faction);
    return u->id;
}

void TestCase_030::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -3; lat <= 3; lat++)
        for (int d = 0; d < 6; d++)
        {
            coordinate c = map.worldStep(lat, 33, 0, d);    // lon 33, 34, 35, -36, -35, -34
            map.cell(c) = mapcell(LAND);
            map.cell(c).bioma = GRASSLAND;
            map.cell(c).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Spanish")));
    factions.push_back(createFaction(findFactionDefinition("Greeks")));
    spanish = factions.first();
    for (auto& f : factions)
    {
        if (f->id != spanish) greeks = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    diplomacy[spanish][greeks].setStatus(FOE);
    diplomacy[greeks][spanish].setStatus(FOE);

    warrior = placeUnit<Warrior>(spanish, 0, 35);
    settler = placeUnit<Settler>(greeks, 0, -36);
    units[settler]->fortify();

    coordinator.a_f_id = spanish;
    coordinator.v_f_id = spanish;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

int TestCase_030::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(map.cell(0,-34).code == LAND && map.cell(0,33).code == LAND && map.cell(0,32).code == OCEAN, "setup: the island crosses the seam");
        REQUIRE(map.worldStep(0,35,0,1) == coordinate(0,-36), "one step east of the last column is the first one");
        REQUIRE(map.worldStep(0,-36,0,-1) == coordinate(0,35), "one step west of the first column is the last one");
        REQUIRE(map.worldStep(23,-23,1,0) == coordinate(23,22), "past the south pole the lon mirrors: (23,-23) -> (23,22)");
        REQUIRE(map.worldStep(-24,-23,-1,0) == coordinate(-24,22), "past the north pole the lon mirrors: (-24,-23) -> (-24,22)");
        REQUIRE(map.toCenterInZeroZero(0,45) == coordinate(0,-27), "lon 45 is lon -27 on a 72 wide map");
        REQUIRE(!map.inWorld(0,36) && !map.inWorld(24,0) && map.inWorld(-24,-36) && map.inWorld(23,35), "the World Model bounds");

        // ---- B ----
        handleKeypress('d', 0, 0);
        phase = 1;
        mark = tick;
    }
    if (phase == 1 && tick == mark + 2)
    {
        REQUIRE(units.find(settler) == units.end() || units[settler]->isDying(), "the Warrior kills the Greek Settler across the seam");
        Unit *w = units[warrior];
        REQUIRE(w->latitude == 0 && w->longitude == -36, "the Warrior stands on (0,-36), not on (0,36)");

        // ---- C ----
        w->availablemoves = w->getUnitMoves();
        CommandOrder co;
        co.command = Command::MoveUnitTo;
        co.parameters.spawnid = warrior;
        co.parameters.factionid = spanish;
        co.parameters.latitude = 0;
        co.parameters.longitude = 45;
        coordinator.push(co);
        phase = 2;
        mark = tick;
    }
    if (phase == 2 && tick == mark + 2)
    {
        Unit *w = units[warrior];
        REQUIRE(w->latitude == 0 && w->longitude == -36, "an order to (0,45) is refused: the Warrior does not move");

        printf("TC030: spheroid steps, a key move across the seam is a battle, an order outside the world refused.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        REQUIRE(false, "the test never finished");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_030();
}
