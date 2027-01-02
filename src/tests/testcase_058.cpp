//  testcase_058.cpp
//  bunmei
//
//  Despotism (SPEC.md "Breakdown of government types vs game actions"). The Vikings have Birka, Kattegat
//  (the capital, with the Palace) and Uppsala, each with a Market and population 1. At first the land
//  gives no coins.
//    A: the capital takes every coin, savings included, and pays all the units and buildings; one unit
//       for each population point, and one more for each city, are free; /citytax does nothing.
//    B: with few coins the units are paid first and the buildings fall, but never the Palace.
//    C: with none, only the free units stay, the oldest ones; a bigger population keeps more.
//    D: waste: 3 or more food, shields or trade in a tile give one less, in Despotism only.
//    E: the coins the city screen announces are the ones of the year.
//    F: without a capital each city keeps its coins and pays its own buildings; nobody pays the units.
//    G: st and at: fear of the defenders, and no worry about the money.

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_058.h"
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

static int vikings = -1, kattegat = -1, birka = -1, uppsala = -1;

TestCase_058::TestCase_058()
{

}

TestCase_058::~TestCase_058()
{

}

int TestCase_058::number()
{
    return 50;
}

std::string TestCase_058::title()
{
    return std::string("Despotism: one purse, free units by population, waste, and prosperity");
}

static int placeCity(int faction, const char *name, int lat, int lon)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    c->buildings.push_back((Building*)buildableFactoryById(BUILDABLE_MARKET)->create());
    return c->id;
}

static int placeWarrior(int faction, int lat, int lon, bool fortified)
{
    Warrior *u = new Warrior();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    if (fortified) u->fortify();
    units[u->id] = u;
    return u->id;
}

void TestCase_058::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate(r == FOOD ? 1 : 0);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    birka    = placeCity(vikings, "Birka", 0, 15);
    kattegat = placeCity(vikings, "Kattegat", 0, 0);
    uppsala  = placeCity(vikings, "Uppsala", 0, -15);
    cities[kattegat]->setCapitalCity();

    cities[kattegat]->buildings.push_back((Building*)buildableFactoryById(BUILDABLE_PALACE)->create());
    placeWarrior(vikings, 10, 10, false);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void addBuilding(int cityid, int buildable)
{
    Building *b = (Building*)buildableFactoryById(buildable)->create();
    cities[cityid]->buildings.push_back(b);
    dee.regDep(cityContext(cityid), b->getPerkCodes());
    updateGrowthFactor(cities[cityid]);
}

static int coinsOf(int cityid) { return cities[cityid]->resources[COINS]; }
static bool alive(int unitid) { return units.find(unitid) != units.end(); }
static bool near(float a, float b) { return fabsf(a - b) < 0.001f; }

// A year that starts with these coins; nobody grows nor starves.
static void runYear(int inBirka, int inKattegat, int inUppsala)
{
    cities[birka]->resources[COINS] = inBirka;
    cities[kattegat]->resources[COINS] = inKattegat;
    cities[uppsala]->resources[COINS] = inUppsala;
    for (auto& [id, c] : cities)
    {
        c->resources[FOOD] = 20;
        c->st = 0.3f;
        c->at = 0.5f;
    }
    endOfYear();
    controller.query.active = false;
}

static void setLand(int r, int rate)
{
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon).setResourceProductionRate(r, rate);
}

int TestCase_058::check(int tick)
{
    Faction *v = factions[vikings];
    City *b = cities[birka], *k = cities[kattegat], *u = cities[uppsala];
    if (tick == 50)
    {
        // One Warrior is outside already, so the turn stays open.
        setGovernment(v, GOVERNMENT_DESPOTISM, dee);
        v->citytax = 0.0f;
        int w[8] = { units.begin()->first };
        for (int i = 1; i < 8; i++) w[i] = i < 3 ? placeWarrior(vikings, 0, 15, true) : placeWarrior(vikings, 10, 10, false);
        REQUIRE(b->getCityPop() == 1 && k->getCityPop() == 1 && u->getCityPop() == 1, "setup: three cities of population 1");

        // ---- A ---- 8 units, 6 of them free (2 for each city), and 4 buildings.
        runYear(10, 20, 30);
        REQUIRE(coinsOf(birka) == 0 && coinsOf(uppsala) == 0, "the ruler takes the coins of every city, without /citytax");
        REQUIRE(coinsOf(kattegat) == 60 - 2 - 4, "and pays the two units that are not free, and every building");

        // ---- B ----
        runYear(1, 1, 1);
        REQUIRE(units.size() == 8, "with 3 coins the two units are paid first");
        REQUIRE(k->buildings.size() == 1 && k->buildings[0]->getSubType() == BUILDING_PALACE, "the last coin is for the Palace: the Market of the capital is destroyed");
        REQUIRE(b->buildings.empty() && u->buildings.empty(), "and the ones of the other cities");
        REQUIRE(near(u->st, 0.3f + 0.1f) && near(u->at, 0.5f + 0.1f + 0.02f), "the people notice");
        REQUIRE(coinsOf(birka) == 0 && coinsOf(kattegat) == 0 && coinsOf(uppsala) == 0, "nobody ends under 0");

        // ---- C ----
        u->increaseCityPop();
        runYear(0, 0, 0);
        REQUIRE(units.size() == 7 && alive(w[6]) && !alive(w[7]), "4 population points in 3 cities keep 7 units, the newest one is lost");
        REQUIRE(k->buildings.size() == 1 && k->isCapitalCity(), "the Palace stays without a coin");
        u->decreaseCityPop();
        runYear(0, 0, 0);
        REQUIRE(units.size() == 6 && alive(w[0]) && alive(w[5]) && !alive(w[6]), "with 3, another one is lost");

        // ---- D ----
        int expected[][2] = { {1,1}, {2,2}, {3,2}, {4,3} };
        for (auto& e : expected)
            for (int r : ALL_CORE_RESOURCES)
            {
                setLand(r, e[0]);
                bool wasted = r == FOOD || r == SHIELDS || r == TRADE;
                setGovernment(v, GOVERNMENT_DESPOTISM, dee);
                REQUIRE(b->getTileProductionRate(0, 0, r) == (wasted ? e[1] : e[0]), "from 3 on, a tile loses one food, shield or trade, and nothing else");
                REQUIRE(b->getProductionRate(r) == (wasted ? e[1] : e[0]) * b->numberOfWorkingTiles(), "in every tile the city works");
                setGovernment(v, GOVERNMENT_MONARCHY, dee);
                REQUIRE(b->getTileProductionRate(0, 0, r) == e[0], "a monarchy wastes nothing");
            }
        setGovernment(v, GOVERNMENT_DESPOTISM, dee);

        // ---- E ----
        for (int r : ALL_CORE_RESOURCES) setLand(r, r == COINS ? 3 : r == FOOD ? 1 : 0);
        for (int id : {birka, kattegat, uppsala}) addBuilding(id, BUILDABLE_MARKET);
        std::unordered_map<int, int> announced;
        for (auto& [id, c] : cities)
            announced[id] = cityProductionRate(c, COINS) + cityTaxBalance(c) - c->getBuildingConsumptionRate(COINS);
        REQUIRE(announced[birka] == 0 && announced[uppsala] == 0 && announced[kattegat] > 0, "the city screen: everything goes to the capital");
        runYear(0, 0, 0);
        for (auto& [id, c] : cities) REQUIRE(c->resources[COINS] == announced[id], "and the year does that (the six units are free)");

        // ---- F ----
        setLand(COINS, 0);
        k->setCapitalCity(false);
        placeWarrior(vikings, 10, 10, false);
        runYear(10, 0, 30);
        REQUIRE(coinsOf(birka) == 9 && coinsOf(uppsala) == 29, "without a capital each city keeps its coins and pays its Market");
        REQUIRE(k->buildings.size() == 1 && coinsOf(kattegat) == 0, "one without coins loses it");
        REQUIRE(units.size() == 7, "nobody pays the units, and they stay");
        k->setCapitalCity();

        // ---- G ---- Birka has two defenders, Uppsala none.
        runYear(50, 50, 50);
        REQUIRE(near(b->st, 0.3f - 2*0.03f) && near(b->at, 0.5f + 0.02f), "two defenders frighten Birka");
        REQUIRE(near(u->st, 0.3f) && coinsOf(uppsala) == 0, "a city without coins does not worry about them");

        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_058();
}
