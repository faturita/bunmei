//  testcase_040.cpp
//  bunmei
//
//  PROBE (issue): saves/zulus6, a Zulu Galleon trading with Augsburg (Germans, at peace) cannot
//  buy Gunpowder from the commerce screen. Loads the save as TC020 D does, prints what
//  BuyResourceOrder checks, pushes the order and prints the outcome.

#include <stdio.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_040.h"
#include "../mapmodel.h"
#include "../mapio.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../savegame.h"
#include "../technologies.h"
#include "../dee.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Transport.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int, int> prices;
extern std::unordered_map<int, int> commodityxresource;
extern int year;

TestCase_040::TestCase_040() {}
TestCase_040::~TestCase_040() {}
int TestCase_040::number() { return 40; }
std::string TestCase_040::title() { return std::string("PROBE zulus6 Galleon buys Gunpowder in Augsburg"); }

static int galleon = -1, augsburg = -1, zulus = -1;

void TestCase_040::init()
{
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("PROBE start\n");
    MapDimension dimension = getMapDimension(2);   // zulus6.map is a mapsize 2 world (144x96)
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initPrices(prices);

    loadMap("saves/zulus6.map");
    printf("PROBE map loaded\n");
    std::string data; SaveGameInfo info;
    if (!readSaveGame("saves/zulus6", data, info)) { printf("PROBE: cannot read the save\n"); return; }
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
    for (auto& f : factions) { f->song = nullptr; f->autoPlayer = true; }

    for (auto& f : factions) if (std::string(f->name) == "Zulus") zulus = f->id;
    for (auto& [k,c] : cities) if (std::string(c->name) == "Augsburg") augsburg = c->id;
    printf("PROBE year %d zulus %d augsburg %d (faction %d)\n", year, zulus, augsburg, augsburg >= 0 ? cities[augsburg]->faction : -1);
    for (auto& [k,u] : units)
        if (Transport *t = dynamic_cast<Transport*>(u))
            if (u->faction == zulus)
                printf("PROBE transport %d %s at %d,%d tradecity %d manifest %d/%d moves %d\n", u->id, u->name, u->latitude, u->longitude, t->tradecityid, t->manifest(), t->capacity(), u->availablemoves);
    if (augsburg >= 0)
    {
        City *c = cities[augsburg];
        printf("PROBE Augsburg at %d,%d gunpowder %d price %d status zulus->germans %d germans->zulus %d canTrade %d\n",
               c->latitude, c->longitude, c->resources[gunpowder], prices[gunpowder],
               diplomacy[zulus][c->faction].status, diplomacy[c->faction][zulus].status, canTradeWith(zulus, c));
        int sum = 0, nunits = 0;
        for (auto& [k2,c2] : cities) if (c2->faction == zulus) { printf("PROBE Zulu city %s coins %d capital %d\n", c2->name, c2->resources[COINS], c2->isCapitalCity()); sum += c2->resources[COINS]; }
        for (auto& [k2,u2] : units) if (u2->faction == zulus) nunits++;
        printf("PROBE Zulu coins summed %d, units %d\n", sum, nunits);
        City *t = factionTreasury(zulus);
        printf("PROBE Zulu treasury %s coins %d (faction coins %d)\n", t ? t->name : "none", t ? t->resources[COINS] : -1, factions[zulus]->coins);
    }
    coordinator.a_f_id = zulus;
    coordinator.v_f_id = zulus;
}

int TestCase_040::check(int tick)
{
    if (tick == 50)
    {
        for (auto& [k,u] : units)
            if (Transport *t = dynamic_cast<Transport*>(u))
                if (u->faction == zulus && t->tradecityid == augsburg) galleon = u->id;
        printf("PROBE trading transport %d\n", galleon);
        if (galleon < 0) { message = "no Zulu transport trades with Augsburg"; isdone = true; return 0; }
        CommandOrder co;
        co.command = Command::BuyResourceOrder;
        co.parameters.factionid = zulus;
        co.parameters.spawnid = galleon;
        co.parameters.cityid = augsburg;
        co.parameters.resourceid = gunpowder;
        coordinator.push(co);
    }
    if (tick == 60)
    {
        Transport *t = dynamic_cast<Transport*>(units[galleon]);
        printf("PROBE after: manifest %d, Augsburg gunpowder %d\n", t->manifest(), cities[augsburg]->resources[gunpowder]);
        for (Shippable *s : t->getCargo()) printf("PROBE cargo 0x%x\n", s->getId());
        isdone = true;
        return 0;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_040(); }
