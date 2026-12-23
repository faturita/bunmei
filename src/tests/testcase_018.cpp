//  testcase_018.cpp
//  bunmei2
//
//  The AI (automation.cpp, verbatim from bunmei) and the /newciv and /autoplayer commands.
//  Vikings (human) and Romans (autoPlayer) on a grassland island.  The Vikings' only unit is
//  sentried at first, so their turn ends at once and the Romans play year after year.
//    A: two Roman Settlers on good spots, one tile apart: the first one the AI moves founds a
//       city where it stands.
//    B: the Roman Warrior fortifies in a Roman city.
//    C: the other Settler is now too close: it walks away (GoTo) and founds a second city more
//       than 3 tiles from the first.
//    D: a Roman city of pop 2 with nothing to build is given a Worker (nobody improves its tiles
//       yet), and once there are Workers, a Settler (land is still free).
//    E: /autoplayer on hands the Vikings to the computer (their Warrior moves by itself), the
//       order with off gives them back.
//    F: /newciv: a new civilization arises with its units, its diplomacy row, its tech graph.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <unordered_map>
#include <algorithm>

#include "testcase_018.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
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
#include "../units/Worker.h"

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

static int vikings = -1, romans = -1;
static int vwarrior = -1, rsettler = -1, rsettler2 = -1, rwarrior = -1;
static int phase = 0, mark = 0;
static int first = -1;                  // The first Roman city.
static coordinate vstart(0,0);

TestCase_018::TestCase_018()
{

}

TestCase_018::~TestCase_018()
{

}

int TestCase_018::number()
{
    return 18;
}

std::string TestCase_018::title()
{
    return std::string("AI: settlers found cities, warriors fortify, city production; /autoplayer; /newciv");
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

void TestCase_018::init()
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
        for (int lon = -12; lon <= 12; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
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

    vwarrior  = placeUnit<Warrior>(vikings, -7, -11);
    units[vwarrior]->sentry();
    rsettler  = placeUnit<Settler>(romans, 0, 0);
    rwarrior  = placeUnit<Warrior>(romans, 0, 0);
    rsettler2 = placeUnit<Settler>(romans, 1, 1);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = vwarrior;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static bool posted(const std::string &msg)
{
    for (auto &m : messages)
        if (m.msg == msg) return true;
    return false;
}

static void typeLine(const char *text)
{
    handleKeypress('t', 0, 0);
    for (int i = 0; text[i]; i++)
        handleKeypress((unsigned char)text[i], 0, 0);
    handleKeypress(13, 0, 0);
}

int TestCase_018::check(int tick)
{
    if (phase == 0)
    {
        for (auto& [k,c] : cities)
            if (c->faction == romans) first = c->id;
        if (first >= 0)
        {
            // ---- A ----
            City *c = cities[first];
            REQUIRE((c->latitude == 0 && c->longitude == 0) || (c->latitude == 1 && c->longitude == 1), "a Roman Settler founds a city on the good spot it stands on");
            phase = 1;
        }
    }
    if (phase == 1 && units[rwarrior]->isFortified())
    {
        // ---- B ----
        City *c = findCityAt(units[rwarrior]->latitude, units[rwarrior]->longitude);
        REQUIRE(c != nullptr && c->faction == romans, "the Roman Warrior fortifies in a Roman city");
        phase = 2;
    }
    if (phase == 2)
    {
        City *second = nullptr;
        for (auto& [k,c] : cities)
            if (c->faction == romans && c->id != first) second = c;
        if (second)
        {
            // ---- C ----
            City *c = cities[first];
            // @NOTE: getNextUnitId() gives the id of a dead unit again: a new Warrior may have it.
            auto isSettler = [](int id) { return units.find(id) != units.end() && units[id]->getSubType() == UNIT_SETTLER; };
            REQUIRE(!isSettler(rsettler) && !isSettler(rsettler2), "both Settlers became cities");
            REQUIRE(std::max(abs(second->latitude - c->latitude), abs(second->longitude - c->longitude)) > 3, "the second city keeps the AI's spacing (more than 3 tiles from the first)");

            // ---- D ----
            c->setCityPop(2);
            while (!c->productionQueue.empty()) c->productionQueue.pop();
            phase = 3;
        }
    }
    if (phase == 3 && !cities[first]->productionQueue.empty())
    {
        REQUIRE(std::string(cities[first]->productionQueue.front()->name) == "Worker", "a pop 2 AI city with no Worker around builds a Worker");

        // One Worker per city: now the land is what the city has to go for.
        City *c = cities[first];
        placeUnit<Worker>(romans, c->latitude, c->longitude);
        placeUnit<Worker>(romans, c->latitude, c->longitude);
        c->setCityPop(2);
        while (!c->productionQueue.empty()) c->productionQueue.pop();
        phase = 31;
    }
    if (phase == 31 && !cities[first]->productionQueue.empty())
    {
        REQUIRE(std::string(cities[first]->productionQueue.front()->name) == "Settler", "a pop 2 AI city with free land around builds a Settler");

        // ---- E ----
        // The Vikings' Warrior wakes up: it keeps their turn open until somebody moves it.
        units[vwarrior]->wakeUp();
        vstart = units[vwarrior]->getCoordinate();
        phase = 4;
    }
    if (phase == 4 && coordinator.a_f_id == vikings && !factions[vikings]->autoPlayer)
    {
        if (units[vwarrior]->availablemoves > 0)
        {
            coordinator.a_u_id = vwarrior;          // Woken up mid-turn: selected, as a player would.
            typeLine("/autoplayer on");
            phase = 5;
            mark = tick;
        }
    }
    if (phase == 5 && tick == mark + 5)
    {
        REQUIRE(factions[vikings]->autoPlayer && posted("Vikings is now played by the computer."), "/autoplayer on hands the faction to the AI");
    }
    if (phase == 5 && tick > mark + 5 && units.count(vwarrior) && (units[vwarrior]->getCoordinate() != vstart || units[vwarrior]->isFortified() || units[vwarrior]->isAuto()))
    {
        CommandOrder co;
        co.command = Command::SetAutoPlayerOrder;
        co.parameters.factionid = vikings;
        co.parameters.enabled = false;
        coordinator.push(co);
        phase = 6;
        mark = tick;
    }
    if (phase == 6 && tick == mark + 5)
    {
        REQUIRE(!factions[vikings]->autoPlayer && posted("Vikings is now played by a human."), "the order with off gives the faction back");

        // ---- F ----
        size_t n = factions.size();
        typeLine("/newciv");
        mark = (int)n;
        phase = 7;
    }
    if (phase == 7 && (int)factions.size() == mark + 1)
    {
        int nf = -1;
        for (auto& f : factions)
            if (f->id != vikings && f->id != romans) nf = f->id;
        REQUIRE(nf >= 0, "/newciv adds a faction");
        int count = 0;
        for (auto& [k,u] : units) if (u->faction == nf) count++;
        REQUIRE(count == 3, "the new civilization starts with its three units");
        REQUIRE(techtree.factionCount() == nf + 1 && techtree.graph(nf).isDiscovered(TECH_ROOT), "it gets its own tech graph");
        REQUIRE(diplomacy[nf][vikings].status == NO_CONTACT && diplomacy[nf][romans].status == NO_CONTACT, "and a diplomacy row (no contact with anybody)");
        REQUIRE(posted(std::string("Travellers report of a new nation under the sun: the ") + factions[nf]->name + "."), "bunmei's message for a new nation");
        int civs = 0;
        for (int code = GREEK_CIVILIZATION; code <= SPANISH_CIVILIZATION; code++)
            if (dee.verifyDep(factionContext(nf), code)) civs++;
        REQUIRE(civs == 1, "the new civilization starts with its *_CIVILIZATION perk");

        printf("TC018: AI founds two cities, fortifies, builds a Settler; /autoplayer on/off; /newciv.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 6000 && !isdone)
    {
        char buf[128];
        snprintf(buf, sizeof(buf), "timed out in phase %d", phase);
        message = buf;
        isdone = true;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_018();
}
