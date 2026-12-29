//  testcase_045.cpp
//  bunmei
//
//  The Stable (SPEC.md Cities table: horses -> 2 horses, VETERAN_RIDER). Kattegat builds one,
//  Birka never does. Everything is built by endOfYear().
//    A: Riders built in Birka, or in Kattegat before the Stable, have their own attack.
//    B: a completed Stable gives Kattegat VETERAN_RIDER, and Birka nothing.
//    C: every unit of RIDERS built there attacks +50%, same defense; a Chariot does not.
//    D: a Barracks doubles attack and defense; with a Stable too, the bonuses add up (+150%
//       attack). A Settler, 0/0, stays unarmed.
//    E: one horse makes two; none makes none; stopped by its arrow (a real click) the horses
//       stay. A frame is dumped to tmp/tc045.ppm.
//    F: a savegame brings the Stable, its perk and every unit's bonuses back.

#include <stdio.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_045.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../City.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../cityscreenui.h"
#include "../savegame.h"
#include "../technologies.h"
#include "../dee.h"
#include "../messages.h"
#include "../resources.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../codes.h"
#include "../buildable.h"
#include "../buildings/Building.h"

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
extern std::vector<Message> messages;
extern int year;

static int vikings = -1, kattegat = -1, birka = -1;
static std::unordered_map<int, std::pair<float,float>> strength;    // every unit's attack and defense, before saving

TestCase_045::TestCase_045() {}
TestCase_045::~TestCase_045() {}
int TestCase_045::number() { return 44; }
std::string TestCase_045::title()
{
    return std::string("Stable: horses make horses, and riders built in its city attack +50%");
}

void TestCase_045::init()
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
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    vikings = factions.first();
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    City *c = new City(&map, vikings, getNextCityId(), 0, 0);
    c->setName("Kattegat");
    cities[c->id] = c;
    kattegat = c->id;

    City *k = new City(&map, vikings, getNextCityId(), 6, 6);
    k->setName("Birka");
    cities[k->id] = k;
    birka = k->id;

    // A unit with its moves left: the turn stays open, endOfYear() runs only when the test calls it.
    Warrior *w = new Warrior();
    w->latitude = 0; w->longitude = 0; w->id = getNextUnitId(); w->faction = vikings;
    w->availablemoves = w->getUnitMoves();
    units[w->id] = w;
    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = w->id;
}

#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// The city completes `buildable` in one endOfYear(), with everything it needs in stock.
static void build(City *c, int buildable)
{
    while (!c->productionQueue.empty()) c->productionQueue.pop();
    c->productionQueue.push(buildableFactoryById(buildable));
    for (int r : {(int)SHIELDS, (int)horses, (int)guns}) c->resources[r] = 250;
    c->resources[COINS] = 1000;
    for (auto& [id, k] : cities) k->resources[FOOD] = 50;   // These tiles give none: a city would starve and be lost.
    endOfYear();
}

// The same for a unit, which is returned (null if it was not built).
static Unit* buildUnit(City *c, int buildable)
{
    c->setCityPop(5);
    std::unordered_map<int, Unit*> before = units;
    build(c, buildable);
    for (auto& [id, u] : units)
        if (!before.count(id) && u->latitude == c->latitude && u->longitude == c->longitude) return u;
    return nullptr;
}

// A left click dx,dy world pixels from the city, at the centre of the window at mapzoom 2.
static void clickAt(float dx, float dy)
{
    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2 + dx*2*ww/1200.0f), (int)(wh/2 + dy*2*wh/800.0f));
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

struct Rider { int buildable, subtype; float aw, dw; };
// @NOTE: A copy of SPEC.md's units table for the RIDERS. Edit both together.
static const std::vector<Rider> SPEC_RIDERS = {
    { BUILDABLE_HORSEMAN,    UNIT_HORSEMAN,    2, 1 },
    { BUILDABLE_HORSEARCHER, UNIT_HORSEARCHER, 2, 1 },
    { BUILDABLE_CAVALRY,     UNIT_CAVALRY,     6, 3 },
};

int TestCase_045::check(int tick)
{
    City *c = cities[kattegat];
    if (tick == 50)
    {
        City *b = cities[birka];

        // ---- A ----
        REQUIRE(RIDERS.size() == SPEC_RIDERS.size(), "RIDERS has the SPEC units");
        for (const Rider &r : SPEC_RIDERS)
        {
            REQUIRE(RIDERS.count(r.subtype), "RIDERS has the SPEC units");
            for (City *city : {c, b})
            {
                Unit *u = buildUnit(city, r.buildable);
                REQUIRE(u && u->getSubType() == r.subtype && u->getAttack() == r.aw, "without a Stable a rider has its own attack");
            }
        }

        // ---- B ----
        build(c, BUILDABLE_STABLE);
        REQUIRE(c->buildings.size() == 1 && c->buildings[0]->getSubType() == BUILDING_STABLE, "Kattegat completes the Stable");
        REQUIRE(dee.verifyDep(cityContext(kattegat), VETERAN_RIDER) && !dee.verifyDep(cityContext(birka), VETERAN_RIDER), "only Kattegat gets VETERAN_RIDER");

        // ---- C ----
        for (const Rider &r : SPEC_RIDERS)
        {
            Unit *u = buildUnit(c, r.buildable);
            REQUIRE(u && u->getAttack() == r.aw*1.5f && u->getDefense() == r.dw, "a rider built with a Stable attacks +50%, defends the same");
            u = buildUnit(b, r.buildable);
            REQUIRE(u && u->getAttack() == r.aw, "one built in Birka does not");
        }
        Unit *chariot = buildUnit(c, BUILDABLE_CHARIOT);
        REQUIRE(chariot && chariot->getAttack() == 3, "a Chariot is not a rider");

        // ---- D ----  Birka has the Barracks alone. A Cavalry is 6/3.
        build(b, BUILDABLE_BARRACKS);
        build(c, BUILDABLE_BARRACKS);
        Unit *vb = buildUnit(b, BUILDABLE_CAVALRY);
        Unit *vk = buildUnit(c, BUILDABLE_CAVALRY);
        REQUIRE(vb && vb->getAttack() == 12 && vb->getDefense() == 6, "a Barracks adds 100% to attack and defense");
        REQUIRE(vk && vk->getAttack() == 15 && vk->getDefense() == 6, "with a Stable too, +150% attack");
        Unit *vs = buildUnit(b, BUILDABLE_SETTLER);
        REQUIRE(vs && vs->isVeteran() && vs->getAttack() == 0 && vs->getDefense() == 0, "a Settler built with a Barracks is still unarmed");

        // ---- E ----
        c->resources[COINS] = 100;
        c->resources[horses] = 1;
        operateCityBuildings(c);
        REQUIRE(c->resources[horses] == 2, "one horse makes two");
        c->resources[horses] = 0;
        operateCityBuildings(c);
        REQUIRE(c->resources[horses] == 0, "no horse makes none");
        c->resources[horses] = 5;

        controller.query.active = false;
        resetzoom();
        centermapinmap(0, 0);
        controller.cityid = kattegat;
        controller.view = 2;
    }
    if (tick == 80)
    {
        dumpFrame("tmp/tc045.ppm");
        std::vector<ManufactureRow> rows = getManufactureRows(c);
        REQUIRE(rows.size() == 1 && rows[0].mfg_id == horses && rows[0].inputs == std::vector<int>{horses} && rows[0].enough, "the City Production box has the Stable's row");
        clickAt(rows[0].arrowx, rows[0].y);
    }
    if (tick == 90)
    {
        REQUIRE(!c->useresource[horses], "its arrow stops the horses");
        operateCityBuildings(c);
        REQUIRE(c->resources[horses] == 5, "and they stay as they are");

        // ---- F ----
        for (auto& [id, u] : units) strength[id] = { u->getAttack(), u->getDefense() };
        savegame("tc045.sav");
        std::string data; SaveGameInfo info;
        REQUIRE(readSaveGame("saves/tc045.sav", data, info), "the savegame reads back");
        units.clear();
        cities.clear();
        factions.clear();
        dee.clear();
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
        loadDisabledResources(sin);
        loadVeterans(sin);
        REQUIRE(units.size() == strength.size(), "every unit comes back");
        for (auto& [id, u] : units)
            REQUIRE(u->getAttack() == strength[id].first && u->getDefense() == strength[id].second, "with the attack and defense it had");
        for (auto& f : factions) f->song = nullptr;
        c = cities[kattegat];
        REQUIRE(c && c->buildings.size() == 2 && c->buildings[0]->getSubType() == BUILDING_STABLE, "the Stable comes back as a Stable");
        REQUIRE(dee.verifyDep(cityContext(kattegat), VETERAN_RIDER) && !c->useresource[horses], "with its perk, still stopped");

        printf("TC045: Stable built, riders +50%% attack, horses 1 -> 2, stopped by its arrow, saved and loaded.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_045(); }
