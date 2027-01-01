//  testcase_053.cpp
//  bunmei
//
//  Landing on foreign land (saves/english8: two Troopships at war could not land on the French coast).
//    A: at peace nobody lands.
//    B: under open borders (Trade Agreement) a unit lands, but the land keeps its owner.
//    C: at war a unit lands on a tile of the enemy and on one worked by its city, and takes them;
//       an unarmed unit too. One unit per order.
//    D: on its own land it lands too.
//    E: nobody lands on top of an enemy unit, nor in an enemy city.
//    F: a ship that beats a unit on land, alone or in a city, stays at sea with its passengers.

#include "testcase_053.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../resources.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Troopship.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern int year;

extern std::unordered_map<int, City*> cities;

static int boat = -1, cargo[6], lone = -1, guard = -1;
static int vikings = -1, romans = -1, roma = -1, ostia = -1;

TestCase_053::TestCase_053()
{

}

TestCase_053::~TestCase_053()
{

}

int TestCase_053::number()
{
    return 53;
}

std::string TestCase_053::title()
{
    return std::string("A ship lands its units on foreign land by the DefCon table, as if they walked in");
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

void TestCase_053::init()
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

    roma = placeCity(romans, 0, 7, "Roma");

    // The coast belongs to the Romans, as their culture leaves it: (2,8) is worked by the city.
    for (int lat = -8; lat <= 8; lat++)
        map.cell(lat,8).setOwnedBy(romans);
    map.cell(2,8).setCityOwnership(romans, roma);
    ostia = placeCity(romans, -1, 8, "Ostia");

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

static void sail(int boat, int lat, int lon)
{
    CommandOrder co;
    co.command = Command::MoveUnitTo;
    co.parameters.factionid = vikings;
    co.parameters.spawnid = boat;
    co.parameters.latitude = lat;
    co.parameters.longitude = lon;
    coordinator.a_u_id = boat;
    units[boat]->availablemoves = units[boat]->getUnitMoves();
    order(co);
}

static bool isAt(int unit, int lat, int lon)
{
    return units[unit]->latitude == lat && units[unit]->longitude == lon;
}

int TestCase_053::check(int tick)
{
    if (tick == 50)
    {
        boat = placeUnit<Troopship>(vikings, 2, 9);
        Ship *ship = dynamic_cast<Ship*>(units[boat]);
        for (int i = 0; i < 6; i++)
        {
            cargo[i] = (i == 2) ? placeUnit<Settler>(vikings, 5, 0) : placeUnit<Warrior>(vikings, 5, 0);
            moveOntoNavalUnit(units[cargo[i]], ship, 2, 9);
        }
        REQUIRE(ship->manifest() == 6, "six units aboard");

        // ---- A ----
        sail(boat, 1, 8);
        REQUIRE(ship->manifest() == 6 && map.cell(1,8).isOwnedBy(romans), "at peace nobody lands");

        // ---- B ----
        diplomacy[vikings][romans].setStatus(TRADE_AGREEMENT);
        sail(boat, 1, 8);
        REQUIRE(ship->manifest() == 5 && isAt(cargo[0], 1, 8), "open borders: a unit lands");
        REQUIRE(map.cell(1,8).isOwnedBy(romans), "and the land keeps its owner");

        // ---- C ----
        diplomacy[vikings][romans].setStatus(FOE);
        sail(boat, 3, 8);
        REQUIRE(ship->manifest() == 4 && isAt(cargo[1], 3, 8) && !units[cargo[1]]->isSentry(), "at war a unit lands on enemy land");
        REQUIRE(map.cell(3,8).isOwnedBy(vikings) && units[cargo[1]]->availablemoves == 0, "takes the tile, and its turn is over");
        REQUIRE(isAt(boat, 2, 9) && map.cell(2,9).isOwnedBy(vikings), "the ship stays at sea");
        sail(boat, 2, 8);
        REQUIRE(ship->manifest() == 3 && isAt(cargo[2], 2, 8) && map.cell(2,8).isOwnedBy(vikings), "an unarmed unit lands on a tile the city works");

        // ---- D ----
        sail(boat, 3, 8);
        REQUIRE(ship->manifest() == 2 && isAt(cargo[3], 3, 8), "a second unit lands on the same tile, now its own");

        // ---- E ----
        sail(boat, 1, 9);
        sail(boat, 0, 9);
        sail(boat, -1, 8);
        REQUIRE(isAt(boat, 0, 9) && ship->manifest() == 2 && cities[ostia]->faction == romans, "nobody lands in an enemy city");
        lone = placeUnit<Warrior>(romans, 0, 8);
        sail(boat, 0, 8);
        REQUIRE(ship->manifest() == 2, "nobody lands on top of an enemy unit");

        // ---- F ----
        REQUIRE(units[lone]->isDying() && isAt(boat, 0, 9), "the ship beats the unit from the sea");
        REQUIRE(!map.cell(0,8).isOwnedBy(vikings) && map.cell(0,9).isOwnedBy(vikings), "and takes no land");
        guard = placeUnit<Warrior>(romans, -1, 8);
        sail(boat, -1, 8);
        REQUIRE(units[guard]->isDying() && cities[ostia]->faction == romans, "it beats the defender of a city too");
    }
    if (tick == 120)
    {
        REQUIRE(units.count(lone) == 0 && units.count(guard) == 0, "the beaten units are gone");
        REQUIRE(isAt(boat, 0, 9) && isAt(cargo[4], 0, 9) && isAt(cargo[5], 0, 9), "the ship and its passengers are at sea");
        sail(boat, 0, 8);
        REQUIRE(isAt(cargo[4], 0, 8) && map.cell(0,8).isOwnedBy(vikings), "now the coast is clear to land");

        printf("TC053: landings follow the DefCon table; a ship that wins stays at sea.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_053();
}
