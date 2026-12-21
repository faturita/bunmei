//  testcase_028.cpp
//  bunmei
//
//  A refused order is ignored, and the orders after it in the queue are still processed in the
//  same processCommandOrders() call.  Two Viking Settlers: the first stands on land claimed by
//  a city, the second on free land.
//    A: BuildCityOrder for both in one queue: the first is refused (it stays a Settler), the
//       second founds its city.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_028.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../City.h"
#include "../units/Unit.h"
#include "../units/Settler.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int,std::queue<std::string>> citynames;

static int vikings = -1, romans = -1;
static int refused = -1, settler = -1;

TestCase_028::TestCase_028()
{

}

TestCase_028::~TestCase_028()
{

}

int TestCase_028::number()
{
    return 28;
}

std::string TestCase_028::title()
{
    return std::string("A refused order does not stop the rest of the command queue");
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

void TestCase_028::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initNaming(citynames);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        if (f->id != vikings) romans = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());

    refused = placeUnit<Settler>(vikings, 0, 0);
    settler = placeUnit<Settler>(vikings, 0, 10);
    map.cell(0,0).setCityOwnership(romans, 99);         // Land worked by a (Roman) city.

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = refused;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void push(Command command, int unit)
{
    CommandOrder co;
    co.command = command;
    co.parameters.factionid = vikings;
    co.parameters.spawnid = unit;
    coordinator.push(co);
}

int TestCase_028::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        push(Command::BuildCityOrder, refused);
        push(Command::BuildCityOrder, settler);
        processCommandOrders();

        REQUIRE(units.find(refused) != units.end() && units[refused]->getSubType() == UNIT_SETTLER && findCityAt(0,0) == nullptr, "the Settler on claimed land is refused and stays a Settler");
        REQUIRE(coordinator.empty(), "the refusal leaves nothing behind in the queue");
        REQUIRE(findCityAt(0,10) != nullptr, "the order after the refused one is processed in the same call");

        printf("TC028: a refused BuildCityOrder is ignored, the next order in the queue still runs.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_028();
}
