//  testcase_043.cpp
//  bunmei
//
//  The information screen ('#', view 3) on saves/spanish3 (a mapsize 2 world).
//    A: Madrid makes SCIENCE only from its TRADE: the tiles give 0, the screen's row must not.
//    B: every Spanish row is the city's headcount, then cityProductionRate() of each core
//       resource, the same numbers the city screen draws.
//    C: '#' opens the screen and the game draws it; a frame is dumped to tmp/tc043.ppm.

#include <stdio.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_043.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapio.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../savegame.h"
#include "../technologies.h"
#include "../dee.h"
#include "../resources.h"
#include "../infoui.h"
#include "../units/Unit.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, int> prices;
extern std::unordered_map<int, int> commodityxresource;
extern int year;

static int spanish = -1, madrid = -1;
static bool loaded = false;

TestCase_043::TestCase_043()
{

}

TestCase_043::~TestCase_043()
{

}

int TestCase_043::number()
{
    return 43;
}

std::string TestCase_043::title()
{
    return std::string("Information screen: population column, production with the trade conversion");
}

void TestCase_043::init()
{
    MapDimension dimension = getMapDimension(2);   // spanish3.map is a mapsize 2 world
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initPrices(prices);

    loadMap("saves/spanish3.map");
    std::string data; SaveGameInfo info;
    if (!readSaveGame("saves/spanish3", data, info)) return;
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
    for (auto& f : factions) { f->song = nullptr; f->autoPlayer = true; }

    for (auto& f : factions) if (std::string(f->name) == "Spanish") spanish = f->id;
    for (auto& [k,c] : cities) if (std::string(c->name) == "Madrid") madrid = c->id;
    loaded = (spanish >= 0 && madrid >= 0);
    if (!loaded) return;

    // The Spanish are the player and keep the turn open: endOfYear() never runs in this test.
    factions[spanish]->autoPlayer = false;
    coordinator.a_f_id = spanish;
    coordinator.v_f_id = spanish;
    for (auto& [k,u] : units) if (u->faction == spanish) { coordinator.a_u_id = u->id; u->availablemoves = u->getUnitMoves(); break; }
}

#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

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

int TestCase_043::check(int tick)
{
    if (tick == 30)
    {
        REQUIRE(loaded, "saves/spanish3 loads, with the Spanish and Madrid");

        // ---- A ----
        City *m = cities[madrid];
        std::vector<int> row = getInfoScreenRow(m);
        int s = 1;
        while (ALL_CORE_RESOURCES[s-1] != SCIENCE) s++;
        printf("TC043: Madrid hc %d, science tiles %d, trade conversion %d, row %d\n",
               m->getHeadCount(), m->getProductionRate(SCIENCE), cityTradeConversionRate(m, SCIENCE), row[s]);
        REQUIRE(m->getProductionRate(SCIENCE) == 0 && cityTradeConversionRate(m, SCIENCE) > 0, "Madrid's science comes from its trade");
        REQUIRE(row[s] > 0, "the info screen shows Madrid's science");

        // ---- B ----
        for (City *c : getCitiesForFaction(spanish))
        {
            std::vector<int> r = getInfoScreenRow(c);
            REQUIRE((int)r.size() == CORE_RESOURCE_COUNT + 1 && r[0] == c->getHeadCount(), "the first column is the population");
            for (int i = 0; i < CORE_RESOURCE_COUNT; i++)
                REQUIRE(r[i+1] == cityProductionRate(c, ALL_CORE_RESOURCES[i]), "each column is the city's production of that resource");
        }

        // ---- C ----
        handleKeypress('#', 0, 0);
    }
    if (tick == 60)
    {
        REQUIRE(controller.view == 3, "'#' opens the information screen");
        dumpFrame("tmp/tc043.ppm");
        printf("TC043: info screen rows = headcount + cityProductionRate(); Madrid's science shown.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_043(); }
