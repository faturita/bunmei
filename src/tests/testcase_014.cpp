//  testcase_014.cpp
//  bunmei2
//
//  The city screen through real clicks (processMouse(), window pixels), as a player would:
//    A: a click on your own city opens its screen (view 2) and does not select the units on it.
//    B: a click on a row of the Units box activates that unit (ActivateUnitOrder).
//    C: a click on "Change" fills the city's buildable list (PopulateBuildableOrder); a click on
//       an item of that list sets the production (ChangeProductionOrder).  The production
//       box gives one band per required resource (Settler 2, Pretorian 3, shields alone 1).
//    D: a click on a worked tile frees it; a click on a free tile works it (AssignWorkTileOrder,
//       pushed by the next drawn frame as bunmei does).
//    E: ESC goes back to the map.
//    F: with a list longer than the box: scroll it down, pick an item; then "Change" again must
//       open the list, not pick something by itself (saves/game4: the scroll offset stayed).
//       Neither does "Change" while the list is open and scrolled.  Leaving the screen with the list open and entering again shows it closed.
//  The camera is put at mapzoom 2 on the city; clicks are tile offsets from the city converted
//  to window pixels (whole tiles for lat/lon, half tiles for the Change list rows).

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_014.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../dee.h"
#include "../technologies.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../City.h"
#include "../cityscreenui.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern std::unordered_map<int, int> commodityxresource;
extern std::vector<Message> messages;

static int vikings = -1, settler = -1, w1 = -1, w2 = -1, cityid = -1, expected = -1;
static std::string picked, before;
static coordinate freed(0,0);

TestCase_014::TestCase_014()
{

}

TestCase_014::~TestCase_014()
{

}

int TestCase_014::number()
{
    return 14;
}

std::string TestCase_014::title()
{
    return std::string("City screen: open by click, Units box, Change list, tile work, ESC");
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

void TestCase_014::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initNaming(citynames);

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
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    settler = placeUnit<Settler>(vikings, 0, 0);
    w1 = placeUnit<Warrior>(vikings, 0, 0);
    w2 = placeUnit<Warrior>(vikings, 0, 0);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = settler;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click dx,dy world pixels from the city, which is at the centre of the window at mapzoom 2.
static void clickAt(float dx, float dy)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2 + dx*2*ww/1200.0f), (int)(wh/2 + dy*2*wh/800.0f));
}

// The centre of the city screen's tile lat,lon (offsets from the city, as clickOnCityScreen()).
static void clickTile(int lat, int lon)
{
    clickAt(lon*16, lat*16);
}

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

int TestCase_014::check(int tick)
{
    if (tick == 50)
        handleKeypress('b', 0, 0);
    if (tick == 60)
    {
        REQUIRE(cities.size() == 1, "'b' must found the city");
        cityid = cities.begin()->second->id;
        controller.query.active = false;           // The research selector of the first city.

        // ---- A ----
        resetzoom();
        centermapinmap(0, 0);
        coordinator.a_u_id = w1;
        clickTile(0, 0);
    }
    if (tick == 70)
    {
        REQUIRE(controller.view == 2 && controller.cityid == cityid, "a click on your city opens its screen");
        REQUIRE(coordinator.a_u_id == w1, "opening the city must not select the units on it");

        // ---- B ----
        std::vector<Unit*> stationed = getUnitsAtCity(cities[cityid]);
        REQUIRE(stationed.size() == 2, "both Warriors are listed in the Units box");
        expected = stationed[1]->id;
        coordinator.a_u_id = stationed[0]->id;
        clickTile(6, 0);                            // Units box, second row (rows 5..9).
    }
    if (tick == 80)
    {
        REQUIRE(coordinator.a_u_id == expected, "a click on a Units box row activates that unit");

        // ---- C ----
        REQUIRE(cities[cityid]->buildable.empty(), "the buildable list starts empty");
        clickTile(4, 5);                            // "Change"
    }
    if (tick == 90)
    {
        City *c = cities[cityid];
        REQUIRE(!c->buildable.empty(), "Change fills the buildable list");
        int idx = -1;
        for (int i = 0; i < (int)c->buildable.size(); i++)
            if (std::string(c->buildable[i]->name) == "Settler") idx = i;
        REQUIRE(idx >= 0, "a Settler can be built");
        for (auto *bf : c->buildable)
            REQUIRE(std::string(bf->name) != "Palace", "the Palace, already built, is not offered");
        clickAt(6*16, 80 + 8*idx);                  // The list's rows are half tiles from row 5.
    }
    if (tick == 100)
    {
        City *c = cities[cityid];
        REQUIRE(c->productionQueue.size() == 1 && std::string(c->productionQueue.front()->name) == "Settler", "a click on an item sets what the city builds");
        REQUIRE(posted(std::string(c->name) + " is now building Settler."), "bunmei's message for the change");

        // The production box: one band per required resource, the box's rows shared evenly.
        // Shields alone keep the old 10-row grid; the Settler (shields + food, drawn by the
        // frames since the pick) gets 4+4; the Pretorian (shields, iron OR copper shown as AND)
        // 3+3+3, and its bands plus the gaps fit the box (rows 5..9 + 7 px = 71 px).
        int rows, perRow; float colsepar;
        getProductionStorageLayout(40, 1, rows, perRow, colsepar);
        REQUIRE(rows == 10, "a shields-only buildable keeps the whole 10-row grid");
        REQUIRE(c->productionQueue.front()->getRequiredResources().size() == 2, "the Settler needs shields and food");
        getProductionStorageLayout(factoryRequirement(c->productionQueue.front(), FOOD), 2, rows, perRow, colsepar);
        REQUIRE(rows == 4 && factoryRequirement(c->productionQueue.front(), FOOD) == 25, "two bands of 4 rows; the Settler's food band holds 25");
        BuildableFactory *pretorian = buildableFactoryById(BUILDABLE_PRETORIAN);
        REQUIRE(pretorian && pretorian->getRequiredResources().size() == 3, "the Pretorian lists shields, iron and copper");
        REQUIRE(factoryRequirement(pretorian, SHIELDS) == 60 && factoryRequirement(pretorian, iron) == 25 && factoryRequirement(pretorian, copper) == 25, "the Pretorian's bands hold 60 shields, 25 iron and 25 copper");
        getProductionStorageLayout(60, 3, rows, perRow, colsepar);
        REQUIRE(rows == 3 && 3*rows*7 + 2*PRODUCTION_SECTION_GAP <= 71, "three bands of 3 rows fit the box");
        REQUIRE(colsepar*(perRow-1) + 7 <= 80.5f, "60 shields in a 3-row band stay inside the box's 80 px");

        // ---- D ----
        bool found = false;
        for (int lat = -3; lat <= 3 && !found; lat++)
            for (int lon = -3; lon <= 3 && !found; lon++)
                if (!(lat == 0 && lon == 0) && c->workingOn(lat, lon)) { freed = coordinate(lat, lon); found = true; }
        REQUIRE(found, "a pop 1 city works one tile besides its centre");
        clickTile(freed.lat, freed.lon);
    }
    if (tick == 110)
    {
        City *c = cities[cityid];
        REQUIRE(!c->workingOn(freed.lat, freed.lon), "a click on a worked tile frees it");
        int lat = (freed.lat == 2) ? -2 : 2;
        clickTile(lat, 2);
        freed = coordinate(lat, 2);
    }
    if (tick == 120)
    {
        City *c = cities[cityid];
        REQUIRE(c->workingOn(freed.lat, freed.lon) && c->numberOfWorkingTiles() == 2, "a click on a free tile works it, within the allowance");

        // ---- F ----
        for (int tech = TECH_HUNTING; tech <= TECH_SHIP_BUILDING; tech++)
            dee.regDep(factionContext(vikings), tech);
        clickTile(4, 5);                            // "Change"
    }
    if (tick == 130)
    {
        City *c = cities[cityid];
        REQUIRE(c->buildable.size() > 12, "with more technologies the list is longer than the box (9 rows)");
        for (int i = 0; i < 3; i++)
            clickAt(18*8, 18*8);                    // The list's down arrow.
    }
    if (tick == 135)
        clickTile(4, 5);                            // "Change" while the list is open and scrolled.
    if (tick == 140)
    {
        City *c = cities[cityid];
        REQUIRE(std::string(c->productionQueue.front()->name) == "Settler", "a click on Change with the list open picks nothing either");
        clickAt(6*16, 80);                          // The first row shown.
    }
    if (tick == 150)
    {
        City *c = cities[cityid];
        picked = c->productionQueue.front()->name;
        REQUIRE(picked == c->buildable[3]->name, "the list was scrolled 3 rows: the first row shown is the fourth item");
        clickTile(4, 5);                            // "Change" again.
    }
    if (tick == 160)
    {
        City *c = cities[cityid];
        REQUIRE(std::string(c->productionQueue.front()->name) == picked, "pressing Change must not pick anything by itself");
        clickAt(6*16, 80);                          // The first row of the list, at the top again.
    }
    if (tick == 170)
    {
        City *c = cities[cityid];
        REQUIRE(std::string(c->productionQueue.front()->name) == c->buildable[0]->name, "the list opens again from its top");
        clickTile(4, 5);                            // Open it, and leave the screen like that.
        handleKeypress(27, 0, 0);
        resetzoom();
        centermapinmap(0, 0);
        clickTile(0, 0);
    }
    if (tick == 180)
    {
        REQUIRE(controller.view == 2, "the city screen opens again");
        before = cities[cityid]->productionQueue.front()->name;
        clickAt(6*16, 80 + 8*3);                    // Where the fourth item would be.
    }
    if (tick == 190)
    {
        REQUIRE(std::string(cities[cityid]->productionQueue.front()->name) == before, "the list starts closed: a click there picks nothing");

        // ---- E ----
        handleKeypress(27, 0, 0);
        REQUIRE(controller.view == 1, "ESC goes back to the map");

        printf("TC014: open by click, Units box, Change list + pick, tile freed and worked, ESC, long list scrolled and opened again.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_014();
}
