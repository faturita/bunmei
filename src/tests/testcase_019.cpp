//  testcase_019.cpp
//  bunmei2
//
//  The information screen (infoui.cpp, bunmei's, and bunmei's TC043), through the keys:
//    A: getCitiesForFaction() lists the faction's cities only (two Viking, one Roman).
//    B: '#' opens the screen (view 3); the game draws it for a while (drawInfoScreen() every
//       frame) without crashing; '#' again closes it.
//    C: '#' then ESC also goes back to the map.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_019.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../City.h"
#include "../infoui.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

static int vikings = -1, romans = -1;

TestCase_019::TestCase_019()
{

}

TestCase_019::~TestCase_019()
{

}

int TestCase_019::number()
{
    return 19;
}

std::string TestCase_019::title()
{
    return std::string("Information screen: the faction's cities, '#' toggles view 3, ESC closes it");
}

static void placeCity(int faction, int lat, int lon, const char *name)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
}

void TestCase_019::init()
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

    placeCity(vikings, 0, 0, "Kattegat");
    placeCity(vikings, 0, 5, "Birka");
    placeCity(romans, -5, 0, "Roma");

    // A unit with its moves left: the Vikings' turn stays open.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

int TestCase_019::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        std::vector<City*> v = getCitiesForFaction(vikings);
        std::vector<City*> r = getCitiesForFaction(romans);
        REQUIRE(v.size() == 2 && r.size() == 1, "two Viking cities and one Roman");
        for (City *c : v)
            REQUIRE(c->faction == vikings, "only the faction's own cities are listed");
        REQUIRE(std::string(r[0]->name) == "Roma", "the Roman list holds Roma");
        REQUIRE(getCitiesForFaction(17).empty(), "an unknown faction has no cities");

        // ---- B ----
        REQUIRE(controller.view == 1, "the map is on");
        handleKeypress('#', 0, 0);
        REQUIRE(controller.view == 3, "'#' opens the information screen");
    }
    if (tick == 100)
    {
        REQUIRE(controller.view == 3, "it stays open (drawn for 50 ticks)");
        handleKeypress('#', 0, 0);
        REQUIRE(controller.view == 1, "'#' again closes it");

        // ---- C ----
        handleKeypress('#', 0, 0);
        handleKeypress(27, 0, 0);
        REQUIRE(controller.view == 1, "ESC goes back to the map");

        printf("TC019: cities per faction, '#' opens/closes view 3 (drawn), ESC.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_019();
}
