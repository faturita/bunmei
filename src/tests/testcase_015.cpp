//  testcase_015.cpp
//  bunmei2
//
//  Combat, bunmei's rules, every move through the 'd' key (east) as a player.  Vikings (human)
//  against Romans, NO_CONTACT (landSeizure) unless said otherwise.  Warrior 1/1, Swordman 4/1,
//  Spearman 1/3, Settler 0/0 (attack/defense).  An idle Viking Warrior far away keeps its moves,
//  so the Vikings' turn never ends during the test.
//    A: Swordman -> Roman Warrior on open land: wins, takes the tile (owned, moves 0); the loser
//       plays its destroy animation (drawn by the game) and cleanUnits() deletes it.
//    B: Warrior -> Roman Spearman: loses (steps in, dies, steps back), then deleted by cleanUnits();
//       the Spearman stays.
//    C: Settler -> Roman Warrior: "A Settler cannot attack because it has no attack power.", no move.
//    D: Swordman -> Roman city held only by a Settler (no defense): the city and the Settler
//       change faction, bunmei's messages.
//    E: Swordman -> Roman city with a Warrior: the Warrior dies, the city stays Roman and the
//       Swordman steps back to where it came from.
//    F: at PEACE the same move is no attack and no capture.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_015.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../City.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Swordman.h"
#include "../units/Spearman.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1;
static int swordA = -1, romanA = -1, warriorB = -1, spearB = -1, settlerC = -1, romanC = -1;
static int swordD = -1, settlerD = -1, swordE = -1, romanE = -1;
static int cityD = -1, cityE = -1;

TestCase_015::TestCase_015()
{

}

TestCase_015::~TestCase_015()
{

}

int TestCase_015::number()
{
    return 15;
}

std::string TestCase_015::title()
{
    return std::string("Combat: win and take the tile, lose, no attack power, capture a city, beat a city's defender, peace");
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
    return c->id;
}

void TestCase_015::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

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
        if (f->id != vikings) romans = f->id;
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    factions[romans]->autoPlayer = true;
    factions[romans]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    swordA   = placeUnit<Swordman>(vikings, -6, 0);  romanA = placeUnit<Warrior>(romans, -6, 1);
    warriorB = placeUnit<Warrior>(vikings, -3, 0);   spearB = placeUnit<Spearman>(romans, -3, 1);
    settlerC = placeUnit<Settler>(vikings, 0, 0);    romanC = placeUnit<Warrior>(romans, 0, 1);
    swordD   = placeUnit<Swordman>(vikings, 3, 0);
    cityD    = placeCity(romans, 3, 2, "Roma");      settlerD = placeUnit<Settler>(romans, 3, 2);
    swordE   = placeUnit<Swordman>(vikings, 6, 0);
    cityE    = placeCity(romans, 6, 2, "Antium");    romanE = placeUnit<Warrior>(romans, 6, 2);
    placeUnit<Warrior>(vikings, -8, -8);            // Idle: the Vikings' turn never ends by itself.

    // The two cities are a step away: the Swordmen walk one tile first (free land, no fight).
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = swordA;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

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

int TestCase_015::check(int tick)
{
    if (tick == 50) east(swordA);
    if (tick == 52) east(warriorB);
    if (tick == 54) east(settlerC);
    if (tick == 56) east(swordD);           // (3,0) -> (3,1), free land.
    if (tick == 58) east(swordE);           // (6,0) -> (6,1), free land.
    if (tick == 60)
    {
        // ---- A ----
        REQUIRE(at(swordA, -6, 1), "the winner takes the tile");
        REQUIRE(map.cell(-6,1).isOwnedBy(vikings) && units[swordA]->availablemoves == 0, "the tile is the winner's, and the attack ends its turn");
        REQUIRE(units.find(romanA) == units.end() || units[romanA]->isDestroying(), "the loser is being destroyed");

        // ---- B ----
        REQUIRE(units.find(warriorB) == units.end() || units[warriorB]->isDying(), "a losing attacker dies (its animation first)");
        REQUIRE(at(spearB, -3, 1), "the defender stays");

        // ---- C ----
        REQUIRE(at(settlerC, 0, 0) && at(romanC, 0, 1), "a Settler does not attack");
        REQUIRE(posted("A Settler cannot attack because it has no attack power."), "bunmei's message for no attack power");

        // The two Swordmen are next to the cities now; their move is refreshed for the attack.
        REQUIRE(at(swordD, 3, 1) && at(swordE, 6, 1), "the Swordmen walked to the cities");
        units[swordD]->availablemoves = units[swordD]->getUnitMoves();
        units[swordE]->availablemoves = units[swordE]->getUnitMoves();
        east(swordD);
    }
    if (tick == 62) east(swordE);
    if (tick == 120)
    {
        REQUIRE(units.find(romanA) == units.end(), "the destroyed unit is deleted once its animation ends");
        REQUIRE(units.find(warriorB) == units.end(), "the losing attacker is deleted once its animation ends (cleanUnits())");

        // ---- D ----
        City *d = cities[cityD];
        REQUIRE(at(swordD, 3, 2) && d->faction == vikings, "an undefended city is captured");
        REQUIRE(units[settlerD]->faction == vikings, "the units caught inside are captured too");
        REQUIRE(posted("City Roma has been conquered by Vikings. 0 pieces plundered."), "bunmei's conquest message");
        REQUIRE(posted("A Settler in Roma has been captured by Vikings."), "bunmei's message for the captured unit");

        // ---- E ----
        City *e = cities[cityE];
        REQUIRE(units.find(romanE) == units.end(), "the city's defender is beaten and deleted");
        REQUIRE(e->faction == romans, "a city whose defender dies is not taken by that attack");
        REQUIRE(at(swordE, 6, 1), "the attacker steps back to where it came from");

        // ---- F ----
        diplomacy[vikings][romans].setStatus(PEACE);
        units[swordE]->availablemoves = units[swordE]->getUnitMoves();
        east(swordE);
    }
    if (tick == 130)
    {
        REQUIRE(at(swordE, 6, 1) && cities[cityE]->faction == romans, "at PEACE a move into the city is neither an attack nor a capture");

        printf("TC015: win + tile, lose, no attack power, capture with units inside, defender beaten + step back, peace.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_015();
}
