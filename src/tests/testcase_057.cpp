//  testcase_057.cpp
//  bunmei
//
//  Tribalism and Monarchy (SPEC.md "Breakdown of government types vs game actions"). The Vikings have
//  Birka, Kattegat (the capital, with the Palace) and Uppsala. The land gives no coins, so each year
//  only pays: 1 coin per building and per unit.
//    A: Tribalism: a city pays its buildings and the units fortified in it, the capital the other
//       units; /citytax does nothing.
//    B: Tribalism: a city that cannot pay its fortified units loses the newest ones, with a rich capital.
//    C: unpaid buildings are destroyed, the newest first, with their perks, but never the Palace; the
//       people notice.
//    D: a poor capital loses the other units; no city ends under 0.
//    E: Monarchy: the capital pays every unit, and receives the city tax.
//    F: the debts from before are forgotten, they do not destroy anything.
//    G: st and at in each government, with luxury, money, people and defenders.
//    H: the coins of the faction (HUD) are the ones in its capital.
//    (Despotism: TC058. The common rules, with debts: TC050.)

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_057.h"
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

TestCase_057::TestCase_057()
{

}

TestCase_057::~TestCase_057()
{

}

int TestCase_057::number()
{
    return 50;
}

std::string TestCase_057::title()
{
    return std::string("Tribalism and Monarchy: who pays buildings and units, what is lost, and prosperity");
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

void TestCase_057::init()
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

int TestCase_057::check(int tick)
{
    Faction *v = factions[vikings];
    City *b = cities[birka], *k = cities[kattegat], *u = cities[uppsala];
    if (tick == 50)
    {
        int explorer = units.begin()->first;        // Outside, so the turn stays open: the capital pays it.

        // ---- A ----
        setGovernment(v, GOVERNMENT_TRIBALISM, dee);
        v->citytax = 1.0f;
        int first = placeWarrior(vikings, 0, 15, true), second = placeWarrior(vikings, 0, 15, true);
        int awake = placeWarrior(vikings, 0, 15, false);
        runYear(50, 50, 50);
        REQUIRE(coinsOf(birka) == 50 - 1 - 2, "a tribal city pays its Market and the two units fortified in it");
        REQUIRE(coinsOf(kattegat) == 50 - 2 - 2, "the capital pays its two buildings, the unit that is awake and the one outside");
        REQUIRE(coinsOf(uppsala) == 50 - 1, "a city with no units pays its Market only");

        // ---- B ----
        runYear(2, 50, 50);
        REQUIRE(alive(first) && !alive(second) && alive(awake) && alive(explorer), "the newest fortified unit is lost, the capital does not pay for it");
        REQUIRE(coinsOf(birka) == 0 && coinsOf(kattegat) == 46, "and the others are paid");

        // ---- C ----
        addBuilding(uppsala, BUILDABLE_GRANARY);
        REQUIRE(near(u->growthfactor, 0.5f), "setup: the Granary works");
        runYear(50, 50, 1);
        REQUIRE(u->buildings.size() == 1 && u->buildings[0]->getSubType() == BUILDING_MARKET && coinsOf(uppsala) == 0, "the newest building is destroyed, the other one is paid");
        REQUIRE(near(u->growthfactor, 1.0f) && !dee.verifyDep(cityContext(uppsala), HALF_POPULATION_CODE_1), "its perk goes with it");
        REQUIRE(near(u->st, 0.3f + 0.1f + 0.02f) && near(u->at, 0.5f + 0.1f + u->getCityPop()*0.03f), "its people get poorer and sadder, and worry about the money");

        // ---- D ----
        runYear(50, 0, 50);
        REQUIRE(k->buildings.size() == 1 && k->buildings[0]->getSubType() == BUILDING_PALACE && k->isCapitalCity(), "the Palace is never destroyed, even as the newest one");
        REQUIRE(alive(first) && !alive(awake) && !alive(explorer), "a capital without coins loses the units that no city pays");
        REQUIRE(coinsOf(kattegat) == 0, "and it does not end under 0");

        // ---- E ----
        setGovernment(v, GOVERNMENT_MONARCHY, dee);
        placeWarrior(vikings, 10, 10, false);
        runYear(50, 50, 50);
        REQUIRE(coinsOf(birka) == 49 && coinsOf(kattegat) == 50 - 1 - 2, "in a monarchy the capital pays every unit, the fortified ones too");
        for (int lat = map.minlat; lat < map.maxlat; lat++)
            for (int lon = map.minlon; lon < map.maxlon; lon++)
                map.cell(lat,lon).setResourceProductionRate(COINS, 3);
        int income = cityProductionRate(b, COINS);
        REQUIRE(income >= 3, "setup: now the land gives coins");
        v->citytax = 1.0f;
        runYear(50, 50, 50);
        REQUIRE(coinsOf(birka) == 49 && coinsOf(kattegat) == 50 + cityProductionRate(k, COINS) + income + cityProductionRate(u, COINS) - 1 - 2, "the city tax goes to the capital");

        // ---- F ----
        v->citytax = 0.0f;
        runYear(-500, -500, 50);
        REQUIRE(b->buildings.size() == 1 && coinsOf(birka) == income - 1, "a debt from before is forgotten");
        REQUIRE(alive(first), "and costs no units either");

        // ---- G ---- Birka has one defender, Uppsala none.
        runYear(50, 50, 50);
        REQUIRE(near(b->st, 0.3f - 0.02f) && near(b->at, 0.5f + b->getCityPop()*0.01f), "a monarchy: one defender calms the city");
        REQUIRE(near(u->st, 0.3f), "no defender, nothing to calm it");
        u->resources[LUXURY] = 5;
        runYear(50, 50, 9 + 1 - cityProductionRate(u, COINS));
        REQUIRE(coinsOf(uppsala) == 9 && near(u->st, 0.3f + 0.01f - 0.05f) && near(u->at, 0.5f + u->getCityPop()*0.01f - 0.05f), "9 coins are few, and 5 luxury points make up for it");
        setGovernment(v, GOVERNMENT_TRIBALISM, dee);
        runYear(50, 50, 9 + 1 - cityProductionRate(u, COINS));
        REQUIRE(near(b->st, 0.3f) && near(b->at, 0.5f + b->getCityPop()*0.03f), "a tribe: defenders do not calm the city");
        REQUIRE(near(u->st, 0.3f + 0.02f), "and few coins worry it twice as much");

        // ---- H ----
        cities[birka]->resources[COINS] = 1000;
        cities[kattegat]->resources[COINS] = 30;
        reSetCities();
        REQUIRE(v->coins == 30, "the faction has the coins of its capital, not of all its cities");

        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_057();
}
