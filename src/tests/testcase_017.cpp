//  testcase_017.cpp
//  bunmei2
//
//  GoTo and the path search (automation.cpp).
//  An island (lat,lon -8..8) with a wall of water at lon 2 from lat -8 to 6: from (0,0) to (0,4)
//  a land unit has to go round through lat 7..8.
//    A: determineLandMass() counts the island's tiles; findPath() gives a first step that heads
//       south, round the wall, never into it.
//    B: 'G' then a click on (0,4) sends the Warrior (SetUnitDestinationOrder); processGoTo()
//       walks it there over several turns, only on land, and the GoTo ends on arrival.
//    C: a target in the sea is unreachable for a land unit: the GoTo is dropped, no move.
//    D: a Trireme's path to a coast tile: through the sea, one step at a time.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_017.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Trireme.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;

static int vikings = -1, warrior = -1, trireme = -1;
static bool wet = false;                // The Warrior ever stood on water.
static int mark = 0;                    // >0: the tick the GoTo was given; <0: minus the tick of phase C.

TestCase_017::TestCase_017()
{

}

TestCase_017::~TestCase_017()
{

}

int TestCase_017::number()
{
    return 17;
}

std::string TestCase_017::title()
{
    return std::string("GoTo: path search round water, 'G' + click, processGoTo over turns, unreachable target, naval path");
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

void TestCase_017::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(OCEAN);
            map.cell(lat,lon).setVisible(0);
        }
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            map.cell(lat,lon).setVisible(0);
        }
    for (int lat = -8; lat <= 6; lat++)
    {
        map.cell(lat,2) = mapcell(OCEAN);
        map.cell(lat,2).setVisible(0);
    }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    warrior = placeUnit<Warrior>(vikings, 0, 0);
    trireme = placeUnit<Trireme>(vikings, 0, 12);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

int TestCase_017::check(int tick)
{
    Unit *w = units[warrior];
    if (map.cell(w->latitude, w->longitude).code != LAND) wet = true;

    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(determineLandMass(coordinate(0,0)) == 17*17 - 15, "the island has 17x17 tiles minus the 15 of the water wall");
        std::vector<coordinate> path = findPath(w, 0, 4);
        REQUIRE(!path.empty(), "there is a way round the wall");
        coordinate next = path.back();
        REQUIRE(next.lat == 1 && next.lon >= -1 && next.lon <= 1, "the first step heads south, round the wall (ties: any of the three)");

        // ---- B ----
        resetzoom();
        centermapinmap(0, 4);
        coordinator.a_u_id = warrior;
        handleKeypress('G', 0, 0);
        // The Trireme sleeps meanwhile: only the Warrior moves, and its turn ends when it is done.
        units[trireme]->sentry();
    }
    if (tick == 55)
    {
        int ww, wh;
        glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
        processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, ww/2, wh/2);
    }
    if (tick == 60)
    {
        REQUIRE(w->isAuto() || w->latitude != 0 || w->longitude != 0, "'G' + click sends the unit (SetUnitDestinationOrder)");
        mark = tick;
    }
    if (mark > 0 && tick > mark && !isdone && !w->isAuto() && w->latitude == 0 && w->longitude == 4)
    {
        REQUIRE(!wet, "the GoTo walks on land only");
        REQUIRE(tick - mark > 1, "the way round takes several steps");

        // ---- C ----
        CommandOrder co;
        co.command = Command::SetUnitDestinationOrder;
        co.parameters.spawnid = warrior;
        co.parameters.factionid = vikings;
        co.parameters.latitude = 0;
        co.parameters.longitude = 20;
        coordinator.push(co);
        w->availablemoves = w->getUnitMoves();
        mark = -tick;
    }
    if (mark < 0 && tick == -mark + 10)
    {
        REQUIRE(!w->isAuto() && w->latitude == 0 && w->longitude == 4, "an unreachable target is dropped and the unit stays");

        // ---- D ----
        std::vector<coordinate> path = findPath(units[trireme], 0, 8);
        REQUIRE(!path.empty(), "the Trireme has a path to the coast");
        coordinate next = path.back();
        REQUIRE(next.lon == 11 && next.lat >= -1 && next.lat <= 1 && map.cell(next.lat,next.lon).code == OCEAN, "the Trireme's path to the coast goes through the sea, one tile closer (ties: any of the three)");

        printf("TC017: land mass, path round water, 'G' + click walked over turns, unreachable target dropped, naval path.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        REQUIRE(false, "the GoTo never arrived");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_017();
}
