//  testcase_048.cpp
//  bunmei
//
//  The state religion of a faction (Faction::religion), SPEC.md "Religion".
//    A: every faction starts with none; 'W' offers only None while no religion is founded, and an
//       AI faction gets no dialog.
//    B: 'W' offers the religions founded in the world; a click only pushes the order, and the next
//       update() changes the faction. The Romans do not change.
//    C: the current one, one not founded, a bad type or an unknown faction change nothing.
//    D: the order survives serialize()/deserialize(); the faction can go back to none.
//    E: picking a religion plays its song, only when the faction is the one on screen.
//    (Saved and loaded: TC047, F.)

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_048.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../government.h"
#include "../religion.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../font/DrawFonts.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;

static int vikings = -1, romans = -1;

TestCase_048::TestCase_048()
{

}

TestCase_048::~TestCase_048()
{

}

int TestCase_048::number()
{
    return 48;
}

std::string TestCase_048::title()
{
    return std::string("State religion: the 'W' dialog and SetStateReligionOrder");
}

static void placeWarrior(int faction, int lat, int lon)
{
    Warrior *u = new Warrior();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
}

void TestCase_048::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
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
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions)
        setGovernment(f, GOVERNMENT_DESPOTISM, dee);

    placeWarrior(vikings, 0, 0);
    placeWarrior(romans, 10, 20);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click on option `index` of the open dialog, through processMouse() (see testcase_007).
static void clickOption(int index)
{
    float rawHeight = 2*16 + 25*(1 + controller.query.options.size());
    float boxHeight = ceil(rawHeight / 16) * 16;
    float y = (800 - boxHeight) / 2 + 16 + 25 + 25*index + 12;

    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2), (int)(y/800*wh));
}

// The last sound asked for (sounds.cpp).
struct SoundOrder { Vec3f source; char soundname[256]; };
extern SoundOrder soundelement;
extern bool mute;

static CommandOrder religionOrder(int faction, int type)
{
    CommandOrder co;
    co.command = Command::SetStateReligionOrder;
    co.parameters.factionid = faction;
    co.parameters.religionid = type;
    return co;
}

int TestCase_048::check(int tick)
{
    typedef std::vector<std::string> Options;
    Faction *v = factions[vikings], *r = factions[romans];
    if (tick == 50)
    {
        mute = true;        // The sounds are still asked for, but not played.
        // ---- A ----
        REQUIRE(v->religion == RELIGION_NONE && r->religion == RELIGION_NONE, "every faction starts without a state religion");
        v->autoPlayer = true;
        handleKeypress('W', 0, 0);
        REQUIRE(!controller.query.active, "'W' must not open a dialog for an AI faction");
        v->autoPlayer = false;

        handleKeypress('W', 0, 0);
        REQUIRE(controller.query.active && controller.query.options == Options({"None (current)"}), "with no religion founded, 'W' offers only None");
        clickOption(0);
        REQUIRE(!controller.query.active, "a click on the option closes the dialog");
    }
    if (tick == 60)
    {
        // ---- B ----
        REQUIRE(messages.empty(), "picking the current one announces nothing");
        dee.regDep(worldContext(), FIRST_BUDDHISM);
        dee.regDep(worldContext(), FIRST_ISLAM);
        handleKeypress('W', 0, 0);
        REQUIRE(controller.query.active && controller.query.options == Options({"None (current)", "Buddhism", "Islam"}), "'W' must offer the religions founded in the world");
        strcpy(soundelement.soundname, "");
        clickOption(1);
        REQUIRE(v->religion == RELIGION_NONE, "the answer is a CommandOrder: nothing changes before update()");
    }
    if (tick == 70)
    {
        REQUIRE(v->religion == RELIGION_BUDDHISM && r->religion == RELIGION_NONE, "the Vikings, and only them, must be Buddhist");
        REQUIRE(messages.size() == 1 && messages[0].msg == "Buddhism is now the state religion of the Vikings.", "the state religion is announced");
        REQUIRE(strcmp(soundelement.soundname, "sounds/buddhism.wav") == 0, "and its song plays");
        strcpy(soundelement.soundname, "");

        // ---- C ----
        coordinator.push(religionOrder(vikings, RELIGION_BUDDHISM));
        coordinator.push(religionOrder(vikings, RELIGION_JUDAISM));
        coordinator.push(religionOrder(vikings, RELIGION_COUNT));
        coordinator.push(religionOrder(vikings, -1));
        coordinator.push(religionOrder(17, RELIGION_ISLAM));
    }
    if (tick == 80)
    {
        REQUIRE(v->religion == RELIGION_BUDDHISM && r->religion == RELIGION_NONE, "refused orders must change nothing");
        REQUIRE(messages.size() == 1, "nor announce anything");
        REQUIRE(strlen(soundelement.soundname) == 0, "nor play anything");

        // ---- D ----
        CommandOrder back;
        REQUIRE(CommandOrder::deserialize(religionOrder(romans, RELIGION_ISLAM).serialize(), back), "the order must deserialize");
        REQUIRE(back.command == Command::SetStateReligionOrder && back.parameters.factionid == romans && back.parameters.religionid == RELIGION_ISLAM, "with its faction and religion");

        handleKeypress('W', 0, 0);
        REQUIRE(controller.query.options == Options({"None", "Buddhism (current)", "Islam"}), "the dialog marks the current one");
        clickOption(0);
    }
    if (tick == 90)
    {
        REQUIRE(v->religion == RELIGION_NONE, "a faction can go back to no state religion");
        REQUIRE(messages.size() == 2, "and it is announced");
        REQUIRE(strlen(soundelement.soundname) == 0, "without a song");

        // ---- E ----
        coordinator.push(religionOrder(romans, RELIGION_ISLAM));
    }
    if (tick == 100)
    {
        REQUIRE(r->religion == RELIGION_ISLAM && strlen(soundelement.soundname) == 0, "the Romans, not on screen, pick theirs in silence");

        printf("TC048: start, 'W' + click, refused orders, serialization, back to none.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_048();
}
