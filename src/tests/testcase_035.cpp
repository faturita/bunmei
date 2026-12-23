//  testcase_035.cpp
//  bunmei
//
//  The *_CIVILIZATION perks (codes.h).  Every row of the civilization table is made into a
//  faction and started with registerCivilization(), as game setup and /newciv do.
//    A: each faction holds exactly its own *_CIVILIZATION perk, under its own context.

#include <stdio.h>
#include <string>
#include <unordered_map>

#include "testcase_035.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../dee.h"
#include "../codes.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;

// @NOTE: Each civilization and its perk, as codes.h names them. Edit with the civilization table.
struct CivRow { const char *name; int code; };
static const CivRow CIVS[] = {
    { "Vikings", VIKING_CIVILIZATION },   { "Romans", ROMAN_CIVILIZATION },       { "Greeks", GREEK_CIVILIZATION },
    { "Chinese", CHINESE_CIVILIZATION },  { "Egyptians", EGYPTIAN_CIVILIZATION }, { "Babylonians", BABYLONIAN_CIVILIZATION },
    { "English", ENGLISH_CIVILIZATION },  { "Mongols", MONGOL_CIVILIZATION },     { "Russians", RUSSIAN_CIVILIZATION },
    { "Zulus", ZULU_CIVILIZATION },       { "Germans", GERMAN_CIVILIZATION },     { "French", FRENCH_CIVILIZATION },
    { "Aztec", AZTEC_CIVILIZATION },      { "Americans", AMERICAN_CIVILIZATION }, { "Indians", INDIAN_CIVILIZATION },
    { "Incan", INCAN_CIVILIZATION },      { "Japanese", JAPANESE_CIVILIZATION },  { "Spanish", SPANISH_CIVILIZATION },
};
static const int NCIVS = (int)(sizeof(CIVS)/sizeof(CIVS[0]));
static int fids[NCIVS];

TestCase_035::TestCase_035()
{

}

TestCase_035::~TestCase_035()
{

}

int TestCase_035::number()
{
    return 35;
}

std::string TestCase_035::title()
{
    return std::string("Every civilization starts with its own *_CIVILIZATION perk");
}

void TestCase_035::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);

    for (int i = 0; i < NCIVS; i++)
    {
        Faction *f = createFaction(findFactionDefinition(CIVS[i].name));
        f->autoPlayer = false;
        f->song = nullptr;
        fids[i] = factions.push_back(f);
        registerCivilization(f);
    }
    initDiplomacy(diplomacy, factions.size());
    coordinator.a_f_id = factions.first();
    coordinator.v_f_id = factions.first();
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = std::string(msg) + ": " + CIVS[i].name; isdone = true; return 0; }

int TestCase_035::check(int tick)
{
    if (tick == 20)
    {
        int i = 0;
        REQUIRE(numberOfFactionDefinitions() == NCIVS, "the test lists every civilization");
        for (i = 0; i < NCIVS; i++)
        {
            REQUIRE(dee.verifyDep(factionContext(fids[i]), CIVS[i].code), "the faction holds its own civilization perk");
            for (int j = 0; j < NCIVS; j++)
                if (j != i)
                    REQUIRE(!dee.verifyDep(factionContext(fids[i]), CIVS[j].code), "and no other civilization's");
        }

        printf("TC035: %d civilizations, each with exactly its own *_CIVILIZATION perk.\n", NCIVS);
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        int i = 0;
        REQUIRE(false, "the test never finished");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_035();
}
