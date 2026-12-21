//  testcase_016.cpp
//  bunmei2
//
//  Commerce, bunmei's rules.  An island (lat,lon -8..8) in the ocean; the Vikings (human) have
//  Kattegat (capital, 0,0), Birka (0,5) and the coastal Hedeby (6,8); the Romans have Roma (-5,0).
//  Moves go through the keys (w/a/s/d, z = south-west, c = south-east), the screens through
//  real clicks; the cargo orders are pushed as the city screen pushes them.  An idle Viking
//  Warrior far away keeps the Vikings' turn open.
//    A: Kattegat gathers iron from an IRON tile in range only once it has a Mine (one a year).
//    B: a Swordman is built with 40 shields and 25 iron, both taken from the city; a Pretorian
//       (iron OR copper) with 60 shields and 25 copper when there is no iron.
//    C: a Wagon loads 100 iron, then a second stack of the rest, then nothing (the city is
//       empty); it unloads a stack in Birka.
//    D: the Wagon steps into Roma at PEACE: the commerce screen opens ("A Wagon opens trade
//       with Roma."); a click on the "buy" arrow buys copper with the capital's coins; selling
//       the iron stack pays the capital back.
//    E: a Warrior boards a Trireme, sails with it, lands on free coast; a Settler boards, and
//       the Trireme docks in Hedeby, where the Settler gets off.
//    F: the market screen's totals: every visible city's stock.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_016.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../City.h"
#include "../marketui.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Swordman.h"
#include "../units/Pretorian.h"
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
extern std::unordered_map<int, int> commodityxresource;
extern std::unordered_map<int, int> prices;
extern ImprovementResources improvementresources;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1;
static int kattegat = -1, birka = -1, hedeby = -1, roma = -1;
static int wagon = -1, trireme = -1, warrior = -1, settler = -1;

TestCase_016::TestCase_016()
{

}

TestCase_016::~TestCase_016()
{

}

int TestCase_016::number()
{
    return 16;
}

std::string TestCase_016::title()
{
    return std::string("Commerce: gathering, building with resources, Wagon cargo, trade at peace, Trireme board/land/dock, market");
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

void TestCase_016::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initPrices(prices);
    initImprovementResources(improvementresources);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
        }
    for (int lat = -10; lat <= 10; lat++)
        for (int lon = -10; lon <= 12; lon++)
            map.cell(lat,lon).setVisible(0);
    map.cell(1,1).resource = IRON;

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
    diplomacy[vikings][romans].setStatus(PEACE);

    kattegat = placeCity(vikings, 0, 0, "Kattegat");
    cities[kattegat]->setCapitalCity();
    cities[kattegat]->resources[COINS] = 100;
    birka  = placeCity(vikings, 0, 5, "Birka");
    hedeby = placeCity(vikings, 6, 8, "Hedeby");
    roma   = placeCity(romans, -5, 0, "Roma");
    cities[roma]->resources[copper] = 150;
    cities[roma]->resources[COINS] = 100;

    wagon   = placeUnit<Wagon>(vikings, 0, 0);
    trireme = placeUnit<Trireme>(vikings, 3, 9);
    warrior = placeUnit<Warrior>(vikings, 3, 8);
    settler = placeUnit<Settler>(vikings, 2, 8);
    placeUnit<Warrior>(vikings, -8, -8);            // Idle: the Vikings' turn never ends by itself.

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = wagon;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void key(int id, char k)
{
    coordinator.a_u_id = id;
    handleKeypress(k, 0, 0);
}

static void pushCargo(Command command, int unit, int city, int resource)
{
    CommandOrder co;
    co.command = command;
    co.parameters.spawnid = unit;
    co.parameters.factionid = vikings;
    co.parameters.cityid = city;
    co.parameters.resourceid = resource;
    coordinator.push(co);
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

static int stack(int unit, int slot, int &resource)
{
    std::vector<Shippable*> cargo = dynamic_cast<Transport*>(units[unit])->getCargo();
    if (slot >= (int)cargo.size()) { resource = 0; return 0; }
    resource = cargo[slot]->getId();
    return dynamic_cast<Resource*>(cargo[slot])->amount;
}

int TestCase_016::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        City *k = cities[kattegat];
        REQUIRE(k->getCommodityProductionRate(iron) == 0, "iron needs a Mine on the IRON tile");
        map.cell(1,1).buildMine();
        REQUIRE(k->getCommodityProductionRate(iron) == 1, "with the Mine the tile gives one iron a year");
        endOfYear();
        REQUIRE(k->resources[iron] == 1, "a year gathers the iron into the city");

        // ---- B ----
        k->resources[iron] = 25;
        k->resources[SHIELDS] = 40 - k->getProductionRate(SHIELDS);
        while (!k->productionQueue.empty()) k->productionQueue.pop();
        k->productionQueue.push(new SwordmanFactory());
        size_t before = units.size();
        endOfYear();
        REQUIRE(units.size() == before + 1 && k->resources[iron] == 1 && k->resources[SHIELDS] == 0, "the Swordman takes 40 shields and 25 iron (1 iron gathered this year)");

        // The OR branch: with no iron to speak of, a Pretorian takes 60 shields and 25 COPPER.
        k->resources[iron] = 0;
        k->resources[copper] = 25;
        k->resources[SHIELDS] = 60 - k->getProductionRate(SHIELDS);
        k->productionQueue.push(new PretorianFactory());
        before = units.size();
        endOfYear();
        bool pretorianBuilt = false;
        for (auto& [id,u] : units)
            if (std::string(u->name) == "Pretorian" && u->faction == vikings) pretorianBuilt = true;
        REQUIRE(units.size() == before + 1 && pretorianBuilt, "a Pretorian is built with copper instead of iron");
        REQUIRE(k->resources[copper] == 0 && k->resources[SHIELDS] == 0 && k->resources[iron] == 1, "the Pretorian takes 60 shields and 25 copper, and leaves the iron");

        // ---- C ----
        k->resources[iron] = 150;
        pushCargo(Command::LoadCargoOrder, wagon, kattegat, iron);
        pushCargo(Command::LoadCargoOrder, wagon, kattegat, iron);
        pushCargo(Command::LoadCargoOrder, wagon, kattegat, iron);
    }
    if (tick == 60)
    {
        int r0, r1;
        REQUIRE(stack(wagon, 0, r0) == 100 && r0 == iron, "the Wagon loads a stack of 100 iron");
        REQUIRE(stack(wagon, 1, r1) == 50 && r1 == iron && cities[kattegat]->resources[iron] == 0, "the rest goes into a second stack; the city is empty");

        units[wagon]->latitude = 0;
        units[wagon]->longitude = 5;
        pushCargo(Command::UnloadCargoOrder, wagon, birka, iron);
    }
    if (tick == 70)
    {
        int r0;
        REQUIRE(cities[birka]->resources[iron] == 100 && stack(wagon, 0, r0) == 50, "the Wagon unloads its first iron stack in Birka");

        // ---- D ----
        units[wagon]->latitude = -4;
        units[wagon]->longitude = 0;
        units[wagon]->availablemoves = units[wagon]->getUnitMoves();
        key(wagon, 'w');
    }
    if (tick == 80)
    {
        REQUIRE(controller.view == 4 && controller.cityid == roma && controller.tradeunitid == wagon, "a Wagon entering a foreign city at peace opens the commerce screen");
        REQUIRE(at(wagon, -4, 0) && posted("A Wagon opens trade with Roma."), "the Wagon stays outside; bunmei's message");

        // The commerce screen centres the camera on Roma every frame; at mapzoom 2 a tile is
        // 32 logical pixels.  The "buy" arrow of the first row: tile (5,-5) from the city.
        resetzoom();

        // A and B ran two endOfYear(): salaries and trade moved coins.  Known amounts for D.
        cities[kattegat]->resources[COINS] = 100;
        cities[roma]->resources[COINS] = 100;
        cities[roma]->resources[iron] = 0;
    }
    if (tick == 85)
    {
        int ww, wh;
        glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
        processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2 + (-5*16)*2*ww/1200.0f), (int)(wh/2 + (5*16)*2*wh/800.0f));
    }
    if (tick == 95)
    {
        int r1;
        REQUIRE(stack(wagon, 1, r1) == 100 && r1 == copper, "a click on the buy arrow buys 100 copper into the free slot");
        REQUIRE(cities[kattegat]->resources[COINS] == 0 && cities[roma]->resources[COINS] == 200 && cities[roma]->resources[copper] == 50, "the capital pays Roma 1 coin a unit");

        pushCargo(Command::SellResourceOrder, wagon, roma, iron);
    }
    if (tick == 105)
    {
        int r0;
        stack(wagon, 0, r0);
        REQUIRE(r0 == copper && cities[roma]->resources[iron] == 50, "selling the iron stack empties that slot into Roma");
        REQUIRE(cities[kattegat]->resources[COINS] == 50 && cities[roma]->resources[COINS] == 150, "Roma pays the capital");
        handleKeypress(27, 0, 0);
        REQUIRE(controller.view == 1, "ESC closes the commerce screen");

        // ---- E ----
        key(warrior, 'd');
    }
    if (tick == 110)
    {
        REQUIRE(at(warrior, 3, 9) && units[warrior]->isSentry() && units[warrior]->availablemoves == 0, "the Warrior boards the Trireme (sentried, no moves)");
        key(trireme, 'd');
    }
    if (tick == 115)
    {
        REQUIRE(at(trireme, 3, 10) && at(warrior, 3, 10), "the passenger sails with the Trireme");
        key(trireme, 'a');
    }
    if (tick == 120) key(trireme, 'a');
    if (tick == 125)
    {
        REQUIRE(at(trireme, 3, 9) && at(warrior, 3, 8) && !units[warrior]->isSentry(), "the Warrior lands on the free coast; the Trireme stays at sea");
        REQUIRE(map.cell(3,8).isOwnedBy(vikings), "the landed unit holds its tile");
        key(settler, 'c');
    }
    if (tick == 130)
    {
        REQUIRE(at(settler, 3, 9) && units[settler]->isSentry(), "the Settler boards");
        units[trireme]->availablemoves = units[trireme]->getUnitMoves();
        key(trireme, 's');
    }
    if (tick == 135) key(trireme, 's');
    if (tick == 140) key(trireme, 'z');
    if (tick == 145)
    {
        REQUIRE(at(trireme, 6, 8), "the Trireme docks in its own city");
        REQUIRE(at(settler, 6, 8) && !units[settler]->isSentry() && dynamic_cast<Transport*>(units[trireme])->manifest() == 0, "the passengers get off in the city");

        // ---- F ----
        std::unordered_map<int,int> stock = getShippableStockForFaction(vikings);
        int expected = 0;
        for (auto& [k,c] : cities) expected += c->resources[copper];
        REQUIRE(stock[copper] == expected && stock[iron] == cities[birka]->resources[iron] + cities[roma]->resources[iron], "the market adds up every visible city's stock");

        printf("TC016: gathering, building with iron, Wagon load/unload, trade at peace (buy click, sell), Trireme board/sail/land/dock, market.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_016();
}
