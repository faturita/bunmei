//  testcase_054.cpp
//  bunmei
//
//  Improvements that need a technology: irrigation (Agriculture), mine (Mining), railroad (Railroad).
//    A: with none of them known (the Romans know them, it does not count) 'I', 'M' and 'R' are
//       refused and told; a road needs nothing.
//    B: each technology allows its own improvement and no other.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_054.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../dee.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../units/Unit.h"
#include "../units/Worker.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern ImprovementEffort improvementeffort;
extern ImprovementResources improvementresources;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;
extern int year;

static int vikings = -1;
static int romans = -1, roadW = -1, riverW = -1, mineW = -1, railW = -1;

TestCase_054::TestCase_054()
{

}

TestCase_054::~TestCase_054()
{

}

int TestCase_054::number()
{
    return 54;
}

std::string TestCase_054::title()
{
    return std::string("Irrigation, mines and railroads wait for Agriculture, Mining and Railroad");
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

void TestCase_054::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initImprovementEffort(improvementeffort);
    initImprovementResources(improvementresources);
    initImprovementBiomaRestrictions(improvementbiomarestrictions);

    // A grassland island around the map centre.
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
        }

    map.cell(-2,-1).bioma = RIVER;      // Water for the irrigation at (-2,0).

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    romans = factions.next(vikings);
    factions[romans]->autoPlayer = false;
    factions[romans]->song = nullptr;
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());
    dee.regDep(factionContext(romans), {TECH_AGRICULTURE, TECH_MINING, TECH_RAILROAD});

    roadW  = placeUnit<Worker>(0,0)->id;
    riverW = placeUnit<Worker>(-2,0)->id;
    mineW  = placeUnit<Worker>(2,0)->id;
    railW  = placeUnit<Worker>(4,0)->id;

    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon).setVisible(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = roadW;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// The player selects unit `id` and presses `key`.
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

// The three keys, each on its own Worker, processed at once.
static void tryAll()
{
    messages.clear();
    order(riverW, 'I');
    order(mineW, 'M');
    order(railW, 'R');
    processCommandOrders();
}

int TestCase_054::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        tryAll();
        REQUIRE(!units[riverW]->isWorking() && posted("Cannot build an irrigation: Agriculture has not been discovered."), "no irrigation without Agriculture");
        REQUIRE(!units[mineW]->isWorking() && posted("Cannot build a mine: Mining has not been discovered."), "no mine without Mining");
        REQUIRE(!units[railW]->isWorking() && posted("Cannot build a railroad: Railroad has not been discovered."), "no railroad without Railroad");
        order(roadW, 'r');
        processCommandOrders();
        REQUIRE(units[roadW]->isRoading(), "a road needs no technology");

        // ---- B ----
        dee.regDep(factionContext(vikings), TECH_RAILROAD);
        tryAll();
        REQUIRE(units[railW]->isRailroading() && !units[riverW]->isWorking() && !units[mineW]->isWorking(), "Railroad allows the railroad only");
        dee.regDep(factionContext(vikings), TECH_MINING);
        tryAll();
        REQUIRE(units[mineW]->isMining() && !units[riverW]->isWorking(), "Mining allows the mine");
        dee.regDep(factionContext(vikings), TECH_AGRICULTURE);
        tryAll();
        REQUIRE(units[riverW]->isIrrigating(), "Agriculture allows the irrigation");

        printf("TC054: irrigation, mine and railroad wait for their technologies.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_054();
}
