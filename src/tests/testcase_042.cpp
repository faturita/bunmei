//  testcase_042.cpp
//  bunmei
//
//  CITY_TILE_IRRIGATION (SPEC.md city perks): the city serves as a water source, so its own
//  tile and the adjacent ones can be irrigated with no river, lake, oasis or irrigation nearby.
//    A: on dry grassland, without the perk, neither the city tile nor its neighbours have water.
//    B: an Aqueduct completed by endOfYear() gives the perk; then the city tile and the 4 neighbours do; a diagonal or a tile 2 away do not.
//    C: a Worker next to the city is put to irrigate with 'I'; one 2 tiles away is refused.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_042.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../dee.h"
#include "../codes.h"
#include "../resources.h"
#include "../buildable.h"
#include "../units/Unit.h"
#include "../units/Worker.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::vector<Message> messages;
extern ImprovementEffort improvementeffort;
extern ImprovementResources improvementresources;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;

static int vikings = -1, kattegat = -1, nearW = -1, farW = -1;

TestCase_042::TestCase_042()
{

}

TestCase_042::~TestCase_042()
{

}

int TestCase_042::number()
{
    return 42;
}

std::string TestCase_042::title()
{
    return std::string("CITY_TILE_IRRIGATION: the city is a water source for its tile and the adjacent ones");
}

template <class T> static Unit* placeUnit(int lat, int lon)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = vikings;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    map.cell(lat,lon).setOwnedBy(vikings);
    return u;
}

void TestCase_042::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initImprovementEffort(improvementeffort);
    initImprovementResources(improvementresources);
    initImprovementBiomaRestrictions(improvementbiomarestrictions);

    // A dry grassland island: no river, lake or oasis anywhere near the city.
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            // Food on every tile, or the city starves in endOfYear() and is abandoned.
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());
    dee.regDep(factionContext(vikings), TECH_AGRICULTURE);

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    nearW = placeUnit<Worker>(0,1)->id;
    farW  = placeUnit<Worker>(0,3)->id;

    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon).setVisible(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nearW;
}

#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void order(int id, char key)
{
    coordinator.a_u_id = id;
    handleKeypress(key, 0, 0);
}

static bool posted(const char *msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

int TestCase_042::check(int tick)
{
    if (tick == 30)
    {
        // ---- A ----
        REQUIRE(!tileHasWaterOasisOrIrrigationNearby(0,0) && !tileHasWaterOasisOrIrrigationNearby(0,1)
                && !tileHasWaterOasisOrIrrigationNearby(-1,0), "without the perk the city is no water source");

        // ---- B: an Aqueduct completed by endOfYear() gives the city the perk ----
        City *c = cities[kattegat];
        while (!c->productionQueue.empty()) c->productionQueue.pop();
        c->productionQueue.push(buildableFactoryById(BUILDABLE_AQUEDUCT));
        c->resources[SHIELDS] = 200;
        endOfYear();
        REQUIRE(dee.verifyDep(cityContext(kattegat), CITY_TILE_IRRIGATION), "the Aqueduct gives CITY_TILE_IRRIGATION");
        REQUIRE(cities.count(kattegat) && findCityAt(0,0) == c, "the city still stands after the year");
        REQUIRE(tileHasWaterOasisOrIrrigationNearby(0,0), "the city tile can be irrigated");
        REQUIRE(tileHasWaterOasisOrIrrigationNearby(-1,0) && tileHasWaterOasisOrIrrigationNearby(1,0)
                && tileHasWaterOasisOrIrrigationNearby(0,-1) && tileHasWaterOasisOrIrrigationNearby(0,1), "the 4 adjacent tiles can be irrigated");
        REQUIRE(!tileHasWaterOasisOrIrrigationNearby(1,1) && !tileHasWaterOasisOrIrrigationNearby(0,2)
                && !tileHasWaterOasisOrIrrigationNearby(0,3), "a diagonal or a tile 2 away cannot");

        // ---- C ----
        order(nearW, 'I');
        order(farW, 'I');
    }
    if (tick == 40)
    {
        REQUIRE(units[nearW]->isIrrigating(), "'I' next to the city must be accepted");
        REQUIRE(!units[farW]->isWorking() && posted("Cannot build an irrigation here: no river, oasis, lake or irrigated tile nearby."), "'I' 2 tiles away must be refused");
        printf("TC042: a city with an Aqueduct (CITY_TILE_IRRIGATION) waters its tile and the 4 around it; Workers irrigate next to it.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_042(); }
