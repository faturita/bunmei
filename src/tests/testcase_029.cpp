//  testcase_029.cpp
//  bunmei
//
//  An enemy guest on our own land (saves/aztecs1: a Roman Worker on a working tile of an Aztec city,
//  at war, and the Aztec Warrior next to it walked onto its tile without fighting).  An island
//  (lat,lon -8..8); (0,1) is worked by an Aztec city and a Roman Worker stands there without owning
//  it (it walked in under open borders).  Aztecs and Romans are FOES.
//    A: an Aztec Settler (attack 0) has no path onto the Worker's tile.
//    B: the Aztec Warrior at (0,0) steps onto (0,1): it is a battle, the Worker is destroyed and the
//       Warrior takes the tile, which stays Aztec.
//    C: (saves/game1) the Aztec Settler at (2,0) walks into its own city at (2,1): no "cannot attack".

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_029.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Worker.h"
#include "../City.h"

#include "../messages.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::vector<Message> messages;

static int aztecs = -1, romans = -1, warrior = -1, settler = -1, worker = -1;
static int phase = 0, mark = 0;

TestCase_029::TestCase_029()
{

}

TestCase_029::~TestCase_029()
{

}

int TestCase_029::number()
{
    return 29;
}

std::string TestCase_029::title()
{
    return std::string("An enemy guest on our own land is attacked: hostility comes from its faction, not from the tile");
}

// claim = false places a guest: the tile keeps its owner.
template <class T> static int placeUnit(int faction, int lat, int lon, bool claim = true)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    if (claim)
        map.cell(lat,lon).setOwnedBy(faction);
    return u->id;
}

void TestCase_029::init()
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

    factions.push_back(createFaction(findFactionDefinition("Aztec")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    aztecs = factions.first();
    for (auto& f : factions)
    {
        if (f->id != aztecs) romans = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    diplomacy[aztecs][romans].setStatus(FOE);
    diplomacy[romans][aztecs].setStatus(FOE);

    map.cell(0,1).setCityOwnership(aztecs, 99);          // Worked by an Aztec city.

    warrior = placeUnit<Warrior>(aztecs, 0, 0);
    settler = placeUnit<Settler>(aztecs, 2, 0);
    City *home = new City(&map, aztecs, getNextCityId(), 2, 1);
    home->setName("Tenochtitlan");
    cities[home->id] = home;
    worker  = placeUnit<Worker>(romans, 0, 1, false);   // The guest.
    units[worker]->fortify();
    int keeper = placeUnit<Warrior>(romans, -6, -6);    // Romans do not vanish with the Worker.
    units[keeper]->fortify();

    coordinator.a_f_id = aztecs;
    coordinator.v_f_id = aztecs;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

int TestCase_029::check(int tick)
{
    if (tick == 50)
    {
        REQUIRE(map.cell(0,1).isOwnedBy(aztecs), "setup: the Worker's tile is Aztec");

        // ---- A ----
        REQUIRE(findPath(units[settler], 0, 1).empty(), "a Settler has no path onto a tile where a Roman stands");

        // ---- C ----
        CommandOrder walk;
        walk.command = Command::MoveUnitTo;
        walk.parameters.spawnid = settler;
        walk.parameters.factionid = aztecs;
        walk.parameters.latitude = 2;
        walk.parameters.longitude = 1;
        coordinator.push(walk);

        // ---- B ----
        CommandOrder co;
        co.command = Command::MoveUnitTo;
        co.parameters.spawnid = warrior;
        co.parameters.factionid = aztecs;
        co.parameters.latitude = 0;
        co.parameters.longitude = 1;
        coordinator.push(co);
        phase = 1;
        mark = tick;
    }
    if (phase == 1 && tick == mark + 2)
    {
        REQUIRE(units.find(warrior) != units.end(), "the Warrior survives (attack 1 against defense 0)");
        Unit *w = units[warrior];
        REQUIRE(units.find(worker) == units.end() || units[worker]->isDying(),
                "the Aztec Warrior destroys the Roman Worker on Aztec land");
        REQUIRE(w->latitude == 0 && w->longitude == 1, "the Warrior takes the tile");
        REQUIRE(map.cell(0,1).isOwnedBy(aztecs), "the tile stays Aztec");

        Unit *s = units[settler];
        REQUIRE(s->latitude == 2 && s->longitude == 1, "the Settler walks into its own city");
        for (auto &m : messages)
            REQUIRE(m.msg.find("cannot attack") == std::string::npos, "entering our own city is no attack");
        phase = 2;
    }
    if (phase == 2 && units.find(worker) == units.end())
    {
        REQUIRE(map.cell(0,1).isOwnedBy(aztecs), "the tile stays Aztec after the Worker is removed");

        printf("TC029: no path onto the enemy guest for a Settler; the Warrior destroys it and holds the tile; the Settler enters its own city.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        REQUIRE(false, "the Worker was never removed");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_029();
}
