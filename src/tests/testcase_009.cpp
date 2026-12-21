//  testcase_009.cpp
//  bunmei2
//
//  The teletype (bunmei's 't'), driven through handleKeypress() as the GLFW callbacks do
//  (printable keys, 13 = Enter, 127 = Backspace):
//    A: 't' opens it; "dance" goes to the line, not to the game ('d' and 'a' are move keys);
//       Backspace drops the last char.  Drawn by drawHUD() while open (the game runs it).
//    B: Enter posts "danc" as the faction's message, closes the line and empties it.
//    C: "/foo bar" (not a command; every bunmei command is live since the savegames) is only
//       posted as text: no other message, the unit does not move.
//    D: with the line closed, 'd' is a move key again.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_009.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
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

static int vikings = -1, warrior = -1;
static size_t posted = 0;

TestCase_009::TestCase_009()
{

}

TestCase_009::~TestCase_009()
{

}

int TestCase_009::number()
{
    return 9;
}

std::string TestCase_009::title()
{
    return std::string("Teletype: typing, Backspace, Enter posts the line, keys go back to the game");
}

void TestCase_009::init()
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
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());

    Warrior *w = new Warrior();
    w->latitude = 0;
    w->longitude = 0;
    w->id = getNextUnitId();
    w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    warrior = w->id;
    map.cell(0,0).setOwnedBy(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void type(const char *text)
{
    for (int i = 0; text[i]; i++)
        handleKeypress((unsigned char)text[i], 0, 0);
}

int TestCase_009::check(int tick)
{
    Unit *u = units[warrior];

    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(!controller.isTeletype(), "the teletype starts closed");
        handleKeypress('t', 0, 0);
        REQUIRE(controller.isTeletype() && controller.str.empty(), "'t' must open an empty teletype");
        type("dance");
        handleKeypress(127, 0, 0);
        REQUIRE(controller.str == "danc", "typed keys go to the line and Backspace drops the last one");
        REQUIRE(controller.registers.roll == 0 && controller.registers.pitch == 0, "typed keys must not reach the game");
        posted = messages.size();
    }
    if (tick == 60)
    {
        // Drawn for 10 ticks; the move keys typed did nothing.
        REQUIRE(u->latitude == 0 && u->longitude == 0, "typing must not move the unit");

        // ---- B ----
        handleKeypress(13, 0, 0);
        REQUIRE(!controller.isTeletype() && controller.str.empty(), "Enter must close and empty the line");
        REQUIRE(messages.size() == posted + 1 && messages[0].msg == "danc" && messages[0].faction == vikings, "Enter posts the line as the faction's message");

        // ---- C ----
        handleKeypress('t', 0, 0);
        type("/foo bar");
        handleKeypress(13, 0, 0);
        REQUIRE(messages.size() == posted + 2 && messages[0].msg == "/foo bar", "an unknown command is only posted as text");
    }
    if (tick == 70)
    {
        REQUIRE(messages.size() == posted + 2, "nothing else may be posted (no command ran)");
        REQUIRE(u->latitude == 0 && u->longitude == 0, "the command must not move the unit");

        // ---- D ----
        handleKeypress('d', 0, 0);
        REQUIRE(controller.registers.roll == 1, "with the line closed 'd' is a move key again");

        printf("TC009: typing, Backspace, Enter posts the line, commands inert, keys back to the game.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_009();
}
