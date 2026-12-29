//  testcase_033.cpp
//  bunmei
//
//  The manufacturing buildings (README.md Cities table + Manufactured goods table), plus the
//  Warehouse, Depot, Forge, Aqueduct and Stable rows.
//  One Viking city on a grassland island.
//    A: every row of the README copy below matches its factory (id, name, tech, city perk,
//       shields, tools) and its building (subtype, asset, inputs, either-of inputs, output).
//    B: each building, given its inputs, makes 1 of its output (a Stable 2) in operateCityBuildings().
//    C: with Feudalism and Ship Building a city can build a Forge but not a Factory; once the
//       Forge stands (SHIELD_SURPLUS_CODE) the Factory is buildable.
//    D: with the Forge a year adds 50% more shields (endOfYear()).
//    E: storage of each commodity / mfg good: 300, 600 with a Warehouse, 900 with a Depot too;
//       a Depot can only be built where a Warehouse stands.

#include <stdio.h>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#include <unordered_map>

#include "testcase_033.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../dee.h"
#include "../codes.h"
#include "../resources.h"
#include "../buildable.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../buildings/Building.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

static int vikings = -1;
static int kattegat = -1;

// @NOTE: A copy of README.md's Cities rows for the Forge and the manufacturing buildings, with
// their Manufactured goods recipe ("/" = alternatives, "+" = required). Edit both together.
struct ReadmeBuilding
{
    int buildable, subtype;
    const char *name, *asset;
    int tech, cityPerk, shields, tools;
    std::vector<int> required, alternatives;
    int output;     // -1: makes nothing
    int perk;       // -1: produces no perk
    int made = 1;   // how many of its output a turn
};

static const std::vector<ReadmeBuilding> README_BUILDINGS = {
    { BUILDABLE_WAREHOUSE,        BUILDING_WAREHOUSE,        "Warehouse",         "warehouse",        TECH_POTTERY,       -1,                  100, 0,   {},                    {},                           -1,              STORAGE_EXPANSION_1 },
    { BUILDABLE_DEPOT,            BUILDING_DEPOT,            "Depot",             "depot",            TECH_POTTERY,       STORAGE_EXPANSION_1, 100, 100, {},                    {},                           -1,              STORAGE_EXPANSION_2 },
    { BUILDABLE_AQUEDUCT,         BUILDING_AQUEDUCT,         "Aqueduct",          "aqueduct",         TECH_CONSTRUCTION,  -1,                  200, 0,   {},                    {},                           -1,              CITY_TILE_IRRIGATION },
    { BUILDABLE_STABLE,           BUILDING_STABLE,           "Stable",            "stable",           TECH_HORSEBACK_RIDING, -1,               60,  0,   {horses},              {},                           horses,          VETERAN_RIDER, 2 },
    { BUILDABLE_FORGE,            BUILDING_FORGE,            "Forge",             "forge",            TECH_FEUDALISM,     -1,                  100, 0,   {},                    {},                           -1,              SHIELD_SURPLUS_CODE },
    { BUILDABLE_FACTORY,          BUILDING_FACTORY,          "Factory",           "factory",          TECH_SHIP_BUILDING, SHIELD_SURPLUS_CODE, 200, 0,   {},                    {iron, copper},               tools,           -1 },
    { BUILDABLE_ROLLINGHOUSE,     BUILDING_ROLLINGHOUSE,     "Rolling House",     "rollinghouse",     TECH_CHARTERS,      -1,                  100, 0,   {tobacco},             {},                           cigars,          -1 },
    { BUILDABLE_PROCESSINGPLANT,  BUILDING_PROCESSINGPLANT,  "Processing Plant",  "processingplant",  TECH_SHIP_BUILDING, -1,                  100, 0,   {sugar},               {},                           rum,             -1 },
    { BUILDABLE_ARMORY,           BUILDING_ARMORY,           "Armory",            "armory",           TECH_GUNPOWDER,     -1,                  100, 50,  {tools, gunpowder},    {},                           guns,            -1 },
    { BUILDABLE_TEXTILEMILL,      BUILDING_TEXTILEMILL,      "Textile Mill",      "textilemill",      TECH_STEAM_POWER,   -1,                  100, 0,   {},                    {cotton, furs},               textiles,        -1 },
    { BUILDABLE_STEELWORKS,       BUILDING_STEELWORKS,       "Steelworks",        "steelworks",       TECH_STEEL,         -1,                  100, 100, {tools},               {},                           steel,           -1 },
    { BUILDABLE_ASSEMBLYPLANT,    BUILDING_ASSEMBLYPLANT,    "Assembly Plant",    "assemblyplant",    TECH_AUTOMOBILES,   -1,                  100, 100, {steel, oil},          {},                           automobiles,     -1 },
    { BUILDABLE_OILREFINERY,      BUILDING_OILREFINERY,      "Oil Refinery",      "oilrefinery",      TECH_PLASTICS,      -1,                  100, 100, {oil},                 {},                           plastics,        -1 },
    { BUILDABLE_PHARMA,           BUILDING_PHARMA,           "Pharma",            "pharma",           TECH_MEDICINE,      -1,                  100, 100, {},                    {spices, furs, sugar},        pharmaceuticals, -1 },
    { BUILDABLE_SEMICONDUCTORFAB, BUILDING_SEMICONDUCTORFAB, "Semiconductor Fab", "semiconductorfab", TECH_ELECTRONICS,   -1,                  100, 100, {},                    {aluminium, litium, silver},  electronics,     -1 },
    { BUILDABLE_GIGAFACTORY,      BUILDING_GIGAFACTORY,      "Gigafactory",       "gigafactory",      TECH_ROBOTICS,      -1,                  100, 100, {electronics, steel},  {},                           robotics,        -1 },
};

TestCase_033::TestCase_033()
{

}

TestCase_033::~TestCase_033()
{

}

int TestCase_033::number()
{
    return 33;
}

std::string TestCase_033::title()
{
    return std::string("Manufacturing buildings agree with README; a Factory needs a Forge");
}

void TestCase_033::init()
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
            map.cell(lat,lon).bioma = GRASSLAND;
            // Each tile yields 2 food, 2 shields, 2 trade (as TC013): shields to work with in D.
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    // A unit with its moves left: the turn stays open, so endOfYear() never runs the buildings itself.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure (with the building's name) and stops the testcase.
static std::string failure;
#define REQUIRE(cond, msg) if (!(cond)) { failure = std::string(msg) + ": " + r.name; message = failure; isdone = true; return 0; }
#define REQUIRE0(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static bool sameSet(std::vector<int> a, std::vector<int> b)
{
    std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
    return a == b;
}

static bool canBuildHere(City *c, int buildable)
{
    c->buildable.clear();
    populateCityBuildables(c);
    for (BuildableFactory *bf : c->buildable)
        if (bf->getId() == buildable) return true;
    return false;
}

int TestCase_033::check(int tick)
{
    if (tick == 50)
    {
        City *c = cities[kattegat];

        for (const ReadmeBuilding &r : README_BUILDINGS)
        {
            // ---- A ----
            BuildableFactory *bf = buildableFactoryById(r.buildable);
            REQUIRE(bf != nullptr, "the factory is registered");
            REQUIRE(std::string(bf->name) == r.name, "the factory has the README name");
            REQUIRE(bf->getDependencyCodes() == std::vector<int>{r.tech}, "the factory needs the README tech");
            REQUIRE(bf->getCityDependencyCodes() == (r.cityPerk < 0 ? std::vector<int>{} : std::vector<int>{r.cityPerk}), "the factory needs the README city perk");
            REQUIRE(bf->getRequiredAmount(SHIELDS) == r.shields, "the factory costs the README shields");
            REQUIRE(bf->getRequiredAmount(tools) == r.tools, "the factory costs the README tools");

            Building *b = (Building*)bf->create();
            REQUIRE(b->getType() == BuildableType::BUILDING && b->getSubType() == r.subtype, "the building has its subtype");
            REQUIRE(std::string(b->name) == r.name, "the building has the README name");
            REQUIRE(std::string(b->assetname) == std::string("assets/assets/city/") + r.asset + ".png", "the building uses its asset");
            REQUIRE(std::ifstream(b->assetname).good(), "the asset file exists");
            REQUIRE(b->getPerkCodes() == (r.perk < 0 ? std::vector<int>{} : std::vector<int>{r.perk}), "the building produces the README perk");
            REQUIRE(b->getConsumptionRate(COINS) == 1, "the building costs 1 coin a turn");

            std::vector<int> inputs, outputs;
            for (int id : ALL_COMMODITIES_AND_MFGGOODS)
            {
                if (b->getConsumptionRate(id) > 0) inputs.push_back(id);
                if (b->getProductionRate(id) > 0) outputs.push_back(id);
            }
            std::vector<int> recipe = r.required;
            recipe.insert(recipe.end(), r.alternatives.begin(), r.alternatives.end());
            REQUIRE(sameSet(inputs, recipe), "the building consumes the README inputs");
            REQUIRE(b->getAlternativeInputs() == r.alternatives, "the building's either-of inputs are the README ones, in order");
            REQUIRE(outputs == (r.output < 0 ? std::vector<int>{} : std::vector<int>{r.output}), "the building makes the README output");

            // ---- B ----  The required inputs plus the LAST alternative only (so the first ones are skipped).
            if (r.output >= 0)
            {
                for (int id : ALL_COMMODITIES_AND_MFGGOODS) c->resources[id] = 0;
                c->resources[COINS] = 100;
                for (int id : r.required) c->resources[id] = 3;
                if (!r.alternatives.empty()) c->resources[r.alternatives.back()] = 3;
                c->buildings.clear();
                c->buildings.push_back(b);
                operateCityBuildings(c);
                // The Stable's output is also its input: 3 horses - 1 + 2.
                bool same = std::find(r.required.begin(), r.required.end(), r.output) != r.required.end();
                REQUIRE(c->resources[r.output] == (same ? 2 : 0) + r.made, "the building makes its amount of output");
                for (int id : r.required) if (id != r.output) REQUIRE(c->resources[id] == 2, "the building uses 1 of each required input");
                if (!r.alternatives.empty()) REQUIRE(c->resources[r.alternatives.back()] == 2, "the building uses 1 of the alternative in stock");
            }
            c->buildings.clear();
        }

        // ---- C ----
        dee.regDep(factionContext(vikings), TECH_FEUDALISM);
        dee.regDep(factionContext(vikings), TECH_SHIP_BUILDING);
        dee.regDep(factionContext(vikings), TECH_POTTERY);
        REQUIRE0(canBuildHere(c, BUILDABLE_FORGE), "with Feudalism the city can build a Forge");
        REQUIRE0(!canBuildHere(c, BUILDABLE_FACTORY), "with Ship Building but no Forge the city cannot build a Factory");
        Building *forge = (Building*)buildableFactoryById(BUILDABLE_FORGE)->create();
        c->buildings.push_back(forge);
        dee.regDep(cityContext(c->id), forge->getPerkCodes());     // as endOfYear() does when a building is completed
        REQUIRE0(dee.verifyDep(cityContext(c->id), SHIELD_SURPLUS_CODE), "the Forge gives the city SHIELD_SURPLUS_CODE");
        REQUIRE0(canBuildHere(c, BUILDABLE_FACTORY), "with a Forge the city can build a Factory");
        REQUIRE0(!canBuildHere(c, BUILDABLE_FORGE), "and no second Forge");

        // ---- D ----  A Palace in the queue (10000 shields) keeps the shields accumulating.
        while (!c->productionQueue.empty()) c->productionQueue.pop();
        c->productionQueue.push(buildableFactoryById(BUILDABLE_PALACE));
        c->resources[SHIELDS] = 0;
        c->setCityPop(2);
        c->assignTile(coordinate(1,0));
        c->assignTile(coordinate(0,1));
        int shieldRate = c->getProductionRate(SHIELDS);
        REQUIRE0(shieldRate >= 2, "setup: the city's tiles yield at least 2 shields");
        REQUIRE0(cityPerkProductionBonus(c, SHIELDS) == shieldRate/2 && cityPerkProductionBonus(c, FOOD) == 0, "the Forge adds 50% of the shields, nothing else");
        endOfYear();
        printf("TC033 shields: rate %d, after a year with a Forge %d\n", shieldRate, c->resources[SHIELDS]);
        REQUIRE0(c->resources[SHIELDS] == shieldRate + shieldRate/2, "a year with a Forge adds 150% of the tile shields");

        // ---- E ----
        c->resources[iron] = 2000; c->resources[tools] = 2000;
        capResources(c);
        REQUIRE0(c->resources[iron] == 300 && c->resources[tools] == 300, "without a Warehouse a city stores 300 of each");
        REQUIRE0(canBuildHere(c, BUILDABLE_WAREHOUSE) && !canBuildHere(c, BUILDABLE_DEPOT), "with Pottery but no Warehouse the city cannot build a Depot");
        Building *warehouse = (Building*)buildableFactoryById(BUILDABLE_WAREHOUSE)->create();
        c->buildings.push_back(warehouse);
        dee.regDep(cityContext(c->id), warehouse->getPerkCodes());
        REQUIRE0(canBuildHere(c, BUILDABLE_DEPOT), "with a Warehouse the city can build a Depot");
        c->resources[iron] = 2000; c->resources[tools] = 2000;
        capResources(c);
        REQUIRE0(c->resources[iron] == 600 && c->resources[tools] == 600, "with a Warehouse a city stores 600 of each");
        Building *depot = (Building*)buildableFactoryById(BUILDABLE_DEPOT)->create();
        c->buildings.push_back(depot);
        dee.regDep(cityContext(c->id), depot->getPerkCodes());
        c->resources[iron] = 2000; c->resources[tools] = 2000;
        capResources(c);
        REQUIRE0(c->resources[iron] == 900 && c->resources[tools] == 900, "with a Warehouse and a Depot a city stores 900 of each");

        printf("TC033: %d buildings agree with README, each makes its output, a Factory needs a Forge.\n", (int)README_BUILDINGS.size());
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        REQUIRE0(false, "the test never finished");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_033();
}
