//  testcase_051.cpp
//  bunmei
//
//  A city that completes a Palace becomes the capital. The Vikings have Birka, Kattegat (the capital)
//  and Uppsala, each with a Market; the Romans have Roma, their capital.
//    A: a Palace needs 1000 shields: with one less nothing changes.
//    B: completed in Birka: Birka has the flag and the only Palace, Kattegat keeps its Market. Roma,
//       of another faction, does not change. Kattegat still pays the units that year, Birka from the next one.
//    C: Kattegat, without a Palace now, can build one again and take the capital back.
//    D: a faction with no capital gets one by building a Palace.
//    E: the Romans conquer Uppsala, the capital: its Palace is destroyed, its Market is not. The Vikings
//       have no capital, the Romans still have only Roma. Birka builds a Palace: the capital again.
//       Conquering a city that is not a capital changes no capital.

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_051.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../City.h"
#include "../resources.h"
#include "../buildable.h"
#include "../government.h"
#include "../religion.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../font/DrawFonts.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int, int> commodityxresource;

static int vikings = -1, romans = -1, kattegat = -1, birka = -1, uppsala = -1, roma = -1;

TestCase_051::TestCase_051()
{

}

TestCase_051::~TestCase_051()
{

}

int TestCase_051::number()
{
    return 51;
}

std::string TestCase_051::title()
{
    return std::string("A new Palace moves the capital: the previous one loses its Palace");
}

static int placeCity(int faction, const char *name, int lat, int lon)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    c->buildings.push_back((Building*)buildableFactoryById(BUILDABLE_MARKET)->create());
    return c->id;
}

static void placeWarrior(int faction, int lat, int lon)
{
    Warrior *u = new Warrior();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
}

void TestCase_051::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);

    // Each worked tile gives 2 coins and 10 trade: the coins of a city are both, harvested and converted.
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate(r == COINS ? 2 : r == TRADE ? 10 : r == FOOD ? 1 : 0);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    romans = factions.next(vikings);
    for (auto& f : factions)
    {
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions) setGovernment(f, GOVERNMENT_REPUBLIC, dee);     // The common rules: no waste, debts allowed.

    birka    = placeCity(vikings, "Birka", 0, 15);
    kattegat = placeCity(vikings, "Kattegat", 0, 0);
    uppsala  = placeCity(vikings, "Uppsala", 0, -15);
    roma     = placeCity(romans, "Roma", 15, 0);
    for (int id : {kattegat, roma})
    {
        cities[id]->setCapitalCity();
        cities[id]->buildings.push_back((Building*)buildableFactoryById(BUILDABLE_PALACE)->create());
    }

    for (int i = 0; i < 3; i++) placeWarrior(vikings, 0, 0);
    placeWarrior(romans, 15, 0);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static int palaces(int city)
{
    int n = 0;
    for (Building *b : cities[city]->buildings) n += (b->getSubType() == BUILDING_PALACE);
    return n;
}

// `city` is the capital with the only Palace, among the three Viking cities; none if it is -1.
static bool capitalIs(int city)
{
    for (int id : {birka, kattegat, uppsala})
        if (cities[id]->isCapitalCity() != (id == city) || palaces(id) != (id == city)) return false;
    return cities[roma]->isCapitalCity() && palaces(roma) == 1;
}

// A year in which `city` is building a Palace, and ends its gathering with that many shields.
static void palaceYear(int city, int shields)
{
    City *c = cities[city];
    for (auto& [id, o] : cities) { o->resources[COINS] = 0; o->resources[FOOD] = 20; }
    while (!c->productionQueue.empty()) c->productionQueue.pop();
    c->productionQueue.push(buildableFactoryById(BUILDABLE_PALACE));
    c->resources[SHIELDS] = shields - cityProductionRate(c, SHIELDS);
    endOfYear();
}

// A Roman Warrior walks into the undefended city.
static bool conquer(int id)
{
    City *c = cities[id];
    c->noDefense();
    placeWarrior(romans, c->latitude, c->longitude + 1);
    Unit *invader = nullptr;
    for (Unit *u : unitsAt(coordinate(c->latitude, c->longitude + 1))) if (u->faction == romans) invader = u;
    bool forceBreak = false;
    return captureCity(invader, c->latitude, c->longitude, forceBreak) && c->faction == romans;
}

int TestCase_051::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(capitalIs(kattegat), "setup: Kattegat is the capital");
        REQUIRE(!canCityBuild(cities[kattegat], buildableFactoryById(BUILDABLE_PALACE)) && canCityBuild(cities[birka], buildableFactoryById(BUILDABLE_PALACE)), "any city but the capital can build a Palace");
        palaceYear(birka, 999);
        REQUIRE(capitalIs(kattegat), "a Palace is not built with 999 shields");

        // ---- B ----
        int coins = cityProductionRate(cities[birka], COINS), old = cityProductionRate(cities[kattegat], COINS);
        palaceYear(birka, 1000);
        REQUIRE(cities[birka]->resources[SHIELDS] == 0, "the Palace takes 1000 shields");
        REQUIRE(capitalIs(birka), "Birka is the capital, with the only Palace of the Vikings");
        REQUIRE(cities[kattegat]->buildings.size() == 1 && cities[birka]->buildings.size() == 2, "the previous capital keeps its other buildings");
        REQUIRE(cities[birka]->resources[COINS] == coins - 1 && cities[kattegat]->resources[COINS] == old - 2 - 3, "the capital of that year paid the units and both its buildings");
        REQUIRE(factionCapital(vikings) == cities[birka], "and it is the treasury");

        // ---- C ----
        REQUIRE(canCityBuild(cities[kattegat], buildableFactoryById(BUILDABLE_PALACE)), "the previous capital can build a Palace again");
        palaceYear(kattegat, 1000);
        REQUIRE(capitalIs(kattegat), "and take the capital back");

        // ---- D ----
        cities[kattegat]->setCapitalCity(false);
        cities[kattegat]->buildings.pop_back();
        REQUIRE(capitalIs(-1) && factionCapital(vikings) == nullptr, "setup: no capital");
        palaceYear(uppsala, 1000);
        REQUIRE(capitalIs(uppsala), "without a capital, the city that builds a Palace is the capital");

        // ---- E ----
        diplomacy[romans][vikings].setStatus(FOE);
        REQUIRE(conquer(uppsala), "setup: the Romans conquer Uppsala");
        REQUIRE(!cities[uppsala]->isCapitalCity() && palaces(uppsala) == 0, "a conquered capital is not a capital and has no Palace");
        REQUIRE(cities[uppsala]->buildings.size() == 1, "its Market stays");
        REQUIRE(capitalIs(-1) && factionCapital(vikings) == nullptr, "the Vikings have no capital");
        REQUIRE(factionCapital(romans) == cities[roma], "and the Romans only have theirs");
        palaceYear(birka, 1000);
        REQUIRE(capitalIs(birka) && factionCapital(vikings) == cities[birka], "a Palace in one of the remaining cities gives them a capital again");
        REQUIRE(conquer(kattegat) && capitalIs(birka) && factionCapital(romans) == cities[roma], "conquering another city changes no capital");

        printf("TC051: a new Palace moves the capital; a conquered capital loses its Palace.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_051();
}
