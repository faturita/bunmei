//  testcase_008.cpp
//  bunmei2
//
//  Worker land improvements, from bunmei's TC022 (road over several turns), TC038 (irrigation
//  rules), TC027 (resource-gated quarry), TC039 (already built) and TC024/TC071 (selecting a
//  working unit interrupts it).  The orders go in through the keys (handleKeypress()), as a player.
//    A: 'r' road on grassland, 'I' irrigation beside a river, 'U' quarry on marble: accepted, and
//       nothing is built at once.  'I' with no water, 'I' on hills (river beside), 'U' without
//       marble: refused with bunmei's messages.  'r' on a Warrior: ignored (not a Worker).
//    B: when the workers are idle again (5 years later) the three improvements are on their tiles;
//       the new irrigation is a water source for its neighbour.
//    C: 'r' again on the road: "already built".  'M' then ActivateUnitOrder (the unit click):
//       the work stops and no mine is ever built.
//  One human faction: the turn ends when every awake unit has spent its moves (autoEndOfTurn).

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_008.h"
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
static int roadW = -1, riverW = -1, quarryW = -1, dryW = -1, hillsW = -1, noMarbleW = -1, warrior = -1;
static int startYear = 0;
static int phase = 0, mark = 0;      // Phases B/C and the tick they started.

TestCase_008::TestCase_008()
{

}

TestCase_008::~TestCase_008()
{

}

int TestCase_008::number()
{
    return 8;
}

std::string TestCase_008::title()
{
    return std::string("Worker land improvements: Build orders, rules, several turns of work, already built, interrupt");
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

void TestCase_008::init()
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

    // (-3,0) hills with a river west; (-2,0) grassland with a river west; (4,0) marble.
    map.cell(-3,0).bioma = HILLS;
    map.cell(-3,-1).bioma = RIVER;
    map.cell(-2,-1).bioma = RIVER;
    map.cell(4,0).resource = MARBLE;

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());
    dee.regDep(factionContext(vikings), TECH_AGRICULTURE);
    dee.regDep(factionContext(vikings), TECH_MINING);

    roadW     = placeUnit<Worker>(0,0)->id;
    dryW      = placeUnit<Worker>(-5,4)->id;
    hillsW    = placeUnit<Worker>(-3,0)->id;
    riverW    = placeUnit<Worker>(-2,0)->id;
    noMarbleW = placeUnit<Worker>(2,0)->id;
    quarryW   = placeUnit<Worker>(4,0)->id;
    warrior   = placeUnit<Warrior>(6,0)->id;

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

int TestCase_008::check(int tick)
{
    if (tick == 50)
    {
        order(roadW, 'r');
        order(riverW, 'I');
        order(quarryW, 'U');
        order(dryW, 'I');
        order(hillsW, 'I');
        order(noMarbleW, 'U');
        order(warrior, 'r');
    }
    if (tick == 60)
    {
        // ---- A ----
        REQUIRE(units[roadW]->isRoading(), "'r' must put the worker to build a road");
        REQUIRE(units[riverW]->isIrrigating(), "'I' beside a river must be accepted");
        REQUIRE(units[quarryW]->isQuarrying(), "'U' on marble must be accepted");
        REQUIRE(!map.cell(0,0).hasRoad() && !map.cell(-2,0).hasIrrigation() && !map.cell(4,0).hasQuarry(), "improvements take several turns, not one order");

        REQUIRE(!units[dryW]->isWorking() && posted("Cannot build an irrigation here: no river, oasis, lake or irrigated tile nearby."), "irrigation with no water nearby must be refused");
        REQUIRE(!units[hillsW]->isWorking() && posted("Cannot build an irrigation here: unsuitable terrain."), "irrigation on hills must be refused, river or not");
        REQUIRE(!units[noMarbleW]->isWorking() && posted("Cannot build a quarry here: no marble."), "a quarry without marble must be refused");
        REQUIRE(!units[warrior]->isWorking(), "only a Worker builds improvements");

        // The idle units sleep, so the turn ends when the workers have spent their moves.
        for (int id : {dryW, hillsW, noMarbleW, warrior})
            units[id]->fortify();
        startYear = year;
    }
    if (phase == 0 && tick > 60 && !units[roadW]->isWorking() && !units[riverW]->isWorking() && !units[quarryW]->isWorking())
    {
        // ---- B: effort 9 (quarry too), a Worker spends 2 moves a year: 5 years of work ----
        REQUIRE(year - startYear >= 5, "the improvements must take several turns of work");
        REQUIRE(map.cell(0,0).hasRoad() && !units[roadW]->isWorking(), "the road must be built after enough turns, and the worker idle");
        REQUIRE(map.cell(-2,0).hasIrrigation() && !units[riverW]->isWorking(), "the irrigation must be built after enough turns");
        REQUIRE(map.cell(4,0).hasQuarry() && !units[quarryW]->isWorking(), "the quarry must be built after enough turns");
        REQUIRE(map.cell(0,0).improvements == ROAD && map.cell(4,0).improvements == QUARRY, "each finalizer builds only its own improvement");
        REQUIRE(tileHasWaterOasisOrIrrigationNearby(-2,1) && !tileHasWaterOasisOrIrrigationNearby(-5,4), "irrigation extends from an irrigated tile, not from dry land");

        // ---- C ----
        units[riverW]->fortify();
        units[quarryW]->fortify();
        order(roadW, 'r');
        phase = 1; mark = tick;
    }
    if (phase == 1 && tick == mark + 2)
    {
        REQUIRE(posted("Cannot build a road here: already built.") && !units[roadW]->isWorking(), "an existing road must not be built again");
        order(roadW, 'M');
        phase = 2; mark = tick;
    }
    if (phase == 2 && tick == mark + 2)
    {
        REQUIRE(units[roadW]->isMining(), "'M' must put the worker to build a mine");

        // The unit click (ActivateUnitOrder) on the working worker.
        CommandOrder co;
        co.command = Command::ActivateUnitOrder;
        co.parameters.spawnid = roadW;
        co.parameters.factionid = vikings;
        coordinator.push(co);
        phase = 3; mark = tick;
    }
    if (phase == 3 && tick == mark + 2)
    {
        REQUIRE(!units[roadW]->isWorking() && !map.cell(0,0).hasMine(), "selecting a working unit must interrupt it, with no mine built");
        printf("TC008: 3 improvements built over several turns, 3 refusals + warrior ignored, already built, interrupt.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick >= 2000)
    {
        REQUIRE(false, "timed out waiting for the workers");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_008();
}
