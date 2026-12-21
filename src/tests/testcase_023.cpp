//  testcase_023.cpp
//  bunmei
//
//  Trade without a screen, as an AI or a remote player does it: only with CommandOrders, each one
//  going through serialize()/deserialize().  An island (lat,lon -8..8): the Vikings (an AI here) have
//  Kattegat (capital, 0,0), the Romans have Roma (-6,0), with borders, and the port of Ostia (8,8).
//    A: PEACE, with Roman land all around Roma: the Wagon has no way to get next to it.  With one
//       free tile next to the city there is one, and the GoTo opens trade from that tile.
//    B: the whole trip: load 30 iron, GoTo Roma, sell 20, buy 15 copper, GoTo home, unload 5.
//       No screen opens for an AI.
//    C: a Trireme opens trade with Ostia from the sea.
//    D: refused: buying with no open trade, after moving away, or at war; loading from a foreign city
//       or from far away; another faction's unit; coins as cargo; a negative quantity.
//    E: a Transport's path goes around a foreign city with open borders instead of through it.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_023.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../City.h"
#include "../resources.h"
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
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int, int> prices;

static int vikings = -1, romans = -1;
static int kattegat = -1, roma = -1, ostia = -1;
static int wagon = -1, trireme = -1;

TestCase_023::TestCase_023()
{

}

TestCase_023::~TestCase_023()
{

}

int TestCase_023::number()
{
    return 23;
}

std::string TestCase_023::title()
{
    return std::string("Trade with orders only: an AI's Transports load, travel, sell, buy and unload; bad cargo orders are refused");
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

void TestCase_023::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initPrices(prices);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        if (f->id != vikings) romans = f->id;
        f->autoPlayer = false;          // check() makes the Vikings an AI: nobody moves before.
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    diplomacy[vikings][romans].setStatus(PEACE);

    kattegat = placeCity(vikings, 0, 0, "Kattegat");
    cities[kattegat]->setCapitalCity();
    roma  = placeCity(romans, -6, 0, "Roma");
    ostia = placeCity(romans, 8, 8, "Ostia");
    for (int lat = -7; lat <= -5; lat++)
        for (int lon = -1; lon <= 1; lon++)
            if (lat != -6 || lon != 0)
                map.cell(lat,lon).setCityOwnership(romans, 99);   // Not Roma's: it would release the tiles it cannot work.

    wagon   = placeUnit<Wagon>(vikings, 0, 0);
    trireme = placeUnit<Trireme>(vikings, 8, 10);
    placeUnit<Warrior>(vikings, -8, -8);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = wagon;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// Sends the order as text, as a remote player would, and runs it.
static void order(CommandOrder co)
{
    CommandOrder received;
    if (CommandOrder::deserialize(co.serialize(), received))
        coordinator.push(received);
    processCommandOrders();
}

static void cargo(Command command, int faction, int unit, int city, int resource, int quantity)
{
    CommandOrder co;
    co.command = command;
    co.parameters.factionid = faction;
    co.parameters.spawnid = unit;
    co.parameters.cityid = city;
    co.parameters.resourceid = resource;
    co.parameters.quantity = quantity;
    order(co);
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

static int tradingWith(int unit)
{
    return dynamic_cast<Transport*>(units[unit])->tradecityid;
}

static int aboard(int unit, int resource)
{
    int amount = 0;
    for (Shippable* s : dynamic_cast<Transport*>(units[unit])->getCargo())
        if (s->getId() == resource) amount += dynamic_cast<Resource*>(s)->amount;
    return amount;
}

int TestCase_023::check(int tick)
{
    if (tick == 50)
    {
        // Everything runs inside this tick, so the AI's own decisions do not get in the way.
        factions[vikings]->autoPlayer = true;
        City *k = cities[kattegat], *r = cities[roma];
        k->resources[iron] = 50;   k->resources[COINS] = 100; k->resources[copper] = 0;
        r->resources[copper] = 40; r->resources[COINS] = 100; r->resources[iron] = 0;

        // ---- A ----
        REQUIRE(findPath(units[wagon], -6, 0).empty(), "at PEACE, a city surrounded by its own land cannot be reached");
        map.cell(-5,1).releaseOwner();
        map.cell(-5,1).f_id_owner = FREE_LAND;
        map.cell(-5,1).owners = 0;
        map.cell(-5,1).c_id_owner = UNASSIGNED_LAND;
        REQUIRE(!findPath(units[wagon], -6, 0).empty(), "one free tile next to the city is enough");

        // ---- B ----
        cargo(Command::LoadCargoOrder, vikings, wagon, kattegat, iron, 30);
        REQUIRE(aboard(wagon, iron) == 30 && k->resources[iron] == 20, "the Wagon loads the 30 iron it was asked to");
        cargo(Command::SellResourceOrder, vikings, wagon, roma, iron, 20);
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, copper, 15);
        REQUIRE(aboard(wagon, iron) == 30 && aboard(wagon, copper) == 0 && r->resources[COINS] == 100, "D: no trade before it is open");

        travel(wagon, -6, 0);
        REQUIRE(units[wagon]->latitude == -5 && units[wagon]->longitude == 1, "the Wagon goes to the free tile and stays outside the city");
        REQUIRE(tradingWith(wagon) == roma, "an AI's Wagon opens trade at PEACE");
        REQUIRE(controller.view == 1, "no screen opens for an AI");

        cargo(Command::SellResourceOrder, vikings, wagon, roma, iron, 20);
        REQUIRE(aboard(wagon, iron) == 10 && r->resources[iron] == 20, "it sells 20 of its 30 iron");
        REQUIRE(k->resources[COINS] == 120 && r->resources[COINS] == 80, "Roma pays the capital");
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, copper, 15);
        REQUIRE(aboard(wagon, copper) == 15 && r->resources[copper] == 25, "it buys 15 copper");
        REQUIRE(k->resources[COINS] == 105 && r->resources[COINS] == 95, "the capital pays Roma");

        // ---- D, with the trade open ----
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, copper, -5);
        cargo(Command::SellResourceOrder, vikings, wagon, roma, copper, -5);
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, COINS, 10);
        cargo(Command::BuyResourceOrder, romans, wagon, roma, copper, 10);
        cargo(Command::BuyResourceOrder, vikings, wagon, ostia, copper, 10);
        cargo(Command::LoadCargoOrder, vikings, wagon, roma, copper, 10);
        cargo(Command::LoadCargoOrder, vikings, wagon, kattegat, iron, 10);
        cargo(Command::UnloadCargoOrder, vikings, wagon, kattegat, copper, 10);
        REQUIRE(aboard(wagon, copper) == 15 && aboard(wagon, iron) == 10 && aboard(wagon, COINS) == 0, "bad orders must not change the cargo");
        REQUIRE(r->resources[copper] == 25 && k->resources[iron] == 20 && k->resources[copper] == 0 && k->resources[COINS] == 105 && r->resources[COINS] == 95, "nor any city");

        diplomacy[vikings][romans].setStatus(FOE);
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, copper, 10);
        REQUIRE(aboard(wagon, copper) == 15, "a war ends the trade");
        diplomacy[vikings][romans].setStatus(PEACE);

        // ---- B, back home ----
        travel(wagon, 0, 0);
        REQUIRE(units[wagon]->latitude == 0 && units[wagon]->longitude == 0 && tradingWith(wagon) == -1, "the Wagon is back, and moving closed the trade");
        cargo(Command::BuyResourceOrder, vikings, wagon, roma, copper, 10);
        REQUIRE(aboard(wagon, copper) == 15, "no trade after moving away");
        cargo(Command::UnloadCargoOrder, vikings, wagon, kattegat, copper, 5);
        REQUIRE(aboard(wagon, copper) == 10 && k->resources[copper] == 5, "it unloads 5 of its 15 copper");
        cargo(Command::UnloadCargoOrder, vikings, wagon, kattegat, copper, 0);
        REQUIRE(aboard(wagon, copper) == 0 && k->resources[copper] == 15, "quantity 0 is the whole stack");

        // ---- D, at home with a free slot: only the owner, the city and the kind of cargo are wrong ----
        cargo(Command::LoadCargoOrder, romans, wagon, kattegat, copper, 5);
        REQUIRE(aboard(wagon, copper) == 0, "a faction cannot load another faction's Wagon");
        cargo(Command::LoadCargoOrder, vikings, wagon, roma, copper, 5);
        REQUIRE(aboard(wagon, copper) == 0, "a Wagon loads only from the city where it is");
        cargo(Command::LoadCargoOrder, vikings, wagon, kattegat, COINS, 5);
        REQUIRE(aboard(wagon, COINS) == 0 && k->resources[COINS] == 105, "coins are not cargo");

        // ---- C ----
        travel(trireme, 8, 8);
        REQUIRE(tradingWith(trireme) == ostia && map.cell(units[trireme]->latitude, units[trireme]->longitude).code == OCEAN, "a Trireme opens trade from the sea");

        // ---- E ----
        diplomacy[vikings][romans].setStatus(TRADE_AGREEMENT);
        travel(wagon, -5, 0);
        map.cell(-6,-1).bioma = MOUNTAINS;            // The way through Roma would be the cheapest.
        map.cell(-6,1).bioma = MOUNTAINS;
        std::vector<coordinate> path = findPath(units[wagon], -7, 0);
        REQUIRE(units[wagon]->latitude == -5 && !path.empty(), "open borders: the Wagon enters Roman land");
        for (coordinate c : path)
            REQUIRE(!(c.lat == -6 && c.lon == 0), "the path must go around Roma, where it would stop to trade");

        printf("TC023: closed borders, whole trade trip with orders only, Trireme, refused orders, path around a market.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_023();
}
