//  testcase_034.cpp
//  bunmei
//
//  /ruthless (usercontrols.cpp teletype, engine.cpp captureCity/destroyCity).  Vikings (human)
//  against Romans (human, NO_CONTACT: landSeizure).  Two undefended Roman cities of pop 5, a
//  Viking Swordman a step west of each.  An idle Viking Warrior keeps the Vikings' turn open.
//    A: typing /ruthless turns it on, with a message.
//    B: the Swordman moves into Roma (pop 5, a Roman Settler inside): Roma is destroyed, all its
//       tiles are free land again, the Swordman holds the tile, the Settler is captured.
//    C: typing /ruthless again turns it off: the other Swordman conquers Antium as before.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_034.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../City.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Swordman.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1;
static int swordB = -1, settlerB = -1, swordC = -1;
static int roma = -1, antium = -1;

TestCase_034::TestCase_034()
{

}

TestCase_034::~TestCase_034()
{

}

int TestCase_034::number()
{
    return 34;
}

std::string TestCase_034::title()
{
    return std::string("/ruthless: a captured city is destroyed regardless of its population");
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

// A city of pop 5 working 5 tiles besides its own.
static int placeCity(int faction, int lat, int lon, const char *name)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    c->setCityPop(5);
    for (int i = 0; i < 5; i++) c->assignWorkingTile();
    return c->id;
}

void TestCase_034::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -10; lat <= 10; lat++)
        for (int lon = -10; lon <= 10; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate(r == FOOD ? 2 : 0);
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

    roma   = placeCity(romans, -4, 2, "Roma");     settlerB = placeUnit<Settler>(romans, -4, 2);
    antium = placeCity(romans,  5, 2, "Antium");
    swordB = placeUnit<Swordman>(vikings, -4, 1);
    swordC = placeUnit<Swordman>(vikings,  5, 1);
    placeUnit<Warrior>(vikings, -9, -9);           // Idle: the Vikings' turn never ends by itself.

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = swordB;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void typeLine(const char *text)
{
    handleKeypress('t', 0, 0);
    for (int i = 0; text[i]; i++)
        handleKeypress((unsigned char)text[i], 0, 0);
    handleKeypress(13, 0, 0);
}

// The player selects unit `id` and presses 'd' (one tile east).
static void east(int id)
{
    coordinator.a_u_id = id;
    handleKeypress('d', 0, 0);
}

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

static bool at(int id, int lat, int lon)
{
    return units.find(id) != units.end() && units[id]->latitude == lat && units[id]->longitude == lon;
}

int TestCase_034::check(int tick)
{
    if (tick == 50)
    {
        REQUIRE(cities[roma]->numberOfWorkingTiles() == 6 && cities[antium]->numberOfWorkingTiles() == 6, "setup: two pop-5 cities working 6 tiles each");

        // ---- A ----
        REQUIRE(!ruthless, "ruthless mode starts off");
        typeLine("/ruthless");
        REQUIRE(ruthless, "/ruthless turns it on");
        REQUIRE(posted("Ruthless mode is ON: captured cities are destroyed."), "/ruthless says so");

        east(swordB);
    }
    if (tick == 60)
    {
        // ---- B ----
        REQUIRE(cities.find(roma) == cities.end(), "Roma, pop 5, is destroyed");
        REQUIRE(findCityAt(-4, 2) == nullptr, "no city stands there any more");
        for (int lat = -7; lat <= -1; lat++)
            for (int lon = -1; lon <= 5; lon++)
                REQUIRE(!map.cell(lat,lon).belongsToCity(), "every tile Roma worked is free of any city");
        REQUIRE(at(swordB, -4, 2) && map.cell(-4,2).isOwnedBy(vikings), "the Swordman holds the ruins' tile");
        REQUIRE(units.find(settlerB) != units.end() && units[settlerB]->faction == vikings, "the Settler caught inside is captured");
        REQUIRE(posted("City Roma has been destroyed by Vikings."), "the destruction is announced");
        REQUIRE(cities.find(antium) != cities.end() && cities[antium]->faction == romans, "the other Roman city is untouched");

        // ---- C ----
        typeLine("/ruthless");
        REQUIRE(!ruthless && posted("Ruthless mode is OFF: captured cities are conquered."), "/ruthless again turns it off");
        east(swordC);
    }
    if (tick == 70)
    {
        REQUIRE(cities.find(antium) != cities.end() && cities[antium]->faction == vikings, "with ruthless off a city is conquered, not destroyed");
        REQUIRE(posted("City Antium has been conquered by Vikings. 0 pieces plundered."), "the usual conquest message");

        printf("TC034: /ruthless on: pop-5 Roma destroyed, tiles freed, units captured; off: Antium conquered.\n");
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
    return new TestCase_034();
}
