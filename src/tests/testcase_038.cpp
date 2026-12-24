//  testcase_038.cpp
//  bunmei
//
//  Clean ('L', BuildCleanOrder, BuildClean, cleanTile()). A grassland island, one human faction.
//  (0,0) forest with a forest east of it and plains west of it; (3,0) swamp; (5,0) jungle with
//  game on it; (7,0) grassland.
//    A: 'L' on the forest, swamp and jungle: accepted, nothing changes at once. 'L' on the
//       grassland: refused. 'L' on a Warrior on forest: ignored (not a Worker).
//    B: when the workers are idle again (effort 12, 2 moves a year: 6 years) forest -> plains,
//       swamp and jungle -> grassland; the blend bits of the tile and its neighbours follow;
//       the tiles' yields are the new bioma's; the resource stays; the terrain revision moved.
//    C: 'L' again on the new plains: refused.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_038.h"
#include "../mapmodel.h"
#include "../mapgen.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../improvements.h"
#include "../units/Unit.h"
#include "../units/Worker.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern ImprovementEffort improvementeffort;
extern ImprovementResources improvementresources;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;
extern ProductionRates productionrates;
extern int year;

static int vikings = -1;
static int forestW = -1, swampW = -1, jungleW = -1, grassW = -1, warrior = -1;
static int startYear = 0;
static unsigned long startTerrain = 0;
static int phase = 0, mark = 0;

TestCase_038::TestCase_038()
{

}

TestCase_038::~TestCase_038()
{

}

int TestCase_038::number()
{
    return 38;
}

std::string TestCase_038::title()
{
    return std::string("Clean: a Worker turns Swamp/Jungle into Grassland and Forest into Plains");
}

template <class T> static Unit* placeUnit(int lat, int lon)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = vikings;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    map.cell(lat,lon).setOwnedBy(vikings);
    return u;
}

void TestCase_038::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initImprovementEffort(improvementeffort);
    initImprovementResources(improvementresources);
    initImprovementBiomaRestrictions(improvementbiomarestrictions);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
        }

    map.cell(0,0).bioma = FOREST;
    map.cell(0,1).bioma = FOREST;
    map.cell(0,-1).bioma = PLAINS;
    map.cell(3,0).bioma = SWAMP;
    map.cell(5,0).bioma = JUNGLE;
    map.cell(5,0).resource = GAME;
    map.cell(-4,0).bioma = FOREST;

    // Blend bits and base yields, as generateMap() leaves them.
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon).bioma = blendedBioma(map, lat, lon);
    assignProductionRates(map);

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    forestW = placeUnit<Worker>(0,0)->id;
    swampW  = placeUnit<Worker>(3,0)->id;
    jungleW = placeUnit<Worker>(5,0)->id;
    grassW  = placeUnit<Worker>(7,0)->id;
    warrior = placeUnit<Warrior>(-4,0)->id;

    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon).setVisible(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = forestW;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void order(int id, char key)
{
    coordinator.a_u_id = id;
    handleKeypress(key, 0, 0);
}

static int postedCount(const char *msg)
{
    int n = 0;
    for (auto &m : messages)
        if (m.msg == msg) n++;
    return n;
}

// The tile's stored base yields are exactly bioma's (and its resource's).
static bool yieldsAre(int lat, int lon, int bioma)
{
    mapcell &c = map.cell(lat,lon);
    std::array<int,CORE_RESOURCE_COUNT> want = tileBaseProductionRates(productionrates, LAND, bioma, c.resource);
    for (int i = 0; i < CORE_RESOURCE_COUNT; i++)
        if (c.getResourceProductionRate(i) != want[i]) return false;
    return true;
}

int TestCase_038::check(int tick)
{
    if (tick == 50)
    {
        REQUIRE(map.cell(0,0).bioma == (FOREST|0x04) && map.cell(0,1).bioma == (FOREST|0x01) && map.cell(0,-1).bioma == PLAINS, "setup: the forests join each other, the plains stand alone");
        REQUIRE(yieldsAre(0,0,FOREST) && !yieldsAre(0,0,PLAINS) && !yieldsAre(3,0,GRASSLAND), "setup: forest and plains yield differently, so do swamp and grassland");
        startTerrain = mapcell::terrainrevision;
        order(forestW, 'L');
        order(swampW, 'L');
        order(jungleW, 'L');
        order(grassW, 'L');
        order(warrior, 'L');
    }
    if (tick == 60)
    {
        // ---- A ----
        REQUIRE(units[forestW]->isCleaning() && units[swampW]->isCleaning() && units[jungleW]->isCleaning(), "'L' on forest, swamp and jungle must put the workers to clean");
        REQUIRE((map.cell(0,0).bioma & 0xf0) == FOREST && (map.cell(3,0).bioma & 0xf0) == SWAMP && (map.cell(5,0).bioma & 0xf0) == JUNGLE, "cleaning takes several turns, not one order");
        REQUIRE(!units[grassW]->isWorking() && postedCount("Cannot clean here: only swamp, jungle or forest.") == 1, "grassland cannot be cleaned");
        REQUIRE(!units[warrior]->isWorking() && (map.cell(-4,0).bioma & 0xf0) == FOREST, "only a Worker cleans");

        units[grassW]->fortify();
        units[warrior]->fortify();
        startYear = year;
    }
    if (phase == 0 && tick > 60 && !units[forestW]->isWorking() && !units[swampW]->isWorking() && !units[jungleW]->isWorking())
    {
        // ---- B: effort 12, 2 moves a year ----
        REQUIRE(year - startYear >= 6, "cleaning must take 6 turns of work");
        REQUIRE(map.cell(0,0).bioma == (PLAINS|0x01), "forest becomes plains, joined to the plains west of it");
        REQUIRE(map.cell(0,-1).bioma == (PLAINS|0x04), "the plains west now join the cleaned tile");
        REQUIRE(map.cell(0,1).bioma == FOREST, "the forest east no longer joins it");
        REQUIRE(map.cell(3,0).bioma == (GRASSLAND|0x0f) && map.cell(5,0).bioma == (GRASSLAND|0x0f), "swamp and jungle become grassland, joined on every side");
        REQUIRE(map.cell(2,0).bioma == (GRASSLAND|0x0f), "a grassland neighbour now joins the cleaned tile on that side too");
        REQUIRE(yieldsAre(0,0,PLAINS) && yieldsAre(3,0,GRASSLAND) && yieldsAre(5,0,GRASSLAND), "the cleaned tiles yield as their new bioma");
        REQUIRE(map.cell(5,0).resource == GAME && map.cell(0,0).improvements == 0, "the resource stays, no improvement is added");
        REQUIRE(mapcell::terrainrevision == startTerrain + 3, "each clean asks the renderer to rebuild the terrain once");

        // ---- C ----
        order(forestW, 'L');
        phase = 1; mark = tick;
    }
    if (phase == 1 && tick == mark + 2)
    {
        REQUIRE(!units[forestW]->isWorking() && postedCount("Cannot clean here: only swamp, jungle or forest.") == 2, "the new plains cannot be cleaned again");
        printf("TC038: forest->plains, swamp/jungle->grassland after 6 turns, blends + yields follow, 2 refusals + warrior ignored.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick >= 3000)
    {
        REQUIRE(false, "timed out waiting for the workers");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_038();
}
