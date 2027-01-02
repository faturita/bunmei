//  testcase_007.cpp
//  bunmei2
//
//  Diplomacy.  Phases A-C are bunmei's TC019: a Viking warrior walks east across two Roman-owned
//  tiles while the Viking/Roman relation changes between the steps:
//    (0,1): NO_CONTACT (landSeizure=true)                -> enters AND seizes
//    (0,2): PEACE (landSeizure=false, openBorders=false)  -> blocked, stays put
//    (0,2): TRADE_AGREEMENT (openBorders=true only)       -> enters, does NOT seize
//  Then, with a Roman warrior 3 tiles away:
//    D: the Romans' AI, in its turn, sends an emissary that offers PEACE and the human is asked;
//       a click on "Peace" (through processMouse(), so the dialog's own hit-testing) agrees on it.
//    E: 'k' -> what to offer to the Romans; a click on "Declare WAR." pushes SetDiplomacyOrder FOE,
//       applied by the next update().
//    F: SetDiplomacyOrder with the same faction twice, a bad status, an unknown faction, or anything
//       but war changes nothing.
//  The Romans are an autoPlayer so only the human Vikings are asked.

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_007.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../opus5_5.h"
#include "../Faction.h"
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

static int vikings = -1, romans = -1, warrior = -1, roman = -1;
static int vikingSongs = 0, romanSongs = 0;
static void vikingSong() { vikingSongs++; }
static void romanSong() { romanSongs++; }

TestCase_007::TestCase_007()
{

}

TestCase_007::~TestCase_007()
{

}

int TestCase_007::number()
{
    return 7;
}

std::string TestCase_007::title()
{
    return std::string("Diplomacy: DefCon land entry, first contact, the dialog, 'k' and SetDiplomacyOrder");
}

static Unit* placeWarrior(int faction, int lat, int lon)
{
    Warrior *w = new Warrior();
    w->latitude = lat;
    w->longitude = lon;
    w->id = getNextUnitId();
    w->faction = faction;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    return w;
}

void TestCase_007::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    // An island around the map centre, default bioma (1 move per tile), as TC019.
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            map.cell(lat,lon) = mapcell(LAND);

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
        if (f->id != vikings) romans = f->id;
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = vikingSong;
    factions[romans]->autoPlayer = true;
    factions[romans]->song = romanSong;

    initDiplomacy(diplomacy, factions.size());

    // Roman-owned tiles east of the Viking warrior: ownership alone is what evaluateLandEntry() checks.
    map.cell(0,1).setOwnedBy(romans);
    map.cell(0,2).setOwnedBy(romans);

    warrior = placeWarrior(vikings, 0, 0)->id;
    map.cell(0,0).setOwnedBy(vikings);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click on option `index` of the open dialog, in window pixels, through processMouse().
// Same geometry as dialog.cpp: a 1200x800 HUD, box centred, PADDING 16, LINE_HEIGHT 25, 16 px tiles.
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

static void pushDiplomacy(int a, int b, int status)
{
    CommandOrder co;
    co.command = Command::SetDiplomacyOrder;
    co.parameters.factionid = a;
    co.parameters.targetfactionid = b;
    co.parameters.status = status;
    coordinator.push(co);
}

int TestCase_007::check(int tick)
{
    Unit *u = units[warrior];

    // ---- A: NO_CONTACT seizes ----
    if (tick == 50)
    {
        controller.registers.pitch = 0;
        controller.registers.roll = 1;
    }
    if (tick == 100)
    {
        REQUIRE(u->latitude == 0 && u->longitude == 1, "NO_CONTACT: the warrior must enter the Roman tile (0,1)");
        REQUIRE(map.cell(0,1).isOwnedBy(vikings), "NO_CONTACT: the entered tile must be seized");

        // ---- B: PEACE blocks ----
        diplomacy[vikings][romans].setStatus(PEACE);
        controller.registers.pitch = 0;
        controller.registers.roll = 1;
    }
    if (tick == 150)
    {
        REQUIRE(u->latitude == 0 && u->longitude == 1, "PEACE: the move onto Roman land must be blocked");
        REQUIRE(map.cell(0,2).isOwnedBy(romans), "PEACE: the blocked tile must stay Roman");

        // ---- C: TRADE_AGREEMENT opens the borders, no seizure ----
        diplomacy[vikings][romans].setStatus(TRADE_AGREEMENT);
        controller.registers.pitch = 0;
        controller.registers.roll = 1;
    }
    if (tick == 200)
    {
        REQUIRE(u->latitude == 0 && u->longitude == 2, "TRADE_AGREEMENT: the warrior must enter (0,2)");
        REQUIRE(map.cell(0,2).isOwnedBy(romans) && !map.cell(0,2).isOwnedBy(vikings), "TRADE_AGREEMENT: the tile must not be seized");

        // ---- D: first contact ----
        roman = placeWarrior(romans, 0, 5)->id;
        diplomacy[vikings][romans].setStatus(NO_CONTACT);
        REQUIRE(!controller.query.active, "no dialog before the first contact");
        endOfYear();
        processCommandOrders();
        REQUIRE(!controller.query.active && !diplomacy[vikings][romans].hasOfferFrom(romans, year), "the engine sends no emissary for an AI");
        coordinator.a_f_id = romans;
        miraPlayerTurn();
        coordinator.a_f_id = vikings;
    }
    if (tick == 210)
    {
        // The offer went through the queue, and the dialog is drawn by now (drawHUD()).
        REQUIRE(controller.query.active, "first contact must open the peace offer");
        REQUIRE(controller.query.message == "An emissary from Romans offers you Peace. What do you accept?", "the emissary tells what is offered");
        std::vector<std::string> answers = {"Peace", "Armistice", "Ceasefire", "Refuse."};
        REQUIRE(controller.query.options == answers, "the answers go from the status offered down");
        REQUIRE(romanSongs == 1 && vikingSongs == 0, "first contact plays the offering faction's song");
        clickOption(0);
        REQUIRE(!controller.query.active, "a click on an option must close the dialog");
        REQUIRE(diplomacy[vikings][romans].status == NO_CONTACT, "the answer is a CommandOrder: nothing changes before update()");
    }
    if (tick == 215)
    {
        REQUIRE(diplomacy[vikings][romans].status == PEACE && !diplomacy[romans][vikings].landSeizure, "\"Peace\" must make PEACE, for both sides");
        REQUIRE(messages.size() >= 2 && messages[0].msg == "Vikings have declared peace with Romans.", "the peace message must be posted");

        // ---- E: 'k' ----
        REQUIRE(coordinator.a_f_id == vikings && units.find(coordinator.a_u_id) != units.end(), "it must be the Vikings' turn with an active unit");
        coordinator.a_u_id = warrior;
        handleKeypress('k', 0, 0);
        REQUIRE(controller.query.active && controller.query.message == "What shall we offer to Romans?", "'k' must negotiate with the nearby Romans");
        REQUIRE(controller.query.options.size() == 9 && controller.query.options[0] == "Vassalage" && controller.query.options[4] == "Peace (current)" && controller.query.options[7] == "Declare WAR.", "every status can be offered, and war declared");
        REQUIRE(romanSongs == 2, "'k' plays the other faction's song");
    }
    if (tick == 220)
    {
        clickOption(7);
        REQUIRE(!controller.query.active, "a click on \"Declare WAR.\" must close the dialog");
        REQUIRE(diplomacy[vikings][romans].status == PEACE, "the answer is a CommandOrder: nothing changes before update()");
    }
    if (tick == 230)
    {
        REQUIRE(diplomacy[vikings][romans].status == FOE, "\"Declare WAR.\" must lead to war (SetDiplomacyOrder FOE)");
        REQUIRE(diplomacy[romans][vikings].landSeizure && diplomacy[romans][vikings].openBorders, "FOE flags come from the DefCon table");
        REQUIRE(messages[0].msg == "Vikings are at WAR with Romans.", "the war message must be posted");

        // ---- F: invalid orders ----
        pushDiplomacy(vikings, vikings, PEACE);
        pushDiplomacy(vikings, romans, 99);
        pushDiplomacy(vikings, romans, PEACE);
        pushDiplomacy(vikings, 17, PEACE);
    }
    if (tick == 240)
    {
        REQUIRE(diplomacy[vikings][romans].status == FOE, "invalid SetDiplomacyOrders must change nothing");
        REQUIRE(diplomacy[vikings][vikings].status == NO_CONTACT, "a faction has no relation with itself");

        printf("TC007: seize / block / open borders, first contact + click, 'k' + click, invalid orders rejected.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_007();
}
