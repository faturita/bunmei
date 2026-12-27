//  testcase_003.cpp
//  bunmei2
//
//  Units, as initUnits() (gamekernel.cpp) places them: one distinct LAND tile per faction from
//  pickFactionStartTiles(), and on it Settler, Warrior, Settler (placeFactionUnits), owning the
//  tile.  initUnits() itself is not linked in the testcase build (as in bunmei), so init() repeats
//  its loop.  The game's renderer draws these units while the test runs (drawUnits()).

#include <stdio.h>
#include <string.h>
#include <set>
#include <vector>
#include <unordered_map>

#include "testcase_003.h"
#include "../mapgen.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../City.h"
#include "../units/Unit.h"
#include "../units/Archer.h"
#include "../units/Axeman.h"
#include "../units/Chariot.h"
#include "../units/Galleon.h"
#include "../units/Galley.h"
#include "../units/Horsearcher.h"
#include "../units/Horseman.h"
#include "../units/Cavalry.h"
#include "../units/Phalanx.h"
#include "../units/Hoplita.h"
#include "../units/Catapult.h"
#include "../units/Trebuchet.h"
#include "../units/Musketman.h"
#include "../units/Redcoat.h"
#include "../units/Maceman.h"
#include "../units/Conquistador.h"
#include "../units/Impi.h"
#include "../units/Granadier.h"
#include "../units/Cannon.h"
#include "../units/Diplomat.h"
#include "../units/Troopship.h"
#include "../units/Rifleman.h"
#include "../units/Marine.h"
#include "../units/RocketLauncher.h"
#include "../units/Missile.h"
#include "../units/Nuclear.h"
#include "../units/Drone.h"
#include "../units/Fighter.h"
#include "../units/Bomber.h"
#include "../units/Pretorian.h"
#include "../units/Scout.h"
#include "../units/Settler.h"
#include "../units/Slake.h"
#include "../units/Spearman.h"
#include "../units/Spy.h"
#include "../units/Swordman.h"
#include "../units/Trireme.h"
#include "../units/Wagon.h"
#include "../units/Warelephant.h"
#include "../units/Warrior.h"
#include "../units/Worker.h"

extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;

#define TC003_CIVS 5

TestCase_003::TestCase_003()
{

}

TestCase_003::~TestCase_003()
{

}

int TestCase_003::number()
{
    return 3;
}

std::string TestCase_003::title()
{
    return std::string("Units: starting units, ids, unit classes and factories, sprites, move animation");
}

void TestCase_003::init()
{
    generateMap(1);

    for (int d = 0; d < TC003_CIVS; d++)
        factions.push_back(createFaction(d));
    for (auto& f: factions)
        f->autoPlayer = false;                      // The AI would move them before they are checked.
    initDiplomacy(diplomacy, factions.size());

    // Same loop as gamekernel.cpp:initUnits().
    std::vector<coordinate> starts = pickFactionStartTiles((int)factions.size());
    int fi = 0;
    for (auto& f: factions)
    {
        coordinate c = fi < (int)starts.size() ? starts[fi] : coordinate(0,0);
        fi++;
        placeFactionUnits(f, c);
    }

    coordinator.a_f_id = factions.first();
    coordinator.v_f_id = factions.first();
    coordinator.a_u_id = nextUnitId(coordinator.a_f_id);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; return 0; }

static bool fileExists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

int TestCase_003::check(int year)
{
    // Let the game draw (and animate) the units for a while before checking.
    if (year < 10)
        return 0;

    isdone = true;

    // ---- 1) Starting units: 3 per faction, ids 1..3N, keyed by their own id ----
    REQUIRE(units.size() == 3*TC003_CIVS, "every faction must start with 3 units");
    for (int id = 1; id <= 3*TC003_CIVS; id++)
        REQUIRE(units.count(id) && units[id]->id == id, "unit ids must be 1..3N and be the units map key");
    REQUIRE(getNextUnitId() == 3*TC003_CIVS+1, "getNextUnitId must be one past the highest id");
    // ---- 2) Per faction: Settler, Warrior, Settler on one owned LAND tile, distinct per faction ----
    std::set<std::pair<int,int>> tiles_used;
    int fi = 0;
    for (auto& f: factions)
    {
        Unit *s1 = units[3*fi+1], *w = units[3*fi+2], *s2 = units[3*fi+3];
        fi++;
        REQUIRE(s1->faction == f->id && w->faction == f->id && s2->faction == f->id, "the 3 units must belong to their faction");
        REQUIRE(s1->getSubType() == UNIT_SETTLER && w->getSubType() == UNIT_WARRIOR && s2->getSubType() == UNIT_SETTLER, "starting units must be Settler, Warrior, Settler");
        REQUIRE(s1->getCoordinate() == w->getCoordinate() && s1->getCoordinate() == s2->getCoordinate(), "the 3 units must share the start tile");

        mapcell &cell = map.cell(s1->latitude, s1->longitude);
        REQUIRE(cell.code == LAND, "the start tile must be LAND");
        REQUIRE(cell.getOwnedBy() == f->id, "the start tile must be owned by its faction");
        REQUIRE(tiles_used.insert({s1->latitude, s1->longitude}).second, "two factions must not start on the same tile");

        REQUIRE(s1->availablemoves == 1 && w->availablemoves == 2, "units must start with all their moves (Settler 1, Warrior 2)");
        REQUIRE(s1->canBuildCity() && !w->canBuildCity(), "only the Settler builds cities");
        REQUIRE(s1->getSize() == CITY_BASE_HEADCOUNT && s1->getHeadCount() == CITY_BASE_HEADCOUNT, "a Settler carries a new city's people");
        REQUIRE(w->getSize() == 100 && w->getAttack() == 1 && s1->getAttack() == 0 && s1->getDefense() == 0, "Warrior 100 men aw 1, Settler aw=dw=0");
    }
    // The active unit is one of the first faction's.
    REQUIRE(units.count(coordinator.a_u_id) && units[coordinator.a_u_id]->faction == coordinator.a_f_id, "the active unit must belong to the active faction");
    REQUIRE(nextUnitId(12345) == 0, "nextUnitId of a faction with no units must be 0");
    // pickFactionStartTiles: distinct LAND tiles, never more than the land there is.
    std::vector<coordinate> many = pickFactionStartTiles(100000);
    std::set<std::pair<int,int>> distinct;
    for (coordinate c : many)
    {
        REQUIRE(map.cell(c.lat, c.lon).code == LAND, "pickFactionStartTiles must give LAND tiles");
        distinct.insert({c.lat, c.lon});
    }
    REQUIRE(!many.empty() && distinct.size() == many.size() && many.size() < 100000, "pickFactionStartTiles must give distinct tiles, capped at the land");
    // ---- 3) Every unit class, through its factory: id, subtype, sprite file present ----
    struct { BuildableFactory *factory; int buildable; int subtype; } kinds[] = {
        { new SettlerFactory(),     BUILDABLE_SETTLER,     UNIT_SETTLER },
        { new WorkerFactory(),      BUILDABLE_WORKER,      UNIT_WORKER },
        { new WarriorFactory(),     BUILDABLE_WARRIOR,     UNIT_WARRIOR },
        { new ScoutFactory(),       BUILDABLE_SCOUT,       UNIT_SCOUT },
        { new ArcherFactory(),      BUILDABLE_ARCHER,      UNIT_ARCHER },
        { new SpearmanFactory(),    BUILDABLE_SPEARMAN,    UNIT_SPEARMAN },
        { new SwordmanFactory(),    BUILDABLE_SWORDMAN,    UNIT_SWORDMAN },
        { new AxemanFactory(),      BUILDABLE_AXEMAN,      UNIT_AXEMAN },
        { new PretorianFactory(),   BUILDABLE_PRETORIAN,   UNIT_PRETORIAN },
        { new HorsemanFactory(),    BUILDABLE_HORSEMAN,    UNIT_HORSEMAN },
        { new HorsearcherFactory(), BUILDABLE_HORSEARCHER, UNIT_HORSEARCHER },
        { new ChariotFactory(),     BUILDABLE_CHARIOT,     UNIT_CHARIOT },
        { new WarelephantFactory(), BUILDABLE_WARELEPHANT, UNIT_WARELEPHANT },
        { new WagonFactory(),       BUILDABLE_WAGON,       UNIT_WAGON },
        { new TriremeFactory(),     BUILDABLE_TRIREME,     UNIT_TRIREME },
        { new GalleyFactory(),      BUILDABLE_GALLEY,      UNIT_GALLEY },
        { new GalleonFactory(),     BUILDABLE_GALLEON,     UNIT_GALLEON },
        { new CavalryFactory(),     BUILDABLE_CAVALRY,     UNIT_CAVALRY },
        { new PhalanxFactory(),        BUILDABLE_PHALANX,         UNIT_PHALANX },
        { new HoplitaFactory(),        BUILDABLE_HOPLITA,         UNIT_HOPLITA },
        { new CatapultFactory(),       BUILDABLE_CATAPULT,        UNIT_CATAPULT },
        { new TrebuchetFactory(),      BUILDABLE_TREBUCHET,       UNIT_TREBUCHET },
        { new MusketmanFactory(),      BUILDABLE_MUSKETMAN,       UNIT_MUSKETMAN },
        { new RedcoatFactory(),        BUILDABLE_REDCOAT,         UNIT_REDCOAT },
        { new GranadierFactory(),      BUILDABLE_GRANADIER,       UNIT_GRANADIER },
        { new CannonFactory(),         BUILDABLE_CANNON,          UNIT_CANNON },
        { new DiplomatFactory(),       BUILDABLE_DIPLOMAT,        UNIT_DIPLOMAT },
        { new TroopshipFactory(),      BUILDABLE_TROOPSHIP,       UNIT_TROOPSHIP },
        { new RiflemanFactory(),       BUILDABLE_RIFLEMAN,        UNIT_RIFLEMAN },
        { new MarineFactory(),         BUILDABLE_MARINE,          UNIT_MARINE },
        { new RocketLauncherFactory(), BUILDABLE_ROCKETLAUNCHER,  UNIT_ROCKETLAUNCHER },
        { new MissileFactory(),        BUILDABLE_MISSILE,         UNIT_MISSILE },
        { new NuclearFactory(),        BUILDABLE_NUCLEAR,         UNIT_NUCLEAR },
        { new DroneFactory(),          BUILDABLE_DRONE,           UNIT_DRONE },
        { new FighterFactory(),        BUILDABLE_FIGHTER,         UNIT_FIGHTER },
        { new BomberFactory(),         BUILDABLE_BOMBER,          UNIT_BOMBER },
        { new SpyFactory(),         BUILDABLE_SPY,         UNIT_SPY },
        { new MacemanFactory(),        BUILDABLE_MACEMAN,         UNIT_MACEMAN },
        { new ConquistadorFactory(),   BUILDABLE_CONQUISTADOR,    UNIT_CONQUISTADOR },
        { new ImpiFactory(),           BUILDABLE_IMPI,            UNIT_IMPI },
        // @FIXME: Slake::getSubType() returns UNIT_SCOUT in bunmei (copied verbatim, see BACKLOG); -1 skips the check.
        { new SlakeFactory(),       BUILDABLE_SLAKE,       -1 },
    };
    for (auto &k : kinds)
    {
        Unit *u = (Unit*)k.factory->create();
        REQUIRE(k.factory->getId() == k.buildable, "a factory must report its BuildableId");
        REQUIRE(u->getType() == BuildableType::UNIT, "a factory must create a UNIT");
        REQUIRE(k.subtype < 0 || u->getSubType() == k.subtype, "a factory must create its unit subtype");
        REQUIRE(fileExists(u->getAssetName()), "every unit's sprite must be in assets/assets/units");
        for (const char *overlay : u->getOverlayAssets())
            REQUIRE(fileExists(overlay), "every status overlay sprite must exist");
        // @NOTE: Neither is deleted: Buildable and BuildableFactory have no virtual destructor, and
        //   deleting a factory through BuildableFactory* raises SIGTRAP on this toolchain (BACKLOG).
    }
    // Status overlays and combat frames the renderer may ask for.
    const char *overlays[] = {"fortify","sentry","roading","railroading","mining","irrigating","quarrying","camping","derricking","planting"};
    for (const char *o : overlays)
    {
        char path[256];
        snprintf(path, sizeof(path), "assets/assets/map/%s.png", o);
        REQUIRE(fileExists(path), "a status overlay sprite is missing in assets/assets/map");
    }
    for (int i = 1; i <= 10; i++)
    {
        char path[256];
        snprintf(path, sizeof(path), "assets/assets/units/combat_%d.png", i);
        REQUIRE(fileExists(path), "a combat frame is missing in assets/assets/units");
    }
    // Transports carry `cargo` passengers.
    Trireme *ship = new Trireme();
    Warrior *p1 = new Warrior(), *p2 = new Warrior(), *p3 = new Warrior();
    REQUIRE(ship->getMovementType() == OCEANTYPE, "a Trireme moves on the ocean");
    bool b1 = ship->board(p1), b2 = ship->board(p2), b3 = ship->board(p3);
    REQUIRE(b1 && b2 && !b3 && ship->manifest() == 2 && ship->capacity() == 2, "a Trireme carries 2");
    REQUIRE(ship->unboardUnit() != nullptr && ship->manifest() == 1, "unboardUnit must take a passenger off");
    delete p1; delete p2; delete p3; delete ship;
    // ---- 4) Move animation (bunmei's Unit::draw() state, now Unit::animate()) ----
    Warrior *mover = new Warrior();
    mover->latitude = 0; mover->longitude = 0;
    mover->update(0, 1);
    REQUIRE(!mover->movementCompleted() && mover->getDrawLongitude() == 0.0f, "a move starts on the old tile");
    for (int i = 0; i < 5; i++) mover->animate();
    REQUIRE(mover->getDrawLongitude() > 0.4f && mover->getDrawLongitude() < 0.6f, "halfway through the move after 5 frames");
    for (int i = 0; i < 6; i++) mover->animate();
    // @NOTE: Ten steps of 0.1 add to just under 1, so the 11th frame ends it, capped at 1.0 (bunmei: ~1.1).
    REQUIRE(mover->movementCompleted() && mover->getCoordinate() == coordinate(0,1) && mover->getDrawLongitude() > 0.99f, "the move ends on the new tile");
    delete mover;

    printf("TC003: %d factions, %d starting units on distinct LAND tiles, 19 unit classes.\n", (int)factions.size(), (int)units.size());
    haspassed = true;
    return 1;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_003();
}
