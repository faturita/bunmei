//  testcase_021.cpp
//  bunmei
//
//  GoTo and the rules of entry.  An island (lat,lon -8..8) with a strip of empty Roman land at lon 2
//  from lat -8 to 6; a Viking Settler (attack 0) at (0,0) has to reach (0,4).
//    A: at PEACE the border is closed: the path goes round the strip.
//    B: with NO_CONTACT the strip is open (README.md DefCon table), but not the tile a Roman stands on.
//    C: the Settler crosses the strip, and is never told that it cannot attack.
//    D: the next step of a path closes while walking: the Settler finds another way and arrives.
//    E: the strip closes from coast to coast: the GoTo is dropped and the human keeps the unit's moves.

#include <stdio.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_021.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../mapcamera.h"
#include "../tiles.h"
#include "../engine.h"
#include "../automation.h"
#include "../Faction.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"
#include "../units/Settler.h"

#include "../messages.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;

static int vikings = -1, romans = -1, settler = -1, roman = -1;
static int phase = 0, mark = 0;

TestCase_021::TestCase_021()
{

}

TestCase_021::~TestCase_021()
{

}

int TestCase_021::number()
{
    return 21;
}

std::string TestCase_021::title()
{
    return std::string("GoTo obeys borders and enemies; unarmed units cross empty hostile land; a closed step is replanned");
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

void TestCase_021::init()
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
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        if (f->id != vikings) romans = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());

    for (int lat = -8; lat <= 6; lat++)
        map.cell(lat,2).setCityOwnership(romans, 99);    // Worked by a city: culture does not free it each year.

    settler = placeUnit<Settler>(vikings, 0, 0);
    roman   = placeUnit<Warrior>(romans, 0, 2);
    units[roman]->fortify();

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = settler;
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

static void setStatus(int status)
{
    diplomacy[vikings][romans].setStatus((DiplomaticStatus)status);
    diplomacy[romans][vikings].setStatus((DiplomaticStatus)status);
}

static void sendSettler(int lat, int lon)
{
    CommandOrder co;
    co.command = Command::SetUnitDestinationOrder;
    co.parameters.spawnid = settler;
    co.parameters.factionid = vikings;
    co.parameters.latitude = lat;
    co.parameters.longitude = lon;
    coordinator.push(co);
}

// The row where the path crosses the strip, 99 when it does not.
static int crossing(const std::vector<coordinate> &path)
{
    for (auto &c : path)
        if (c.lon == 2) return c.lat;
    return 99;
}

int TestCase_021::check(int tick)
{
    Unit *s = units[settler];

    if (tick == 50)
    {
        // ---- A ----
        setStatus(PEACE);
        REQUIRE(crossing(findPath(s, 0, 4)) == 7, "at PEACE the path goes round the Roman strip");
        REQUIRE(findPath(s, 0, 2).empty(), "there is no path onto a tile behind a closed border");

        // ---- B ----
        setStatus(NO_CONTACT);
        int row = crossing(findPath(s, 0, 4));
        REQUIRE(row >= -2 && row <= 2 && row != 0, "with no contact the path crosses the strip, beside the Roman");
        REQUIRE(findPath(s, 0, 2).empty(), "a Settler has no path onto a tile where a Roman stands");

        // ---- C ----
        sendSettler(0, 4);
        phase = 1;
        mark = tick;
    }
    if (phase == 1 && tick > mark + 1 && !s->isAuto())
    {
        REQUIRE(s->latitude == 0 && s->longitude == 4, "the Settler crosses the empty hostile strip");
        for (auto &m : messages)
            REQUIRE(m.msg.find("cannot attack") == std::string::npos, "walking over empty land is no attack");

        // ---- D ----
        sendSettler(0, 7);
        phase = 2;
        mark = tick;
    }
    if (phase == 2 && s->isAuto() && s->longitude == 5 && s->availablemoves > 0)
    {
        setStatus(PEACE);
        REQUIRE(!s->path.empty(), "the rest of the path is kept in the unit");
        for (int lat = s->latitude - 1; lat <= s->latitude + 1; lat++)
            map.cell(lat,6).setCityOwnership(romans, 99);
        phase = 3;
    }
    if (phase == 3 && !s->isAuto())
    {
        REQUIRE(s->latitude == 0 && s->longitude == 7, "the Settler finds another way when its next step closes");

        // ---- E ----
        for (int lat = -8; lat <= 8; lat++)
            map.cell(lat,2).setCityOwnership(romans, 99);
        s->availablemoves = s->getUnitMoves();
        sendSettler(0, 0);
        phase = 4;
        mark = tick;
    }
    if (phase == 4 && tick == mark + 4)
    {
        REQUIRE(!s->isAuto() && s->latitude == 0 && s->longitude == 7, "a target behind closed borders is dropped");
        REQUIRE(s->availablemoves > 0, "the human keeps the unit's moves");

        printf("TC021: closed borders avoided, empty hostile land crossed, enemies avoided, path replanned, GoTo dropped.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    if (tick > 3000 && !isdone)
    {
        REQUIRE(false, "the Settler never arrived");
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_021();
}
