//  testcase_005.cpp
//  bunmei2
//
//  User controls and the turn, through the game's own path: check() presses keys with
//  handleKeypress() and clicks with processMouse() (exactly what the GLFW callbacks call), and
//  the game's update() (bunmei2.cpp) turns them into CommandOrders and runs the turn.
//  The human plays the first faction; the other two are autoPlayers, which (no AI yet) end
//  their turn at once.  It is a sequence of phases, one key per tick at most.

#include <stdio.h>
#include <math.h>
#include <vector>
#include <unordered_map>

#include "testcase_005.h"
#include "../glheaders.h"
#include "../mapgen.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../mapcamera.h"
#include "../units/Unit.h"

extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern int year;

static int human = -1;
static int phase = 0;
static int waitStart = 0;

// The move keys of usercontrols.cpp and what they add to (lat, lon).
struct MoveKey { char key; int dlat, dlon; };
static const MoveKey MOVEKEYS[] = { {'w',-1,0}, {'s',1,0}, {'a',0,-1}, {'d',0,1}, {'q',-1,-1}, {'e',-1,1}, {'z',1,-1}, {'c',1,1} };

// A key that moves u onto a LAND neighbour costing at most maxcost (0 = none found).
static char findMoveKey(Unit *u, float maxcost, coordinate &target)
{
    for (const MoveKey &k : MOVEKEYS)
    {
        coordinate t = map.worldStep(u->latitude, u->longitude, k.dlat, k.dlon);
        if (map.cell(t.lat, t.lon).code != LAND) continue;
        if (travelCost(u->latitude, u->longitude, t.lat, t.lon) > maxcost) continue;
        target = t;
        return k.key;
    }
    return 0;
}

static Unit *humanUnitWithMoves(int except)
{
    for (auto& [k,u] : units)
        if (u->faction == human && u->id != except && u->availablemoves > 0 && !u->isFortified() && !u->isSentry())
            return u;
    return nullptr;
}

TestCase_005::TestCase_005()
{

}

TestCase_005::~TestCase_005()
{

}

int TestCase_005::number()
{
    return 5;
}

std::string TestCase_005::title()
{
    return std::string("User controls and the turn: move, Tab, fortify, click, end of turn, space, pending moves");
}

void TestCase_005::init()
{
    generateMap(1);

    for (int d = 0; d < 3; d++)
        factions.push_back(createFaction(d));
    initDiplomacy(diplomacy, factions.size());     // As initWorldModelling(): every pair at NO_CONTACT.

    human = factions.first();
    for (auto& f : factions)
        f->autoPlayer = (f->id != human);

    // Same loop as gamekernel.cpp:initUnits().  @NOTE: The test needs the human to start next to
    //   a LAND tile costing at most 1 move (a random start may be a lone or rough tile), so it
    //   draws start tiles again until it does.
    std::vector<coordinate> starts;
    for (int tries = 0; tries < 1000; tries++)
    {
        starts = pickFactionStartTiles((int)factions.size());
        bool ok = false;
        for (const MoveKey &k : MOVEKEYS)
        {
            coordinate t = map.worldStep(starts[0].lat, starts[0].lon, k.dlat, k.dlon);
            if (map.cell(t.lat, t.lon).code == LAND && travelCost(starts[0].lat, starts[0].lon, t.lat, t.lon) <= 1.0f) ok = true;
        }
        if (ok) break;
    }
    int fi = 0;
    for (auto& f: factions)
        placeFactionUnits(f, starts[fi++]);

    coordinator.a_f_id = human;
    coordinator.v_f_id = human;
    coordinator.a_u_id = nextMovableUnitId(human);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// State carried between phases.
static int U = 0, V = 0, S = 0;
static coordinate from(0,0), to(0,0);
static float movesBefore = 0, cost = 0;
static int ownersBefore = 0;
static int pendingYears = 0;

int TestCase_005::check(int tick)
{
    if (tick < 10) return 0;
    if (tick > 5000) { REQUIRE(false, "timeout: the turn sequence never finished"); }

    switch (phase)
    {
    case 0:     // A key moves the active unit one tile.
    {
        REQUIRE(year == -4000 && coordinator.a_f_id == human, "the human faction must play first, year -4000");
        REQUIRE(units.count(coordinator.a_u_id) && units[coordinator.a_u_id]->faction == human, "the active unit must be the human's");
        Unit *u = units[coordinator.a_u_id];
        char key = findMoveKey(u, u->availablemoves, to);
        REQUIRE(key != 0, "no affordable LAND neighbour for the active unit (map too small?)");
        U = u->id; from = u->getCoordinate(); movesBefore = u->availablemoves;
        cost = travelCost(from.lat, from.lon, to.lat, to.lon);
        ownersBefore = map.cell(from.lat, from.lon).owners;
        handleKeypress(key, 0, 0);
        phase = 1;
        return 0;
    }
    case 1:     // The move happened: position, moves, ownership, fog.  Then Tab.
    {
        Unit *u = units[U];
        REQUIRE(u->getCoordinate() == to, "the key must move the active unit to the neighbour tile");
        REQUIRE(fabsf(u->availablemoves - (movesBefore - cost)) < 1e-4, "the move must cost travelCost() moves");
        REQUIRE(map.cell(from.lat, from.lon).owners == ownersBefore-1, "the unit must release its share of the old tile");
        REQUIRE(map.cell(to.lat, to.lon).isOwnedBy(human), "the unit must own the tile it moved onto");
        for (int dlat=-1; dlat<=1; dlat++)
            for (int dlon=-1; dlon<=1; dlon++)
                REQUIRE(map.cell(map.worldStep(to.lat, to.lon, dlat, dlon)).isVisible(human), "the moved unit must reveal around it");
        REQUIRE(year == -4000, "the turn must not end while units have moves");

        // Tab: the next movable unit, at once (no command).
        int before = coordinator.a_u_id;
        handleKeypress(9, 0, 0);
        Unit *a = units.count(coordinator.a_u_id) ? units[coordinator.a_u_id] : nullptr;
        REQUIRE(a && a->faction == human && a->availablemoves > 0, "Tab must activate a human unit with moves");
        (void)before;

        // 'F': fortify the active unit (a command, executed by the next update()).
        V = coordinator.a_u_id;
        handleKeypress('F', 0, 0);
        phase = 2;
        return 0;
    }
    case 2:     // Fortified.  Then a click selects another unit.
    {
        REQUIRE(units[V]->isFortified() && units[V]->availablemoves == 0, "'F' must fortify the unit and spend its moves");
        REQUIRE(coordinator.a_u_id != V, "the fortified unit must not stay active");

        Unit *w = humanUnitWithMoves(coordinator.a_u_id);
        if (!w) w = humanUnitWithMoves(-1);
        REQUIRE(w != nullptr, "a human unit with moves must remain");
        S = w->id;

        // Click the centre of the window with the camera on that unit's tile.
        MapScreenCoordinate sc = map.worldToMap(w->getCoordinate());
        centermapinmap(sc.lat, sc.lon);
        coordinate cc = getCurrentCenter();
        REQUIRE(cc == w->getCoordinate(), "getCurrentCenter must be the REAL tile at the centre");
        int ww, wh;
        glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
        processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, ww/2, wh/2);
        phase = 3;
        return 0;
    }
    case 3:     // The click activated it.  Now spend every move: the turn must end by itself.
    {
        REQUIRE(coordinator.a_u_id == S, "a click on an own unit with moves must activate it");
        phase = 4;
        waitStart = tick;
        return 0;
    }
    case 4:
    {
        if (year == -4000)
        {
            if (coordinator.a_f_id != human) return 0;      // AI turns pass by themselves.
            REQUIRE(units.count(coordinator.a_u_id), "while the human has moves there must be an active unit");
            Unit *u = units[coordinator.a_u_id];

            // The last unit with moves is sentried instead of moved: then nothing but
            // autoEndOfTurn (noMoreMovementsLeft) can end the turn -- a move would end it
            // through switchUnitIfNoMovesLeft() as well.
            if (humanUnitWithMoves(u->id) == nullptr)
            {
                handleKeypress('S', 0, 0);
                return 0;
            }
            char key = findMoveKey(u, 1000, to);
            REQUIRE(key != 0, "no LAND neighbour to keep moving");
            handleKeypress(key, 0, 0);
            return 0;
        }

        // endOfYear ran: moves refreshed, the fortified unit stays fortified, human plays again.
        REQUIRE(year == -3999, "the year must end once every faction has ended its turn");
        REQUIRE(coordinator.a_f_id == human, "the turn must restart with the first faction");
        for (auto& [k,u] : units)
            if (u->faction == human)
                REQUIRE(u->availablemoves == u->getUnitMoves() || u->availablemoves < u->getUnitMoves(), "moves refreshed");
        REQUIRE(units[V]->isFortified() && units[V]->availablemoves == units[V]->getUnitMoves(), "endOfYear refreshes a fortified unit's moves too");
        REQUIRE(units.count(coordinator.a_u_id) && units[coordinator.a_u_id]->faction == human, "setUpFaction must pick a human unit");

        // ---- Pending move: a Settler with half a move steps onto a tile that costs more ----
        Unit *s = nullptr;
        for (auto& [k,u] : units)
            if (u->faction == human && u->getUnitMoves() == 1 && !u->isFortified() && !u->hasPendingMove()) { s = u; break; }
        REQUIRE(s != nullptr, "a human Settler must exist");
        activateUnit(s);
        s->availablemoves = 0.5;
        char key = findMoveKey(s, 1000, to);
        REQUIRE(key != 0, "no LAND neighbour for the pending move");
        cost = travelCost(s->latitude, s->longitude, to.lat, to.lon);
        S = s->id; from = s->getCoordinate();
        // Years until the debt 0.5-cost is paid back at 1 move per year.
        pendingYears = (int)ceilf(cost - 0.5f - 1e-4f);
        if (pendingYears < 1) pendingYears = 1;
        handleKeypress(key, 0, 0);
        phase = 5;
        return 0;
    }
    case 5:     // Pending: the unit stays, in debt.  Then space ends the human turn at once.
    {
        Unit *s = units[S];
        REQUIRE(s->hasPendingMove() && s->getCoordinate() == from, "a move costing more than the moves left must stay pending");
        REQUIRE(fabsf(s->availablemoves - (0.5f - cost)) < 1e-4, "a pending move puts the unit in movement debt");
        // Wake the fortified unit (what clicking it does): it has its refreshed moves, so the
        // turn would NOT end by itself -- only the space bar ends it.
        activateUnit(units[V]);
        REQUIRE(!units[V]->isFortified() && units[V]->availablemoves > 0, "activateUnit must unfortify a unit, which keeps its moves");
        REQUIRE(!noMoreMovementsLeft(human), "for the space test a human unit must still have moves");
        handleKeypress(' ', 0, 0);
        phase = 6;
        return 0;
    }
    case 6:
    {
        if (year < -3999 + pendingYears)
        {
            // Space on every human turn until the debt is paid.
            if (coordinator.a_f_id == human && year > -3999) handleKeypress(' ', 0, 0);
            return 0;
        }
        REQUIRE(year == -3999 + pendingYears, "space must end the human turn and the year must advance");
        Unit *s = units[S];
        REQUIRE(!s->hasPendingMove() && s->getCoordinate() == to, "the pending move must complete at the end of year when the debt is paid");
        REQUIRE(map.cell(to.lat, to.lon).isOwnedBy(human) && map.cell(to.lat, to.lon).isVisible(human), "the completed move owns and reveals its tile");

        printf("TC005: move, Tab, fortify, click, auto end of turn, space, pending move (cost %.1f, %d year(s)); year %d.\n", cost, pendingYears, year);
        haspassed = true;
        isdone = true;
        return 1;
    }
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_005();
}
