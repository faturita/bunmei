//  testcase_026.cpp
//  bunmei
//
//  Ships sink with everybody aboard.  Land up to longitude 8, ocean from 9 on, at war:
//    A: attacked at sea, the ship defends and not its passengers; they all go down, "3 units have
//       been lost." and sounds/sink.wav is played.  The active unit can be one of them.
//    B: a ship that loses against a coastal city sinks with its passenger.
//    C: an empty ship: "1 unit has been lost."
//    D: in a port of its own the passengers survive, awake and off the ship, and nothing is posted.
//    E: a ship disbanded at sea sinks with its passengers.

#include <stdio.h>
#include <string.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_026.h"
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
#include "../units/Spearman.h"
#include "../units/Wagon.h"
#include "../units/Trireme.h"
#include "../messages.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern int year;

extern std::unordered_map<int, City*> cities;

extern std::vector<Message> messages;

// The last sound asked for (sounds.cpp).
struct SoundOrder { Vec3f source; char soundname[256]; };
extern SoundOrder soundelement;

static int vikings = -1, romans = -1, port = -1;
static int boatA = -1, a1 = -1, a2 = -1, boatB = -1, b1 = -1, boatC = -1, boatD = -1, d1 = -1, boatE = -1, e1 = -1;

TestCase_026::TestCase_026()
{

}

TestCase_026::~TestCase_026()
{

}

int TestCase_026::number()
{
    return 26;
}

std::string TestCase_026::title()
{
    return std::string("Sinking: a ship takes its passengers down at sea, not in its own port");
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

void TestCase_026::init()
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
    diplomacy[vikings][romans].setStatus(FOE);

    port = placeCity(vikings, 0, 8, "Port");
    placeCity(romans, 5, 8, "Ostia");
    units[placeUnit<Spearman>(romans, 5, 8)]->fortify();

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

static int passenger(int lat, int lon, int boat)
{
    int id = placeUnit<Warrior>(vikings, lat, lon);
    step(id, units[boat]->latitude, units[boat]->longitude);
    return id;
}

static bool gone(int id)
{
    return units.find(id) == units.end();
}

static int posted(const std::string &msg)
{
    int count = 0;
    for (auto &m : messages)
        if (m.msg == msg) count++;
    return count;
}

int TestCase_026::check(int tick)
{
    if (tick == 50)
    {
        // ---- A, the battle ----
        boatA = placeUnit<Trireme>(vikings, -5, 9);
        a1 = passenger(-5, 8, boatA);
        a2 = passenger(-4, 8, boatA);
        REQUIRE(dynamic_cast<Ship*>(units[boatA])->manifest() == 2, "two passengers aboard");
        int count = 0;
        REQUIRE(getDefender(-5, 9, count, romans) == units[boatA] && count == 1, "at sea only the ship defends");
        units[boatA]->destroy();                // As attack() leaves the loser.
        coordinator.a_u_id = a1;

        // ---- B ----
        boatB = placeUnit<Trireme>(vikings, 5, 9);
        b1 = passenger(4, 8, boatB);
        REQUIRE(shipCarrying(units[b1]) == units[boatB], "a passenger aboard for B");
        step(boatB, 5, 8);
        REQUIRE(units[boatB]->isDying() && units[boatB]->longitude == 8, "the Trireme loses against the city");
    }
    if (tick == 120)
    {
        REQUIRE(gone(boatA) && gone(a1) && gone(a2), "the ship sinks with its passengers");
        REQUIRE(posted("3 units have been lost.") == 1, "the message counts the ship and everybody aboard");
        REQUIRE(units.find(coordinator.a_u_id) != units.end() || coordinator.a_u_id == CONTROLLING_NONE, "the active unit is not a drowned one");
        REQUIRE(gone(boatB) && gone(b1), "a ship that loses against a city sinks with its passenger");
        REQUIRE(posted("2 units have been lost.") == 1, "and it is told");
        REQUIRE(strcmp(soundelement.soundname, "sounds/sink.wav") == 0, "the sound of sinking");
        strcpy(soundelement.soundname, "");

        // ---- C, D, E ----
        boatC = placeUnit<Trireme>(vikings, -7, 12);
        units[boatC]->destroy();

        boatD = placeUnit<Trireme>(vikings, 0, 8);
        d1 = placeUnit<Warrior>(vikings, 0, 8);
        unitOrder(Command::BoardShipOrder, vikings, d1);
        REQUIRE(shipCarrying(units[d1]) == units[boatD], "a passenger aboard in port");
        units[boatD]->destroy();

        boatE = placeUnit<Trireme>(vikings, 2, 9);
        e1 = passenger(2, 8, boatE);
        unitOrder(Command::DisbandUnitOrder, vikings, boatE);
        REQUIRE(gone(boatE) && gone(e1) && posted("2 units have been lost.") == 2, "a ship disbanded at sea sinks with its passenger");
    }
    if (tick == 190)
    {
        REQUIRE(gone(boatC) && posted("1 unit has been lost.") == 1, "an empty ship is one unit; the one in port is not told");
        REQUIRE(gone(boatD) && !gone(d1) && !units[d1]->isSentry() && shipCarrying(units[d1]) == nullptr, "in its own port the passenger survives, awake");
        REQUIRE(map.cell(0,8).isOwnedBy(vikings), "and the city keeps its tile");

        printf("TC026: sunk at sea, against a city, empty, in port, disbanded.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_026();
}
