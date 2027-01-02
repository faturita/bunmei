//  testcase_046.cpp
//  bunmei
//
//  LUXURY from resources (SPEC.md "Luxury"): each year a city turns one of each luxury resource
//  it has, and may use (City::useresource), into one LUXURY. One Viking city.
//    A: the SPEC list; one of each makes 8, and the city and info screens announce them.
//    B: endOfYear() does it once, and the luxury lowers the affluence threshold.
//    C: nothing in stock makes nothing; a resource out of the list is never used.
//    D: a real click on an arrow stops that resource only, another one allows it again.
//    E: spices: the Pharma takes the last one first; stopped, neither uses them.
//    F: rum made this year is converted this year.
//    G: silver from a mine has its row with none in stock, and can be stopped to pile it up.
//    The city screen shows only the resources in stock or arriving this year, with no gaps.
//    A frame with a grey, a red and green arrows is dumped to tmp/tc046.ppm.

#include <stdio.h>
#include <math.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_046.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../government.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../cityscreenui.h"
#include "../savegame.h"
#include "../technologies.h"
#include "../dee.h"
#include "../messages.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../codes.h"
#include "../buildable.h"
#include "../buildings/ProcessingPlant.h"
#include "../buildings/Pharma.h"
#include "../infoui.h"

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
extern std::vector<Message> messages;
extern int year;
extern std::unordered_map<int, int> commodityxresource;

static int vikings = -1, kattegat = -1;

TestCase_046::TestCase_046() {}
TestCase_046::~TestCase_046() {}
int TestCase_046::number() { return 44; }
std::string TestCase_046::title()
{
    return std::string("Luxury made from the city's resources, stopped by its arrow");
}

void TestCase_046::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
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
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions) setGovernment(f, GOVERNMENT_REPUBLIC, dee);     // The common rules: no waste, debts allowed.

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    // A unit with its moves left: the turn stays open, endOfYear() runs only when the test calls it.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void clickAt(float dx, float dy);

// `amount` of every luxury resource, nothing else but coins and food (these tiles give none).
static void stock(City *c, int amount)
{
    for (int r : ALL_COMMODITIES_AND_MFGGOODS) c->resources[r] = 0;
    for (int r : ALL_LUXURY_RESOURCES) c->resources[r] = amount;
    c->resources[COINS] = 100;
    c->resources[FOOD] = 50;
    c->resources[LUXURY] = 0;
}

static LuxuryRow rowOf(int r_id)
{
    for (const LuxuryRow &row : getLuxuryRows(cities[kattegat]))
        if (row.r_id == r_id) return row;
    return LuxuryRow{0, false, false, 0, 0};
}
static bool shown(int r_id) { return rowOf(r_id).r_id == r_id; }
static void clickArrow(int r_id) { LuxuryRow row = rowOf(r_id); clickAt(row.arrowx, row.y); }

// A left click dx,dy world pixels from the city, at the centre of the window at mapzoom 2.
static void clickAt(float dx, float dy)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2 + dx*2*ww/1200.0f), (int)(wh/2 + dy*2*wh/800.0f));
}

// A frame of the window, as a binary PPM (top row first).
static void dumpFrame(const char *path)
{
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    int w = vp[2], h = vp[3];
    std::vector<unsigned char> px(w*h*3);
    glReadBuffer(GL_FRONT);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h-1; y >= 0; y--) fwrite(&px[y*w*3], 1, w*3, f);
    fclose(f);
}

int TestCase_046::check(int tick)
{
    City *c = cities[kattegat];
    if (tick == 50)
    {
        // ---- A ----
        std::vector<int> spec = {silver, gems, silk, spices, wine, textiles, rum, cigars};  // SPEC.md "Luxury"
        REQUIRE(std::vector<int>(std::begin(ALL_LUXURY_RESOURCES), std::end(ALL_LUXURY_RESOURCES)) == spec, "the luxury resources are the SPEC ones");
        stock(c, 3);
        REQUIRE(cityLuxuryConversionRate(c) == 8 && cityProductionRate(c, LUXURY) == 8, "3 of each announce 8 luxury, not 24");
        REQUIRE(getInfoScreenRow(c)[1 + LUXURY] == 8, "so does the info screen");
        produceLuxury(c);
        REQUIRE(c->resources[LUXURY] == 8, "one luxury from each resource");
        for (int r : spec) REQUIRE(c->resources[r] == 2, "one unit of each is used");

        // ---- B ----
        stock(c, 3);
        c->st = 0.5f; c->at = 1.0f;
        endOfYear();
        for (int r : spec) REQUIRE(c->resources[r] == 2, "endOfYear() uses one unit of each");
        printf("TC046 at %.3f st %.3f\n", c->at, c->st);
        REQUIRE(fabsf(c->at - (1.0f - 0.08f + 0.01f)) < 0.001f && fabsf(c->st - 0.42f) < 0.001f, "8 luxury lower the thresholds by 0.08");

        // ---- C ----
        stock(c, 0);
        c->resources[iron] = 5;
        REQUIRE(getLuxuryRows(c).empty() && cityLuxuryConversionRate(c) == 0, "nothing in stock: no rows");
        produceLuxury(c);
        REQUIRE(c->resources[LUXURY] == 0 && c->resources[gems] == 0 && c->resources[iron] == 5, "and nothing is made");

        // ---- D ----
        stock(c, 3);
        c->resources[wine] = 0;             // The one without a row.
        REQUIRE(getLuxuryRows(c).size() == 7 && !shown(wine), "only the resources in stock have a row");
        REQUIRE(rowOf(textiles).y == rowOf(spices).y + 7, "and there is no gap");
        controller.query.active = false;
        resetzoom();
        centermapinmap(0, 0);
        controller.cityid = kattegat;
        controller.view = 2;
        clickArrow(silver);
    }
    if (tick == 60)
    {
        for (int r : ALL_COMMODITIES_AND_MFGGOODS)
            REQUIRE(c->useresource[r] == (r != silver), "a click on the silver arrow stops the silver only");
        REQUIRE(rowOf(silver).disabled && !rowOf(gems).disabled, "its row is the disabled one");
        produceLuxury(c);
        REQUIRE(c->resources[silver] == 3 && c->resources[gems] == 2 && c->resources[LUXURY] == 6, "the silver is kept, the others are used");
        c->resources[LUXURY] = 0;
        c->buildings.push_back(new Pharma());
        c->resources[spices] = 1;           // Only for the Pharma: a red arrow for the frame.
    }
    if (tick == 90)
    {
        dumpFrame("tmp/tc046.ppm");
        clickArrow(silver);
        clickArrow(spices);
    }
    if (tick == 100)
    {
        REQUIRE(c->useresource[silver], "a click on the grey arrow allows the silver again");

        // ---- E ----
        REQUIRE(!c->useresource[spices], "setup: the spices are stopped");
        stock(c, 0);
        c->resources[spices] = 2;
        endOfYear();
        REQUIRE(c->resources[spices] == 2 && c->resources[pharmaceuticals] == 0, "stopped spices make neither pharmaceuticals nor luxury");
        c->useresource[spices] = true;
        stock(c, 0);
        c->resources[spices] = 1;
        REQUIRE(!rowOf(spices).enough, "the only spices are for the Pharma: the arrow says so");
        c->at = 0.5f; c->st = 0.0f;
        endOfYear();
        REQUIRE(c->resources[spices] == 0 && c->resources[pharmaceuticals] == 1 && fabsf(c->at - 0.51f) < 0.001f, "the Pharma takes them first, no luxury");
        stock(c, 0);
        c->resources[spices] = 2;
        REQUIRE(rowOf(spices).enough, "two are enough for both");
        endOfYear();
        REQUIRE(c->resources[spices] == 0 && c->resources[pharmaceuticals] == 1, "and both use one");

        // ---- F ----
        c->buildings.clear();
        c->buildings.push_back(new ProcessingPlant());
        stock(c, 0);
        c->resources[sugar] = 1;
        REQUIRE(shown(rum) && rowOf(rum).enough && getLuxuryRows(c).size() == 1, "the rum to be made this year counts");
        c->at = 0.5f; c->st = 0.0f;
        endOfYear();
        REQUIRE(c->resources[sugar] == 0 && c->resources[rum] == 0 && fabsf(c->at - 0.5f) < 0.001f, "the year's rum is converted");

        // ---- G ----
        c->buildings.clear();
        stock(c, 0);
        map.cell(1,1).resource = SILVER;
        map.cell(1,1).buildMine();
        REQUIRE(c->getCommodityProductionRate(silver) == 1, "setup: a silver mine");
        REQUIRE(shown(silver) && rowOf(silver).enough && getLuxuryRows(c).size() == 1 && cityLuxuryConversionRate(c) == 1, "the mine's silver counts with none in stock");
        endOfYear();
        REQUIRE(c->resources[silver] == 0, "and it is used the same year");
        c->useresource[silver] = false;
        REQUIRE(shown(silver) && rowOf(silver).disabled, "stopped, its row stays, grey");
        endOfYear();
        REQUIRE(c->resources[silver] == 1, "and the silver piles up");

        printf("TC046: 8 luxury resources, one each a year, stopped by the arrow, buildings first.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_046(); }
