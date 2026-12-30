//  testcase_047.cpp
//  bunmei
//
//  Religions (SPEC.md "Religion", religion.h). The Vikings have two cities, the Romans one.
//    A: the SPEC table: technology, FIRST_* perk, an icon and a song that exist. A new city has no religion
//       and shows no icon.
//    B: a discovery (/discover's order) founds the religion: the world perk, and all the people of
//       ONE city of the Vikings, which the message names, with its song; every faction receives it. The Romans discover it later: nothing changes.
//    C: the city is a random one: over many foundings each of the two gets some. A source is not
//       picked while there is another city; with only sources left, one is replaced.
//    D: a year of research (endOfYear()) founds one too, for the first one in the turn order; it
//       converts all the people of a city with several religions.
//    E: a city founded later has no religion; a faction without cities founds nothing.
//    F: a savegame brings the shares, the perks and the state religions back (and the city tax).
//    City screens dumped: tmp/tc047.ppm (three religions), tmp/tc047_all.ppm (the seven) and
//    tmp/tc047_none.ppm (none).

#include <stdio.h>
#include <math.h>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "testcase_047.h"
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
#include "../religion.h"
#include <fstream>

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
extern std::unordered_map<int, int> commodityxresource;

static int vikings = -1, romans = -1, kattegat = -1, birka = -1, roma = -1;

TestCase_047::TestCase_047() {}
TestCase_047::~TestCase_047() {}
int TestCase_047::number() { return 44; }
std::string TestCase_047::title()
{
    return std::string("Religions: founded by the first civilization, shares of the people in each city");
}

static int placeCity(int faction, const char *name, int lat, int lon)
{
    City *c = new City(&map, faction, getNextCityId(), lat, lon);
    c->setName(name);
    cities[c->id] = c;
    return c->id;
}

void TestCase_047::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);
    initCommodities(commodityxresource);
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
    romans = factions.next(vikings);
    for (auto& f : factions) { f->autoPlayer = false; f->song = nullptr; }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);

    kattegat = placeCity(vikings, "Kattegat", 0, 0);
    birka    = placeCity(vikings, "Birka", 6, 6);
    roma     = placeCity(romans, "Roma", -6, -6);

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

// @NOTE: A copy of SPEC.md's religion table. Edit both together.
struct SpecRow { int type; const char *name; int tech, perk; const char *song; };
static const std::vector<SpecRow> SPEC_RELIGIONS = {
    { RELIGION_DINGIR,       "Dingir",       TECH_CEREMONIAL_BURIAL, FIRST_DINGIR, "dingir" },
    { RELIGION_HINDUISM,     "Hinduism",     TECH_POLYTHEISM,        FIRST_HINDUISM, "hinduism" },
    { RELIGION_BUDDHISM,     "Buddhism",     TECH_MYSTICISM,         FIRST_BUDDHISM, "buddhism" },
    { RELIGION_JUDAISM,      "Judaism",      TECH_MONOTHEISM,        FIRST_JUDAISM, "judaism" },
    { RELIGION_CHRISTIANITY, "Christianity", TECH_THEOLOGY,          FIRST_CHRISTIANITY, "christianity" },
    { RELIGION_ISLAM,        "Islam",        TECH_MONARCHY,          FIRST_ISLAM, "islam" },
    { RELIGION_CONFUCIANISM, "Confucianism", TECH_CODE_OF_LAWS,      FIRST_CONFUCIANISM, "confucianism" },
};

static void discover(int faction, int tech)
{
    CommandOrder co;
    co.command = Command::DiscoverTechOrder;
    co.parameters.factionid = faction;
    co.parameters.techid = tech;
    coordinator.push(co);
}

// The last sound asked for (sounds.cpp).
struct SoundOrder { Vec3f source; char soundname[256]; };
extern SoundOrder soundelement;
extern bool mute;

static bool is(float a, float b) { return fabsf(a - b) < 0.0001f; }

// The shares add up to 1 in every city, none is negative.
static bool convex()
{
    for (auto& [id, c] : cities)
    {
        float sum = 0;
        for (float s : c->religion) { if (s < 0) return false; sum += s; }
        if (c->religion.size() != RELIGION_COUNT || !is(sum, 1.0f)) return false;
    }
    return true;
}

// The only city with followers of the religion, all of its people; nullptr if there is not exactly one.
static City *sourceOf(int type)
{
    City *source = nullptr;
    for (auto& [id, c] : cities)
        if (c->religion[type] != 0)
        {
            if (source != nullptr || c->religion[type] != 1.0f) return nullptr;
            source = c;
        }
    return source;
}

static void forget(City *c)
{
    c->religion.assign(RELIGION_COUNT, 0.0f);
    c->religion[RELIGION_NONE] = 1.0f;
    c->sourceof = RELIGION_NONE;
}

static bool noReligion(City *c) { return c->religion[RELIGION_NONE] == 1.0f; }

static void showCity(int id, int lat, int lon)
{
    controller.query.active = false;
    resetzoom();
    centermapinmap(lat, lon);
    controller.cityid = id;
    controller.view = 2;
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

int TestCase_047::check(int tick)
{
    City *k = cities[kattegat], *b = cities[birka], *r = cities[roma];
    if (tick == 50)
    {
        mute = true;        // Many foundings follow: the sounds are still asked for, but not played.
        // ---- A ----
        REQUIRE(SPEC_RELIGIONS.size() + 1 == RELIGION_COUNT && getReligion(RELIGION_NONE) == nullptr, "the religions are the SPEC ones");
        for (const SpecRow &row : SPEC_RELIGIONS)
        {
            const Religion *rel = getReligion(row.type);
            REQUIRE(rel && std::string(rel->name) == row.name && rel->techCode == row.tech && rel->perkCode == row.perk, "each religion has the SPEC name, technology and perk");
            REQUIRE(std::ifstream(rel->assetname).good(), "each religion has its icon");
            rel->song();
            REQUIRE(soundelement.soundname == "sounds/" + std::string(row.song) + ".wav" && std::ifstream(soundelement.soundname).good(), "each religion has its song");
            REQUIRE(!dee.verifyDep(worldContext(), row.perk), "nobody founded it yet");
        }
        REQUIRE(convex() && noReligion(k), "a new city has no religion");
        strcpy(soundelement.soundname, "");
        coordinator.v_f_id = vikings;
        discover(vikings, TECH_MYSTICISM);
    }
    if (tick == 60)
    {
        // ---- B ----
        REQUIRE(dee.verifyDep(worldContext(), FIRST_BUDDHISM), "discovering Mysticism founds Buddhism");
        City *source = sourceOf(RELIGION_BUDDHISM);
        REQUIRE(convex() && (source == k || source == b), "in one city of the Vikings, all of its people");
        REQUIRE(noReligion(source == k ? b : k) && noReligion(r), "and in no other city");
        bool told = false;
        for (auto& m : messages) told |= m.faction == -1 && m.msg == std::string("Buddhism has been founded in ") + source->name + ".";
        REQUIRE(told, "the message names the city, and is for every faction");
        REQUIRE(strcmp(soundelement.soundname, "sounds/buddhism.wav") == 0, "and its song plays");
        discover(romans, TECH_MYSTICISM);
    }
    if (tick == 70)
    {
        REQUIRE(dee.verifyDep(factionContext(romans), TECH_MYSTICISM) && noReligion(r), "the second one to discover it founds nothing");

        // ---- C ----
        int times[2] = { 0, 0 };
        for (int i = 0; i < 100; i++)
        {
            for (City *c : {k, b}) forget(c);
            dee.unregDep(worldContext(), FIRST_BUDDHISM);
            foundReligions(dee);
            City *source = sourceOf(RELIGION_BUDDHISM);
            REQUIRE(source == k || source == b, "always one city of the Vikings");
            times[source == b]++;
        }
        REQUIRE(times[0] > 10 && times[1] > 10, "the city is a random one");

        // The second religion always goes to the other city; the third has to replace one of them.
        dee.regDep(factionContext(vikings), TECH_POLYTHEISM);
        for (int i = 0; i < 30; i++)
        {
            for (City *c : {k, b}) forget(c);
            dee.unregDep(worldContext(), FIRST_BUDDHISM);
            dee.unregDep(worldContext(), FIRST_HINDUISM);
            foundReligions(dee);
            City *hindu = sourceOf(RELIGION_HINDUISM), *buddhist = sourceOf(RELIGION_BUDDHISM);
            REQUIRE(hindu && buddhist && hindu != buddhist, "a source is not replaced while there is another city");
            REQUIRE(hindu->sourceof == RELIGION_HINDUISM && buddhist->sourceof == RELIGION_BUDDHISM, "each city knows what it is the source of");
            // With followers of something else but not a source, a city can still be picked.
            forget(buddhist);
            convertCity(buddhist, RELIGION_ISLAM);
            dee.unregDep(worldContext(), FIRST_BUDDHISM);
            foundReligions(dee);
            REQUIRE(sourceOf(RELIGION_BUDDHISM) == buddhist && sourceOf(RELIGION_HINDUISM) == hindu, "believers alone do not make a source");
        }
        dee.regDep(factionContext(vikings), TECH_THEOLOGY);
        foundReligions(dee);
        City *last = sourceOf(RELIGION_CHRISTIANITY);
        REQUIRE(last != nullptr && last->sourceof == RELIGION_CHRISTIANITY && convex(), "with only sources left, one is replaced");

        k->religion = { 0, 0, 0.5f, 0.3f, 0, 0, 0.2f, 0 };
        b->religion = { 0, 0.2f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.3f };
        showCity(kattegat, 0, 0);
    }
    if (tick == 90)
    {
        dumpFrame("tmp/tc047.ppm");
        showCity(birka, 6, 6);
    }
    if (tick == 110)
    {
        dumpFrame("tmp/tc047_all.ppm");
        showCity(roma, -6, -6);
    }
    if (tick == 130)
    {
        dumpFrame("tmp/tc047_none.ppm");
        controller.view = 1;

        // ---- D ----  Both about to know Ceremonial Burial, the only thing left in Warrior Code's reach.
        for (int f : {vikings, romans})
        {
            for (int t = TECH_FIRST; t <= TECH_LAST; t++)
                if (t != TECH_CEREMONIAL_BURIAL) techtree.graph(f).getTech(t)->discovered = true;
            techtree.graph(f).rebuildFrontier();
            REQUIRE(techtree.setResearchTarget(f, TECH_WARRIOR_CODE), "setup: both study Warrior Code");
            techtree.setPendingScience(f, 1000);
        }
        for (auto& [id, c] : cities) { c->resources[FOOD] = 50; c->resources[COINS] = 100; }
        endOfYear();
        REQUIRE(dee.verifyDep(factionContext(vikings), TECH_CEREMONIAL_BURIAL) && dee.verifyDep(factionContext(romans), TECH_CEREMONIAL_BURIAL), "setup: both discover it the same year");
        City *source = nullptr;                     // Birka already had some followers of Dingir.
        for (City *c : {k, b}) if (c->religion[RELIGION_DINGIR] == 1.0f) source = c;
        REQUIRE(dee.verifyDep(worldContext(), FIRST_DINGIR) && source != nullptr && noReligion(r), "a year of research founds it, for the first in the turn order");
        REQUIRE(convex() && source->religion[RELIGION_BUDDHISM] == 0, "and it replaces the other religions of the city");

        // ---- E ----
        for (City *c : {k, b}) forget(c);
        City *late = cities[placeCity(vikings, "Uppsala", 6, -6)];
        REQUIRE(noReligion(late), "a city founded later has no religion");
        r->faction = vikings;                       // The Romans are left without cities...
        dee.regDep(factionContext(romans), TECH_MONARCHY);
        coordinator.v_f_id = vikings;
        strcpy(soundelement.soundname, "");
        foundReligions(dee);
        REQUIRE(!dee.verifyDep(worldContext(), FIRST_ISLAM), "without cities there is nowhere to found Islam");
        r->faction = romans;
        foundReligions(dee);
        REQUIRE(dee.verifyDep(worldContext(), FIRST_ISLAM) && sourceOf(RELIGION_ISLAM) == r, "with one they found it");

        REQUIRE(strcmp(soundelement.soundname, "sounds/islam.wav") == 0, "its song plays for everybody, also when the founder is not on screen");

        // ---- F ----
        k->religion = { 0.1f, 0, 0.4f, 0.3f, 0, 0, 0.2f, 0 };
        std::unordered_map<int, std::vector<float>> before;
        std::unordered_map<int, int> beforesource;
        for (auto& [id, c] : cities) { before[id] = c->religion; beforesource[id] = c->sourceof; }
        REQUIRE(beforesource[roma] == RELIGION_ISLAM, "setup: Rome is a source");
        factions[romans]->religion = RELIGION_ISLAM;
        factions[romans]->citytax = 0.3f;
        savegame("tc047.sav");
        std::string data; SaveGameInfo info;
        REQUIRE(readSaveGame("saves/tc047.sav", data, info), "the savegame reads back");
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
        for (auto& f : factions) f->song = nullptr;
        REQUIRE(noReligion(cities[kattegat]), "setup: new city objects");
        loadReligions(sin);
        loadCityTaxes(sin);
        REQUIRE(factions[romans]->citytax == 0.3f && factions[vikings]->citytax == 0.0f, "every faction with its city tax");
        REQUIRE(cities.size() == before.size(), "every city comes back");
        for (auto& [id, c] : cities) REQUIRE(c->religion == before[id] && c->sourceof == beforesource[id], "with its religions");
        REQUIRE(factions[romans]->religion == RELIGION_ISLAM && factions[vikings]->religion == RELIGION_NONE, "every faction with its state religion");
        REQUIRE(dee.verifyDep(worldContext(), FIRST_BUDDHISM) && !dee.verifyDep(worldContext(), FIRST_CONFUCIANISM), "and exactly the founded ones stay founded");

        printf("TC047: religions founded once, by the first with the technology; shares add up to 1; saved.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase) { return new TestCase_047(); }
