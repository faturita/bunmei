//  testcase_012.cpp
//  bunmei2
//
//  Research wired into the game, from bunmei's TC059 without its city parts (no cities yet, so
//  nobody produces SCIENCE and the science is handed to TechTree::advance() directly).
//    A: initTechnologies(): one graph per faction, only Language known, registered in the DEE,
//       no target.  chooseResearch() does nothing for the autoPlayer and opens bunmei's
//       selector for the human, with Language as the only option.
//    B: a click on the option (processMouse(), the dialog's own hit-testing) pushes
//       SetResearchTargetOrder, applied by update().  Orders for an unknown faction or a
//       technology outside the Frontier change nothing.
//    C: 1000 SCIENCE into Language discovers one child a year, registered for that faction only;
//       after the third Language leaves the Frontier, so a new target is needed.  SCIENCE given with no valid
//       target is banked and spent whole on the next investment.
//    D: chooseResearch() does not re-ask while the target is valid, does when forced.
//    E: endOfYear() itself asks the human (the selector), and discovers nothing with no SCIENCE.
//    F: a discovery in endOfYear() plays sounds/discovery.wav for the human, not for the AI.

#include <stdio.h>
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_012.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../dee.h"
#include "../technologies.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../font/DrawFonts.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;

// The last sound asked for (sounds.cpp).
struct SoundOrder { Vec3f source; char soundname[256]; };
extern SoundOrder soundelement;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1;

TestCase_012::TestCase_012()
{

}

TestCase_012::~TestCase_012()
{

}

int TestCase_012::number()
{
    return 12;
}

std::string TestCase_012::title()
{
    return std::string("Research in the game: initTechnologies, chooseResearch (not for an AI, human selector + click), SetResearchTargetOrder, discoveries into the DEE");
}

void TestCase_012::init()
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
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
        if (f->id != vikings) romans = f->id;
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    factions[romans]->autoPlayer = true;
    factions[romans]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    // A unit with its moves left: the Vikings' turn never ends by itself, so the game loop
    // never runs endOfYear() behind the test's back.
    Warrior *w = new Warrior();
    w->latitude = 0;
    w->longitude = 0;
    w->id = getNextUnitId();
    w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    map.cell(0,0).setOwnedBy(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click on option `index` of the open dialog (same geometry as TC007 / dialog.cpp).
static void clickOption(int index)
{
    int lines = (strokeLength(controller.query.message.c_str()) * 0.1f > 700) ? 2 : 1;
    float rawHeight = 2*16 + 25*(lines + controller.query.options.size());
    float boxHeight = ceil(rawHeight / 16) * 16;
    float boxTop = (800 - boxHeight) / 2;
    float y = boxTop + 16 + 25*lines + 25*index + 12;

    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2), (int)(y/800*wh));
}

static void pushResearch(int faction, int tech)
{
    CommandOrder co;
    co.command = Command::SetResearchTargetOrder;
    co.parameters.factionid = faction;
    co.parameters.techid = tech;
    coordinator.push(co);
}

static const char *SELECTOR = "Our scholars await your direction. Which of the areas we know should we invest in?";

int TestCase_012::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        initTechnologies(techtree, (int)factions.size(), dee);
        REQUIRE(techtree.factionCount() == (int)factions.size(), "initTechnologies() builds one graph per faction");
        for (auto& f : factions)
        {
            REQUIRE(techtree.graph(f->id).isDiscovered(TECH_ROOT) && dee.verifyDep(factionContext(f->id), TECH_ROOT), "every faction starts knowing Language, registered in the DEE");
            REQUIRE(techtree.getResearchTarget(f->id) == 0 && techtree.needsResearchTarget(f->id), "a faction starts with no research target");
        }
        REQUIRE(!techtree.graph(vikings).isDiscovered(TECH_HUNTING), "a faction starts knowing the root ONLY");

        chooseResearch(romans);
        chooseResearch(romans, true);
        REQUIRE(techtree.getResearchTarget(romans) == 0 && !controller.query.active, "chooseResearch() does nothing for an AI: no target, no dialog");

        chooseResearch(vikings);
        REQUIRE(controller.query.active && controller.query.message == SELECTOR, "the human gets bunmei's research selector");
        REQUIRE(controller.query.options.size() == 1 && controller.query.options[0] == "Language", "at the start the only option is Language");
        REQUIRE(techtree.getResearchTarget(vikings) == 0, "nothing is set before the player answers");
    }
    if (tick == 60)
    {
        // ---- B ----
        clickOption(0);
        REQUIRE(!controller.query.active, "a click on the option closes the selector");
    }
    if (tick == 70)
    {
        REQUIRE(techtree.getResearchTarget(vikings) == TECH_LANGUAGE, "the answer pushes SetResearchTargetOrder, applied by update()");
        pushResearch(17, TECH_LANGUAGE);
        pushResearch(vikings, TECH_POTTERY);
    }
    if (tick == 80)
    {
        REQUIRE(techtree.getResearchTarget(vikings) == TECH_LANGUAGE, "a technology outside the Frontier cannot be targeted");

        // ---- C ----
        std::vector<int> discovered = techtree.advance(vikings, 1000, dee);
        REQUIRE(discovered.size() == 1 && techtree.graph(vikings).isDiscovered(TECH_HUNTING), "1000 SCIENCE in Language discovers one child (Hunting)");
        REQUIRE(dee.verifyDep(factionContext(vikings), TECH_HUNTING), "a discovery registers its code at faction scope");
        REQUIRE(!techtree.graph(romans).isDiscovered(TECH_HUNTING) && !dee.verifyDep(factionContext(romans), TECH_HUNTING), "the other faction's graph and codes are untouched");
        REQUIRE(techtree.graph(vikings).getTech(TECH_LANGUAGE)->science == 0 && !techtree.needsResearchTarget(vikings), "Language is drained, but still has children to discover");
        techtree.advance(vikings, 1000, dee);
        techtree.advance(vikings, 1000, dee);
        REQUIRE(techtree.needsResearchTarget(vikings), "Language left the Frontier: a new target is needed");

        techtree.advance(vikings, 50, dee);
        REQUIRE(techtree.getPendingScience(vikings) == 50, "SCIENCE with no valid target is banked, not lost");
        REQUIRE(techtree.setResearchTarget(vikings, TECH_HUNTING), "Hunting is in the Frontier now");
        techtree.advance(vikings, 0, dee);
        REQUIRE(techtree.getPendingScience(vikings) == 0 && techtree.graph(vikings).getTech(TECH_HUNTING)->science == 50, "the banked SCIENCE goes whole into the new target");

        // ---- D ----
        chooseResearch(vikings);
        REQUIRE(!controller.query.active, "no question while the target is valid");
        chooseResearch(vikings, true);
        REQUIRE(controller.query.active && controller.query.options.size() == techtree.graph(vikings).getFrontierOrdered().size(), "forced (after a discovery): the whole Frontier is offered");
        controller.query.active = false;

        // ---- E ----
        initTechnologies(techtree, (int)factions.size(), dee);
        size_t posted = messages.size();
        endOfYear();
        REQUIRE(controller.query.active && controller.query.message == SELECTOR, "endOfYear() asks the human what to research");
        REQUIRE(techtree.getResearchTarget(romans) == 0, "endOfYear() does not choose for the AI");
        REQUIRE(!techtree.graph(vikings).isDiscovered(TECH_HUNTING) && messages.size() == posted, "no SCIENCE (no cities): nothing is discovered");

        // ---- F ----
        strcpy(soundelement.soundname, "");
        techtree.graph(romans).invest(TECH_LANGUAGE, 1000);
        endOfYear();
        REQUIRE(techtree.graph(romans).isDiscovered(TECH_HUNTING) && strlen(soundelement.soundname) == 0, "the AI discovers in silence");
        techtree.graph(vikings).invest(TECH_LANGUAGE, 1000);
        endOfYear();
        REQUIRE(techtree.graph(vikings).isDiscovered(TECH_HUNTING) && strcmp(soundelement.soundname, "sounds/discovery.wav") == 0, "the human's discovery plays its sound");

        printf("TC012: init, AI left alone, selector + click, order checks, discoveries into the DEE, banking, re-ask, endOfYear, sound.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_012();
}
