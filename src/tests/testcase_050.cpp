//  testcase_050.cpp
//  bunmei
//
//  The city tax (SPEC.md "Economy"). The Vikings have Birka, Kattegat (the capital) and Uppsala, each
//  with a Market (1 coin a year), and three Warriors; the Romans have one city, not a capital.
//    A: with no tax each city keeps its coins and pays its Market; the capital pays the units.
//    B: /citytax through the teletype; bad values are refused, there and by the order.
//    C: 0.5: half of the coins gathered this year goes to the capital, not the savings. The coins
//       only move: the total is the same as with no tax.
//    D: 1.0: the cities go into deficit for their Market, the capital receives everything.
//    E: salaries bigger than everything put the capital in deficit.
//    F: without a capital there is no tax, and nobody pays the units.
//    The balance the city screen shows (cityTaxBalance()) is what the year does.
//    (Saved and loaded: TC047, F.)

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_050.h"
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

TestCase_050::TestCase_050()
{

}

TestCase_050::~TestCase_050()
{

}

int TestCase_050::number()
{
    return 50;
}

std::string TestCase_050::title()
{
    return std::string("City tax: /citytax moves coins to the capital before the buildings, the capital pays the units");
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

void TestCase_050::init()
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
    cities[kattegat]->setCapitalCity();

    for (int i = 0; i < 3; i++) placeWarrior(vikings, 0, 0);
    placeWarrior(romans, 15, 0);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void type(const char *command)
{
    handleKeypress('t', 0, 0);
    for (const char *k = command; *k; k++) handleKeypress(*k, 0, 0);
    handleKeypress(13, 0, 0);
}

static CommandOrder taxOrder(int faction, float tax)
{
    CommandOrder co;
    co.command = Command::SetCityTaxOrder;
    co.parameters.factionid = faction;
    co.parameters.rates[0] = tax;
    return co;
}

// What each city gathers in the year, and what it gains in it, by city id.
static std::unordered_map<int, int> gathered, balance, gained;

static void runYear(int savings)
{
    for (auto& [id, c] : cities)
    {
        c->resources[COINS] = savings;
        c->resources[FOOD] = 20;            // Neither grows nor starves: the same coins every year.
        gathered[id] = cityProductionRate(c, COINS);
        balance[id] = cityTaxBalance(c);
    }
    endOfYear();
    controller.query.active = false;
    for (auto& [id, c] : cities) gained[id] = c->resources[COINS] - savings;
}

int TestCase_050::check(int tick)
{
    Faction *v = factions[vikings];
    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(v->citytax == 0.0f, "there is no city tax at first");
        runYear(100);
        REQUIRE(gathered[birka] >= 10 && gathered[birka] % 2 == 0, "setup: the cities gather an even number of coins");
        REQUIRE(gained[birka] == gathered[birka] - 1 && gained[uppsala] == gathered[uppsala] - 1, "with no tax a city keeps its coins and pays its Market");
        REQUIRE(gained[kattegat] == gathered[kattegat] - 1 - 3, "the capital pays its Market and the three units");
        REQUIRE(gained[roma] == gathered[roma] - 1, "the Romans have no capital: nobody pays the unit");

        // ---- B ----
        for (const char *bad : {"/citytax", "/citytax 1.5", "/citytax -0.1", "/citytax lots", "/citytax 0.5 0.6"})
        {
            type(bad);
            REQUIRE(coordinator.empty(), "a bad value pushes nothing");
        }
        coordinator.push(taxOrder(vikings, 1.5f));
        coordinator.push(taxOrder(vikings, -1.0f));
        coordinator.push(taxOrder(vikings, NAN));
        coordinator.push(taxOrder(17, 0.5f));
    }
    if (tick == 60)
    {
        REQUIRE(v->citytax == 0.0f, "and the order refuses it too");
        CommandOrder back;
        REQUIRE(CommandOrder::deserialize(taxOrder(romans, 0.3f).serialize(), back) && back.command == Command::SetCityTaxOrder && back.parameters.factionid == romans && back.parameters.rates[0] == 0.3f, "the order survives serialization");
        type("/citytax 0.5");
        REQUIRE(v->citytax == 0.0f, "the command only pushes the order");
    }
    if (tick == 70)
    {
        REQUIRE(v->citytax == 0.5f && factions[romans]->citytax == 0.0f, "/citytax sets it, for that faction only");

        // ---- C ----
        runYear(100);
        int half = gathered[birka]/2 + gathered[uppsala]/2;
        REQUIRE(gained[birka] == gathered[birka]/2 - 1 && gained[uppsala] == gathered[uppsala]/2 - 1, "half of what a city gathers leaves it, before its Market and without touching its savings");
        REQUIRE(gained[kattegat] == gathered[kattegat] + half - 1 - 3, "the capital receives it all and pays the units");
        REQUIRE(balance[birka] == -gathered[birka]/2 && balance[kattegat] == half, "the city screen shows it");
        REQUIRE(gained[birka] + gained[uppsala] + gained[kattegat] == gathered[birka] + gathered[uppsala] + gathered[kattegat] - 3 - 3, "the coins only move");
        type("/citytax 1.0");
    }
    if (tick == 80)
    {
        // ---- D ----
        runYear(0);
        REQUIRE(cities[birka]->resources[COINS] == -1 && cities[uppsala]->resources[COINS] == -1, "with 1.0 the cities are in deficit for their Market");
        REQUIRE(cities[kattegat]->resources[COINS] == gathered[birka] + gathered[uppsala] + gathered[kattegat] - 1 - 3, "and the capital has everything");

        // ---- E ----
        for (int i = 0; i < 200; i++) placeWarrior(vikings, 0, 0);
        runYear(0);
        REQUIRE(cities[kattegat]->resources[COINS] == gathered[birka] + gathered[uppsala] + gathered[kattegat] - 1 - 203 && cities[kattegat]->resources[COINS] < 0, "too many units put the capital in deficit");

        // ---- F ----
        factions[romans]->citytax = 1.0f;
        runYear(10);
        REQUIRE(balance[roma] == 0 && gained[roma] == gathered[roma] - 1, "without a capital there is nowhere to send the tax");

        printf("TC050: /citytax, buildings paid with what is left, capital receives and pays the units, deficits.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_050();
}
