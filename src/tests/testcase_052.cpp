//  testcase_052.cpp
//  bunmei
//
//  The personalities of Mira's AI (opus5_5.cpp). On a plain, four factions with one city each: the
//  Vikings (nobody plays them until F), the Zulus (warmonger), the Indians (pacifist) and the Romans
//  (basic). miraPlayerTurn() is called for each faction, and its orders processed.
//    A: offered a Vassalage, the Indians agree on a Coalition and the Romans on Peace.
//    B: the Zulus accept a Ceasefire while they have no army, and with one they refuse the treaty.
//    C: with the same army, the Zulus declare war on the closest city's faction; the Romans and the
//       Indians on nobody.
//    D: an enemy city with no defense: a spare Roman goes to take it, an Indian does not. With a
//       Warrior inside only a Zulu goes.
//    E: the rates and the city tax are raised to pay an army that the capital cannot pay.
//    F: the game runs by itself: the Zulus conquer Delhi, and the Indians never have a foreign city.

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_052.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../City.h"
#include "../resources.h"
#include "../buildable.h"
#include "../codes.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../opus5_5.h"
#include "../units/Unit.h"
#include "../units/Impi.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int, int> commodityxresource;
extern ImprovementResources improvementresources;
extern ImprovementEffort improvementeffort;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;
extern int year;

static int vikings = -1, zulus = -1, indians = -1, romans = -1;
static int kattegat = -1, ulundi = -1, delhi = -1, roma = -1;

TestCase_052::TestCase_052()
{

}

TestCase_052::~TestCase_052()
{

}

int TestCase_052::number()
{
    return 52;
}

std::string TestCase_052::title()
{
    return std::string("The AI's personalities: Zulus warmongers, Indians pacifists");
}

static int placeCity(int faction, const char *name, int lat, int lon, bool capital = true)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    if (capital)
    {
        c->setCapitalCity();
        c->buildings.push_back((Building*)buildableFactoryById(BUILDABLE_PALACE)->create());
    }
    cities[c->id] = c;
    map.cell(lat,lon).setCityOwnership(faction, c->id);
    return c->id;
}

template<typename T>
static Unit* placeUnit(int faction, int lat, int lon)
{
    T *u = new T();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
    map.cell(lat,lon).setOwnedBy(faction);
    return u;
}

void TestCase_052::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
    initImprovementResources(improvementresources);
    initImprovementEffort(improvementeffort);
    initImprovementBiomaRestrictions(improvementbiomarestrictions);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = PLAINS;
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate(r == FOOD ? 2 : r == SHIELDS ? 1 : r == TRADE ? 2 : 0);
        }

    for (const char *name : {"Vikings", "Zulus", "Indians", "Romans"})
        factions.push_back(createFaction(findFactionDefinition(name)));
    vikings = factions.first();
    zulus = factions.next(vikings);
    indians = factions.next(zulus);
    romans = factions.next(indians);
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions)
    {
        f->autoPlayer = (f->id != vikings);
        f->song = nullptr;
        registerCivilization(f);
    }

    // Delhi is the closest one to Ulundi.
    ulundi   = placeCity(zulus, "Ulundi", 0, -12);
    delhi    = placeCity(indians, "Delhi", 0, 0);
    roma     = placeCity(romans, "Roma", 0, 14);
    kattegat = placeCity(vikings, "Kattegat", -14, 14);
    placeUnit<Warrior>(zulus, 0, -12);
    placeUnit<Warrior>(indians, 0, 0);
    placeUnit<Warrior>(romans, 0, 14);
    placeUnit<Warrior>(vikings, -14, 14);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void offer(int from, int to, int status)
{
    CommandOrder co;
    co.command = Command::OfferTreatyOrder;
    co.parameters.factionid = from;
    co.parameters.targetfactionid = to;
    co.parameters.status = status;
    coordinator.push(co);
    processCommandOrders();
}

// The faction's AI plays the beginning of its turn.
static void turn(int faction)
{
    int active = coordinator.a_f_id, unit = coordinator.a_u_id;
    coordinator.a_f_id = faction;
    miraPlayerTurn();
    processCommandOrders();
    coordinator.a_f_id = active;
    coordinator.a_u_id = unit;
}

// The AI decides for this unit: true when it is sent to the city.
static bool goesTo(Unit *u, int cityid)
{
    int active = coordinator.a_f_id, unit = coordinator.a_u_id;
    reSetCities();                  // Which cities are defended now.
    year++;                         // In the same year, active again with nothing changed means refused.
    coordinator.a_f_id = u->faction;
    coordinator.a_u_id = u->id;
    miraPlayerMoveUnits();
    processCommandOrders();
    coordinator.a_f_id = active;
    coordinator.a_u_id = unit;
    bool goes = u->isAuto() && u->target == cities[cityid]->getCoordinate();
    u->resetGoTo();
    u->packUp();
    u->availablemoves = u->getUnitMoves();
    return goes;
}

static int foes(int faction)
{
    int n = 0;
    for (auto& f : factions) n += (f->id != faction && diplomacy[faction][f->id].status == FOE);
    return n;
}

int TestCase_052::check(int tick)
{
    static int start = 0;

    if (tick == 50)
    {
        // ---- A ----
        offer(vikings, indians, VASSALAGE);
        offer(vikings, romans, VASSALAGE);
        turn(indians);
        turn(romans);
        REQUIRE(diplomacy[vikings][indians].status == COALITION, "the Indians accept a Coalition");
        REQUIRE(diplomacy[vikings][romans].status == PEACE, "the Romans accept Peace");

        // ---- B ----
        offer(vikings, zulus, VASSALAGE);
        turn(zulus);
        REQUIRE(diplomacy[vikings][zulus].status == CEASEFIRE, "with no army, the Zulus accept a Ceasefire at most");
        REQUIRE(foes(zulus) == 0, "and declare no war");

        // ---- C ----
        for (int i = 0; i < 4; i++)
        {
            placeUnit<Impi>(zulus, 0, -12);
            placeUnit<Impi>(indians, 0, 0);
            placeUnit<Impi>(romans, 0, 14);
        }
        turn(indians);
        turn(romans);
        REQUIRE(foes(indians) == 0 && foes(romans) == 0, "an army does not make the Indians nor the Romans declare a war");
        offer(vikings, zulus, VASSALAGE);
        turn(zulus);
        REQUIRE(diplomacy[vikings][zulus].status == CEASEFIRE, "with an army, the Zulus refuse the treaty");
        REQUIRE(diplomacy[zulus][indians].status == FOE && foes(zulus) == 1, "and declare war on the closest city's faction only");

        // ---- D ----
        diplomacy[romans][zulus].setStatus(FOE);
        Unit *roman = placeUnit<Impi>(romans, 0, 14), *indian = placeUnit<Impi>(indians, 0, 0), *zulu = placeUnit<Impi>(zulus, 0, -12);
        std::vector<int> gone;
        REQUIRE(!goesTo(roman, ulundi), "a Roman does not go to a defended city");
        for (auto& [id, u] : units) if (u->faction == zulus && u != zulu) gone.push_back(id);
        for (int id : gone) { units[id]->latitude = 12; }      // Ulundi is left empty.
        zulu->latitude = 12;
        REQUIRE(goesTo(roman, ulundi), "a spare Roman goes to take an enemy city with no defense");
        REQUIRE(!goesTo(indian, ulundi), "an Indian does not");
        for (int id : gone) units[id]->latitude = 0;
        zulu->latitude = 0;
        std::vector<int> impis;
        for (auto& [id, u] : units) if (u->faction == indians && u->getSubType() == UNIT_IMPI) impis.push_back(id);
        for (int id : impis) { delete units[id]; units.erase(id); }
        REQUIRE(goesTo(zulu, delhi), "a Zulu goes to a city defended by a Warrior");

        // ---- E ----
        // Ten more to pay, from the coins of a second city: the capital alone has not enough.
        placeCity(romans, "Ostia", 10, 14, false);
        for (int i = 0; i < 10; i++) placeUnit<Warrior>(romans, 0, 14);
        factions[romans]->rates[0] = 0.0f; factions[romans]->rates[1] = 1.0f;
        year = -1000;
        turn(romans);
        REQUIRE(factions[romans]->rates[0] > 0.5f, "the Romans raise the coins to pay their army");
        float sum = 0;
        for (int i = 0; i < FUNDAMENTAL_RATES; i++) sum += factions[romans]->rates[i];
        REQUIRE(fabs(sum - 1.0f) < 0.01f, "the rates add up to one");
        REQUIRE(factions[romans]->citytax > 0.0f, "and tax the other city");

        // ---- F ----
        factions[vikings]->autoPlayer = true;
        start = tick;
    }

    if (start > 0)
    {
        for (int id : {ulundi, roma, kattegat})
            REQUIRE(cities.count(id) == 0 || cities[id]->faction != indians, "the Indians never take a city");
        if (cities.count(delhi) == 0 || cities[delhi]->faction == zulus)
        {
            printf("TC052: Ulundi conquered Delhi in year %d, tick %d.\n", year, tick - start);
            haspassed = true;
            isdone = true;
            return 1;
        }
        REQUIRE(tick - start < 20000, "the Zulus conquer Delhi");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_052();
}
