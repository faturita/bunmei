//  testcase_006.cpp
//  bunmei2
//
//  Messages and the HUD.  init() welcomes three factions as initWorldModelling() does (the first
//  one human); each faction's song is replaced by a counter, so the test knows which songs were
//  asked for without listening.  The game draws the HUD (drawHUD()) every frame meanwhile, so
//  the message board trimming is the real one.

#include <stdio.h>
#include <string.h>
#include <vector>
#include <unordered_map>

#include "testcase_006.h"
#include "../glheaders.h"
#include "../mapgen.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../coordinator.h"
#include "../messages.h"
#include "../units/Unit.h"

extern Factions factions;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern int year;

static int songsHuman = 0, songsAI = 0;
static void humanSong() { songsHuman++; }
static void aiSong() { songsAI++; }

static int human = -1;
static double extraAt = -1;      // When the 10 extra messages were posted (glfwGetTime()).

static const char *WELCOME = "Sir, our destiny is to build a great empire.  We must start by building our first city.";

TestCase_006::TestCase_006()
{

}

TestCase_006::~TestCase_006()
{

}

int TestCase_006::number()
{
    return 6;
}

std::string TestCase_006::title()
{
    return std::string("Messages and HUD: welcome message, the human's song, message() formatting, board trimming");
}

void TestCase_006::init()
{
    generateMap(1);

    for (int d = 0; d < 3; d++)
        factions.push_back(createFaction(d));

    human = factions.first();
    for (auto& f : factions)
    {
        f->autoPlayer = (f->id != human);
        f->song = f->autoPlayer ? aiSong : humanSong;
    }

    std::vector<coordinate> starts = pickFactionStartTiles((int)factions.size());
    int fi = 0;
    for (auto& f: factions)
        placeFactionUnits(f, starts[fi++]);

    coordinator.a_f_id = human;
    coordinator.v_f_id = human;
    coordinator.a_u_id = nextUnitId(human);

    // As gamekernel.cpp:initWorldModelling().
    for (auto& f: factions)
        welcomeFaction(f);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

int TestCase_006::check(int tick)
{
    if (tick < 10) return 0;

    if (extraAt < 0)
    {
        // ---- welcomeFaction(): one message per faction, newest first; the human's song only ----
        REQUIRE(messages.size() == 3, "welcomeFaction must post one message per faction");
        int i = 0;
        std::vector<int> order;
        for (auto& f : factions) order.insert(order.begin(), f->id);    // Newest first.
        for (const Message &m : messages)
        {
            REQUIRE(m.msg == WELCOME, "the welcome message text must be bunmei's");
            REQUIRE(m.year == -4000, "the welcome message is dated at the start year");
            REQUIRE(m.faction == order[i++], "messages must be newest first, one per faction");
        }
        REQUIRE(songsHuman == 1 && songsAI == 0, "only the human faction's song must play, once");

        // ---- message(): printf formatting, -1 = every faction ----
        ::message(year, -1, "Test %d %s", 5, "ok");
        REQUIRE(messages[0].msg == "Test 5 ok" && messages[0].faction == -1, "message() must format and go to the front");

        // ---- The board: more than 5 messages are kept ~17 s (1000 bunmei frames), then trimmed ----
        for (int k = 0; k < 10; k++)
            ::message(year, human, "Extra %d", k);
        extraAt = glfwGetTime();
        return 0;
    }

    double t = glfwGetTime() - extraAt;
    if (t < 5.0)
    {
        // bunmei2 draws thousands of frames in 5 s: a per-frame counter would have trimmed by now.
        REQUIRE(messages.size() == 14, "the board must not trim before bunmei's ~17 s");
        return 0;
    }
    if (t < 20.0)
    {
        if (messages.size() > 5) return 0;
        REQUIRE(t > 15.0, "the board was trimmed too early");
    }
    REQUIRE(messages.size() == 5, "the board must keep the 5 newest messages after ~17 s");
    REQUIRE(messages[0].msg == "Extra 9", "the newest message must stay first");

    printf("TC006: welcome x3, 1 song (human), message() formatting, board trimmed to 5 after %.1f s.\n", t);
    haspassed = true;
    isdone = true;
    return 1;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_006();
}
