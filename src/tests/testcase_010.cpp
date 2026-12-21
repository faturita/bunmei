//  testcase_010.cpp
//  bunmei2
//
//  The Dependency Evaluation Engine (dee.h/.cpp, verbatim from bunmei).
//    A: the API itself: world/faction/city contexts never collide (faction 0 != city 0),
//       regDep/verifyDep/verifyDepAll/verifyDepAny/unregDep.
//    B: the /enable teletype command, typed through handleKeypress() as a player: world and
//       faction scope register (RegisterDependencyOrder, applied by update()); a bad code, an
//       unknown scope and a city name that does not exist push nothing.
//    C: RegisterDependencyOrder pushed directly with code 0, an unknown faction, an unknown
//       scope or a city: nothing is registered.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_010.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../dee.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;

static int vikings = -1;
static size_t registered = 0;

TestCase_010::TestCase_010()
{

}

TestCase_010::~TestCase_010()
{

}

int TestCase_010::number()
{
    return 10;
}

std::string TestCase_010::title()
{
    return std::string("Dependency Evaluation Engine: contexts, register/verify/unregister, /enable, RegisterDependencyOrder checks");
}

void TestCase_010::init()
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

    // A unit with its moves left: the turn never ends by itself (no endOfYear(), no research selector).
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

static void typeLine(const char *text)
{
    handleKeypress('t', 0, 0);
    for (int i = 0; text[i]; i++)
        handleKeypress((unsigned char)text[i], 0, 0);
    handleKeypress(13, 0, 0);
}

static bool posted(const char *msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

// Every code registered, at any context.
static size_t registrations()
{
    size_t n = 0;
    for (auto &[ctx, codes] : dee.getRegistry())
        n += codes.size();
    return n;
}

static void pushRegister(int scope, int faction, int city, int code)
{
    CommandOrder co;
    co.command = Command::RegisterDependencyOrder;
    co.parameters.scope = scope;
    co.parameters.factionid = faction;
    co.parameters.cityid = city;
    co.parameters.codeid = code;
    coordinator.push(co);
}

int TestCase_010::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        REQUIRE(worldContext() != factionContext(0) && factionContext(0) != cityContext(0) && worldContext() != cityContext(0), "world, faction 0 and city 0 must be different contexts");
        REQUIRE(factionContext(1) != cityContext(1) && factionContext(1) != factionContext(2), "contexts are per instance and per type");

        dee.regDep(factionContext(vikings), TECH_MINING);
        REQUIRE(dee.verifyDep(factionContext(vikings), TECH_MINING), "a registered code must verify");
        REQUIRE(!dee.verifyDep(cityContext(vikings), TECH_MINING) && !dee.verifyDep(worldContext(), TECH_MINING), "a code registered for a faction must not leak to the same-numbered city or the world");
        dee.regDep(factionContext(vikings), std::vector<int>{TECH_ALPHABET, TECH_WRITING});
        REQUIRE(dee.verifyDepAll(factionContext(vikings), {TECH_MINING, TECH_ALPHABET, TECH_WRITING}), "verifyDepAll with every code registered");
        REQUIRE(!dee.verifyDepAll(factionContext(vikings), {TECH_MINING, TECH_POTTERY}), "verifyDepAll fails with one code missing");
        REQUIRE(dee.verifyDepAny(factionContext(vikings), {TECH_POTTERY, TECH_WRITING}) && !dee.verifyDepAny(factionContext(vikings), {TECH_POTTERY}), "verifyDepAny needs one of them");
        REQUIRE(dee.verifyDepAll(factionContext(vikings), {}), "nothing required: all verified");
        dee.unregDep(factionContext(vikings), TECH_MINING);
        dee.unregDep(cityContext(5), TECH_MINING);      // An unknown context: a no-op.
        REQUIRE(!dee.verifyDep(factionContext(vikings), TECH_MINING) && dee.verifyDep(factionContext(vikings), TECH_ALPHABET), "unregDep removes only that code");

        // ---- B ----
        registered = registrations();
        typeLine("/enable world 0x30");
        typeLine("/enable faction 0x31");
        typeLine("/enable world zz");
        typeLine("/enable moon 0x05");
        typeLine("/enable city Kattegate 0x01");
        REQUIRE(!dee.verifyDep(worldContext(), 0x30), "the command only pushes: nothing registered before update()");
    }
    if (tick == 60)
    {
        REQUIRE(dee.verifyDep(worldContext(), 0x30) && posted("Enabled code 0x30 for the WORLD."), "/enable world must register at world scope");
        REQUIRE(dee.verifyDep(factionContext(vikings), 0x31) && !dee.verifyDep(worldContext(), 0x31) && posted("Enabled code 0x31 for faction Vikings."), "/enable faction must register for the calling faction only");
        REQUIRE(posted("Usage: /enable world|faction|city [<cityname>] <hexcode>"), "a bad code or scope must answer with the usage");
        REQUIRE(posted("City 'Kattegate' not found."), "the city scope finds no city of that name");
        REQUIRE(registrations() == registered + 2, "only the two good commands may register anything");

        // ---- C ----
        registered = registrations();
        pushRegister(DEP_SCOPE_WORLD, vikings, 0, 0);
        pushRegister(DEP_SCOPE_FACTION, 17, 0, 0x40);
        pushRegister(9, vikings, 0, 0x41);
        pushRegister(DEP_SCOPE_CITY, vikings, 0, 0x42);
    }
    if (tick == 70)
    {
        REQUIRE(registrations() == registered, "invalid RegisterDependencyOrders must register nothing");
        REQUIRE(!dee.verifyDep(factionContext(17), 0x40) && !dee.verifyDep(cityContext(0), 0x42), "nothing for an unknown faction or a city");

        printf("TC010: contexts, register/verify/unregister, /enable world+faction, refusals.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_010();
}
