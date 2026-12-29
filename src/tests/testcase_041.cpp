//  testcase_041.cpp
//  bunmei
//
//  Supermarket and Hospital (SPEC.md Cities table): each works as the Granary, and each food perk
//  halves again the food the city needs to grow (City::growthfactor). One Viking city.
//    A: the SPEC rows: id, name, tech, shields, the extra good, asset, perk; buildable with their
//       tech only, and built only when the good is in stock. codes.h agrees with SPEC's perk table.
//    B: growthfactor 1, 1/2, 1/4, 1/8 with 0..3 food perks, whichever buildings give them; a
//       Granary completed by endOfYear() sets it; a real growth happens with the box full and
//       leaves the reserve (7/8 of the old box).
//    C: the Food Storage box: one blue line at the end of the reserve, the growth part below it.
//    D: headcount: the reserve is not people, the growth part is (2^n people a food); units built
//       take people from the growth part, then a population point (reserve capped); units that
//       join fill the reserve first (choice a), then the growth part; no perk: as before.
//    E: the city screen with a Granary is drawn (a frame is dumped to tmp/tc041.ppm).

#include <stdio.h>
#include <string>
#include <vector>
#include <fstream>
#include <unordered_map>

#include "testcase_041.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../cityscreenui.h"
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
extern Controller controller;
extern DependencyEvaluationEngine dee;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

static int vikings = -1, kattegat = -1;

// @NOTE: A copy of SPEC.md's Cities rows for the two buildings. Edit both together.
struct SpecBuilding { int buildable, subtype; const char *name, *asset; int tech, shields, good, amount, perk; };
static const std::vector<SpecBuilding> SPEC_BUILDINGS = {
    { BUILDABLE_SUPERMARKET, BUILDING_SUPERMARKET, "Supermarket", "supermarket", TECH_REFRIGERATION, 100, oil,             20, HALF_POPULATION_CODE_2 },
    { BUILDABLE_HOSPITAL,    BUILDING_HOSPITAL,    "Hospital",    "hospital",    TECH_SANITATION,    200, pharmaceuticals, 20, HALF_POPULATION_CODE_3 },
};

// @NOTE: A copy of SPEC.md's "City perks for the dependency tree" table (name, code). Edit both together.
static const std::vector<std::pair<int,int>> SPEC_PERKS = {
    {VETERAN_CODE, 0x02}, {HALF_POPULATION_CODE_1, 0x03}, {TRADE_SURPLUS_CODE, 0x04}, {GOLD_SURPLUS_CODE, 0x05},
    {VETERAN_RIDER, 0x09}, {STORAGE_EXPANSION_1, 0x0a}, {STORAGE_EXPANSION_2, 0x0b}, {SCIENCE_SURPLUS_CODE, 0x0c}, {SHIELD_SURPLUS_CODE, 0x13},
    {PROSPERITY_FACTOR_ADD, 0x0d}, {SAILING_EFFICIENCY, 0x0e}, {BOOST_CITY_DEFENSE_1, 0x0f}, {BOOST_CITY_DEFENSE_2, 0x10},
    {SLOWDOWN_SHIPS, 0x11}, {FIRE_NEARBY_SHIPS, 0x12}, {CITY_TILE_IRRIGATION, 0x14},
    {HALF_POPULATION_CODE_2, 0x15}, {HALF_POPULATION_CODE_3, 0x16},
};

TestCase_041::TestCase_041() {}
TestCase_041::~TestCase_041() {}
int TestCase_041::number() { return 41; }
std::string TestCase_041::title()
{
    return std::string("Supermarket and Hospital: like the Granary, each halves again the food to grow");
}

void TestCase_041::init()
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
            for (int r : ALL_CORE_RESOURCES)
                map.cell(lat,lon).addResourceProductionRate((r == FOOD || r == SHIELDS || r == TRADE) ? 2 : 0);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    // A unit with its moves left: the turn stays open, endOfYear() runs only when the test calls it.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

static std::string failure;
#define REQUIRE(cond, msg) if (!(cond)) { failure = std::string(msg) + ": " + r.name; message = failure; isdone = true; return 0; }
#define REQUIRE0(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static bool canBuildHere(City *c, int buildable)
{
    c->buildable.clear();
    populateCityBuildables(c);
    for (BuildableFactory *bf : c->buildable)
        if (bf->getId() == buildable) return true;
    return false;
}

// Builds `buildable` in the city as endOfYear() does when it is completed.
static void giveBuilding(City *c, int buildable)
{
    Building *b = (Building*)buildableFactoryById(buildable)->create();
    c->buildings.push_back(b);
    dee.regDep(cityContext(c->id), b->getPerkCodes());
}

// A frame of the window, as a binary PPM (top row first).
static void dumpFrame(const char *path)
{
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    int w = vp[2], h = vp[3];
    std::vector<unsigned char> px(w*h*3);
    glReadBuffer(GL_FRONT);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h-1; y >= 0; y--) fwrite(&px[y*w*3], 1, w*3, f);
    fclose(f);
}

int TestCase_041::check(int tick)
{
    City *c = cities[kattegat];
    if (tick == 50)
    {
        // ---- A ----
        for (const SpecBuilding &r : SPEC_BUILDINGS)
        {
            BuildableFactory *bf = buildableFactoryById(r.buildable);
            REQUIRE(bf != nullptr, "the factory is registered");
            REQUIRE(std::string(bf->name) == r.name, "the factory has the SPEC name");
            REQUIRE(bf->getDependencyCodes() == std::vector<int>{r.tech}, "the factory needs the SPEC tech");
            REQUIRE(bf->getCityDependencyCodes().empty(), "the factory needs no city perk");
            REQUIRE(bf->getRequiredAmount(SHIELDS) == r.shields && bf->getRequiredAmount(r.good) == r.amount, "the factory costs the SPEC shields and good");
            Building *b = (Building*)bf->create();
            REQUIRE(b->getSubType() == r.subtype && std::string(b->name) == r.name, "the building has its subtype and name");
            REQUIRE(std::string(b->assetname) == std::string("assets/assets/city/") + r.asset + ".png" && std::ifstream(b->assetname).good(), "the building uses its asset");
            REQUIRE(b->getPerkCodes() == std::vector<int>{r.perk}, "the building produces the SPEC perk");

            REQUIRE(!canBuildHere(c, r.buildable), "not buildable without its tech");
            dee.regDep(factionContext(vikings), r.tech);
            REQUIRE(canBuildHere(c, r.buildable), "buildable with its tech, no Granary needed");

            std::unordered_map<int, Resource*> stock;
            stock[SHIELDS] = new Resource{SHIELDS, r.shields};
            stock[r.good]  = new Resource{r.good, r.amount - 1};
            REQUIRE(bf->fullfillment(stock).empty(), "not built one unit of the good short");
            stock[r.good]->amount = r.amount;
            REQUIRE(bf->fullfillment(stock).size() == 2, "built with the shields and the good");
        }

        for (auto &perk : SPEC_PERKS)
            REQUIRE0(perk.first == perk.second, "codes.h has SPEC's city perk codes");
        for (size_t i = 0; i < SPEC_PERKS.size(); i++)
            for (size_t j = i+1; j < SPEC_PERKS.size(); j++)
                REQUIRE0(SPEC_PERKS[i].first != SPEC_PERKS[j].first, "no two city perks share a code");

        // ---- B ----
        REQUIRE0(c->growthfactor == 1.0f && c->getFoodToGrow() == getPopulationThresshold(c->getCityPop()), "no food perk: the whole thresshold");
        // A Granary completed by endOfYear(): the variable follows the new perk.
        dee.regDep(factionContext(vikings), TECH_POTTERY);
        while (!c->productionQueue.empty()) c->productionQueue.pop();
        c->productionQueue.push(buildableFactoryById(BUILDABLE_GRANARY));
        c->resources[SHIELDS] = 50;
        endOfYear();
        REQUIRE0(dee.verifyDep(cityContext(c->id), HALF_POPULATION_CODE_1), "setup: the Granary was completed");
        REQUIRE0(c->growthfactor == 0.5f, "a completed Granary halves the food to grow");
        giveBuilding(c, BUILDABLE_HOSPITAL);
        updateGrowthFactor(c);
        REQUIRE0(c->growthfactor == 0.25f, "a second food building: a quarter");
        giveBuilding(c, BUILDABLE_SUPERMARKET);
        updateGrowthFactor(c);
        REQUIRE0(c->growthfactor == 0.125f, "three: an eighth");

        c->setCityPop(4);
        REQUIRE0(c->getFoodToGrow() == 50 && c->getFoodReserve() == 350, "pop 4 with three perks: a 350 reserve and a 50 growth part");
        c->resources[FOOD] = 350 + 4*2;                 // the reserve, plus what 4 pop eat in a year
        endOfYear();
        REQUIRE0(c->getCityPop() == 4, "a full reserve alone does not grow the city");
        c->resources[FOOD] = 400 + 4*2;                 // the whole box
        endOfYear();
        printf("TC041 growth: pop %d food %d\n", c->getCityPop(), c->resources[FOOD]);
        REQUIRE0(c->getCityPop() == 5, "a full box grows the city");
        REQUIRE0(c->resources[FOOD] == 350, "only the growth part is used: the reserve stays");
        REQUIRE0(c->getFoodToGrow() == 62 && c->getFoodReserve() == 438, "the bigger box needs its reserve topped up");
        REQUIRE0(c->getHeadCount() == 500 + 100+200+300+400, "food in the reserve is not people");

        // ---- C ----
        for (int pop = 1; pop <= 12; pop++)
        {
            int T = getPopulationThresshold(pop);
            FoodStorageLayout full = getFoodStorageLayout(pop, 0);
            REQUIRE0(full.splitRow == 0, "no food perk: no reserve, no line");
            for (int reserve : {T - T/2, T - T/4, T - T/8})
            {
                FoodStorageLayout L = getFoodStorageLayout(pop, reserve);
                int col, row;
                REQUIRE0(L.splitAt == reserve && L.splitRow > 0, "one line, at the end of the reserve");
                getFoodIconSlot(reserve, L, col, row);
                REQUIRE0(col == 0 && row == L.splitRow, "the growth part starts a new row, under the line");
                getFoodIconSlot(reserve-1, L, col, row);
                REQUIRE0(row == L.splitRow-1, "the reserve ends on the row above the line");
                getFoodIconSlot(T-1, L, col, row);
                REQUIRE0(row < ((3)-(-3))*16/7 && col < L.itemsPerRow, "all the food fits the box");
            }
        }

        // ---- D ----  A Granary: pop 2 is a 100 reserve + 100 growth part (2 people a food).
        c->growthfactor = 0.5f;
        c->setCityPop(2);
        for (int food : {0, 50, 100})
        {
            c->resources[FOOD] = food;
            REQUIRE0(c->getHeadCount() == 600, "up to the blue line the headcount stays at the population point");
        }
        c->resources[FOOD] = 150;
        REQUIRE0(c->getHeadCount() == 700, "above the line each food is 2 people");
        c->resources[FOOD] = 199;
        REQUIRE0(c->getHeadCount() == 798, "and climbs all the way to the next point");

        c->resources[FOOD] = 150;
        c->reduceHeadCount(60);
        REQUIRE0(c->getCityPop() == 2 && c->resources[FOOD] == 120 && c->getHeadCount() == 640, "a unit built takes its people from the growth part");
        c->reduceHeadCount(100);
        printf("TC041 reduce: pop %d food %d hc %d\n", c->getCityPop(), c->resources[FOOD], c->getHeadCount());
        REQUIRE0(c->getCityPop() == 1 && c->getHeadCount() == 540, "past the growth part the city loses a point, the headcount drops by the people taken");
        REQUIRE0(c->resources[FOOD] == 70, "the 100 reserve is capped to the smaller box's 50");

        c->resources[FOOD] = 20;
        c->increaseHeadCount(100);
        REQUIRE0(c->getCityPop() == 1 && c->resources[FOOD] == 85 && c->getHeadCount() == 570, "a unit joining first fills the reserve (30 food), the other 70 are people");
        c->increaseHeadCount(50);
        REQUIRE0(c->getCityPop() == 2 && c->resources[FOOD] == 70 && c->getHeadCount() == 600, "a full box is a new point; the rest fills the new reserve");

        // No perk: the old scheme, exactly.
        c->growthfactor = 1.0f;
        c->setCityPop(2);
        c->resources[FOOD] = 150;
        REQUIRE0(c->getFoodReserve() == 0 && c->getHeadCount() == 750, "no perk: every food is a person");
        c->reduceHeadCount(200);
        REQUIRE0(c->getCityPop() == 1 && c->resources[FOOD] == 50 && c->getHeadCount() == 550, "no perk: a unit built takes exactly its people");
        c->increaseHeadCount(80);
        REQUIRE0(c->getCityPop() == 2 && c->resources[FOOD] == 30 && c->getHeadCount() == 630, "no perk: a unit joining adds exactly its people");

        // ---- E ----  Two perks at pop 3: the line at the 225 reserve of 300, food 260 (35 food, 140 people, above it).
        c->buildings.clear();
        c->setCityPop(3);
        c->growthfactor = 0.25f;
        c->resources[FOOD] = 260;
        REQUIRE0(getCityFoodStorageLayout(c).splitAt == 225, "the city screen draws the line at the city's reserve");
        controller.view = 2;
        controller.cityid = c->id;
    }
    if (tick == 90)
    {
        dumpFrame("tmp/tc041.ppm");
        REQUIRE0(controller.view == 2, "the city screen stays open");
        printf("TC041: SPEC rows + perk codes, growthfactor, growth keeps the reserve, headcount only above the line, city screen drawn.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_041(); }
