//  testcase_039.cpp
//  bunmei
//
//  The market's resource screen (marketui.cpp, view 8). Vikings (human) and Romans on a grassland
//  island the Vikings see, plus a far Roman city they do not see. Clicks are real window clicks.
//    A: the cities holding iron: Birka 120, Kattegat 50, Roma 30 (biggest first); Uppsala (no
//       iron) and the hidden Antium (999) are left out.
//    B: '&' opens the market; a click on the iron row opens view 8 for iron; it draws for a while.
//    C: a click there goes back to the market; a click on steel (second column) opens steel; ESC
//       goes back to the market, ESC again to the map.
//    D: clicks off the rows (header, between the columns, below the last row) do nothing.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_039.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../marketui.h"
#include "../resources.h"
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
extern std::unordered_map<int, int> prices;

static int vikings = -1, romans = -1;
static int kattegat = -1, birka = -1, uppsala = -1, roma = -1, antium = -1;

TestCase_039::TestCase_039()
{

}

TestCase_039::~TestCase_039()
{

}

int TestCase_039::number()
{
    return 39;
}

std::string TestCase_039::title()
{
    return std::string("Market: a click on a resource lists the cities holding it");
}

static int placeCity(int faction, int lat, int lon, const char *name, int ironstock)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    c->resources[iron] = ironstock;
    return c->id;
}

void TestCase_039::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initPrices(prices);
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
        }
    map.cell(-20,20) = mapcell(LAND);
    map.cell(-20,20).bioma = GRASSLAND;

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

    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon).setVisible(vikings);

    kattegat = placeCity(vikings, 0, 0, "Kattegat", 50);
    birka    = placeCity(vikings, 0, 5, "Birka", 120);
    uppsala  = placeCity(vikings, 5, 0, "Uppsala", 0);
    roma     = placeCity(romans, -5, 0, "Roma", 30);
    antium   = placeCity(romans, -20, 20, "Antium", 999);
    cities[birka]->resources[steel] = 7;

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

// A left click at the HUD point hx,hy (1200x800, y down).
static void clickHud(float hx, float hy)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(hx/1200*ww), (int)(hy/800*wh));
}

int TestCase_039::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        std::vector<City*> holders = getCitiesWithResource(vikings, iron);
        REQUIRE(holders.size() == 3, "three visible cities hold iron");
        REQUIRE(holders[0]->id == birka && holders[1]->id == kattegat && holders[2]->id == roma, "biggest stock first: Birka, Kattegat, Roma");
        REQUIRE(getCitiesWithResource(vikings, steel).size() == 1 && getCitiesWithResource(vikings, robotics).empty(), "only the cities that hold the resource");

        // ---- B ----
        handleKeypress('&', 0, 0);
        REQUIRE(controller.view == 7, "'&' opens the market");
        clickHud(200, 160 + 1*34);     // iron: first column, second row
        REQUIRE(controller.view == 8 && controller.marketresource == iron, "a click on the iron row opens the iron screen");
    }
    if (tick == 80)
    {
        // ---- C ----
        REQUIRE(controller.view == 8, "the resource screen stays open while it draws");
        clickHud(600, 400);
        REQUIRE(controller.view == 7, "a click on the resource screen goes back to the market");
        clickHud(700, 160 + 11*34);    // steel: second column, row 12
        REQUIRE(controller.view == 8 && controller.marketresource == steel, "a click on the steel row opens the steel screen");
    }
    if (tick == 100)
    {
        handleKeypress(27, 0, 0);
        REQUIRE(controller.view == 7, "ESC on the resource screen goes back to the market");

        // ---- D ----
        clickHud(200, 100);            // the title / header
        clickHud(550, 160 + 3*34);     // between the two columns
        clickHud(200, 160 + 17*34);    // below the last row
        REQUIRE(controller.view == 7, "clicks off the rows do nothing");
        REQUIRE(marketResourceAt(700, 160) == carbon && marketResourceAt(100, 160 + 16*34) == cotton, "the first row of column two and the last of column one");

        handleKeypress(27, 0, 0);
        REQUIRE(controller.view == 1, "ESC on the market goes back to the map");

        printf("TC039: holders sorted and filtered by visibility, click opens/closes, ESC, off-row clicks ignored.\n");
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
    return new TestCase_039();
}
