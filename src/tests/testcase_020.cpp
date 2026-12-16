//  testcase_020.cpp
//  bunmei2
//
//  Savegames and maps (savegame.cpp, mapio.cpp, verbatim from bunmei).
//  A small world with something in every saved block: the year, two factions (changed rates),
//  two cities (capital, pop, stock, a Granary and a Market), a fortified Warrior, a Worker building a road,
//  a Wagon with iron aboard, a Settler on its way somewhere (GoTo), a road and an irrigation,
//  fog of war, a world and a faction dependency code, research progress, PEACE between the two
//  factions, Kattegat's prosperity (st/at), the Vikings' Monarchy.
//    A: /save tc020.sav and /savemap tc020 typed in the teletype write saves/tc020.sav (+ .map)
//       and saves/tc020.map.
//    B: readSaveGame() accepts the file (format 3, md5 ok) and refuses a copy with one byte changed.
//    C: loadMap() puts back a tile that was changed after /savemap.
//    D: the world is emptied and loaded back as loadWorldModelling() (-loadgame) does: every block.

#include <stdio.h>
#include <string>
#include <queue>
#include <vector>
#include <fstream>
#include <sstream>
#include <unordered_map>

#include "testcase_020.h"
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
#include "../savegame.h"
#include "../mapio.h"
#include "../City.h"
#include "../resources.h"
#include "../buildings/Palace.h"
#include "../buildings/Granary.h"
#include "../buildings/Market.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"
#include "../units/Worker.h"
#include "../units/Wagon.h"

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
extern ImprovementEffort improvementeffort;
extern int year;

static int vikings = -1, romans = -1;
static int warrior = -1, worker = -1, wagon = -1, settler = -1;
static size_t unitCount = 0;

TestCase_020::TestCase_020()
{

}

TestCase_020::~TestCase_020()
{

}

int TestCase_020::number()
{
    return 20;
}

std::string TestCase_020::title()
{
    return std::string("Savegames: /save, /savemap, integrity check, map round trip, full -loadgame restore");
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
    map.set(lat,lon).setOwnedBy(faction);
    return u->id;
}

void TestCase_020::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initImprovementEffort(improvementeffort);
    initNaming(citynames);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.set(lat,lon) = mapcell(OCEAN);
    for (int lat = -8; lat <= 8; lat++)
        for (int lon = -8; lon <= 8; lon++)
        {
            map.set(lat,lon) = mapcell(LAND);
            map.set(lat,lon).bioma = GRASSLAND;
        }
    map.set(1,1).buildRoad();
    map.set(1,2).buildRoad();
    map.set(2,2).buildIrrigation();

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
        if (f->id != vikings) romans = f->id;
    // Both human: nobody moves anything while the test runs (the Vikings' Worker keeps the turn).
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    for (int i = 0; i < FUNDAMENTAL_RATES; i++) factions[vikings]->rates[i] = 0.25f;
    initDiplomacy(diplomacy, factions.size());
    diplomacy[vikings][romans].makePeace();
    initTechnologies(techtree, factions.size(), dee);
    year = -3500;

    for (int lat = -4; lat <= 4; lat++)
        for (int lon = -4; lon <= 4; lon++)
            map.set(lat,lon).setVisible(vikings);

    City *k = new City(&map, vikings, getNextCityId(), 0, 0);
    k->setName("Kattegat");
    k->setCapitalCity();
    k->buildings.push_back(new Palace());
    k->buildings.push_back(new Granary());
    k->buildings.push_back(new Market());
    k->setCityPop(3);
    k->resources[iron] = 40;
    k->resources[FOOD] = 17;
    k->st = 0.25f;
    k->at = 0.75f;
    cities[k->id] = k;
    City *r = new City(&map, romans, getNextCityId(), -6, -6);
    r->setName("Roma");
    cities[r->id] = r;

    warrior = placeUnit<Warrior>(vikings, 0, 0);
    units[warrior]->fortify();
    worker = placeUnit<Worker>(vikings, 3, 3);
    units[worker]->roading(9);
    wagon = placeUnit<Wagon>(vikings, 0, 0);
    Commodity *c = new Commodity(iron, tiles[iron].c_str(), "Commodity");
    c->amount = 30;
    dynamic_cast<Transport*>(units[wagon])->board(c);
    settler = placeUnit<Settler>(vikings, 1, -1);
    units[settler]->goTo(4, -4);
    placeUnit<Warrior>(romans, -6, -6);

    dee.regDep(worldContext(), 0x30);
    dee.regDep(factionContext(vikings), 0x31);
    setGovernment(factions[vikings], GOVERNMENT_MONARCHY, dee);
    techtree.setResearchTarget(vikings, TECH_LANGUAGE);
    techtree.advance(vikings, 1000, dee);           // Discovers Language's children.
    techtree.setResearchTarget(vikings, TECH_HUNTING);
    techtree.setPendingScience(vikings, 7);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = worker;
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

static bool exists(const char *path)
{
    std::ifstream f(path, std::ios::binary);
    return (bool)f;
}

static City* named(const char *name)
{
    for (auto& [k,c] : cities)
        if (std::string(c->name) == name) return c;
    return nullptr;
}

int TestCase_020::check(int tick)
{
    if (tick == 50)
    {
        // The Worker is at work: it must not be the unit that ends the turn while the test runs.
        units[worker]->availablemoves = 1;
        unitCount = units.size();

        // ---- A ----
        typeLine("/save tc020.sav");
        typeLine("/savemap tc020");
        REQUIRE(exists("saves/tc020.sav") && exists("saves/tc020.sav.map"), "/save writes saves/<name> and its paired map");
        REQUIRE(exists("saves/tc020.map"), "/savemap writes saves/<name>.map");

        // ---- B ----
        std::string data;
        SaveGameInfo info;
        REQUIRE(readSaveGame("saves/tc020.sav", data, info) && info.savegameVersion == 3, "readSaveGame accepts the file (format 3, md5 ok)");

        std::ifstream in("saves/tc020.sav", std::ios::binary);
        std::stringstream all;
        all << in.rdbuf();
        std::string bytes = all.str();
        bytes[bytes.size() - 5] ^= 0x01;
        std::ofstream out("saves/tc020_bad.sav", std::ios::binary);
        out.write(bytes.data(), bytes.size());
        out.close();
        REQUIRE(!readSaveGame("saves/tc020_bad.sav", data, info), "a savegame with one byte changed is refused");

        // ---- C ----
        map.set(1,1).improvements = 0;
        map.set(5,5) = mapcell(OCEAN);
        loadMap("saves/tc020.map");
        REQUIRE(map.peek(1,1).hasRoad() && map.peek(5,5).code == LAND && map.peek(2,2).hasIrrigation(), "loadMap puts back the saved tiles");
        REQUIRE(map.peek(3,3).isVisible(vikings) && !map.peek(6,6).isVisible(vikings), "the fog of war comes back with the map");

        // ---- D ----
        units.clear();
        cities.clear();
        factions.clear();
        dee.clear();
        year = 0;
        map.set(1,2).improvements = 0;
        loadMap("saves/tc020.sav.map");
        // gamekernel.cpp:loadWorldModelling()'s reads, in its order (the testcase build links
        // tester.cpp instead of gamekernel.cpp; the -loadgame path itself is run by the simulator).
        REQUIRE(readSaveGame("saves/tc020.sav", data, info), "the savegame reads back");
        std::istringstream sin(data, std::ios::binary);
        sin.read(reinterpret_cast<char*>(&year), sizeof(year));
        loadFactions(sin);
        initDiplomacy(diplomacy, factions.nextId());
        loadDiplomacy(sin);
        initTechnologies(techtree, factions.nextId(), dee);
        loadCities(sin);
        loadUnits(sin);
        loadDependencies(sin);
        loadTechnologies(sin);
        loadUnitStatus(sin);

        REQUIRE(year == -3500, "the year comes back");
        REQUIRE(factions.size() == 2 && std::string(factions[vikings]->name) == "Vikings" && std::string(factions[romans]->name) == "Romans", "the factions come back with their ids");
        REQUIRE(factions[vikings]->rates[2] == 0.25f && !factions[vikings]->autoPlayer, "with their rates and players");
        City *k = named("Kattegat");
        REQUIRE(k && k->faction == vikings && k->isCapitalCity() && k->getCityPop() == 3 && k->latitude == 0 && k->longitude == 0, "Kattegat comes back: faction, capital, pop, place");
        REQUIRE(k->resources[iron] == 40 && k->resources[FOOD] == 17 && k->buildings.size() == 3 && std::string(k->buildings[2]->name) == "Market", "with its stock and its three buildings (a Market stays a Market)");
        REQUIRE(k->st == 0.25f && k->at == 0.75f, "with its prosperity (subsistence and affluence)");
        REQUIRE(diplomacy[vikings][romans].status == PEACE && !diplomacy[romans][vikings].landSeizure && !diplomacy[vikings][romans].openBorders, "the Vikings and the Romans are still at PEACE, with its flags");
        REQUIRE(named("Roma") && !named("Roma")->isCapitalCity(), "Roma comes back, not a capital");
        REQUIRE(units.size() == unitCount, "every unit comes back");
        REQUIRE(units.count(warrior) && units[warrior]->isFortified(), "the Warrior is still fortified");
        REQUIRE(units.count(worker) && units[worker]->isRoading(), "the Worker is still building its road");
        int r0 = 0, amount = 0;
        REQUIRE(units.count(wagon) && dynamic_cast<Transport*>(units[wagon]) != nullptr, "the Wagon comes back as a Wagon (bunmei turned it into a Warrior)");
        std::vector<Shippable*> cargo = dynamic_cast<Transport*>(units[wagon])->getCargo();
        if (!cargo.empty()) { r0 = cargo[0]->getId(); amount = dynamic_cast<Resource*>(cargo[0])->amount; }
        REQUIRE(r0 == iron && amount == 30, "the Wagon still carries its 30 iron");
        REQUIRE(units[settler]->isAuto() && units[settler]->target.lat == 4 && units[settler]->target.lon == -4, "the Settler still goes where it was going");
        REQUIRE(map.peek(1,2).hasRoad(), "the savegame's own map comes back with it");
        REQUIRE(dee.verifyDep(worldContext(), 0x30) && dee.verifyDep(factionContext(vikings), 0x31), "the dependency codes come back");
        REQUIRE(factions[vikings]->gvt == GOVERNMENT_MONARCHY && dee.verifyDep(factionContext(vikings), GOVT_MONARCHY) && !dee.verifyDep(factionContext(vikings), GOVT_DESPOTISM), "the Vikings are still a Monarchy");
        REQUIRE(factions[romans]->gvt == GOVERNMENT_DESPOTISM && dee.verifyDep(factionContext(romans), GOVT_DESPOTISM), "a faction saved without a government perk gets Despotism");
        REQUIRE(techtree.graph(vikings).isDiscovered(TECH_HUNTING) && techtree.getResearchTarget(vikings) == TECH_HUNTING && techtree.getPendingScience(vikings) == 7, "the research progress comes back");

        printf("TC020: /save + /savemap, md5 accepted and refused, map round trip, full restore of every block.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_020();
}
