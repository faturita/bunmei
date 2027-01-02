//  testcase_056.cpp
//  bunmei
//
//  The engine decides nothing for an AI. Vikings (human), Romans and Zulus (AIs), no cities.
//    A: a refused step and a GoTo with no way leave the unit of an AI with its moves.
//    B: SkipUnitOrder spends the turn of a unit, only for its own faction.
//    C: the AI whose order came to nothing skips that unit, and tries again the next year.
//    D: with humans and AIs together endOfYear() sends no emissary; the Romans offer Peace in their
//       turn, and the Zulus, warmongers, nothing.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_056.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../opus5_5.h"
#include "../automation.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern int year;

static int vikings = -1, zulus = -1, romans = -1;

TestCase_056::TestCase_056()
{

}

TestCase_056::~TestCase_056()
{

}

int TestCase_056::number()
{
    return 55;
}

std::string TestCase_056::title()
{
    return std::string("The engine decides nothing for an AI: refused units, emissaries");
}

static int place(int faction, int lat, int lon)
{
    Warrior *w = new Warrior();
    w->latitude = lat;
    w->longitude = lon;
    w->id = getNextUnitId();
    w->faction = faction;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    map.cell(lat,lon).setOwnedBy(faction);
    return w->id;
}

void TestCase_056::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(LAND);

    for (const char *name : {"Romans", "Vikings", "Zulus"})
        factions.push_back(createFaction(findFactionDefinition(name)));
    // The Romans before the human: between two humans the first one sends the emissary.
    romans = factions.first();
    vikings = factions.next(romans);
    zulus = factions.next(vikings);
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions)
    {
        f->autoPlayer = (f->id != vikings);
        f->song = nullptr;
        registerCivilization(f);
    }

    // A unit with its moves left keeps the game in the turn of the Vikings.
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = place(vikings, 0, 0);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void unitOrder(Command command, int unit, int faction, int lat = 0, int lon = 0)
{
    CommandOrder co;
    co.command = command;
    co.parameters.spawnid = unit;
    co.parameters.factionid = faction;
    co.parameters.latitude = lat;
    co.parameters.longitude = lon;
    coordinator.push(co);
}

static void drop() { while (!coordinator.empty()) coordinator.pop(); }

int TestCase_056::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        int roman = place(romans, 0, 3);
        Unit *u = units[roman];
        float moves = u->availablemoves;
        diplomacy[romans][vikings].setStatus(PEACE);
        map.cell(0,4).setOwnedBy(vikings);
        coordinator.a_f_id = romans;
        coordinator.a_u_id = roman;
        unitOrder(Command::MoveUnitTo, roman, romans, 0, 4);
        processCommandOrders();
        REQUIRE(u->longitude == 3 && u->availablemoves == moves, "a refused step leaves the unit where it was, with its moves");
        map.cell(5,5) = mapcell(OCEAN);
        unitOrder(Command::SetUnitDestinationOrder, roman, romans, 5, 5);
        processCommandOrders();
        processGoTo();
        processCommandOrders();
        REQUIRE(!u->isAuto() && u->availablemoves == moves, "a GoTo with no way is dropped, and the unit keeps its moves");

        // ---- B ----
        unitOrder(Command::SkipUnitOrder, roman, vikings);
        processCommandOrders();
        REQUIRE(u->availablemoves == moves, "nobody skips a unit of another faction");
        unitOrder(Command::SkipUnitOrder, roman, romans);
        processCommandOrders();
        REQUIRE(u->availablemoves == 0 && !u->isFortified() && !u->isSentry(), "a skipped unit has no moves, and it is not put to sleep");

        // ---- C ----
        // The orders of the AI are thrown away: to it, they were refused.
        u->availablemoves = moves;
        coordinator.a_u_id = roman;
        miraPlayerMoveUnits();
        REQUIRE(!coordinator.empty() && coordinator.pop().command != Command::SkipUnitOrder, "the AI gives the unit an order");
        drop();
        miraPlayerMoveUnits();
        REQUIRE(coordinator.pop().command == Command::SkipUnitOrder, "it was refused: the AI skips the unit");
        drop();
        year++;
        miraPlayerMoveUnits();
        REQUIRE(!coordinator.empty() && coordinator.pop().command != Command::SkipUnitOrder, "the next year it tries again");
        drop();

        // ---- D ----
        diplomacy[romans][vikings].setStatus(NO_CONTACT);
        place(zulus, 3, 0);
        endOfYear();
        processCommandOrders();
        REQUIRE(!diplomacy[vikings][romans].hasOfferFrom(romans, year) && !diplomacy[vikings][zulus].hasOfferFrom(zulus, year), "the engine sends no emissary for an AI");
        for (int f : {romans, zulus})
        {
            coordinator.a_f_id = f;
            miraPlayerTurn();
            processCommandOrders();
        }
        REQUIRE(diplomacy[vikings][romans].hasOfferFrom(romans, year) && diplomacy[vikings][romans].offered == PEACE, "the Romans offer Peace to the human they meet");
        REQUIRE(!diplomacy[vikings][zulus].hasOfferFrom(zulus, year), "the Zulus offer nothing");
        coordinator.a_f_id = vikings;

        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_056();
}
