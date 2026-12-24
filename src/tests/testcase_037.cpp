//  testcase_037.cpp
//  bunmei
//
//  /discover <tech code> (usercontrols.cpp teletype, DiscoverTechOrder, TechTree::discover).
//  Vikings (human) and Romans, every faction at the root (Language). A Viking city.
//    A: /discover 0x2d: the Vikings know Steam Power (not its parents), its code is in the DEE,
//       it is in their Frontier, a Textile Mill becomes buildable; the Romans learn nothing.
//    B: a decimal code works too: /discover 46 is Industrialization.
//    C: /discover 0x2d again: "We already know Steam Power."; /discover 0x99: no such
//       technology; /discover abc: the usage line.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_037.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../technologies.h"
#include "../dee.h"
#include "../codes.h"
#include "../buildable.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1, kattegat = -1;

TestCase_037::TestCase_037()
{

}

TestCase_037::~TestCase_037()
{

}

int TestCase_037::number()
{
    return 37;
}

std::string TestCase_037::title()
{
    return std::string("/discover <tech code>: the faction discovers that technology at once");
}

void TestCase_037::init()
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
    initTechnologies(techtree, factions.size(), dee);

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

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

static void typeLine(const char *text)
{
    handleKeypress('t', 0, 0);
    for (int i = 0; text[i]; i++)
        handleKeypress((unsigned char)text[i], 0, 0);
    handleKeypress(13, 0, 0);
}

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

static bool canBuild(int buildable)
{
    City *c = cities[kattegat];
    c->buildable.clear();
    populateCityBuildables(c);
    for (BuildableFactory *bf : c->buildable)
        if (bf->getId() == buildable) return true;
    return false;
}

int TestCase_037::check(int tick)
{
    if (tick == 50)
    {
        REQUIRE(!techtree.graph(vikings).isDiscovered(TECH_STEAM_POWER) && !canBuild(BUILDABLE_TEXTILEMILL), "setup: nobody knows Steam Power");
        typeLine("/discover 0x2d");
    }
    if (tick == 60)
    {
        // ---- A ----
        TechGraph &g = techtree.graph(vikings);
        REQUIRE(g.isDiscovered(TECH_STEAM_POWER), "/discover 0x2d discovers Steam Power");
        REQUIRE(!g.isDiscovered(TECH_SHIP_BUILDING) && !g.isDiscovered(TECH_BRONZE_WORKING), "and only Steam Power, not its parents");
        REQUIRE(dee.verifyDep(factionContext(vikings), TECH_STEAM_POWER), "its code is registered for the faction");
        REQUIRE(g.getFrontier().count(TECH_STEAM_POWER) == 1, "it is in the faction's Frontier, to research from");
        REQUIRE(canBuild(BUILDABLE_TEXTILEMILL), "what it unlocks can be built");
        REQUIRE(posted("Our scholars have discovered Steam Power."), "the discovery is announced");
        REQUIRE(!techtree.graph(romans).isDiscovered(TECH_STEAM_POWER) && !dee.verifyDep(factionContext(romans), TECH_STEAM_POWER), "the other faction learns nothing");
        typeLine("/discover 46");
    }
    if (tick == 70)
    {
        // ---- B ----
        REQUIRE(techtree.graph(vikings).isDiscovered(TECH_INDUSTRIALIZATION), "a decimal code works too: 46 is Industrialization");

        // ---- C ----
        typeLine("/discover 0x2d");
        typeLine("/discover 0x99");
        typeLine("/discover abc");
    }
    if (tick == 80)
    {
        REQUIRE(posted("We already know Steam Power."), "a known technology is refused");
        REQUIRE(posted("There is no technology 0x99."), "an unknown code is refused");
        REQUIRE(posted("Usage: /discover <tech code>, e.g. /discover 0x2d"), "a malformed code gets the usage line");

        printf("TC037: /discover hex and decimal, only that tech, DEE + Frontier + buildables, refusals.\n");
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
    return new TestCase_037();
}
