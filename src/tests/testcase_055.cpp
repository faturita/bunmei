//  testcase_055.cpp
//  bunmei
//
//  What the AIs research. No cities: the science is handed to TechTree::advance(), the same for all
//  and more every year, as from a population that grows.
//    A: the engine chooses nothing for an AI, and after its turn each AI (faturita's too) has a target.
//    B: with the same science, the Zulus know more of what arms an army than the Indians, and the
//       Indians more of the sciences than the Zulus and the Romans.
//    C: nobody gets stuck: in the end everybody knows every technology.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_055.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../opus5_5.h"
#include "../faturita.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;

static int zulus = -1, indians = -1, romans = -1;

TestCase_055::TestCase_055()
{

}

TestCase_055::~TestCase_055()
{

}

int TestCase_055::number()
{
    return 55;
}

std::string TestCase_055::title()
{
    return std::string("The AI's research: the army for the Zulus, science for the Indians");
}

void TestCase_055::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(LAND);

    for (const char *name : {"Vikings", "Zulus", "Indians", "Romans"})
        factions.push_back(createFaction(findFactionDefinition(name)));
    int vikings = factions.first();
    zulus = factions.next(vikings);
    indians = factions.next(zulus);
    romans = factions.next(indians);
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions)
    {
        f->autoPlayer = (f->id != vikings);
        f->song = nullptr;
        registerCivilization(f);
    }

    // A unit with its moves left keeps the game in the turn of the Vikings.
    Warrior *w = new Warrior();
    w->latitude = 0;
    w->longitude = 0;
    w->id = getNextUnitId();
    w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// The AI plays the beginning of its turn.
static void turn(int faction, void (*ai)())
{
    int active = coordinator.a_f_id, unit = coordinator.a_u_id;
    coordinator.a_f_id = faction;
    ai();
    processCommandOrders();
    coordinator.a_f_id = active;
    coordinator.a_u_id = unit;
}

static int known(int faction, const std::vector<int> &techs)
{
    int n = 0;
    for (int t : techs) n += techtree.graph(faction).isDiscovered(t);
    return n;
}

int TestCase_055::check(int tick)
{
    if (tick == 50)
    {
        const std::vector<int> ARMY = { TECH_BRONZE_WORKING, TECH_IRON_WORKING, TECH_CONSTRUCTION, TECH_METAL_CASTING,
                                        TECH_FEUDALISM, TECH_GUNPOWDER, TECH_METALLURGY, TECH_MILITARY_TRADITION };
        const std::vector<int> SCIENCES = { TECH_WRITING, TECH_MATHEMATICS, TECH_PHILOSOPHY, TECH_LITERATURE,
                                            TECH_EDUCATION, TECH_ASTRONOMY, TECH_PHYSICS, TECH_MEDICINE };
        const int ais[] = { zulus, indians, romans };

        // ---- A ----
        for (int f : ais)
        {
            chooseResearch(f, true);
            REQUIRE(techtree.getResearchTarget(f) == 0, "the engine does not choose for an AI");
        }
        turn(romans, faturitaPlayerTurn);
        REQUIRE(techtree.getResearchTarget(romans) == TECH_LANGUAGE, "faturita's AI chooses its own");

        // ---- B, C ----
        for (int y = 1; y <= 1000; y++)
        {
            for (int f : ais)
            {
                turn(f, miraPlayerTurn);
                REQUIRE(!techtree.needsResearchTarget(f), "after its turn an AI knows what to research");
                for (int t : techtree.advance(f, 20*y, dee))
                    printf("TC055: year %d %s: %s\n", y, factions[f]->name, techtree.graph(f).getTech(t)->name.c_str());
            }
            for (int f : ais)
                if (y % 10 == 0 && y <= 120)
                    printf("TC055: year %d %s: army %d sciences %d\n", y, factions[f]->name, known(f, ARMY), known(f, SCIENCES));
            if (y == 50 || y == 60)
            {
                REQUIRE(known(zulus, ARMY) > known(indians, ARMY), "the Zulus know more about armies than the Indians");
                REQUIRE(known(indians, SCIENCES) > known(zulus, SCIENCES), "the Indians know more sciences than the Zulus");
                REQUIRE(known(indians, SCIENCES) > known(romans, SCIENCES), "and than the Romans");
            }
        }
        for (int f : ais)
            REQUIRE(techtree.graph(f).getFrontier().empty(), "an AI ends up knowing everything");

        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_055();
}
