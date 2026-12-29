//  testcase_044.cpp
//  bunmei
//
//  Resources a city does not let its buildings use (City::useresource), through real clicks on
//  the arrows of the "City Production" box. A Viking city with a Processing Plant (sugar -> rum),
//  a Factory (iron OR copper -> tools) and an Armory (tools + gunpowder -> guns).
//    A: everything is usable at first, and every building works.
//    B: a click on the rum arrow stops the sugar: the stock stays, no rum, no message, row disabled.
//    C: the Factory: a click stops iron and it goes on with copper; a second one stops it.
//    D: the Armory: a click stops both inputs. Its frame is dumped to tmp/tc044.ppm.
//    E: a savegame brings the disabled resources back.
//    F: a click on a grey arrow allows the inputs again; a click beside an arrow changes nothing.
//    G: another faction cannot change them, and an unknown resource is ignored.

#include <stdio.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_044.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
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
#include "../buildings/ProcessingPlant.h"
#include "../buildings/Factory.h"
#include "../buildings/Armory.h"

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

static int vikings = -1, kattegat = -1;

TestCase_044::TestCase_044() {}
TestCase_044::~TestCase_044() {}
int TestCase_044::number() { return 44; }
std::string TestCase_044::title()
{
    return std::string("City Production arrows: stop the buildings from using a resource");
}

void TestCase_044::init()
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

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    c->buildings.push_back(new ProcessingPlant());
    c->buildings.push_back(new Factory());
    c->buildings.push_back(new Armory());
    cities[c->id] = c;
    kattegat = c->id;

    // A unit with its moves left: the turn stays open, endOfYear() never runs the buildings itself.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// The same stock before every run of the buildings.
static void stock(City *c)
{
    for (int r : ALL_COMMODITIES_AND_MFGGOODS) c->resources[r] = 0;
    c->resources[COINS] = 100;
    c->resources[sugar] = 5; c->resources[iron] = 5; c->resources[copper] = 5;
    c->resources[tools] = 5; c->resources[gunpowder] = 5;
}

// A left click dx,dy world pixels from the city, at the centre of the window at mapzoom 2.
static void clickAt(float dx, float dy)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2 + dx*2*ww/1200.0f), (int)(wh/2 + dy*2*wh/800.0f));
}

// Rows in the order of the buildings: 0 Processing Plant, 1 Factory, 2 Armory.
static ManufactureRow rowOf(int i) { return getManufactureRows(cities[kattegat])[i]; }
static void clickArrow(int i)      { ManufactureRow r = rowOf(i); clickAt(r.arrowx, r.y); }

static void order(int faction, int resource, bool enabled)
{
    CommandOrder co;
    co.command = Command::SetResourceUsageOrder;
    co.parameters.cityid = kattegat;
    co.parameters.factionid = faction;
    co.parameters.resourceid = resource;
    co.parameters.enabled = enabled;
    coordinator.push(co);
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

int TestCase_044::check(int tick)
{
    City *c = cities[kattegat];
    if (tick == 50)
    {
        // ---- A ----
        for (int r : ALL_COMMODITIES_AND_MFGGOODS)
            REQUIRE(c->useresource[r], "every resource is usable at first");
        stock(c);
        operateCityBuildings(c);
        REQUIRE(c->resources[rum] == 1 && c->resources[sugar] == 4, "the Processing Plant makes rum");
        REQUIRE(c->resources[guns] == 1 && c->resources[iron] == 4, "the Factory and the Armory work too");

        resetzoom();
        centermapinmap(0, 0);
        controller.cityid = kattegat;
        controller.view = 2;
        stock(c);
        REQUIRE(getManufactureRows(c).size() == 3 && rowOf(0).enough && !rowOf(0).disabled, "one enabled row per building");
        clickArrow(0);
    }
    if (tick == 60)
    {
        // ---- B ----
        REQUIRE(!c->useresource[sugar], "a click on the rum arrow stops the use of sugar");
        REQUIRE(rowOf(0).disabled && !rowOf(0).enough, "its row is disabled");
        REQUIRE(c->useresource[iron] && c->useresource[tools] && !rowOf(1).disabled && !rowOf(2).disabled, "the other rows are not");
        size_t posted = messages.size();
        operateCityBuildings(c);
        REQUIRE(c->resources[sugar] == 5 && c->resources[rum] == 0, "the sugar is kept and no rum is made");
        REQUIRE(c->resources[guns] == 1, "the other buildings still work");
        REQUIRE(messages.size() == posted, "a building stopped by the player reports no shortage");

        // ---- C ----
        stock(c);
        REQUIRE(rowOf(1).inputs == std::vector<int>{iron}, "setup: the Factory uses iron");
        clickArrow(1);
    }
    if (tick == 70)
    {
        REQUIRE(!c->useresource[iron] && c->useresource[copper], "a click on the Factory stops the iron only");
        REQUIRE(rowOf(1).inputs == std::vector<int>{copper} && rowOf(1).enough && !rowOf(1).disabled, "it goes on with copper");
        c->resources[copper] = 0;
        REQUIRE(rowOf(1).disabled && rowOf(1).inputs == std::vector<int>{iron}, "with no copper the row is the disabled iron");
        c->resources[copper] = 5;
        clickArrow(1);
    }
    if (tick == 80)
    {
        REQUIRE(!c->useresource[iron] && !c->useresource[copper] && rowOf(1).disabled, "a second click stops the copper: disabled");

        // ---- D ----
        clickArrow(2);
    }
    if (tick == 90)
    {
        REQUIRE(!c->useresource[tools] && !c->useresource[gunpowder] && rowOf(2).disabled, "a click on the Armory stops both inputs");
        operateCityBuildings(c);
        REQUIRE(c->resources[iron] == 5 && c->resources[copper] == 5 && c->resources[tools] == 5 && c->resources[gunpowder] == 5, "with everything stopped the stock does not move");
        clickArrow(2);      // Back on, so the frame shows a grey and a green arrow...
    }
    if (tick == 100)
    {
        REQUIRE(c->useresource[tools] && c->useresource[gunpowder] && rowOf(2).enough, "a second click allows both again");
        c->resources[gunpowder] = 0;    // ... and a red one: rum and tools grey, guns short.
    }
    if (tick == 130)
    {
        dumpFrame("tmp/tc044.ppm");

        // ---- E ----
        savegame("tc044.sav");
        std::string data; SaveGameInfo info;
        REQUIRE(readSaveGame("saves/tc044.sav", data, info), "the savegame reads back");
        units.clear();
        cities.clear();
        factions.clear();
        dee.clear();
        std::istringstream sin(data, std::ios::binary);
        sin.read(reinterpret_cast<char*>(&year), sizeof(year));
        loadFactions(sin);
        initDiplomacy(diplomacy, factions.nextId());
        loadDiplomacy(sin);
        initTechnologies(techtree, factions.nextId(), dee);
        loadCities(sin);
        loadUnits(sin);
        loadDependencies(sin);
        loadTechnologies(sin);
        loadUnitStatus(sin);
        for (auto& f : factions) f->song = nullptr;
        REQUIRE(cities.count(kattegat) && cities[kattegat]->useresource[sugar], "setup: a new city object");
        loadDisabledResources(sin);
        c = cities[kattegat];
        for (int r : ALL_COMMODITIES_AND_MFGGOODS)
            REQUIRE(c->useresource[r] == (r != sugar && r != iron && r != copper), "exactly sugar, iron and copper come back disabled");
    }
    if (tick == 140)
    {
        // ---- F ----
        stock(c);
        ManufactureRow r = rowOf(0);
        clickAt(r.arrowx + 7, r.y);     // The rum icon, next to the arrow.
    }
    if (tick == 150)
    {
        REQUIRE(!c->useresource[sugar], "a click beside the arrow changes nothing");
        clickArrow(0);
        clickArrow(1);
    }
    if (tick == 160)
    {
        REQUIRE(c->useresource[sugar] && !rowOf(0).disabled, "a click on the grey arrow allows the sugar again");
        REQUIRE(c->useresource[iron] && c->useresource[copper], "and both inputs of the Factory");

        // ---- G ----
        order(vikings + 1, sugar, false);
        order(vikings, 0x999, false);
    }
    if (tick == 170)
    {
        REQUIRE(c->useresource[sugar], "another faction cannot change it");
        REQUIRE(c->useresource.count(0x999) == 0, "an unknown resource is ignored");

        printf("TC044: arrows stop and allow sugar, iron/copper, tools+gunpowder; stock kept; saved and loaded.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_044(); }
