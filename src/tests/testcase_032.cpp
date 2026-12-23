//  testcase_032.cpp
//  bunmei
//
//  Either-of building inputs (Building::getAlternativeInputs, engine.cpp buildingInputs()).
//  One Viking city on a grassland island, buildings run with operateCityBuildings() directly.
//    A: a Factory with iron and copper uses iron (listed first) and makes 1 tools.
//    B: with no iron it uses copper.
//    C: with neither it makes nothing, and buildingInputs() reports the shortage.
//    D: an Armory (tools + gunpowder, no alternatives) still needs every input.

#include <stdio.h>
#include <string>
#include <unordered_map>

#include "testcase_032.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../buildings/Factory.h"
#include "../buildings/Armory.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

static int vikings = -1;
static int kattegat = -1;

TestCase_032::TestCase_032()
{

}

TestCase_032::~TestCase_032()
{

}

int TestCase_032::number()
{
    return 32;
}

std::string TestCase_032::title()
{
    return std::string("Either-of building inputs: a Factory makes tools from iron OR copper");
}

void TestCase_032::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    // A unit with its moves left: the turn stays open, so endOfYear() never runs the buildings itself.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// Clears the city's stock and gives it these amounts (plenty of coins for the upkeep).
static void stock(City *c, int ironv, int copperv, int toolsv, int gunpowderv)
{
    for (int r : ALL_COMMODITIES_AND_MFGGOODS) c->resources[r] = 0;
    c->resources[COINS] = 100;
    c->resources[iron] = ironv; c->resources[copper] = copperv;
    c->resources[tools] = toolsv; c->resources[gunpowder] = gunpowderv;
}

int TestCase_032::check(int tick)
{
    if (tick == 50)
    {
        City *c = cities[kattegat];
        Factory *factory = new Factory();
        c->buildings.push_back(factory);

        // ---- A ----
        stock(c, 5, 5, 0, 0);
        operateCityBuildings(c);
        REQUIRE(c->resources[tools] == 1, "a Factory with iron and copper makes 1 tools");
        REQUIRE(c->resources[iron] == 4 && c->resources[copper] == 5, "it uses iron, the first alternative, and only one of the two");

        // ---- B ----
        stock(c, 0, 5, 0, 0);
        operateCityBuildings(c);
        REQUIRE(c->resources[tools] == 1 && c->resources[copper] == 4, "with no iron the Factory makes tools from copper");

        // ---- C ----
        stock(c, 0, 0, 0, 0);
        bool enough = true;
        std::vector<int> in = buildingInputs(c, factory, enough);
        REQUIRE(!enough && in.size() == 1 && in[0] == iron, "with neither, buildingInputs() is short and shows the first alternative");
        operateCityBuildings(c);
        REQUIRE(c->resources[tools] == 0 && c->resources[iron] == 0 && c->resources[copper] == 0, "with neither the Factory makes nothing");

        // ---- D ----
        c->buildings.clear();
        c->buildings.push_back(new Armory());
        stock(c, 0, 0, 1, 0);
        operateCityBuildings(c);
        REQUIRE(c->resources[guns] == 0 && c->resources[tools] == 1, "an Armory with tools but no gunpowder makes nothing");
        stock(c, 0, 0, 1, 1);
        operateCityBuildings(c);
        REQUIRE(c->resources[guns] == 1 && c->resources[tools] == 0 && c->resources[gunpowder] == 0, "with tools and gunpowder it makes guns from both");

        printf("TC032: Factory uses iron or copper (iron first), short of both makes nothing; Armory still needs all inputs.\n");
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
    return new TestCase_032();
}
