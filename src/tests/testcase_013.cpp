//  testcase_013.cpp
//  bunmei2
//
//  Cities, bunmei's game mechanism, through the keys and endOfYear().  Every land tile yields
//  2 FOOD, 2 SHIELDS and 2 TRADE.  The Vikings' Warrior keeps its moves, so the game loop never
//  ends the year by itself: the test calls endOfYear() when it wants a year to pass.
//    A: 'b' on a Settler founds the capital: first name of the civilization, Palace, Warrior
//       queued, the Settler gone, "City X (Capital) has been founded.", the research selector.
//    B: 'J' off the city is refused; on the city the Settler's headcount joins it.
//    C: one year adds the worked tiles' production; the queued Warrior is built at 40 shields
//       (a new unit on the city, its people out of the city); food grows the population and
//       each new person works one more tile.  Every factory builds with exactly its declared
//       amounts (getRequiredAmount) and not with one shield less.
//    D: /fundamental 0.25,0.25,0.25,0.25 sets the rates; then TRADE becomes SCIENCE (a
//       discovery) and CULTURE (land taken around the city).
//    E: a pop 1 city with no food is abandoned.
//    F: the Romans' last unit disbanded: the faction is lost and removed.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_013.h"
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
#include "../City.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern std::vector<Message> messages;
extern int year;
extern std::unordered_map<int, int> commodityxresource;

static int vikings = -1, romans = -1;
static int settler = -1, settler2 = -1, warrior = -1, romanWarrior = -1;
static int cityid = -1;
static std::string firstName;
static int ownedAfterFounding = 0;
static int mark = 0;                    // The headcount expected after the join.

TestCase_013::TestCase_013()
{

}

TestCase_013::~TestCase_013()
{

}

int TestCase_013::number()
{
    return 13;
}

std::string TestCase_013::title()
{
    return std::string("Cities: found, join, produce, build, grow, trade rates, research, culture, abandonment, faction loss");
}

template <class T> static int placeUnit(int faction, int lat, int lon)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    map.cell(lat,lon).setOwnedBy(faction);
    return u->id;
}

void TestCase_013::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initNaming(citynames);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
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
    initTechnologies(techtree, factions.size(), dee);
    firstName = citynames[factions[vikings]->definition].front();

    settler  = placeUnit<Settler>(vikings, 0, 0);
    warrior  = placeUnit<Warrior>(vikings, 0, 0);
    settler2 = placeUnit<Settler>(vikings, 0, 4);
    romanWarrior = placeUnit<Warrior>(romans, 7, 7);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = settler;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

static int ownedBy(int f)
{
    int n = 0;
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
            if (map.cell(lat,lon).isOwnedBy(f)) n++;
    return n;
}

static const char *SELECTOR = "Our scholars await your direction. Which of the areas we know should we invest in?";

int TestCase_013::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        handleKeypress('b', 0, 0);
    }
    if (tick == 60)
    {
        REQUIRE(cities.size() == 1, "'b' must found a city");
        City *c = cities.begin()->second;
        cityid = c->id;
        REQUIRE(c->latitude == 0 && c->longitude == 0 && c->faction == vikings, "the city stands where the Settler was, for its faction");
        REQUIRE(firstName == c->name, "the first city takes the civilization's first name");
        REQUIRE(c->isCapitalCity() && c->buildings.size() == 1 && std::string(c->buildings[0]->name) == "Palace", "the first city is the capital, with a Palace");
        REQUIRE(c->productionQueue.size() == 1 && std::string(c->productionQueue.front()->name) == "Warrior", "a new city builds a Warrior first");
        REQUIRE(units.find(settler) == units.end(), "the Settler is gone");
        REQUIRE(posted("City " + firstName + " (Capital) has been founded."), "the founding message must be bunmei's");
        REQUIRE(controller.query.active && controller.query.message == SELECTOR, "the first city asks what to research");
        REQUIRE(c->workingOn(0,0) && c->numberOfWorkingTiles() == 2, "a pop 1 city works its centre and one tile");
        controller.query.active = false;
        ownedAfterFounding = ownedBy(vikings);

        // ---- B ----
        coordinator.a_u_id = settler2;
        handleKeypress('J', 0, 0);
    }
    if (tick == 70)
    {
        REQUIRE(posted("Settler can only join a city of its own.") && units.find(settler2) != units.end(), "'J' off a city must be refused");
        Unit *s2 = units[settler2];
        s2->latitude = 0;
        s2->longitude = 0;
        coordinator.a_u_id = settler2;
        handleKeypress('J', 0, 0);
        mark = cities[cityid]->getHeadCount() + s2->getHeadCount();
    }
    if (tick == 80)
    {
        City *c = cities[cityid];
        REQUIRE(units.find(settler2) == units.end() && c->getHeadCount() == mark, "'J' on the city adds the Settler's headcount and disbands it");
        REQUIRE(c->numberOfWorkingTiles() == c->getCityPop() + 1, "every person works a tile (pop+1 with the centre)");

        // ---- C ----
        int food = c->resources[FOOD], shields = c->resources[SHIELDS];
        int foodRate = c->getProductionRate(FOOD) - c->getConsumptionRate(FOOD);
        int shieldRate = c->getProductionRate(SHIELDS);
        endOfYear();
        REQUIRE(c->resources[SHIELDS] == shields + shieldRate && c->resources[FOOD] == food + foodRate, "a year adds the worked tiles' production minus the upkeep");

        size_t before = units.size();
        int pop = c->getCityPop();
        for (int y = 0; y < 40 && units.size() == before; y++)
            endOfYear();
        REQUIRE(units.size() == before + 1, "the queued Warrior must be built");
        Unit *built = nullptr;
        for (auto& [k,u] : units)
            if (k != warrior && k != romanWarrior) built = u;
        REQUIRE(built && built->latitude == 0 && built->longitude == 0 && built->faction == vikings && std::string(built->name) == "Warrior", "the new Warrior stands on the city, for its faction");
        REQUIRE(c->productionQueue.empty(), "the queue moves on (empty: nothing else was queued)");

        // Every factory's declared amounts (getRequiredAmount, shown by the city screen) are what
        // its fullfillment() asks for: with exactly those it builds and consumes them, with one
        // shield less it does not.  An OR recipe gets all its alternatives and picks one.
        for (BuildableFactory *bf : allBuildableFactories())
        {
            std::unordered_map<int, Resource*> exact, shortOne;
            for (int id : bf->getRequiredResources())
            {
                REQUIRE(bf->getRequiredAmount(id) > 0, "every resource a buildable lists has a required amount");
                exact[id]    = new Resource{id, bf->getRequiredAmount(id)};
                shortOne[id] = new Resource{id, bf->getRequiredAmount(id) - (id == SHIELDS ? 1 : 0)};
            }
            std::vector<Resource*> consumed = bf->fullfillment(exact);
            std::vector<Resource*> refused  = bf->fullfillment(shortOne);
            bool sameAmounts = true;
            for (Resource *r : consumed) { if (r->amount != bf->getRequiredAmount(r->id)) sameAmounts = false; delete r; }
            bool wasRefused = refused.empty();
            for (Resource *r : refused) delete r;
            for (auto& kv : exact) delete kv.second;
            for (auto& kv : shortOne) delete kv.second;
            REQUIRE(!consumed.empty() && sameAmounts, "a buildable is built with exactly its declared amounts, and consumes them");
            REQUIRE(wasRefused, "a buildable is not built with one shield less than declared");
        }

        for (int y = 0; y < 200 && c->getCityPop() <= pop; y++)      // +2 food a year at pop 3: slow.
            endOfYear();
        REQUIRE(c->getCityPop() > pop && c->numberOfWorkingTiles() == c->getCityPop() + 1, "food grows the city and the new person works a tile");

        // ---- D ----
        handleKeypress('t', 0, 0);
        for (const char *k = "/fundamental 0.25,0.25,0.25,0.25"; *k; k++)
            handleKeypress(*k, 0, 0);
        handleKeypress(13, 0, 0);
    }
    if (tick == 90)
    {
        REQUIRE(factions[vikings]->rates[0] == 0.25f && factions[vikings]->rates[1] == 0.25f && factions[vikings]->rates[2] == 0.25f && factions[vikings]->rates[3] == 0.25f, "/fundamental must set the faction's rates");
        REQUIRE(techtree.setResearchTarget(vikings, TECH_LANGUAGE), "Language can be researched");

        size_t posted0 = messages.size();
        for (int y = 0; y < 200 && !techtree.graph(vikings).isDiscovered(TECH_HUNTING); y++)
        {
            endOfYear();
            controller.query.active = false;        // Re-asked after a discovery; the target stays.
        }
        REQUIRE(techtree.graph(vikings).isDiscovered(TECH_HUNTING) && messages.size() > posted0, "the city's SCIENCE (from TRADE) must lead to a discovery");
        REQUIRE(ownedBy(vikings) > ownedAfterFounding, "the city's CULTURE (from TRADE) must take land around it");

        // ---- E ----
        City *c = cities[cityid];
        for (int lat = -3; lat <= 3; lat++)
            for (int lon = -3; lon <= 3; lon++)
                map.cell(lat,lon).setResourceProductionRate(FOOD, 0);
        c->setCityPop(1);
        c->deAssignWorkingTile();
        c->resources[FOOD] = 0;
        std::string name = c->name;
        endOfYear();
        REQUIRE(cities.empty() && posted(name + " has been abandoned."), "a pop 1 city without food is abandoned");
        REQUIRE(!map.cell(0,0).belongsToCity(vikings, cityid), "the abandoned city's tile is released");

        // ---- F ----
        CommandOrder co;
        co.command = Command::DisbandUnitOrder;
        co.parameters.spawnid = romanWarrior;
        co.parameters.factionid = romans;
        coordinator.push(co);
    }
    if (tick == 100)
    {
        REQUIRE(units.find(romanWarrior) == units.end(), "the Roman Warrior is disbanded");
        REQUIRE(!factions.has(romans) && posted("Romans civilization has been lost, but his leader may return."), "a faction with no city and no unit is lost");
        REQUIRE(factions.has(vikings), "the other faction stays");

        printf("TC013: found, join, produce, build, grow, rates, research, culture, abandonment, faction loss.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_013();
}
