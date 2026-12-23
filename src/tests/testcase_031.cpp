//  testcase_031.cpp
//  bunmei
//
//  The tile info box (tileinfoui.cpp), a debugging aid.  Mapsize 1, a grassland island lat/lon
//  -8..8, a Viking city at (0,0) and a Roman one at (0,6), both with CULTURE to spread.
//    A: spreadCulture() leaves each faction's heat on every tile it reaches, city tiles included.
//    B: a Ctrl+click off the centre picks the tile under the pointer (the camera stays) and opens
//       the box: LAND, Grassland, Horse, Irrigation and Road, the owner and one culture line per faction.
//    C: a click on "Close" closes it.

#include <stdio.h>
#include <math.h>
#include <string>
#include <unordered_map>

#include "testcase_031.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../mapcamera.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Controller controller;

static int vikings = -1, romans = -1;
static int kattegat = -1, roma = -1;
static int phase = 0, mark = 0;
static coordinate picked(0,0);

TestCase_031::TestCase_031()
{

}

TestCase_031::~TestCase_031()
{

}

int TestCase_031::number()
{
    return 31;
}

std::string TestCase_031::title()
{
    return std::string("Tile info box: Ctrl+click shows terrain, bioma, resources, improvements, owner and culture shares");
}

static int placeCity(int faction, int lat, int lon, const char *name)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    return c->id;
}

void TestCase_031::init()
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
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        if (f->id != vikings) romans = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());

    kattegat = placeCity(vikings, 0, 0, "Kattegat");
    roma = placeCity(romans, 0, 6, "Roma");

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

static bool has(const std::string &text, const std::string &what)
{
    return text.find(what) != std::string::npos;
}

int TestCase_031::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        cities[kattegat]->resources[CULTURE] = 50;
        cities[roma]->resources[CULTURE] = 20;
        spreadCulture();
        REQUIRE(map.cell(0,3).culture.count(vikings) && map.cell(0,3).culture.count(romans), "both cities heat the tile between them");
        REQUIRE(map.cell(0,3).culture[vikings] > map.cell(0,3).culture[romans], "the bigger CULTURE heats more");
        REQUIRE(map.cell(0,0).culture.count(vikings), "a city tile keeps its heat too (it is only not taken)");
        REQUIRE(map.cell(-20,-30).culture.empty(), "the ocean far away has no culture");

        // ---- B ----
        resetzoom();
        MapScreenCoordinate sc = map.worldToMap(coordinate(0,0));
        centermapinmap(sc.lat, sc.lon);
        int ww, wh;
        glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
        int x = (int)(ww*0.56), y = (int)(wh*0.54);

        picked = getTileAt(x, y);
        float dx, dy;
        offsetFromTile(x, y, picked.lat, picked.lon, dx, dy);
        REQUIRE(fabsf(dx) <= 8.0f && fabsf(dy) <= 8.0f, "getTileAt is the tile under the pixel");
        REQUIRE(!(picked == coordinate(0,0)) && map.cell(picked).code == LAND, "setup: the pixel is on another land tile");

        mapcell &cell = map.cell(picked);
        cell.resource = HORSE;
        cell.buildIrrigation();
        cell.buildRoad();

        processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, GLFW_MOD_CONTROL, x, y);
        REQUIRE(getCurrentCenter() == coordinate(0,0), "a Ctrl+click does not move the camera");
        REQUIRE(controller.query.active, "a Ctrl+click opens the tile info box");

        std::string m = controller.query.message;
        printf("TC031 box:\n%s", m.c_str());
        char tile[64];
        snprintf(tile, sizeof(tile), "Tile %d,%d: LAND", picked.lat, picked.lon);
        REQUIRE(has(m, tile), "the box names the clicked tile and LAND");
        REQUIRE(has(m, "Bioma: Grassland"), "the box shows the bioma");
        REQUIRE(has(m, "Special resource: Horse"), "the box shows the special resource");
        REQUIRE(has(m, "Yields: Food"), "the box shows the yields");
        REQUIRE(has(m, "Irrigation") && has(m, "Road") && !has(m, "Mine"), "the box lists exactly the improvements");
        std::string owner = (cell.f_id_owner == FREE_LAND) ? "Owner: Free land" : std::string("Owner: ") + factions[cell.f_id_owner]->name;
        REQUIRE(has(m, owner), "the box shows the owner");
        REQUIRE(has(m, std::string("Culture ") + factions[vikings]->name + ":") &&
                has(m, std::string("Culture ") + factions[romans]->name + ":"), "the box shows one culture line per faction");
        REQUIRE(controller.query.options.size() == 1 && controller.query.options[0] == "Close", "the box has a single Close option");

        // ---- C ----  Same geometry as dialog.cpp: 1200x800 HUD, box centred, PADDING 16, LINE_HEIGHT 25.
        int lines = 0;
        for (char ch : m) if (ch == '\n') lines++;
        float rawHeight = 2*16 + 25*(lines + 1);
        float boxHeight = ceil(rawHeight / 16) * 16;
        float boxTop = (800 - boxHeight) / 2;
        float oy = boxTop + 16 + 25*lines + 12;
        processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, ww/2, (int)(oy/800*wh));
        REQUIRE(!controller.query.active, "a click on Close closes the box");

        printf("TC031: Ctrl+click tile info box: tile picked under the pointer, all facts shown, Close closes.\n");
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
    return new TestCase_031();
}
