//  testcase_049.cpp
//  bunmei
//
//  The production queue of a city, through real clicks on its screen:
//    A: "Change" and a pick replace the queue; CTRL + "Change" and a pick add to its end (FIFO).
//       What is being built stays, and the message tells the new one waits.
//    B: when the Settler is completed the Warrior follows, with its message; then nothing is left.
//    C: CTRL + "Change" with nothing being built starts it at once.
//    D: "Change" alone still replaces everything, after a CTRL one too.
//    E: what cannot be built when its turn comes (a second Granary, no technology) is skipped, up
//       to Nothing. A building that needs the one just completed is not. Bad orders change nothing.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>

#include "testcase_049.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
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
#include "../cityscreenui.h"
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
extern std::unordered_map<int, int> commodityxresource;
extern std::vector<Message> messages;

static int vikings = -1, settler = -1, cityid = -1;

TestCase_049::TestCase_049()
{

}

TestCase_049::~TestCase_049()
{

}

int TestCase_049::number()
{
    return 49;
}

std::string TestCase_049::title()
{
    return std::string("City production queue: CTRL + Change adds, FIFO, skips what cannot be built");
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

void TestCase_049::init()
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
    vikings = factions.first();
    factions[vikings]->autoPlayer = false;
    factions[vikings]->song = nullptr;
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    settler = placeUnit<Settler>(vikings, 0, 0);
    placeUnit<Warrior>(vikings, 0, 0);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = settler;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click dx,dy world pixels from the city, which is at the centre of the window at mapzoom 2.
static void clickAt(float dx, float dy, int mods = 0)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, mods, (int)(ww/2 + dx*2*ww/1200.0f), (int)(wh/2 + dy*2*wh/800.0f));
}

// The centre of the city screen's tile lat,lon (offsets from the city, as clickOnCityScreen()).
static void clickTile(int lat, int lon, int mods = 0)
{
    clickAt(lon*16, lat*16, mods);
}

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

// The names in the production queue, front first.
static std::string queued()
{
    std::string names;
    for (auto q = cities[cityid]->productionQueue; !q.empty(); q.pop())
        names += std::string(names.empty() ? "" : ",") + q.front()->name;
    return names;
}

// A click on the row of the open Change list that has this buildable (no scrolling: rows 0..8).
static bool pick(int id)
{
    auto &list = cities[cityid]->buildable;
    for (int i = 0; i < (int)list.size() && i < 9; i++)
        if (list[i]->getId() == id) { clickAt(6*16, 80 + 8*i); return true; }
    return false;
}

static void add(int id, int city)
{
    CommandOrder co;
    co.command = Command::AddProductionOrder;
    co.parameters.cityid = city;
    co.parameters.selectedbuildableid = id;
    coordinator.push(co);
}

// A year with enough in the storage to complete whatever is being built.
static void richYear()
{
    City *c = cities[cityid];
    c->resources[SHIELDS] = 2000;
    c->resources[FOOD] = 25 + c->getConsumptionRate(FOOD);        // Settler, and what the people eat.
    c->resources[COINS] = 1000;
    endOfYear();
    controller.query.active = false;                // The research selector would take the clicks.
}

static bool has(const char *building)
{
    for (auto *b : cities[cityid]->buildings) if (strcmp(b->name, building) == 0) return true;
    return false;
}

int TestCase_049::check(int tick)
{
    controller.query.active = false;                // The research selector would take the clicks.
    if (tick == 50)
        handleKeypress('b', 0, 0);
    if (tick == 60)
    {
        REQUIRE(cities.size() == 1, "'b' must found the city");
        cityid = cities.begin()->second->id;
        cities[cityid]->setCityPop(5);
        resetzoom();
        centermapinmap(0, 0);
        clickTile(0, 0);
        clickTile(4, 5);                            // "Change"
    }

    // ---- A ----
    if (tick == 70)
        REQUIRE(controller.view == 2 && pick(BUILDABLE_SETTLER), "setup: a Settler can be picked");
    if (tick == 80)
    {
        REQUIRE(queued() == "Settler", "Change replaces the first Warrior with the Settler");
        messages.clear();
        clickTile(4, 5, GLFW_MOD_CONTROL);          // CTRL + "Change"
    }
    if (tick == 90)
        REQUIRE(pick(BUILDABLE_WARRIOR), "CTRL + Change opens the list");
    if (tick == 100)
    {
        REQUIRE(queued() == "Settler,Warrior", "CTRL + Change adds the Warrior after the Settler");
        std::string name = cities[cityid]->name;
        REQUIRE(posted(name + " will build Warrior later.") && !posted(name + " is now building Warrior."), "the message tells that it waits");
        clickTile(4, 5, GLFW_MOD_CONTROL);
    }
    if (tick == 110)
        REQUIRE(pick(BUILDABLE_WORKER), "setup: a Worker can be picked");
    if (tick == 120)
    {
        REQUIRE(queued() == "Settler,Warrior,Worker", "the order is FIFO");

        // ---- B ----
        std::string name = cities[cityid]->name;
        messages.clear();
        size_t before = units.size();
        richYear();
        REQUIRE(units.size() == before + 1 && queued() == "Warrior,Worker", "the Settler is completed and the Warrior follows");
        REQUIRE(posted(name + " is now building Warrior."), "and the message tells it");
        richYear();
        REQUIRE(queued() == "Worker" && posted(name + " is now building Worker."), "then the Worker");
        messages.clear();
        richYear();
        REQUIRE(units.size() == before + 3 && queued() == "", "then Nothing");
        for (auto &m : messages) REQUIRE(m.msg.find("is now building") == std::string::npos, "with nothing to announce");

        // ---- C ----
        clickTile(4, 5, GLFW_MOD_CONTROL);
    }
    if (tick == 130)
        REQUIRE(pick(BUILDABLE_WARRIOR), "setup: a Warrior can be picked");
    if (tick == 140)
    {
        REQUIRE(queued() == "Warrior" && posted(std::string(cities[cityid]->name) + " is now building Warrior."), "with nothing being built it starts at once");
        add(BUILDABLE_WORKER, cityid);
    }

    // ---- D ----
    if (tick == 150)
    {
        REQUIRE(queued() == "Warrior,Worker", "setup: two in the queue");
        clickTile(4, 5);                            // "Change", without CTRL
    }
    if (tick == 160)
        REQUIRE(pick(BUILDABLE_SETTLER), "setup: a Settler can be picked");
    if (tick == 170)
    {
        REQUIRE(queued() == "Settler", "Change alone replaces the whole queue");

        // ---- E ----
        while (!cities[cityid]->productionQueue.empty()) cities[cityid]->productionQueue.pop();
        for (int code : buildableFactoryById(BUILDABLE_GRANARY)->getDependencyCodes())
            dee.regDep(factionContext(vikings), code);
        for (int code : buildableFactoryById(BUILDABLE_FORGE)->getDependencyCodes())
            dee.regDep(factionContext(vikings), code);
        for (int code : buildableFactoryById(BUILDABLE_FACTORY)->getDependencyCodes())
            dee.regDep(factionContext(vikings), code);
        add(BUILDABLE_GRANARY, cityid);
        add(BUILDABLE_GRANARY, cityid);
        add(BUILDABLE_NUCLEAR, cityid);
        add(BUILDABLE_FORGE, cityid);
        add(BUILDABLE_FACTORY, cityid);
        add(BUILDABLE_NUCLEAR, cityid);
        add(9999, cityid);
        add(BUILDABLE_WARRIOR, 9999);
    }
    if (tick == 180)
    {
        std::string nuclear = buildableFactoryById(BUILDABLE_NUCLEAR)->name;
        City *c = cities[cityid];
        REQUIRE(!canCityBuild(c, buildableFactoryById(BUILDABLE_NUCLEAR)) && !canCityBuild(c, buildableFactoryById(BUILDABLE_FACTORY)), "setup: neither the Nuclear nor the Factory can be built now");
        REQUIRE(queued() == "Granary,Granary," + nuclear + ",Forge,Factory," + nuclear, "nothing is checked when it is added, and bad orders change nothing");
        richYear();
        REQUIRE(has("Granary") && queued() == "Forge,Factory," + nuclear, "the second Granary and the Nuclear are skipped");
        for (int id : buildableFactoryById(BUILDABLE_FORGE)->getRequiredResources()) c->resources[id] = 100;
        richYear();
        REQUIRE(has("Forge") && queued() == "Factory," + nuclear, "the Forge just completed allows the Factory");
        for (int id : buildableFactoryById(BUILDABLE_FACTORY)->getRequiredResources()) c->resources[id] = 100;
        richYear();
        REQUIRE(has("Factory") && queued() == "", "with only the Nuclear left, Nothing");
        add(BUILDABLE_NUCLEAR, cityid);
    }
    if (tick == 190)
    {
        REQUIRE(queued() == "", "nor does it start in a city that builds Nothing");

        printf("TC049: CTRL + Change adds, FIFO with its messages, Change replaces, skipped up to Nothing.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_049();
}
