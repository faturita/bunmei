//  testcase_024.cpp
//  bunmei
//
//  The treaty handshake (README.md "Diplomacy and Wars"), with OfferTreatyOrder sent as text:
//    A: an offer alone changes nothing; 8 against 7 agrees on 7, whoever offers first.
//       A lower offer than the current relation lowers it.
//    B: refusing changes nothing, except with NO_CONTACT: the first refusal makes them foes.
//       An offer can be withdrawn.
//    C: an offer can be answered until the end of the next year, not later.
//    D: war is declared alone and cancels a pending offer; bad orders change nothing.
//    E: an AI answers when its turn starts: up to PEACE, and it never goes below what they have.
//    F: a human is asked, with every status up to the offered one; an offer that arrives while
//       another dialog is open waits, and 'k' answers it.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_024.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../opus5_5.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern int year;

static int vikings = -1, romans = -1, warrior = -1;

TestCase_024::TestCase_024()
{

}

TestCase_024::~TestCase_024()
{

}

int TestCase_024::number()
{
    return 24;
}

std::string TestCase_024::title()
{
    return std::string("Treaty handshake: both sides offer and the lower status is agreed; refuse, expire, war, AI and human answers");
}

static int placeWarrior(int faction, int lat, int lon)
{
    Warrior *u = new Warrior();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    return u->id;
}

void TestCase_024::init()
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
        f->autoPlayer = true;           // Nobody is asked until F.
        f->song = nullptr;
    }
    factions[vikings]->autoPlayer = false;
    initDiplomacy(diplomacy, factions.size());

    warrior = placeWarrior(vikings, 0, 0);
    placeWarrior(romans, 0, 4);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = warrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void diplomacyOrder(Command command, int from, int to, int status)
{
    CommandOrder co, received;
    co.command = command;
    co.parameters.factionid = from;
    co.parameters.targetfactionid = to;
    co.parameters.status = status;
    if (CommandOrder::deserialize(co.serialize(), received))
        coordinator.push(received);
    processCommandOrders();
}

static void offer(int from, int to, int status)
{
    diplomacyOrder(Command::OfferTreatyOrder, from, to, status);
}

int TestCase_024::check(int tick)
{
    if (tick == 50)
    {
        // Everything runs inside this tick: the AI's turns only start where the test says.
        factions[vikings]->autoPlayer = true;
        Diplomacy &relation = diplomacy[vikings][romans];

        // ---- A ----
        offer(vikings, romans, VASSALAGE);
        REQUIRE(relation.status == NO_CONTACT && relation.hasOfferFrom(vikings, year), "an offer waits, and changes nothing");
        offer(romans, vikings, COALITION);
        REQUIRE(relation.status == COALITION && relation.openBorders && !relation.landSeizure, "8 against 7 agrees on 7 (Coalition), with its flags");
        REQUIRE(!relation.hasOfferFrom(vikings, year) && !relation.hasOfferFrom(romans, year), "the agreement uses up the offer");
        relation.setStatus(PEACE);
        offer(vikings, romans, COALITION);
        offer(romans, vikings, VASSALAGE);
        REQUIRE(relation.status == COALITION, "7 against 8 agrees on 7 too");

        // ---- B ----
        offer(vikings, romans, PEACE);
        offer(romans, vikings, VASSALAGE);
        REQUIRE(relation.status == PEACE, "a lower offer lowers the relation, once the other side answers");
        relation.setStatus(COALITION);
        offer(vikings, romans, VASSALAGE);
        offer(romans, vikings, NO_CONTACT);
        REQUIRE(relation.status == COALITION && !relation.hasOfferFrom(vikings, year), "a refused offer changes nothing");
        relation.setStatus(NO_CONTACT);
        offer(vikings, romans, PEACE);
        offer(romans, vikings, NO_CONTACT);
        REQUIRE(relation.status == FOE, "refusing the first emissary makes them foes");
        offer(vikings, romans, PEACE);
        offer(vikings, romans, NO_CONTACT);
        offer(romans, vikings, PEACE);
        REQUIRE(relation.status == FOE && relation.hasOfferFrom(romans, year), "a withdrawn offer cannot be accepted: this one is new");

        // ---- C ----
        year += 1;
        offer(vikings, romans, PEACE);
        REQUIRE(relation.status == PEACE, "an offer can be accepted the next year");
        offer(vikings, romans, COALITION);
        year += 2;
        offer(romans, vikings, COALITION);
        REQUIRE(relation.status == PEACE && relation.hasOfferFrom(romans, year), "two years later it has expired: the answer is a new offer");

        // ---- D ----
        diplomacyOrder(Command::SetDiplomacyOrder, vikings, romans, COALITION);
        REQUIRE(relation.status == PEACE, "only war can be imposed");
        diplomacyOrder(Command::SetDiplomacyOrder, vikings, romans, FOE);
        REQUIRE(relation.status == FOE && !relation.hasOfferFrom(romans, year), "war is declared alone, and cancels the offer");
        offer(vikings, romans, FOE);
        offer(vikings, romans, 9);
        offer(vikings, romans, -1);
        offer(vikings, vikings, PEACE);
        offer(vikings, 17, PEACE);
        REQUIRE(relation.status == FOE && !relation.hasOfferFrom(vikings, year), "bad offers are refused");

        // ---- E ----
        offer(vikings, romans, VASSALAGE);
        coordinator.a_f_id = romans;
        miraPlayerTurn();
        processCommandOrders();
        REQUIRE(relation.status == PEACE, "an AI accepts up to PEACE");
        relation.setStatus(COALITION);
        offer(vikings, romans, VASSALAGE);
        miraPlayerTurn();
        processCommandOrders();
        REQUIRE(relation.status == COALITION, "an AI never answers below the current status");
        offer(vikings, romans, ARMISTICE);
        miraPlayerTurn();
        processCommandOrders();
        REQUIRE(relation.status == ARMISTICE, "an AI lets the other side lower the relation");
        coordinator.a_f_id = vikings;

        // ---- F ----
        factions[vikings]->autoPlayer = false;
        relation.setStatus(PEACE);
        REQUIRE(!controller.query.active, "nobody was asked while both were AIs");
        offer(romans, vikings, TRADE_AGREEMENT);
        std::vector<std::string> answers = {"Trade Agreement", "Non Aggression Agreement", "Peace", "Armistice", "Ceasefire", "Refuse."};
        REQUIRE(controller.query.active && controller.query.options == answers, "the human chooses up to the offered status");
        controller.query.active = false;
        controller.query.selected(1);
        processCommandOrders();
        REQUIRE(relation.status == NON_AGGRESSION_AGREEMENT, "the human's answer closes the handshake");

        controller.query.active = true;
        controller.query.message = "Another question";
        offer(romans, vikings, TRADE_AGREEMENT);
        REQUIRE(controller.query.message == "Another question", "an offer does not replace an open dialog");
        controller.query.active = false;
        coordinator.a_u_id = warrior;
        handleKeypress('k', 0, 0);
        REQUIRE(controller.query.active && controller.query.options == answers, "'k' answers the offer that was waiting");
        controller.query.active = false;
        controller.query.selected(0);
        processCommandOrders();
        REQUIRE(relation.status == TRADE_AGREEMENT, "and it is agreed");

        printf("TC024: agreement on the lower offer, refuse, withdraw, expire, war, bad offers, AI and human answers.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_024();
}
