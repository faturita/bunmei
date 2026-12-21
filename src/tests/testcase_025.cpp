//  testcase_025.cpp
//  bunmei
//
//  Ships and GoTo.  A port (0,8), land up to longitude 8, ocean from 9 on:
//    A: a land unit boards a ship at sea with GoTo; never a foreign ship, nor a full one.
//    B: GoTo takes a ship into its port, the passengers get off; and from the port back to sea.
//    C: entering a city where a ship is docked does NOT board it.
//    D: BoardShipOrder boards it there ('B' too), and the passenger sails with the ship; refused for
//       another faction, with no moves, already aboard, with no ship, a full one or a foreign one.
//    E: a passenger woken up, ordered to move or disbanded in port leaves the ship, and only it: not
//       a resource stack with the same id, nor the ownership of the city's tile.
//    F: a passenger that walks off a ship at sea leaves it too, and the ship keeps its tile, also
//       when it lands the passenger itself.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_025.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../City.h"
#include "../resources.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Wagon.h"
#include "../units/Trireme.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern int year;

extern std::unordered_map<int, City*> cities;

static int vikings = -1, romans = -1, port = -1;
static int boat = -1, w2 = -1, w3 = -1;

TestCase_025::TestCase_025()
{

}

TestCase_025::~TestCase_025()
{

}

int TestCase_025::number()
{
    return 25;
}

std::string TestCase_025::title()
{
    return std::string("Ships: GoTo leaves port and boards at sea; in port only BoardShipOrder boards, and waking up leaves the ship");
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

static int placeCity(int faction, int lat, int lon, const char *name)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    map.cell(lat,lon).setCityOwnership(faction, c->id);
    return c->id;
}

void TestCase_025::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell((abs(lat) <= 8 && abs(lon) <= 8) ? LAND : OCEAN);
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
    diplomacy[vikings][romans].setStatus(PEACE);

    port = placeCity(vikings, 0, 8, "Port");

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = placeUnit<Warrior>(vikings, 5, 0);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void order(CommandOrder co)
{
    CommandOrder received;
    if (CommandOrder::deserialize(co.serialize(), received))
        coordinator.push(received);
    processCommandOrders();
}

// GoTo until the unit stops, with new moves for every step.
static void travel(int unit, int lat, int lon)
{
    CommandOrder co;
    co.command = Command::SetUnitDestinationOrder;
    co.parameters.factionid = vikings;
    co.parameters.spawnid = unit;
    co.parameters.latitude = lat;
    co.parameters.longitude = lon;
    order(co);
    for (int i = 0; i < 60 && units[unit]->isAuto(); i++)
    {
        coordinator.a_u_id = unit;
        units[unit]->availablemoves = units[unit]->getUnitMoves();
        processGoTo();
        processCommandOrders();
    }
}

static void unitOrder(Command command, int faction, int unit, int lat = 0, int lon = 0)
{
    CommandOrder co;
    co.command = command;
    co.parameters.factionid = faction;
    co.parameters.spawnid = unit;
    co.parameters.latitude = lat;
    co.parameters.longitude = lon;
    order(co);
}

static void step(int unit, int lat, int lon)
{
    coordinator.a_u_id = unit;
    units[unit]->availablemoves = units[unit]->getUnitMoves();
    unitOrder(Command::MoveUnitTo, vikings, unit, lat, lon);
}

static void board(int unit)
{
    units[unit]->availablemoves = units[unit]->getUnitMoves();
    unitOrder(Command::BoardShipOrder, vikings, unit);
}

static bool isAt(int unit, int lat, int lon)
{
    return units[unit]->latitude == lat && units[unit]->longitude == lon;
}

int TestCase_025::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        boat = placeUnit<Trireme>(vikings, 1, 10);
        int foreign = placeUnit<Trireme>(romans, 3, 9);
        int w = placeUnit<Warrior>(vikings, 1, 4);
        w3 = placeUnit<Warrior>(vikings, 2, 7);
        w2 = placeUnit<Warrior>(vikings, 2, 8);
        Ship *ship = dynamic_cast<Ship*>(units[boat]);

        travel(w, 1, 10);
        REQUIRE(isAt(w, 1, 4), "a ship that does not touch the coast cannot be reached");
        step(boat, 1, 9);
        travel(w, 1, 9);
        REQUIRE(isAt(w, 1, 9) && shipCarrying(units[w]) == ship && units[w]->isSentry() && !units[w]->isAuto(), "GoTo must take a unit aboard a ship next to the coast");
        travel(w2, 3, 9);
        REQUIRE(isAt(w2, 2, 8), "GoTo must not board a foreign ship");
        step(w2, 3, 9);
        REQUIRE(isAt(w2, 2, 8) && dynamic_cast<Ship*>(units[foreign])->manifest() == 0, "a step must not board a foreign ship either");
        travel(w2, 1, 9);
        REQUIRE(shipCarrying(units[w2]) == ship && ship->manifest() == 2, "the second unit fits");
        travel(w3, 1, 9);
        REQUIRE(isAt(w3, 2, 7), "a full ship cannot be boarded");

        // ---- B ----
        travel(boat, 0, 8);
        REQUIRE(isAt(boat, 0, 8) && ship->manifest() == 0 && isAt(w, 0, 8) && !units[w]->isSentry(), "GoTo takes the ship into port and the passengers get off");
        travel(boat, 0, 13);
        REQUIRE(isAt(boat, 0, 13) && isAt(w, 0, 8), "GoTo must take a docked ship out to sea, without them");
        travel(boat, 0, 8);
        REQUIRE(isAt(boat, 0, 8), "and back");

        // ---- C ----
        step(w3, 1, 7);
        step(w3, 0, 8);
        REQUIRE(isAt(w3, 0, 8) && ship->manifest() == 0 && !units[w3]->isSentry(), "entering the city must not board the docked ship");

        // ---- D ----
        units[w]->availablemoves = units[w]->getUnitMoves();
        unitOrder(Command::BoardShipOrder, romans, w);
        REQUIRE(ship->manifest() == 0, "another faction cannot give the order");
        units[w]->availablemoves = 0;
        unitOrder(Command::BoardShipOrder, vikings, w);
        REQUIRE(ship->manifest() == 0, "boarding needs moves, as at sea");
        board(w);
        REQUIRE(shipCarrying(units[w]) == ship && units[w]->isSentry() && units[w]->availablemoves == 0, "BoardShipOrder boards the docked ship");
        board(w);
        REQUIRE(ship->manifest() == 1, "a unit boards only once");
        units[w2]->availablemoves = units[w2]->getUnitMoves();
        coordinator.a_u_id = w2;
        handleKeypress('B', 0, 0);
        processCommandOrders();
        REQUIRE(shipCarrying(units[w2]) == ship, "'B' boards the active unit");
        board(w3);
        REQUIRE(shipCarrying(units[w3]) == nullptr && !units[w3]->isSentry(), "a full ship is refused in port too");
        travel(boat, 0, 11);
        REQUIRE(isAt(w, 0, 11) && isAt(w2, 0, 11) && isAt(w3, 0, 8), "the passengers sail with the ship, the others stay");
        board(w3);
        REQUIRE(shipCarrying(units[w3]) == nullptr, "no ship in port, no boarding");
        int visitor = placeUnit<Trireme>(romans, 0, 8);
        map.cell(0,8).setCityOwnership(vikings, port);
        board(w3);
        REQUIRE(dynamic_cast<Ship*>(units[visitor])->manifest() == 0, "a foreign ship is not boarded");
        units[visitor]->latitude = 8; units[visitor]->longitude = 20;

        // ---- E ----
        travel(boat, 0, 8);
        Resource *twin = new Commodity(w, "", "Twin");           // A stack with the id of the unit.
        ship->board(dynamic_cast<Shippable*>(twin));
        board(w);
        REQUIRE(ship->manifest() == 2, "a unit and a stack aboard");
        units[w]->availablemoves = units[w]->getUnitMoves();
        unitOrder(Command::ActivateUnitOrder, vikings, w);
        REQUIRE(shipCarrying(units[w]) == nullptr && !units[w]->isSentry(), "waking up in port leaves the ship");
        REQUIRE(ship->manifest() == 1 && ship->getCargo()[0] == dynamic_cast<Shippable*>(twin), "and the stack with the same id stays");
        board(w);
        step(w, 0, 7);
        REQUIRE(isAt(w, 0, 7) && ship->manifest() == 1, "a passenger ordered to move in port leaves the ship");
        travel(w, 0, 8);
        board(w);
        unitOrder(Command::DisbandUnitOrder, vikings, w);
        REQUIRE(units.find(w) == units.end() && ship->manifest() == 1, "a disbanded passenger must not stay in the ship");
        board(w2);
        units[w2]->markForDeletion();
        return 0;       // cleanUnits() erases it when its animation ends.
    }
    if (tick == 120)
    {
        Ship *ship = dynamic_cast<Ship*>(units[boat]);
        REQUIRE(units.find(w2) == units.end() && ship->manifest() == 1, "nor a killed one");
        REQUIRE(map.cell(0,8).isOwnedBy(vikings), "the city keeps its tile");
        travel(boat, 0, 10);
        REQUIRE(isAt(boat, 0, 10), "the ship sails on");

        // ---- F ----
        step(boat, 1, 9);
        step(w3, 1, 8);
        step(w3, 1, 9);
        REQUIRE(shipCarrying(units[w3]) == ship, "aboard at sea");
        units[w3]->availablemoves = units[w3]->getUnitMoves();
        unitOrder(Command::ActivateUnitOrder, vikings, w3);
        REQUIRE(shipCarrying(units[w3]) == ship, "waking up at sea does not leave the ship");
        step(w3, 2, 8);
        REQUIRE(isAt(w3, 2, 8) && shipCarrying(units[w3]) == nullptr, "a passenger that walks off at sea leaves the ship");
        REQUIRE(map.cell(1,9).isOwnedBy(vikings), "and the ship keeps its tile");
        step(w3, 1, 9);
        step(boat, 1, 8);
        REQUIRE(isAt(w3, 1, 8) && shipCarrying(units[w3]) == nullptr && map.cell(1,9).isOwnedBy(vikings), "the ship lands it, and keeps its tile");
        step(boat, 1, 10);
        REQUIRE(isAt(w3, 1, 8), "the landed unit stays on land");

        printf("TC025: GoTo boards at sea and leaves port; in port only BoardShipOrder boards; leaving a docked ship.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_025();
}
