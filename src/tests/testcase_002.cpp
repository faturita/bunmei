//  testcase_002.cpp
//  bunmei2
//
//  Factions, as initFactions() (gamekernel.cpp) builds them: pickStartingCivilizations() gives
//  `count` distinct rows and always includes the -faction row; createFaction() copies the table
//  row; Factions ids are continuous and never reused; initNaming() names cities for every row.
//  initFactions() itself is not linked in the testcase build (as in bunmei): live runs cover it.

#include <stdio.h>
#include <string.h>
#include <set>
#include <queue>
#include <string>
#include <unordered_map>

#include "testcase_002.h"
#include "../mapgen.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"

extern std::unordered_map<int,std::queue<std::string>> citynames;

TestCase_002::TestCase_002()
{

}

TestCase_002::~TestCase_002()
{

}

int TestCase_002::number()
{
    return 2;
}

std::string TestCase_002::title()
{
    return std::string("Factions: civilization table, -civs/-faction start set, ids, city names");
}

void TestCase_002::init()
{
    generateMap(1);     // The game main needs a map to draw.
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; return 0; }

int TestCase_002::check(int year)
{
    if (year < 10)
        return 0;

    isdone = true;

    int rows = numberOfFactionDefinitions();
    REQUIRE(rows == 18, "the table must define 18 civilizations");

    // -faction: case-insensitive lookup, unknown names are -1.
    int zulus = findFactionDefinition("zULus");
    REQUIRE(zulus >= 0 && strcmp(factionDefinitionName(zulus), "Zulus") == 0, "findFactionDefinition must be case-insensitive");
    REQUIRE(findFactionDefinition("Atlanteans") == -1, "an unknown civilization must be -1");

    // -civs: count distinct rows, and the player's row always plays (many random draws).
    for (int trial = 0; trial < 500; trial++)
    {
        std::vector<int> start = pickStartingCivilizations(5, zulus);
        std::set<int> distinct(start.begin(), start.end());
        REQUIRE(start.size() == 5 && distinct.size() == 5, "pickStartingCivilizations must give 5 distinct rows");
        REQUIRE(distinct.count(zulus) == 1, "the -faction civilization must always be in the starting set");
    }
    REQUIRE(pickStartingCivilizations(40, -1).size() == (size_t)rows, "asking for more than the table caps at the table");

    // createFaction copies its table row.
    int romans = findFactionDefinition("Romans");
    Faction *f = createFaction(romans);
    REQUIRE(strcmp(f->name, "Romans") == 0 && f->definition == romans, "createFaction must copy the name and the row");
    REQUIRE(f->red == 255 && f->green == 255 && f->blue == 255 && f->song != nullptr, "createFaction must copy colour and song");

    // Factions: continuous ids in turn order, never reused after a faction is lost.
    Factions fs;
    int a = fs.push_back(createFaction(0)), b = fs.push_back(createFaction(1)), c = fs.push_back(createFaction(2));
    REQUIRE(a == 0 && b == 1 && c == 2 && fs.first() == 0 && fs.next(0) == 1 && fs.next(2) == -1, "ids must be 0,1,2 in turn order");
    Faction *lost = fs[1];
    fs.erase(1);
    delete lost;
    REQUIRE(fs.next(0) == 2 && fs.size() == 2 && fs[1] == nullptr, "erase must drop the faction from the turn order");
    REQUIRE(fs.push_back(createFaction(1)) == 3, "a returning civilization must get a new id");
    fs.clear();
    delete f;

    // City names for every civilization of the table.
    initNaming(citynames);
    for (int d = 0; d < rows; d++)
        REQUIRE(citynames.count(d) && !citynames[d].empty(), "every civilization must have city names");

    printf("TC002: 18 civilizations, start sets, ids and city names (%s founds %s first).\n",
           factionDefinitionName(zulus), citynames[zulus].front().c_str());
    haspassed = true;
    return 1;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_002();
}
