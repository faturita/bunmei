//  testcase_027.cpp
//  bunmei
//
//  Turn control with orders only, as an AI or a remote player has it.  Vikings and Romans, both
//  human, far from each other:
//    A: ActivateUnitOrder selects any unit of the faction by its id: one with moves, a sentried
//       one (woken up), a fortified one (packs up), a working one (stops).  Refused: a unit with
//       no moves left, or another faction's.
//    B: EndTurnOrder from a faction whose turn it is not changes nothing.
//    C: the space bar sends EndTurnOrder: the Romans play.  The Vikings cannot end it for them.
//    D: the Romans end it with the order (as text): the year ends and the Vikings play again.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_027.h"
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
#include "../units/Worker.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern int year;

static int vikings = -1, romans = -1;
static int ready = -1, asleep = -1, guard = -1, worker = -1, tired = -1, roman = -1, startyear = 0;

TestCase_027::TestCase_027()
{

}

TestCase_027::~TestCase_027()
{

}

int TestCase_027::number()
{
    return 27;
}

std::string TestCase_027::title()
{
    return std::string("Turn control with orders: ActivateUnitOrder on any own unit, EndTurnOrder (space bar)");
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

void TestCase_027::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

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

    ready  = placeUnit<Warrior>(vikings, 0, 0);
    asleep = placeUnit<Warrior>(vikings, 0, 1);
    guard  = placeUnit<Warrior>(vikings, 1, 0);
    worker = placeUnit<Worker>(vikings, 1, 1);
    tired  = placeUnit<Warrior>(vikings, 2, 0);
    roman  = placeUnit<Warrior>(romans, 0, 20);
    units[asleep]->sentry();
    units[guard]->fortify();
    units[worker]->roading(5);
    units[worker]->availablemoves = 0;          // As processWork() leaves a working unit.
    units[tired]->availablemoves = 0;

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = ready;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// Through text, as a remote player would send it.
static void order(Command command, int faction, int unit = 0)
{
    CommandOrder co, received;
    co.command = command;
    co.parameters.factionid = faction;
    co.parameters.spawnid = unit;
    if (CommandOrder::deserialize(co.serialize(), received))
        coordinator.push(received);
    processCommandOrders();
}

int TestCase_027::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        order(Command::ActivateUnitOrder, vikings, asleep);
        REQUIRE(coordinator.a_u_id == asleep && !units[asleep]->isSentry(), "a sentried unit is selected and woken up");
        order(Command::ActivateUnitOrder, vikings, guard);
        REQUIRE(coordinator.a_u_id == guard && !units[guard]->isFortified(), "a fortified unit is selected and packs up");
        order(Command::ActivateUnitOrder, vikings, worker);
        REQUIRE(coordinator.a_u_id == worker && !units[worker]->isWorking(), "a working unit is selected and stops");
        order(Command::ActivateUnitOrder, vikings, ready);
        REQUIRE(coordinator.a_u_id == ready, "a unit with moves is selected");
        order(Command::ActivateUnitOrder, vikings, tired);
        REQUIRE(coordinator.a_u_id == ready, "a unit with no moves left is refused");
        order(Command::ActivateUnitOrder, vikings, roman);
        REQUIRE(coordinator.a_u_id == ready, "another faction's unit is refused");

        // ---- B ----
        order(Command::EndTurnOrder, romans);
    }
    if (tick == 55)
    {
        REQUIRE(coordinator.a_f_id == vikings, "a faction cannot end a turn that is not its own");

        // ---- C ----
        startyear = year;
        handleKeypress(' ', 0, 0);
    }
    if (tick == 60)
    {
        REQUIRE(coordinator.a_f_id == romans && year == startyear, "the space bar ends the Vikings' turn: the Romans play");
        order(Command::EndTurnOrder, vikings);
    }
    if (tick == 65)
    {
        REQUIRE(coordinator.a_f_id == romans, "the Vikings cannot end the Romans' turn");

        // ---- D ----
        order(Command::EndTurnOrder, romans);
    }
    if (tick == 70)
    {
        REQUIRE(coordinator.a_f_id == vikings && year == startyear + 1, "the Romans end their turn with the order: the year ends");

        printf("TC027: any own unit activated by id, others refused; EndTurnOrder only for the faction in turn, space bar.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_027();
}
