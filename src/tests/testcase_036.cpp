//  testcase_036.cpp
//  bunmei
//
//  The units (README.md Units table).  A copy of every buildable row below (Slake is not built,
//  it comes from captures) is checked against the registry and the unit classes.
//    A: each row: registered factory, name, techs and civilization perk, shields and materials
//       ("Iron/Copper" = the same amount of either), (aw,dw,moves), sprite file, land or sea.
//    B: with Bronze Working the Greeks can build a Hoplita, the Vikings cannot; same for the
//       Redcoat (English), the Marine (Americans) the Conquistador (Spanish) and the Impi (Zulus).
//    C: a Troopship is a ship that carries units and cargo (6 slots).

#include <stdio.h>
#include <string>
#include <vector>
#include <utility>
#include <unordered_map>

#include "testcase_036.h"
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
#include "../units/Ship.h"
#include "../units/Warrior.h"
#include "../units/Troopship.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

// @NOTE: A copy of README.md's Units rows. Names are the code's display names: README writes
// "War Elephant" and "Horse Archer". Edit both together.
struct ReadmeUnit
{
    int buildable, subtype;
    const char *name;
    std::vector<int> deps;              // techs and civilization perks
    int aw, dw, moves, shields;
    std::vector<std::pair<int,int>> materials;
    int ironOrCopper;                   // 0: none; else that amount of iron OR of copper
    bool ocean;
};

static const std::vector<ReadmeUnit> README_UNITS = {
    { BUILDABLE_SETTLER, UNIT_SETTLER, "Settler", {}, 0, 0, 1, 40, {{FOOD, 25}}, 0, false },
    { BUILDABLE_WORKER, UNIT_WORKER, "Worker", {}, 0, 0, 2, 40, {}, 0, false },
    { BUILDABLE_WAGON, UNIT_WAGON, "Wagon", {TECH_THE_WHEEL}, 0, 0, 2, 40, {}, 0, false },
    { BUILDABLE_WARRIOR, UNIT_WARRIOR, "Warrior", {}, 1, 1, 2, 40, {}, 0, false },
    { BUILDABLE_SCOUT, UNIT_SCOUT, "Scout", {TECH_ANIMAL_HUSBANDRY}, 0, 0, 3, 40, {}, 0, false },
    { BUILDABLE_IMPI, UNIT_IMPI, "Impi", {ZULU_CIVILIZATION}, 3, 3, 2, 40, {}, 0, false },
    { BUILDABLE_ARCHER, UNIT_ARCHER, "Archer", {TECH_ARCHERY}, 1, 2, 1, 40, {}, 0, false },
    { BUILDABLE_PHALANX, UNIT_PHALANX, "Phalanx", {TECH_BRONZE_WORKING}, 3, 2, 1, 40, {}, 0, false },
    { BUILDABLE_HOPLITA, UNIT_HOPLITA, "Hoplita", {TECH_BRONZE_WORKING, GREEK_CIVILIZATION}, 5, 4, 1, 40, {}, 100, false },
    { BUILDABLE_SPEARMAN, UNIT_SPEARMAN, "Spearman", {TECH_WARRIOR_CODE}, 1, 3, 1, 40, {}, 0, false },
    { BUILDABLE_SWORDMAN, UNIT_SWORDMAN, "Swordman", {TECH_IRON_WORKING}, 4, 1, 1, 40, {}, 25, false },
    { BUILDABLE_PRETORIAN, UNIT_PRETORIAN, "Pretorian", {TECH_IRON_WORKING}, 5, 1, 1, 60, {}, 25, false },
    { BUILDABLE_AXEMAN, UNIT_AXEMAN, "Axeman", {TECH_IRON_WORKING}, 3, 1, 1, 40, {}, 25, false },
    { BUILDABLE_HORSEMAN, UNIT_HORSEMAN, "Horseman", {TECH_HORSEBACK_RIDING}, 2, 1, 4, 40, {{horses, 25}}, 0, false },
    { BUILDABLE_CHARIOT, UNIT_CHARIOT, "Chariot", {TECH_THE_WHEEL}, 3, 1, 4, 50, {{horses, 25}}, 0, false },
    { BUILDABLE_WARELEPHANT, UNIT_WARELEPHANT, "Warelephant", {TECH_ANIMAL_HUSBANDRY}, 4, 1, 4, 200, {{elephants, 25}}, 0, false },
    { BUILDABLE_CATAPULT, UNIT_CATAPULT, "Catapult", {TECH_CONSTRUCTION}, 6, 1, 1, 60, {}, 0, false },
    { BUILDABLE_TREBUCHET, UNIT_TREBUCHET, "Trebuchet", {TECH_METAL_CASTING}, 7, 1, 1, 80, {}, 10, false },
    { BUILDABLE_TRIREME, UNIT_TRIREME, "Trireme", {TECH_MAP_MAKING}, 2, 1, 4, 40, {}, 0, true },
    { BUILDABLE_GALLEY, UNIT_GALLEY, "Galley", {TECH_MAP_MAKING, TECH_HORSEBACK_RIDING}, 1, 1, 4, 40, {}, 0, true },
    { BUILDABLE_HORSEARCHER, UNIT_HORSEARCHER, "Horsearcher", {TECH_ANIMAL_HUSBANDRY, TECH_HORSEBACK_RIDING}, 2, 1, 4, 200, {{horses, 25}}, 0, false },
    { BUILDABLE_GALLEON, UNIT_GALLEON, "Galleon", {TECH_SHIP_BUILDING}, 4, 1, 4, 200, {{iron, 100}}, 0, true },
    { BUILDABLE_MACEMAN, UNIT_MACEMAN, "Maceman", {TECH_FEUDALISM}, 5, 5, 1, 60, {}, 30, false },
    { BUILDABLE_CONQUISTADOR, UNIT_CONQUISTADOR, "Conquistador", {TECH_FEUDALISM, SPANISH_CIVILIZATION}, 6, 5, 1, 40, {}, 20, false },
    { BUILDABLE_MUSKETMAN, UNIT_MUSKETMAN, "Musketman", {TECH_GUNPOWDER}, 6, 6, 1, 50, {{guns, 20}}, 0, false },
    { BUILDABLE_REDCOAT, UNIT_REDCOAT, "Redcoat", {TECH_GUNPOWDER, ENGLISH_CIVILIZATION}, 7, 6, 1, 50, {{guns, 30}}, 0, false },
    { BUILDABLE_GRANADIER, UNIT_GRANADIER, "Granadier", {TECH_CHEMISTRY}, 7, 4, 1, 60, {{guns, 30}, {gunpowder, 10}}, 0, false },
    { BUILDABLE_CAVALRY, UNIT_CAVALRY, "Cavalry", {TECH_MILITARY_TRADITION}, 6, 3, 3, 60, {{horses, 50}, {guns, 50}}, 0, false },
    { BUILDABLE_CANNON, UNIT_CANNON, "Cannon", {TECH_METALLURGY}, 8, 2, 1, 20, {{iron, 100}}, 0, false },
    { BUILDABLE_DIPLOMAT, UNIT_DIPLOMAT, "Diplomat", {TECH_PHILOSOPHY}, 1, 1, 3, 40, {}, 0, false },
    { BUILDABLE_TROOPSHIP, UNIT_TROOPSHIP, "Troopship", {TECH_COMBUSTION}, 3, 6, 5, 100, {{oil, 20}}, 0, true },
    { BUILDABLE_RIFLEMAN, UNIT_RIFLEMAN, "Rifleman", {TECH_ELECTRICITY}, 7, 10, 1, 50, {}, 0, false },
    { BUILDABLE_MARINE, UNIT_MARINE, "Marine", {TECH_ELECTRICITY, AMERICAN_CIVILIZATION}, 9, 10, 1, 50, {}, 0, false },
    { BUILDABLE_SPY, UNIT_SPY, "Spy", {TECH_FASCISM}, 1, 1, 3, 80, {}, 0, false },
    { BUILDABLE_ROCKETLAUNCHER, UNIT_ROCKETLAUNCHER, "Rocket Launcher", {TECH_ELECTRONICS}, 12, 5, 2, 300, {{aluminium, 50}, {oil, 50}}, 0, false },
    { BUILDABLE_MISSILE, UNIT_MISSILE, "Missile", {TECH_ROCKETRY, TECH_ELECTRONICS}, 20, 1, 10, 500, {{aluminium, 50}}, 0, false },
    { BUILDABLE_NUCLEAR, UNIT_NUCLEAR, "Nuclear", {TECH_ROCKETRY, TECH_NUCLEAR_ENERGY}, 100, 1, 40, 1000, {{uranium, 20}}, 0, false },
    { BUILDABLE_DRONE, UNIT_DRONE, "Drone", {TECH_ARTIFICIAL_INTELLIGENCE}, 10, 2, 10, 40, {{robotics, 20}}, 0, false },
    { BUILDABLE_FIGHTER, UNIT_FIGHTER, "Fighter", {TECH_FLIGHT}, 13, 2, 10, 70, {{aluminium, 10}, {oil, 20}}, 0, false },
    { BUILDABLE_BOMBER, UNIT_BOMBER, "Bomber", {TECH_LUFTWAFFE}, 20, 1, 20, 100, {{aluminium, 20}, {oil, 20}}, 0, false },
};

static int vikings = -1, greeks = -1, english = -1, americans = -1, spanish = -1, zulus = -1;
static std::unordered_map<int,int> capital;     // faction -> city id

TestCase_036::TestCase_036()
{

}

TestCase_036::~TestCase_036()
{

}

int TestCase_036::number()
{
    return 36;
}

std::string TestCase_036::title()
{
    return std::string("Units agree with README; civilization units only for their civilization");
}

static int addFaction(const char *name, int lat)
{
    Faction *f = createFaction(findFactionDefinition(name));
    f->autoPlayer = false;
    f->song = nullptr;
    int id = factions.push_back(f);
    registerCivilization(f);
    City *c = new City(&map, id, getNextCityId(), lat, 0);
    c->setName(name);
    cities[c->id] = c;
    capital[id] = c->id;
    return id;
}

void TestCase_036::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            map.cell(lat,lon) = mapcell(OCEAN);
    for (int lat = -12; lat <= 12; lat++)
        for (int lon = -4; lon <= 4; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).bioma = GRASSLAND;
        }

    vikings   = addFaction("Vikings",  -9);
    greeks    = addFaction("Greeks",   -3);
    english   = addFaction("English",   3);
    americans = addFaction("Americans", 9);
    spanish   = addFaction("Spanish",  12);
    zulus     = addFaction("Zulus",   -12);
    initDiplomacy(diplomacy, factions.size());

    // A unit with its moves left: the turn stays open.
    Warrior *w = new Warrior();
    w->latitude = -9; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

// Records the first failure (with the unit's name) and stops the testcase.
static std::string failure;
#define REQUIRE(cond, msg) if (!(cond)) { failure = std::string(msg) + ": " + r.name; message = failure; isdone = true; return 0; }
#define REQUIRE0(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static bool fileExists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static bool canBuild(int faction, int buildable)
{
    City *c = cities[capital[faction]];
    c->buildable.clear();
    populateCityBuildables(c);
    for (BuildableFactory *bf : c->buildable)
        if (bf->getId() == buildable) return true;
    return false;
}

int TestCase_036::check(int tick)
{
    if (tick == 30)
    {
        // ---- A ----
        for (const ReadmeUnit &r : README_UNITS)
        {
            BuildableFactory *bf = buildableFactoryById(r.buildable);
            REQUIRE(bf != nullptr, "the factory is registered");
            REQUIRE(std::string(bf->name) == r.name, "the factory has the unit's name");
            REQUIRE(bf->getDependencyCodes() == r.deps, "the factory needs the README techs and perk");
            REQUIRE(bf->getRequiredAmount(SHIELDS) == r.shields, "the factory costs the README shields");

            std::vector<int> expected = { SHIELDS };
            for (auto &m : r.materials)
            {
                REQUIRE(bf->getRequiredAmount(m.first) == m.second, "the factory needs the README amount of each material");
                expected.push_back(m.first);
            }
            if (r.ironOrCopper)
            {
                REQUIRE(bf->getRequiredAmount(iron) == r.ironOrCopper && bf->getRequiredAmount(copper) == r.ironOrCopper, "the factory needs the README Iron/Copper");
                expected.push_back(iron);
                expected.push_back(copper);
            }
            REQUIRE(bf->getRequiredResources() == expected, "the factory lists exactly the README materials");

            Unit *u = (Unit*)bf->create();
            REQUIRE(u->getType() == BuildableType::UNIT && u->getSubType() == r.subtype, "the unit has its subtype");
            REQUIRE(std::string(u->name) == r.name, "the unit has its name");
            REQUIRE((int)u->getAttack() == r.aw && (int)u->getDefense() == r.dw && u->getUnitMoves() == r.moves, "the unit has the README (aw,dw,moves)");
            REQUIRE(fileExists(u->getAssetName()), "the unit's sprite exists");
            REQUIRE((u->getMovementType() == OCEANTYPE) == r.ocean, "the unit moves on land or sea as README says");

            // With exactly its materials (iron for Iron/Copper, then copper alone) the factory builds.
            std::unordered_map<int, Resource*> have;
            have[SHIELDS] = new Resource{SHIELDS, r.shields};
            for (auto &m : r.materials) have[m.first] = new Resource{m.first, m.second};
            if (r.ironOrCopper) have[iron] = new Resource{iron, r.ironOrCopper};
            REQUIRE(!bf->fullfillment(have).empty(), "the factory builds with exactly the README cost");
            if (r.ironOrCopper)
            {
                have[iron]->amount = 0;
                have[copper] = new Resource{copper, r.ironOrCopper};
                REQUIRE(!bf->fullfillment(have).empty(), "the factory builds with copper instead of iron");
            }
            have[SHIELDS]->amount = r.shields - 1;
            REQUIRE(bf->fullfillment(have).empty(), "and not with one shield less");
        }

        // ---- B ----
        for (int f : { vikings, greeks, english, americans, spanish })
        {
            dee.regDep(factionContext(f), TECH_FEUDALISM);
            dee.regDep(factionContext(f), TECH_BRONZE_WORKING);
            dee.regDep(factionContext(f), TECH_GUNPOWDER);
            dee.regDep(factionContext(f), TECH_ELECTRICITY);
        }
        REQUIRE0(canBuild(greeks, BUILDABLE_HOPLITA) && !canBuild(vikings, BUILDABLE_HOPLITA) && !canBuild(english, BUILDABLE_HOPLITA), "only the Greeks build a Hoplita");
        REQUIRE0(canBuild(english, BUILDABLE_REDCOAT) && !canBuild(vikings, BUILDABLE_REDCOAT) && !canBuild(greeks, BUILDABLE_REDCOAT), "only the English build a Redcoat");
        REQUIRE0(canBuild(americans, BUILDABLE_MARINE) && !canBuild(vikings, BUILDABLE_MARINE) && !canBuild(english, BUILDABLE_MARINE), "only the Americans build a Marine");
        REQUIRE0(canBuild(spanish, BUILDABLE_CONQUISTADOR) && !canBuild(vikings, BUILDABLE_CONQUISTADOR) && !canBuild(english, BUILDABLE_CONQUISTADOR), "only the Spanish build a Conquistador");
        REQUIRE0(canBuild(zulus, BUILDABLE_IMPI) && !canBuild(vikings, BUILDABLE_IMPI) && !canBuild(spanish, BUILDABLE_IMPI), "only the Zulus build an Impi");
        REQUIRE0(canBuild(vikings, BUILDABLE_MACEMAN) && canBuild(spanish, BUILDABLE_MACEMAN), "everybody builds a Maceman");
        REQUIRE0(canBuild(vikings, BUILDABLE_PHALANX) && canBuild(vikings, BUILDABLE_MUSKETMAN) && canBuild(vikings, BUILDABLE_RIFLEMAN), "everybody builds the units of those techs");

        // ---- C ----
        Troopship *t = new Troopship();
        REQUIRE0(dynamic_cast<Ship*>(t) != nullptr && t->capacity() == 6, "a Troopship is a ship with 6 slots");
        Warrior *passenger = new Warrior();
        passenger->id = 9999;
        REQUIRE0(t->board(passenger) && t->manifest() == 1, "a Troopship carries units");
        t->update(1, 1);
        REQUIRE0(passenger->latitude == 1 && passenger->longitude == 1, "its passengers move with it");
        REQUIRE0(t->unboardUnit() == passenger && t->manifest() == 0, "and get off it");

        printf("TC036: %d units agree with README; Hoplita/Redcoat/Marine/Conquistador/Impi only for their civilization; Troopship carries units.\n", (int)README_UNITS.size());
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
    return new TestCase_036();
}
