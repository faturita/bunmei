/* engine.cpp -- the game rules (bunmei's engine.cpp), ported whole: civilizations, units, fog
 * of war, the turn, cities, culture, research, diplomacy, combat, commerce, every CommandOrder,
 * and the match log.  The few bunmei2 deviations are marked @NOTE: bunmei2.
 *
 * @NOTE: Part of the engine (SCS): it must link in the headless simulator.  The faction songs
 *   are declared here instead of including sounds/sounds.h (that header pulls GLUT on macOS);
 *   the game links them from sounds.cpp, the simulator from its empty stubs.
 */
#include <string.h>
#include <strings.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>
#include <queue>
#include <vector>
#include <unordered_map>

#include "engine.h"
#include "mapmodel.h"
#include "units/Unit.h"
#include "units/Warrior.h"
#include "units/Settler.h"
#include "units/Worker.h"
#include "units/Scout.h"
#include "units/Archer.h"
#include "units/Spearman.h"
#include "units/Swordman.h"
#include "units/Axeman.h"
#include "units/Pretorian.h"
#include "units/Horseman.h"
#include "units/Cavalry.h"
#include "units/Spy.h"
#include "units/Phalanx.h"
#include "units/Hoplita.h"
#include "units/Catapult.h"
#include "units/Trebuchet.h"
#include "units/Musketman.h"
#include "units/Redcoat.h"
#include "units/Maceman.h"
#include "units/Conquistador.h"
#include "units/Impi.h"
#include "units/Granadier.h"
#include "units/Cannon.h"
#include "units/Diplomat.h"
#include "units/Troopship.h"
#include "units/Rifleman.h"
#include "units/Marine.h"
#include "units/RocketLauncher.h"
#include "units/Missile.h"
#include "units/Nuclear.h"
#include "units/Drone.h"
#include "units/Fighter.h"
#include "units/Bomber.h"
#include "units/Horsearcher.h"
#include "units/Chariot.h"
#include "units/Warelephant.h"
#include "units/Wagon.h"
#include "units/Trireme.h"
#include "units/Galley.h"
#include "units/Galleon.h"
#include "units/Ship.h"
#include "units/Transport.h"
#include "City.h"
#include "buildings/Palace.h"
#include "buildings/Barracks.h"
#include "buildings/Granary.h"
#include "buildings/Market.h"
#include "buildings/Collosseum.h"
#include "buildings/Factory.h"
#include "buildings/Observatory.h"
#include "buildings/Armory.h"
#include "buildings/Forge.h"
#include "buildings/Warehouse.h"
#include "buildings/Depot.h"
#include "buildings/RollingHouse.h"
#include "buildings/ProcessingPlant.h"
#include "buildings/TextileMill.h"
#include "buildings/Steelworks.h"
#include "buildings/AssemblyPlant.h"
#include "buildings/OilRefinery.h"
#include "buildings/Pharma.h"
#include "buildings/SemiconductorFab.h"
#include "buildings/Gigafactory.h"
#include "buildings/Supermarket.h"
#include "buildings/Hospital.h"
#include "buildings/Aqueduct.h"
#include "buildings/Stable.h"
#include "resources.h"
#include "math/yamathutil.h"
#include "tiles.h"
#include "mapgen.h"
#include "coordinator.h"
#include "usercontrols.h"
#include "messages.h"
#include "diplomacy.h"
#include "automation.h"
#include "ai.h"
#include "opus5_5.h"
#include "dee.h"
#include "technologies.h"

extern Map map;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern Factions factions;
extern Coordinator coordinator;
extern int year;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern Controller controller;
extern ImprovementEffort improvementeffort;
extern std::unordered_map<int, int> prices;             // tiles.cpp, initPrices() in generateMap().
extern std::unordered_map<int, std::string> tiles;      // The resource icons (cargo items carry their asset name).
extern ImprovementResources improvementresources;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;

// The "cannot move there" sound (sounds.cpp), declared here for the same reason as the songs.
void blocked();
void built();      // The "city has built something" sound (sounds.cpp), same reason.
void discovery();  // The "new technology" sound (sounds.cpp), same reason.
void win();  void lose();  void sink();  void march();   // The combat sounds (sounds.cpp), same reason.
void peace();  void war();     // The diplomacy sounds (sounds.cpp), same reason.

void vikings();   void romans();      void greeks();     void chinese();
void egyptians(); void babylonians(); void english();    void mongols();
void russians();  void zulus();       void germans();    void french();
void aztec();     void americans();   void indians();    void incan();
void japanese();  void spanish();

extern char matchlog[256];
extern bool record;

// Appends a processed command to the match log (`matchlog`, "saves/match.log" by default), one
// CommandOrder::serialize() line each. The file is started over by the first command of the
// run and flushed on every line, so a crash keeps everything up to it. An empty name, or a
// file that cannot be opened, turns recording off.
static void recordCommandOrder(const CommandOrder& co)
{
    static FILE* log = nullptr;
    static bool failed = false;

    if (failed || matchlog[0] == '\0')
        return;
    if (log == nullptr)
    {
        // Like savegame(): the directory is created if it is not there yet.
        std::filesystem::path p(matchlog);
        if (p.has_parent_path())
            std::filesystem::create_directories(p.parent_path());
        log = fopen(matchlog, "w");
        if (log == nullptr)
        {
            printf("Cannot open match log %s; commands are not recorded.\n", matchlog);
            failed = true;
            return;
        }
    }
    fprintf(log, "%s\n", co.serialize().c_str());
    fflush(log);
}

// The civilizations a faction can be made from. A faction's id is NOT its row here: ids are
// given by factions.push_back() in the order factions arise. The starting factions are the
// first rows in order, so at the start of a game the two happen to coincide.
struct FactionDefinition
{
    const char* name;
    int red, green, blue;
    float rates[FUNDAMENTAL_RATES];
    bool autoPlayer;
    void (*song)();
    int civilization;       // *_CIVILIZATION perk (codes.h), registered when the faction starts
};

static const FactionDefinition FACTION_DEFINITIONS[] = {
    { "Vikings",     255, 0,   0,   {0.5, 0, 0, 0.5}, true, vikings,     VIKING_CIVILIZATION     },
    { "Romans",      255, 255, 255, {0.5, 0.5, 0, 0}, true, romans,      ROMAN_CIVILIZATION      },
    { "Greeks",      0,   0,   255, {0.5, 0.5, 0, 0}, true, greeks,      GREEK_CIVILIZATION      },
    { "Chinese",     0,   255, 255, {0.5, 0.5, 0, 0}, true, chinese,     CHINESE_CIVILIZATION    },
    { "Egyptians",   255, 255, 0,   {0.5, 0.5, 0, 0}, true, egyptians,   EGYPTIAN_CIVILIZATION   },
    { "Babylonians", 0,   255, 0,   {0.5, 0.5, 0, 0}, true, babylonians, BABYLONIAN_CIVILIZATION },
    { "English",     100, 33,  100, {0.5, 0.5, 0, 0}, true, english,     ENGLISH_CIVILIZATION    },
    { "Mongols",     128, 128, 128, {0.5, 0.5, 0, 0}, true, mongols,     MONGOL_CIVILIZATION     },
    { "Russians",    160, 20,  40,  {0.5, 0.5, 0, 0}, true, russians,    RUSSIAN_CIVILIZATION    },
    { "Zulus",       20,  130, 40,  {0.5, 0.5, 0, 0}, true, zulus,       ZULU_CIVILIZATION       },
    { "Germans",     40,  70,  130, {0.5, 0.5, 0, 0}, true, germans,     GERMAN_CIVILIZATION     },
    { "French",      90,  140, 230, {0.5, 0.5, 0, 0}, true, french,      FRENCH_CIVILIZATION     },
    { "Aztec",       235, 175, 30,  {0.5, 0.5, 0, 0}, true, aztec,       AZTEC_CIVILIZATION      },
    { "Americans",   40,  170, 160, {0.5, 0.5, 0, 0}, true, americans,   AMERICAN_CIVILIZATION   },
    { "Indians",     190, 190, 190, {0.5, 0.5, 0, 0}, true, indians,     INDIAN_CIVILIZATION     },
    { "Incan",       200, 130, 20,  {0.5, 0.5, 0, 0}, true, incan,       INCAN_CIVILIZATION      },
    { "Japanese",    245, 225, 230, {0.5, 0.5, 0, 0}, true, japanese,    JAPANESE_CIVILIZATION   },
    { "Spanish",     200, 90,  40,  {0.5, 0.5, 0, 0}, true, spanish,     SPANISH_CIVILIZATION    },
};

void registerCivilization(Faction* f)
{
    dee.regDep(factionContext(f->id), FACTION_DEFINITIONS[f->definition].civilization);
}

int numberOfFactionDefinitions()
{
    return (int)(sizeof(FACTION_DEFINITIONS)/sizeof(FACTION_DEFINITIONS[0]));
}

const char* factionDefinitionName(int definition)
{
    return FACTION_DEFINITIONS[definition].name;
}

int findFactionDefinition(const char* name)
{
    if (name == nullptr)
        return -1;
    for (int d = 0; d < numberOfFactionDefinitions(); d++)
        if (strcasecmp(FACTION_DEFINITIONS[d].name, name) == 0)
            return d;
    return -1;
}

std::vector<int> pickStartingCivilizations(int count, int selected)
{
    std::vector<int> rows(numberOfFactionDefinitions());
    for (int d = 0; d < (int)rows.size(); d++)
        rows[d] = d;

    for (int i = (int)rows.size() - 1; i > 0; i--)
        std::swap(rows[i], rows[getRandomInteger(0, i)]);

    count = std::max(0, std::min(count, (int)rows.size()));

    // The player's civilization always plays: swapped into the loaded set when it fell out.
    auto it = std::find(rows.begin(), rows.end(), selected);
    if (count > 0 && it != rows.end() && it - rows.begin() >= count)
        std::swap(*it, rows[getRandomInteger(0, count - 1)]);

    rows.resize(count);
    return rows;
}

Faction* createFaction(int definition)
{
    const FactionDefinition &def = FACTION_DEFINITIONS[definition];
    Faction *faction = new Faction();
    faction->definition = definition;
    strcpy(faction->name, def.name);
    faction->red = def.red;
    faction->green = def.green;
    faction->blue = def.blue;
    for (int i = 0; i < FUNDAMENTAL_RATES; i++)
        faction->rates[i] = def.rates[i];
    faction->autoPlayer = def.autoPlayer;
    faction->song = def.song;
    return faction;
}

void placeFactionUnits(Faction* f, coordinate c)
{
    Settler *settler = new Settler();
    settler->longitude = c.lon;
    settler->latitude = c.lat;
    settler->id = getNextUnitId();
    settler->faction = f->id;
    settler->availablemoves = settler->getUnitMoves();

    units[settler->id] = settler;
    map.cell(c.lat,c.lon).setOwnedBy(f->id);


    Warrior *warrior = new Warrior();
    warrior->longitude = c.lon;
    warrior->latitude = c.lat;
    warrior->id = getNextUnitId();
    warrior->faction = f->id;
    warrior->availablemoves = warrior->getUnitMoves();


    units[warrior->id] = warrior;
    map.cell(c.lat,c.lon).setOwnedBy(f->id);

    Settler *settler2 = new Settler();
    settler2->longitude = c.lon;
    settler2->latitude = c.lat;
    settler2->id = getNextUnitId();
    settler2->faction = f->id;
    settler2->availablemoves = settler2->getUnitMoves();


    units[settler2->id] = settler2;
    map.cell(c.lat,c.lon).setOwnedBy(f->id);
}

void welcomeFaction(Faction* f)
{
    message(year, f->id, "Sir, our destiny is to build a great empire.  We must start by building our first city.");

    if (!f->autoPlayer && f->song) f->song();
}

bool factionIsLost(int f_id)
{
    for (auto& [k, c] : cities)
        if (c->faction == f_id)
            return false;
    for (auto& [k, u] : units)
        if (u->faction == f_id)
            return false;
    return true;
}

void checkFactionLost(int f_id)
{
    if (!factions.has(f_id) || !factionIsLost(f_id))
        return;

    CommandOrder co;
    co.command = Command::RemoveFactionOrder;
    co.parameters.factionid = f_id;
    coordinator.push(co);
}


void spreadCulture()
{
    // 1. Temperature: every city heats the LAND tiles within its reach, falling with the square of
    // the cheapest unit-movement path to them. Only the terrain counts -- ownership, diplomacy and
    // units never block the path. Contributions of cities of the same faction add up.
    std::map<std::pair<int,int>, std::unordered_map<int,float>> temperature;

    for (auto& [k, c] : cities)
    {
        float q = (float)c->resources[CULTURE];
        c->resources[CULTURE] = 0;                  // CULTURE is spent every year, not stockpiled.
        if (q <= 0) continue;

        // Past this path length the city can no longer lift a tile over the threshold by itself.
        float reach = sqrtf(q / (CULTURE_K * CULTURE_THRESHOLD)) - 1.0f;

        std::map<std::pair<int,int>, float> dist;
        std::priority_queue<std::pair<float, std::pair<int,int>>,
                            std::vector<std::pair<float, std::pair<int,int>>>,
                            std::greater<std::pair<float, std::pair<int,int>>>> open;
        std::pair<int,int> start(c->latitude, c->longitude);
        dist[start] = 0.0f;
        open.push({0.0f, start});

        while (!open.empty())
        {
            auto [d, t] = open.top();
            open.pop();
            if (d > dist[t] || d > reach) continue;

            temperature[t][c->faction] += q / (CULTURE_K * (d + 1.0f) * (d + 1.0f));

            for (int dlat=-1; dlat<=1; dlat++)
                for (int dlon=-1; dlon<=1; dlon++)
                {
                    if (dlat == 0 && dlon == 0) continue;
                    coordinate n = map.worldStep(t.first, t.second, dlat, dlon);
                    std::pair<int,int> nt(n.lat, n.lon);
                    if (nt == t || map.cell(n.lat, n.lon).code != LAND) continue;

                    float nd = d + travelCost(t.first, t.second, n.lat, n.lon);
                    if (nd <= reach && (dist.find(nt) == dist.end() || nd < dist[nt]))
                    {
                        dist[nt] = nd;
                        open.push({nd, nt});
                    }
                }
        }
    }

    // Cities and units keep their tiles: culture only moves where no army or city stands.
    std::set<std::pair<int,int>> occupied;
    for (auto& [k, c] : cities) occupied.insert({c->latitude, c->longitude});
    for (auto& [k, u] : units)  occupied.insert({u->latitude, u->longitude});

    for (int lat=map.minlat; lat<map.maxlat; lat++)
        for (int lon=map.minlon; lon<map.maxlon; lon++)
        {
            mapcell &cell = map.cell(lat, lon);
            if (cell.code != LAND) continue;

            // Keep this year's heat on the tile (occupied ones too) so the tile info box can show it.
            auto it = temperature.find({lat, lon});
            if (it != temperature.end()) cell.culture = it->second; else cell.culture.clear();

            if (occupied.count({lat, lon})) continue;

            // 2. Allegiance: nobody's heat above the threshold means free land; otherwise each
            // faction's share of the tile's heat. At most one share can pass 0.5.
            int owner = FREE_LAND;
            if (it != temperature.end())
            {
                float hottest = 0.0f, total = 0.0f;
                for (auto& [f, temp] : it->second) { hottest = std::max(hottest, temp); total += temp; }

                if (hottest > CULTURE_THRESHOLD)
                    for (auto& [f, temp] : it->second)
                        if (temp / total > CULTURE_ALLEGIANCE) owner = f;
            }

            // 3. Culture moves like an army: in with setOwnedBy(), out with releaseOwner().
            if (owner != FREE_LAND)
            {
                if (cell.getOwnedBy() != owner)
                    cell.setOwnedBy(owner);
            }
            else if (cell.isUnassignedLand() && !cell.isFreeLand())
            {
                cell.releaseOwner();
            }
        }
}

int getNextCityId()
{
    int nextid = 0;
    for (auto& [k, c] : cities) 
    {
        if (c->id>nextid) nextid = c->id;
    }
    return nextid+1;
}

City* findCityAt(int lat, int lon)
{
    assert(map.inWorld(lat,lon) || !"findCityAt(): not a World Model coordinate");
    City* city = nullptr;
    for (auto& [k, c] : cities) 
    {
        if (c->latitude == lat && c->longitude == lon)
        {
            city = c;
        }
    }
    return city;
}

// See engine.h.
std::vector<Unit*> unitsAt(coordinate c)
{
    assert(map.inWorld(c) || !"unitsAt(): not a World Model coordinate");
    std::vector<Unit*> here;
    for (auto& [k, u] : units)
        if (u->latitude == c.lat && u->longitude == c.lon)
            here.push_back(u);
    return here;
}

// The city that acts as a faction's coin treasury for trade (commerce screen buy/sell):
// its capital, or -- if none is flagged -- the first city of that faction found. nullptr if
// the faction has no cities. The engine keeps no persistent per-faction coin pot
// (Faction::coins is recomputed from city COINS every frame in reSetCities), so trade has
// to move coins through a real city.
City* factionTreasury(int faction_id)
{
    City* firstCity = nullptr;
    for (auto& [k, c] : cities)
    {
        if (c->faction != faction_id) continue;
        if (c->isCapitalCity()) return c;
        if (firstCity == nullptr) firstCity = c;
    }
    return firstCity;
}

City* factionCapital(int faction_id)
{
    City* treasury = factionTreasury(faction_id);
    return (treasury != nullptr && treasury->isCapitalCity()) ? treasury : nullptr;
}

int cityTax(City* city, int gathered)
{
    City* capital = factionCapital(city->faction);
    if (capital == nullptr || capital == city || gathered <= 0)
        return 0;
    return (int)((float)gathered * factions[city->faction]->citytax);
}

int cityTaxBalance(City* city)
{
    if (factionCapital(city->faction) != city)
        return -cityTax(city, cityProductionRate(city, COINS));

    int received = 0;
    for (auto& [k, c] : cities)
        if (c->faction == city->faction)
            received += cityTax(c, cityProductionRate(c, COINS));
    return received;
}

void updateGrowthFactor(City* city)
{
    city->growthfactor = 1.0f;
    for (int perk : { HALF_POPULATION_CODE_1, HALF_POPULATION_CODE_2, HALF_POPULATION_CODE_3 })
        if (dee.verifyDep(cityContext(city->id), perk))
            city->growthfactor /= 2.0f;
}

int cityPerkProductionBonus(City* city, int r_id)
{
    if (r_id == SHIELDS && dee.verifyDep(cityContext(city->id), SHIELD_SURPLUS_CODE))
        return city->getProductionRate(SHIELDS) / 2;    // +50% shields (Forge)
    return 0;
}

// The bulk of a city's COINS, SCIENCE and CULTURE is its TRADE converted by the faction's
// fundamental rates (the /fundamental command), which endOfYear() does once a year: it
// doubles the trade first if the city has the TRADE_SURPLUS perk, then splits it coins /
// science / culture across rates[0..2].
//
// This mirrors that arithmetic so the city screen can show those rows without waiting for
// the year to turn. It is a projection of the CURRENT turn: TRADE never accumulates
// (endOfYear zeroes it after converting), so the figure comes from the production rate
// rather than from resources[TRADE], which is 0 between turns.
//
// It is an ADDITION to getProductionRate(), never a replacement: all three can also come
// straight off the tiles. No bioma yields them (gamekernel.cpp BASE_PRODUCTION_RATE), but
// SPECIAL RESOURCES do -- a worked GOLD tile gives COINS 2 + CULTURE 1 and GEMS gives
// CULTURE 2 (RESOURCE_RATE_OVERRIDE). No resource currently yields SCIENCE, but that is
// just today's table, not a rule: adding one (an archaeological dig, say) is a single
// RESOURCE_RATE_OVERRIDE row and needs no change here or in the city screen, because both
// sum getProductionRate() with this conversion for EVERY core resource. testcase_065 pins
// that, SCIENCE included.
int cityTradeConversionRate(City* city, int r_id)
{
    int rateIndex;
    switch (r_id)
    {
        case COINS:   rateIndex = 0; break;
        case SCIENCE: rateIndex = 1; break;
        case CULTURE: rateIndex = 2; break;
        case LUXURY:  rateIndex = 3; break;
        default: return 0;                  // every other resource comes off the tiles
    }

    int trade = city->getProductionRate(TRADE) - city->getConsumptionRate(TRADE);
    if (trade < 0) trade = 0;

    if (dee.verifyDep(cityContext(city->id), TRADE_SURPLUS_CODE))
        trade *= 2;

    return (int)((float)trade * factions[city->faction]->rates[rateIndex]);
}

// See engine.h.
int cityProductionRate(City* city, int r_id)
{
    return city->getProductionRate(r_id) + cityTradeConversionRate(city, r_id) + cityPerkProductionBonus(city, r_id)
         + (r_id == LUXURY ? cityLuxuryConversionRate(city) : 0);
}

int getNextUnitId()
{
    int nextid = 0;
    for (auto& [k, c] : units) 
    {
        if (c->id>nextid) nextid = c->id;
    }
    return nextid+1;
}

int nextUnitId(int faction)
{
    int id = 0;
    for (auto& [k, c] : units) 
    {
        if (c->faction==faction) 
        {
            id = c->id;
            break;
        }
    }
    return id;
}

// World Model coordinates (mapmodel.h): worldStep() wraps, so a unit at the map edge reveals
// across the seam (and past a pole).
//
// The radius is per unit, not a constant here -- see Unit::visionRange.
void revealAround(Unit* unit)
{
    if (unit == nullptr) return;

    // How far it sees is the unit's own business (Unit::visionRange): 1 for everything
    // ordinary, more for a Scout.
    const int r = unit->getVisionRange();

    for (int dlat=-r; dlat<=r; dlat++)
        for (int dlon=-r; dlon<=r; dlon++)
            map.cell(map.worldStep(unit->latitude, unit->longitude, dlat, dlon)).setVisible(unit->faction);
}

// Every unit reveals its surroundings. Called once when a world is set up or loaded, and once
// per turn, so a unit that appeared without moving (produced in a city, unloaded from a ship,
// restored from a savegame) still sees where it stands.
void updateFogOfWar()
{
    for (auto& [k, u] : units)
        revealAround(u);
}

// ---- The turn ------------------------------------------------------------------------------

void checkUnitMeetings(Unit* u)
{
    int targetFactionId = -1;
    int activeFactionId = u->faction;

    targetFactionId = findNearbyEnemyFactionId(u->id, 5);

    if (targetFactionId != -1 && !factions[targetFactionId]->autoPlayer)
    {
        // @NOTE: Between two humans only one side sends the emissary. With both, the two offers would
        // meet and agree on peace before anybody is asked.
        bool sends = factions[activeFactionId]->autoPlayer || activeFactionId < targetFactionId;

        if (sends && diplomacy[u->faction][targetFactionId].status == DiplomaticStatus::NO_CONTACT)
        {
            // First contact: an emissary offers peace.
            CommandOrder co;
            co.command = Command::OfferTreatyOrder;
            co.parameters.factionid       = activeFactionId;
            co.parameters.targetfactionid = targetFactionId;
            co.parameters.status          = PEACE;
            coordinator.push(co);
        }
    }
}

// The city is not a capital any more: its Palace is destroyed.
static void loseCapital(City* c)
{
    c->setCapitalCity(false);
    for (auto it = c->buildings.begin(); it != c->buildings.end(); )
        if ((*it)->getSubType() == BUILDING_PALACE)
        {
            delete *it;
            it = c->buildings.erase(it);
        }
        else
            ++it;
}

// The city has just built a Palace: it is the capital now, and the previous one loses its Palace.
static void moveCapital(City* capital)
{
    for (auto& [k, c] : cities)
        if (c->faction == capital->faction && c != capital)
            loseCapital(c);
    capital->setCapitalCity();
}

void endOfYear()
{
    year++;

    // Fog of war, once a turn: catches a unit that appeared without moving -- produced in a
    // city, unloaded from a ship, or restored from a savegame -- since the movement path
    // only reveals for units that actually moved.
    updateFogOfWar();

    std::unordered_map<int, int> salaries;
    for (auto& [k, u] : units)
    {
        // Units in movement debt (negative moves) recover one year of moves at a time
        // instead of getting the full refresh: crossing a tile that costs more than the
        // unit's moves-per-turn takes several turns.
        if (u->availablemoves < 0)
            u->availablemoves += u->getUnitMoves();
        else
            u->availablemoves = u->getUnitMoves();

        if (u->hasPendingMove() && u->availablemoves >= 0)
            completePendingMove(u);

        checkUnitMeetings(u);

        // @NOTE: Calculate all the salaries....
        salaries[u->faction] += u->getConsumptionRate(COINS);

    }

    std::unordered_map<int, int> taxes;     // What the cities of each faction send to its capital.
    std::vector<int> todelete;
    // Iterate on every city....
    for (auto& [k, c] : cities) 
    {
        // Pick two food items per one population and gather the rest.
        // If granary is present the amount of food that is required to increase the population is half.

        // @FIXME: verify that there is only one city with a palace and that city reset it as the capital.

        printf("City %s\t\t\thas %02d pop and %03d food\n",c->name,c->getCityPop(),c->resources[FOOD]);
        const int savedcoins = c->resources[COINS];

        // Go through all the map locations and gather all the resources.
        for(int r_id : ALL_CORE_RESOURCES)
        {
            c->resources[r_id] += c->getProductionRate(r_id) + cityPerkProductionBonus(c, r_id);
        }

        // Commodities: gathered from every special resource within range regardless of
        // whether the tile is worked (see City::getCommodityProductionRate).
        for(int commodity_id : ALL_COMMODITIES)
        {
            c->resources[commodity_id] += c->getCommodityProductionRate(commodity_id);

        }

        // Reduce the number of resources according to what is required now.
        for(int r_id : ALL_CORE_RESOURCES)
        {
            c->resources[r_id] -= c->getConsumptionRate(r_id);
        }

        // Convert trade accordingly.  Trade is not accummulated
        if (dee.verifyDep(cityContext(c->id), TRADE_SURPLUS_CODE))
        {
            c->resources[TRADE] *= 2;   // Double the trade if the city has the trade surplus perk
        }

        c->resources[COINS] += (int)((float)c->resources[TRADE] * factions[c->faction]->rates[0]);
        c->resources[SCIENCE] += (int)((float)c->resources[TRADE] * factions[c->faction]->rates[1]);
        c->resources[CULTURE] += (int)((float)c->resources[TRADE] * factions[c->faction]->rates[2]);
        c->resources[LUXURY] += (int)((float)c->resources[TRADE] * factions[c->faction]->rates[3]);

        c->resources[TRADE]=0;

        if (dee.verifyDep(cityContext(c->id), SCIENCE_SURPLUS_CODE))
        {
            c->resources[SCIENCE] *= 2;   // Double the science if the city has the science surplus perk
        }

        // The city tax, on the coins gathered this year (not on the savings), before the city pays
        // for its buildings with what is left.
        int tax = cityTax(c, c->resources[COINS] - savedcoins);
        c->resources[COINS] -= tax;
        taxes[c->faction] += tax;

        // Production from building and costs deductions.
        operateCityBuildings(c);

        // After the buildings: what they made this year counts, and they come first for a shared input.
        produceLuxury(c);

        // @NOTE: c->coresources[COINS] can be negative.

        // Peek the production queue.
        if (c->productionQueue.size()>0)
        {
            BuildableFactory *bf = c->productionQueue.front();

            // @FIXME: Allow to get all the required resources in a table and call the check with the list of the amount of
            //.  required resources so each factory can check its own rule.

            // Access bf and get the list of needed resources (just the ids)
            // load the number of resources available into a list
            // and check calling fullfilment(list) which will return the list of deductions.

            // If true, the list of pairs (resource, amount) will be used to deduct the resources from the city.

            std::vector<int> requiredResources = bf->getRequiredResources();

            std::unordered_map<int, Resource*> availableResources;
            for (int r_id : requiredResources)
            {
                availableResources[r_id] = new Resource{r_id, c->resources[r_id]};
            }

            std::vector<Resource*> consumedResources = bf->fullfillment(availableResources);
            if ( consumedResources.size() > 0)
            {
                for (Resource* r : consumedResources)
                {
                    c->resources[r->id] -= r->amount;          // Consume the resources and confirm the creation.
                }

                // Access the production queue from the city, build the latest thing in the queue and move forward with the next one
                c->productionQueue.pop();
                Buildable *b = bf->create();

                if (b->getType() == BuildableType::UNIT)
                {
                    Unit *unit = (Unit*)b;
                    unit->longitude = c->longitude;
                    unit->latitude = c->latitude;
                    unit->id = getNextUnitId();
                    unit->faction = c->faction;
                    unit->availablemoves = unit->getUnitMoves();

                    if (RIDERS.count(unit->getSubType()) && dee.verifyDep(cityContext(c->id), VETERAN_RIDER))
                    {
                        unit->veteranRider();
                    }

                    if (dee.verifyDep(cityContext(c->id), VETERAN_CODE))  // Set the code name as something that depends on the feature
                    {
                        unit->veteran();
                    }

                    units[unit->id] = unit;

                    c->reduceHeadCount(unit->getSize());
                }
                else
                {
                    Building *building = (Building*)b;
                    building->faction = c->faction;
                    c->buildings.push_back(building);

                    dee.regDep(cityContext(c->id), building->getPerkCodes());
                    updateGrowthFactor(c);

                    if (building->getSubType() == BUILDING_PALACE)
                        moveCapital(c);

                    message(year, c->faction, "City %s has built %s.",c->name,building->name);
                    // Only the faction the user is looking at hears its own cities building.
                    if (c->faction == coordinator.v_f_id)
                        built();
                }

                // After the new building and its perks: they count for what comes next.
                startNextProduction(c);
            }
        } else { // Reset resources if there is nothing to build.
            c->resources[SHIELDS] = 0;
            //message(year, c->faction, "City %s has nothing to build.",c->name);
        }
        capResources(c);
        
        // Balance city population according to available resources. The box (reserve + growth
        // part, City::getFoodReserve()) is full: the growth part becomes the new population point
        // and the reserve stays. A shortage eats the growth part first, so the reserve protects pop.
        if (c->resources[FOOD]>= getPopulationThresshold(c->getCityPop()))
        {
            int reserve = c->getFoodReserve();
            c->increaseCityPop();

            c->resources[FOOD] = reserve;

            c->assignWorkingTile();
        } else
        if (c->resources[FOOD]<0)  // Out of food, reduce population accordingly.
        {
            c->resources[FOOD] = 0;
            if (c->getCityPop()>1)
            {
                c->decreaseCityPop();
                c->deAssignWorkingTile();
            } else if (c->getCityPop() == 1)
            {
                // The city is abandoned.
                todelete.push_back(c->id);

                // @FIXME: When a city is captured with pop 1 it should be burned.
            }

        }

    }

    // The capital receives the taxes and pays the salaries of the units, into deficit if needed.
    // After the loop: every city has to send its tax first.
    for (auto& f : factions)
    {
        City* c = factionCapital(f->id);
        if (c == nullptr) continue;
        c->resources[COINS] += taxes[f->id] - salaries[f->id];
        printf("City %s\t\t\thas received %d in taxes and paid %d in salaries (Net in city %d).\n",c->name,taxes[f->id],salaries[f->id],c->resources[COINS]);
    }

    for(auto& cid:todelete)
    {
        City* c = cities[cid];
        // The city is abandoned.
        message(year, c->faction, "%s has been abandoned.",c->name);

        int f_id = c->faction;
        destroyCity(c);

        checkFactionLost(f_id);

        // @FIXME: Check the consistency of the map regarding that no deleted city should be still marked there
    }

    // ---- Culture -----------------------------------------------------------------------
    // After every city has converted its TRADE (and after abandoned cities are gone, so they
    // do not radiate): spend each city's CULTURE heating the land around it.
    spreadCulture();

    // --- Prosperity ----------------------------------------------------------------------
     for (auto& [k, c] : cities)
    {
        const float FACTOR = 0.01f;

        // @NOTE: This is very libertarian for the current times, deficit makes people unhappy.
        int deficit = std::abs( std::min(0, c->resources[COINS]) );

        // What makes people happy
        c->st -= (c->resources[LUXURY] * FACTOR);
        c->at -= (c->resources[LUXURY] * FACTOR);

        // What makes people poor and sad.
        c->st += (deficit * FACTOR);
        c->at += (c->getCityPop() * FACTOR);

        // Clamp the subsistence and affluence levels to the range [0.0, 1.0].
        c->st = std::max(0.0f, c->st);
        c->at = std::max(0.0f, c->at);

        c->st = std::min(1.0f, c->st);
        c->at = std::min(1.0f, c->at);

        // @NOTE: Ensure that the subsistence level does not exceed the affluence level.
        c->st = std::min( c->st, c->at);  

        printf("City %s\t\t\tst=%.2f, at=%.2f (luxury spent=%d) for faction %d.\n", c->name, c->st, c->at, c->resources[LUXURY], c->faction);


        // City gathered luxury from this year is consumed.
        c->resources[LUXURY] = 0;
    }   

    // ---- Research ----------------------------------------------------------------------
    // Every city's SCIENCE for the year is pooled per faction, poured into whatever that
    // faction currently has selected, and the city's counter cleared -- SCIENCE is spent on
    // research, not stockpiled in the city. Then the tech graph is stepped: anything that
    // fires is discovered and its dependency code registered, which is what makes the
    // buildables gated behind it appear.
    std::unordered_map<int,int> sciencePerFaction;
    for (auto& [k, c] : cities)
    {
        sciencePerFaction[c->faction] += c->resources[SCIENCE];

        printf("City %s\t\t\thas contributed %d science to faction %d.\n", c->name, c->resources[SCIENCE], c->faction);


        c->resources[SCIENCE] = 0;
    }

    for(auto& f:factions)
    {
        // A faction with no target yet (or one that just went stale because everything it led
        // to is known) is asked now, if it is a human one: the AIs choose in their own turn.
        chooseResearch(f->id);

        std::vector<int> discovered = techtree.advance(f->id, sciencePerFaction[f->id], dee);
        for (int id : discovered)
        {
            const Tech* t = techtree.graph(f->id).getTech(id);
            message(year, f->id, "Our scholars have discovered %s.", t != nullptr ? t->name.c_str() : "something");
        }

        // Every discovery widens the Frontier, so the faction decides again where ALL of its
        // science goes from here: the player is re-prompted. Science handed to
        // advance() before that is answered is banked by TechTree, not lost.
        if (!discovered.empty())
        {
            chooseResearch(f->id, true);

            // Only for the human: the AIs' discoveries are not told either.
            if (!f->autoPlayer)
                discovery();
        }
    }

    foundReligions(dee);

    for(auto& f:factions)
    {
        f->ready();
    }
}

// This is core of the game and does not depend on government's structure or policies.
void endOfYear_migrated()
{
    // @TODO: Migrate the rest of the end-of-year logic from endOfYear() to this function.
    year++;

    // Fog of war, once a turn: catches a unit that appeared without moving -- produced in a
    // city, unloaded from a ship, or restored from a savegame -- since the movement path
    // only reveals for units that actually moved.
    updateFogOfWar();

    for (auto& [k, u] : units)
    {
        // Units in movement debt (negative moves) recover one year of moves at a time
        // instead of getting the full refresh: crossing a tile that costs more than the
        // unit's moves-per-turn takes several turns.
        if (u->availablemoves < 0)
            u->availablemoves += u->getUnitMoves();
        else
            u->availablemoves = u->getUnitMoves();

        if (u->hasPendingMove() && u->availablemoves >= 0)
            completePendingMove(u);

        checkUnitMeetings(u);

    }

    foundReligions(dee);

    for(auto& f:factions)
    {
        f->ready();
    }    
}



int findNearbyEnemyFactionId(int unitId, int radius)
{
    // @FIXME: Check if this is really necessary....
    auto it = units.find(unitId);
    if (it == units.end() || it->second == nullptr)
    {
        return -1;
    }

    Unit* u = it->second;
    int targetFactionId = -1;

    int maxDistSq = (radius > 0) ? (radius * radius) : -1;
    int nearestDistSq = -1;

    for (auto& [otherUnitId, otherUnit] : units)
    {
        if (otherUnitId == unitId || otherUnit == nullptr)
        {
            continue;
        }

        if (otherUnit->faction == u->faction)
        {
            continue;
        }

        int dLat = otherUnit->latitude - u->latitude;
        int dLon = otherUnit->longitude - u->longitude;
        int distSq = (dLat * dLat + dLon * dLon);

        if (maxDistSq >= 0 && distSq > maxDistSq)
        {
            continue;
        }

        if (nearestDistSq < 0 || distSq < nearestDistSq)
        {
            nearestDistSq = distSq;
            targetFactionId = otherUnit->faction;
        }
    }

    return targetFactionId;
}

void activateUnit(Unit* u)
{
    coordinator.a_u_id = u->id;

    // Waking up a passenger in port takes it off the ship. At sea there is nowhere to go.
    if (map.cell(u->latitude,u->longitude).code == LAND)
        leaveShip(u);

    if (u->isFortified())
        u->packUp();

    if (u->isSentry())
        u->wakeUp();

    if (u->isWorking())
        u->completed();
}

bool noMoreMovementsLeft(int fid)
{
    bool nomore = true;
    for(auto& [k, u] : units) 
    {
        if (u->faction == fid && !u->isFortified() && !u->isSentry() && u->availablemoves>0)
        {
            nomore = false;
        }

    }
    return nomore;
}

void setUpFaction()
{

    //printf("Setting up faction %d - %s\n",coordinator.a_f_id,factions[coordinator.a_f_id]->name);
    coordinator.a_u_id=nextMovableUnitId(coordinator.a_f_id);

    reSetCities();

}

bool endOfTurnForAllFactions()
{
    for(auto& f:factions)
    {
        if (!f->isDone())
            return false;
    }
    return true;
}

// This function returns the next unit that can be moved.
int nextMovableUnitId(int f_id)
{
    Faction *faction = factions[f_id];

    std::vector<int> ids;
    for (auto& [k, u] : units) 
    {
        if (u->faction==f_id && u->availablemoves>0 && u->isSentry()==false && u->isFortified()==false && u->isDying()==false)
        {
            ids.push_back(u->id);
        }
    }

    if (ids.size()==0) return CONTROLLING_NONE;
    return ids[(faction->p)++ % ids.size()];
}

// ---- Movement ------------------------------------------------------------------------------

// Cost in movement points of moving from a tile onto an adjacent one (real coordinates):
// the bioma of the DESTINATION tile decides (initMovementCosts), unless the two tiles are
// connected by a road or a railroad, which override the terrain cost.
float travelCost(int fromlat, int fromlon, int tolat, int tolon)
{
    mapcell &from = map.cell(fromlat,fromlon);
    mapcell &to   = map.cell(tolat,tolon);

    if (from.hasRailroad() && to.hasRailroad())
        return RAILROAD_MOVEMENT_COST;

    if ((from.hasRoad() || from.hasRailroad()) && (to.hasRoad() || to.hasRailroad()))
        return ROAD_MOVEMENT_COST;

    // The bioma variants (grassland_w, ...) share the cost of their base bioma (high nibble).
    int basebioma = to.bioma & 0xf0;
    if (movementcosts.find(basebioma) != movementcosts.end())
        return movementcosts[basebioma];

    return 1.0f;
}

LandEntry evaluateLandEntry(int f_id, mapcell &cell)
{
    if (cell.isFreeLand() || cell.isOwnedBy(f_id))
        return LandEntry::ENTER_AND_CLAIM;

    int owner = cell.getOwnedBy();
    if (diplomacy[f_id][owner].landSeizure)
        return LandEntry::ENTER_AND_CLAIM;
    if (diplomacy[f_id][owner].openBorders)
        return LandEntry::ENTER;
    return LandEntry::BLOCKED;
}

// Execute a move that was left pending while the unit paid its movement debt.
// The map may have changed in the meantime, so the move is re-validated; if it is no
// longer possible the pending move is simply cancelled (the unit stays where it is).
void completePendingMove(Unit* unit)
{
    coordinate t = unit->getPendingMove();
    unit->clearPendingMove();

    if (!((map.cell(t.lat,t.lon).code==LAND && unit->getMovementType()==LANDTYPE) ||
        (map.cell(t.lat,t.lon).code==OCEAN && unit->getMovementType()==OCEANTYPE) ))
        return;

    LandEntry entry = evaluateLandEntry(unit->faction, map.cell(t.lat,t.lon));
    if (entry == LandEntry::BLOCKED)
        return;

    // A plain move cannot end on an enemy unit or an enemy city (combat and capture are
    // resolved by moveUnit at the moment the order is given, not here).
    for (Unit* u : unitsAt(t))
        if (u->faction != unit->faction)
            return;

    City* there = findCityAt(t.lat, t.lon);
    if (there != nullptr && there->faction != unit->faction)
        return;

    leaveShip(unit);
    map.cell(unit->latitude, unit->longitude).releaseOwner();
    unit->update(t.lat,t.lon);

    if (entry == LandEntry::ENTER_AND_CLAIM)
        map.cell(unit->latitude, unit->longitude).setOwnedBy(unit->faction);

    // endOfYear() runs updateFogOfWar() BEFORE completing pending moves, so a unit arriving
    // here has to reveal for itself or it stays blind until the following year.
    revealAround(unit);

    printf("Pending move completed: unit %d arrived at (%d,%d)\n", unit->id, t.lat, t.lon);
}

Unit* getDefender(int lat, int lon, int &numberofdefenders, int f_id)
{
    Unit* defender = nullptr;
    numberofdefenders = 0;
    for (Unit* u : unitsAt(coordinate(lat,lon)))
    {
        if (u->faction != f_id)
        {
            // At sea the ship defends, its passengers do not (they sink with it).
            if (map.cell(lat,lon).code == OCEAN && u->getMovementType() != OCEANTYPE)
                continue;

            // @NOTE: How to pick which defender.  This should be rule-based.
            defender = u;
            numberofdefenders++;
        }
    }

    return defender;
}

// Call it before deleting a unit: a ship takes its passengers down with it.  Docked in a city (a
// ship only enters its own) they are safe, they just get off.
static void sinkPassengers(Unit* unit)
{
    Ship* ship = dynamic_cast<Ship*>(unit);
    if (ship == nullptr)
        return;

    if (findCityAt(ship->latitude, ship->longitude) != nullptr)
    {
        while (Unit* passenger = ship->unboardUnit())
        {
            passenger->wakeUp();
            map.cell(passenger->latitude, passenger->longitude).setOwnedBy(passenger->faction);
        }
        return;
    }

    int lost = 1;       // The ship.
    while (Unit* passenger = ship->unboardUnit())
    {
        int id = passenger->id;
        units.erase(id);
        delete passenger;
        lost++;

        if (id == coordinator.a_u_id)
            coordinator.a_u_id = nextMovableUnitId(coordinator.a_f_id);
    }

    message(year, ship->faction, lost == 1 ? "%d unit has been lost." : "%d units have been lost.", lost);
    sink();
}

void cleanUnits()
{
    std::vector<int> unitstodelete;

    for(auto& [k, u] : units) 
    {
        if (u->isMarkedForDeletion())
        {
            unitstodelete.push_back(u->id);
        }
    }

    for(auto& uid:unitstodelete)
    {
        // It sank already, with its ship.
        if (units.find(uid) == units.end())
            continue;

        Unit* u = units[uid];
        int f_id = u->faction;

        sinkPassengers(u);
        leaveShip(u);       // Or the ship would keep a deleted passenger.
        map.cell(u->latitude, u->longitude).releaseOwner();

        units.erase(u->id);
        delete u;

        checkFactionLost(f_id);

        // The active unit can be a dying unit (killed in battle, erased here once its
        // animation completes): the id in the coordinator would go stale and any
        // units[a_u_id] access would insert a null pointer in the map (segfault in drawHUD).
        if (uid == coordinator.a_u_id)
            coordinator.a_u_id = nextMovableUnitId(coordinator.a_f_id);
    }
}


bool attack(Unit* attacker, int lat, int lon, bool &forceBreak)
{
    std::vector<int> unitstodelete;
    bool confirmed = false;

    // Find the enemy unit located there
    City* city = findCityAt(lat,lon);

    int numberofdefenders = 0;
    Unit *defender = getDefender(lat,lon,numberofdefenders,attacker->faction);

    // Attacking requires landSeizure with the defender's faction (README.md DefCon table):
    // an open-borders-only relation (trade agreement, coalition, vassalage) lets you walk in
    // but not fight.
    // @NOTE: The defender's faction, NOT the tile owner's: a unit that walked in under open borders
    //   stands as a guest on land that is not its own, and war must not make it untouchable.
    // getDefender() already skips our own units; our own city is no enemy either.
    int enemy = defender != nullptr ? defender->faction :
                (city != nullptr && city->faction != attacker->faction ? city->faction : -1);
    bool hostile = enemy != -1 && diplomacy[attacker->faction][enemy].landSeizure;

    if (hostile)
    {
        Unit *winner = nullptr;
        Unit *loser = nullptr;

        //assert(defender!=nullptr || !"Error: a tile is marked by owner but it does not belong to a city and there aren't any unit in it.");
        // Only against a unit or a city: empty hostile land is open to unarmed units (README.md DefCon table).
        if (attacker->getAttack() == 0 && (defender!=nullptr || city!=nullptr))
        {
            message(year, attacker->faction, "A %s cannot attack because it has no attack power.", attacker->name);
            forceBreak = true; // Do not keep processing the move, stop here.
            return false;
        }

        if (defender!=nullptr)
        {
            int chance = getRandomInteger(0,1);

            // Coordinate who wins the battle.
            if (defender->getDefense()>attacker->getAttack() || (defender->getDefense()==attacker->getAttack() && chance == 0) )
            {
                lose();
                winner = defender;
                loser = attacker;
            }
            else if (defender->getDefense()<attacker->getAttack() || (defender->getDefense()==attacker->getAttack() && chance == 1))
            {
                win();
                winner = attacker;
                loser = defender;
            }

            // @NOTE: Eventually we can have a draw, a stalemate, or a retreat.
        }
        else
        {
            return false;
        }

        if (winner == attacker && attacker->getMovementType() == OCEANTYPE && map.cell(lat,lon).code == LAND)
        {
            // A ship fires from the sea: it never moves into the land tile, nor do its passengers.
            attacker->availablemoves--;

            loser->destroy();
            confirmed = true;
        }
        else
        if (winner == attacker && city == nullptr && numberofdefenders==1)
        {
            // The attacker wins, move forward capturing the new tile.
            leaveShip(attacker);
            map.cell(attacker->latitude, attacker->longitude).releaseOwner();

            // Confirm the change
            attacker->update(lat,lon);

            map.cell(attacker->latitude, attacker->longitude).setOwnedBy(attacker->faction);

            attacker->availablemoves=0;

            loser->destroy();
            confirmed = true;
        }
        else
        if (winner == attacker && (city != nullptr || numberofdefenders>1) )
        {
            // Move forward, do not confirm it and go back.
            attacker->update(lat,lon);

            attacker->availablemoves--;

            attacker->goBackOnCompletion();

            loser->destroy();
            confirmed = true;
        } else
        if (winner == defender)
        {
            leaveShip(attacker);
            map.cell(attacker->latitude, attacker->longitude).releaseOwner();

            attacker->availablemoves=0;

            attacker->update(lat,lon);
            coordinator.a_u_id = nextMovableUnitId(coordinator.a_f_id);

            attacker->markForDeletion();
            confirmed = true;
        }


    }   

    return confirmed;
}


bool ruthless = false;

void destroyCity(City* c)
{
    // Every tile the city works goes back to free land, its own tile last.
    for (int lat = -3; lat <= 3; lat++)
        for (int lon = -3; lon <= 3; lon++)
            c->deAssignTile(coordinate(lat, lon));
    c->setCityPop(0);
    map.cell(c->latitude, c->longitude).releaseCityOwnership();  // The removing of the 0,0 tile.
    cities.erase(c->id);
    delete c;
}

bool captureCity(Unit* invader, int lat, int lon, bool &forceBreak)
{
    // A naval unit cannot occupy or capture a land city -- it has no way to hold ground.
    // (Ship now shares the Unit/Transport interface, so without this guard an armed
    // Trireme/Galleon moving onto an undefended enemy city tile would "capture" it.)
    // A defended enemy city is still left to attack() below, so ships can bombard.
    if (invader->getMovementType() == OCEANTYPE)
        return false;

    // Move into an empty city.
    if (map.cell(lat,lon).belongsToCity())
    {
        // Find the city located there
        City *city = findCityAt(lat,lon);

        if (city!=nullptr)
        {
            // Capturing requires landSeizure with the city's faction (README.md DefCon
            // table), same as attack().
            bool hostile = city->faction != invader->faction &&
                           diplomacy[invader->faction][city->faction].landSeizure;

            // Check if the city is not defended.
            if (hostile && !city->isDefendedCity())
            {

                if (invader->getAttack() == 0)
                {
                    message(year, invader->faction, "A %s cannot invade because it has no attack power.", invader->name);
                    forceBreak = true; // Do not keep processing the move, stop here.
                    return false;
                }

                leaveShip(invader);
                map.cell(invader->latitude, invader->longitude).releaseOwner();

                invader->update(lat,lon);

                map.cell(invader->latitude, invader->longitude).setOwnedBy(invader->faction);

                invader->availablemoves=0;   

                // Perhaps we should do some form of cleaning first, and a reassignment.
                city->reAssignWorkingTiles(invader->faction);
                std::set<int> losers = { city->faction };
                city->faction = invader->faction;
                city->setDefense();

                // The faction that lost it has no capital until it builds a Palace somewhere else.
                if (city->isCapitalCity())
                    loseCapital(city);

                // Units caught inside the city could not defend it (or it would not have been
                // captured): they are captured too and flip to the conquering faction.
                for (Unit* u : unitsAt(coordinate(lat,lon)))
                {
                    if (u->faction != invader->faction)
                    {
                        losers.insert(u->faction);
                        u->faction = invader->faction;
                        u->availablemoves = 0;
                        message(year, invader->faction, "A %s in %s has been captured by %s.", u->name, city->name, factions[invader->faction]->name);
                    }
                }

                march();
                if (ruthless)
                {
                    // /ruthless: the city is razed whatever its population; the invader keeps the tile.
                    message(year, invader->faction, "City %s has been destroyed by %s.", city->name, factions[invader->faction]->name);
                    destroyCity(city);
                    map.cell(lat,lon).setOwnedBy(invader->faction);
                }
                else
                    message(year, invader->faction, "City %s has been conquered by %s. %d pieces plundered.",city->name, factions[invader->faction]->name, city->resources[COINS]);  

                for (int f_id : losers)
                    checkFactionLost(f_id);

                // @FIXME: We may loose some coins here.  I am just capturing everything.
                printf("Capture City Condition\n");
                return true;    
            }
        }
    }   

    return false; 
}


bool canTradeWith(int faction, City* city)
{
    return city != nullptr && city->faction != faction && diplomacy[faction][city->faction].status >= PEACE;
}

// A Transport (Wagon/Trireme/Galleon) of any faction moving onto another faction's city tile,
// with that faction at PEACE or better (DiplomaticStatus >= PEACE): opens the trade with that
// city (Transport::tradecityid) instead of moving/docking/capturing. The borders do not matter:
// it never enters. A human also gets the commerce screen, which only shows that trade. Same shape as captureCity()/attack()
// in the moveUnit() chain -- returns true when it handled the move. The transport stays
// where it is (a foreign city tile is not ours to stand on) and just spends its move.
bool engageTrade(Unit* unit, int lat, int lon)
{
    Transport* transport = dynamic_cast<Transport*>(unit);
    if (transport == nullptr)
        return false;
    if (!map.cell(lat,lon).belongsToCity())
        return false;

    City* city = findCityAt(lat,lon);
    if (!canTradeWith(unit->faction, city))
        return false;

    unit->availablemoves = 0;
    transport->tradecityid = city->id;

    if (!factions[unit->faction]->autoPlayer)
    {
        controller.view = 4;             // commerce screen (drawScene / processMouse)
        controller.cityid = city->id;
        controller.tradeunitid = unit->id;
    }

    message(year, unit->faction, "A %s opens trade with %s.", unit->name, city->name);
    return true;
}

bool moveOntoNavalUnit(Unit* passenger, Ship* navalunit, int lat, int lon)
{
    if (navalunit!=nullptr)
    {
        // A plain (Shippable*) cast here would be a C-style cast between unrelated types
        // (Unit does not inherit Shippable) -- it compiles down to reinterpret_cast, which
        // does NOT adjust for the passenger's actual Unit/Shippable subobject offsets and
        // produces a corrupt pointer at runtime. dynamic_cast is the only safe cross-cast,
        // and it can legitimately fail here (e.g. a Trireme/Galley/Wagon passenger, none of
        // which implement Shippable) -- board() must not be called with a null passenger.
        Shippable* shippablepassenger = dynamic_cast<Shippable*>(passenger);
        if (shippablepassenger!=nullptr && navalunit->board(shippablepassenger))
        {
            map.cell(passenger->latitude, passenger->longitude).releaseOwner();

            passenger->update(lat,lon);
            passenger->sentry();

            // @FIXME: Check what is the meaning of this here....
            //map.cell(passenger->latitude, passenger->longitude).setOwnedBy(passenger->faction);

            passenger->availablemoves=0;

            printf("Move onto naval unit condition\n");
            return true;
        } 
        else
        {
            printf("The boat is full.\n");
            return false;
        }
    }

    return false;
}

bool land(Unit* navalunit, int lat, int lon)
{
    // Chek if navalunit is actually a boat, and that we are moving towards a place where is land.
    if (map.cell(lat,lon).code == LAND)
    {
        if(Ship* trireme = dynamic_cast<Ship*>(units[coordinator.a_u_id]))
        {
            // Same rule as walking in (SPEC.md DefCon table): at war the coast of the enemy can be invaded.
            LandEntry entry = evaluateLandEntry(navalunit->faction, map.cell(lat,lon));
            if (entry == LandEntry::BLOCKED || findCityAt(lat,lon) != nullptr)
                return false;

            // Nobody lands on top of an enemy unit: that is a combat.
            for (Unit* u : unitsAt(coordinate(lat,lon)))
                if (u->faction != navalunit->faction && diplomacy[navalunit->faction][u->faction].landSeizure)
                    return false;

            // unboardUnit() (not unboard()) skips over any resource cargo (Commodity/MfgGood)
            // aboard -- only an actual passenger Unit disembarks here; cargo stays aboard
            // until explicitly unloaded through the city UI.
            // @NOTE: The passenger released its tile when it boarded: the one under the ship is the ship's.
            if (Unit* passenger = trireme->unboardUnit())
            {
                passenger->wakeUp();
                passenger->update(lat,lon);

                if (entry == LandEntry::ENTER_AND_CLAIM)
                    map.cell(passenger->latitude, passenger->longitude).setOwnedBy(passenger->faction);

                passenger->availablemoves=0;

                printf("Units Landed condition\n");
                return true;
            }
        }
    }

    return false;

} 

// A naval unit entering a city of its OWN faction: the ship docks on the city tile and
// everything it is shipping is unboarded and awakened (enemy cities go through captureCity).
bool dockInCity(Unit* navalunit, int lat, int lon)
{
    if (navalunit->getMovementType()!=OCEANTYPE || map.cell(lat,lon).code != LAND || !map.cell(lat,lon).belongsToCity())
        return false;

    City* city = findCityAt(lat,lon);

    if (city==nullptr || city->faction != navalunit->faction)
        return false;

    if (Ship* trireme = dynamic_cast<Ship*>(navalunit))
    {
        map.cell(trireme->latitude, trireme->longitude).releaseOwner();

        // Trireme::update also moves the passengers onto the city tile.
        trireme->update(lat,lon);

        map.cell(trireme->latitude, trireme->longitude).setOwnedBy(trireme->faction);

        trireme->availablemoves--;

        // unboardUnit() (not unboard()) only ever removes an actual passenger Unit -- any
        // resource cargo (Commodity/MfgGood) stays aboard the docked ship until explicitly
        // unloaded through the city UI, instead of being silently ejected and lost here.
        while (Unit* passenger = trireme->unboardUnit())
        {
            passenger->wakeUp();

            map.cell(passenger->latitude, passenger->longitude).setOwnedBy(passenger->faction);

            passenger->availablemoves=0;
        }

        printf("Dock in city condition\n");
        return true;
    }

    return false;
}

Ship* findShipToBoard(Unit* passenger, int lat, int lon)
{
    // A ship or a wagon cannot be carried.
    if (dynamic_cast<Shippable*>(passenger) == nullptr)
        return nullptr;

    for (Unit* u : unitsAt(coordinate(lat,lon)))
    {
        Ship* ship = dynamic_cast<Ship*>(u);
        if (ship != nullptr &&
            u->faction == passenger->faction && ship->manifest() < ship->capacity())
            return ship;
    }
    return nullptr;
}

Ship* shipCarrying(Unit* unit)
{
    for (auto& [k, u] : units)
        if (Ship* ship = dynamic_cast<Ship*>(u))
            for (Shippable* s : ship->getCargo())
                if (dynamic_cast<Unit*>(s) == unit)
                    return ship;
    return nullptr;
}

void leaveShip(Unit* unit)
{
    Ship* ship = shipCarrying(unit);
    if (ship == nullptr)
        return;

    // @NOTE: Not removeCargo(id): a resource stack can have the same id as a unit. Everything goes
    // out and back in, in the same order, except the unit.
    for (int n = ship->manifest(); n > 0; n--)
    {
        Shippable* s = ship->unboard();
        if (dynamic_cast<Unit*>(s) != unit)
            ship->board(s);
    }

    // Boarding released the tile, now the unit stands on it again.
    map.cell(unit->latitude, unit->longitude).setOwnedBy(unit->faction);
}

bool moveForward(Unit* unit, int lat, int lon)
{
    // @FIXME: I am checking consistency again here...
    if (!((map.cell(lat,lon).code==LAND && unit->getMovementType()==LANDTYPE) || 
        (map.cell(lat,lon).code==OCEAN && unit->getMovementType()==OCEANTYPE) ))
    {
        return false;
    }

    LandEntry entry = evaluateLandEntry(unit->faction, map.cell(lat,lon));

    if (entry == LandEntry::BLOCKED)
    {
        if (!factions[coordinator.a_f_id]->autoPlayer)
            blocked();
        return false;
    }

    // March into a new tile (only allows movement in the tiles that I own @FIXME)
    {
        float cost = travelCost(unit->latitude, unit->longitude, lat, lon);

        if (cost > unit->availablemoves)
        {
            // The tile costs more than the unit has: the unit stays, goes into movement
            // DEBT (availablemoves negative) and the move completes at the endOfYear
            // refresh once availablemoves recovers to >= 0.
            unit->availablemoves -= cost;
            unit->setPendingMove(coordinate(lat,lon));

            printf("Pending move condition: cost %.2f, moves left %.2f\n", cost, unit->availablemoves);
            return true;
        }

        leaveShip(unit);        // A passenger that walks off its ship.
        map.cell(unit->latitude, unit->longitude).releaseOwner();

        // Normal, regular movement....
        unit->update(lat,lon);

        unit->availablemoves -= cost;

        if (entry == LandEntry::ENTER_AND_CLAIM)
            map.cell(unit->latitude, unit->longitude).setOwnedBy(unit->faction);

        printf("Move forward condition\n");
        return true;

    }


}

// Lat, lon are expressed in real map units.
void moveUnit(Unit* unit, int lat, int lon)
{
    assert(map.inWorld(lat,lon) || !"moveUnit(): the target is not a World Model coordinate");
    if (unit->availablemoves>0)
    {
        // Moving on ends the trade it had open.
        if (Transport* transport = dynamic_cast<Transport*>(unit))
            transport->tradecityid = -1;

        // A ship at sea is boarded by stepping onto it. One docked in a city is not: entering the
        // city is just that, and boarding there takes its own order (BoardShipOrder).
        Ship* navalunit = (map.cell(lat,lon).code==OCEAN) ? findShipToBoard(unit,lat,lon) : nullptr;


        // @NOTE: moving into a ship
        if ((map.cell(lat,lon).code==LAND && unit->getMovementType()==LANDTYPE) || 
            (map.cell(lat,lon).code==OCEAN && navalunit!=nullptr) ||
            (map.cell(lat,lon).code==OCEAN && unit->getMovementType()==OCEANTYPE) || 
            (map.cell(lat,lon).code==LAND && unit->getMovementType()==OCEANTYPE)) // Allow ocean units to land
        {
            bool forceBreak = false;
            bool handled =
                land(unit,lat,lon) ||
                dockInCity(unit,lat,lon) ||
                moveOntoNavalUnit(unit, navalunit,lat,lon) ||
                engageTrade(unit,lat,lon) ||
                captureCity(unit,lat,lon, forceBreak) ||
                (!forceBreak && attack(unit,lat,lon, forceBreak)) ||
                (!forceBreak && moveForward(unit,lat,lon));

            // Whatever the move turned out to be -- a step, a landing, boarding a ship,
            // taking a city -- the unit is somewhere new, so it sees somewhere new.
            if (handled)
                revealAround(unit);

            if (!handled)
            {
                // @NOTE: Here it means that for some reason the unit cannot move to the target tile.
                printf("Unit %d cannot move to (%d,%d)\n", unit->id, lat, lon);

                // The step was refused: drop the GoTo, or it would be tried again on every tick.
                unit->resetGoTo();

                // An AUTOMATED unit whose move is impossible -- blocked by an enemy city or
                // unit it cannot fight through (Settlers never attack), diplomacy, etc. --
                // must not keep re-issuing the exact same blocked step every tick (the game
                // then looks frozen). Drop its moves so switchUnitIfNoMovesLeft()
                // advances to the next unit and the AI re-plans from scratch next turn.
                if (factions.has(unit->faction) &&
                    factions[unit->faction]->autoPlayer)
                {
                    unit->availablemoves = 0;
                }
            }

        } else
        {
            factions[coordinator.a_f_id]->blinkingrate = 10;
            if (!factions[coordinator.a_f_id]->autoPlayer) blocked();  // @FIXME: differentiate between controlling unit and activeunit (active is what i am currently using indeed)
        }
    }
}

void switchUnitIfNoMovesLeft()
{
    if (coordinator.a_u_id != CONTROLLING_NONE)
        if (units.find(coordinator.a_u_id)!=units.end())
            if (units[coordinator.a_u_id]->availablemoves<=0)   // <=: movement debt is negative
            {
                int cid = nextMovableUnitId(coordinator.a_f_id);
                if (cid != CONTROLLING_NONE)
                {
                    coordinator.a_u_id = cid;
                }
                else
                {
                    coordinator.endofturn = true;
                }
            }
}

// ---- Commands --------------------------------------------------------------------------------

// Ask a human faction where its SCIENCE should go next, with the controller.query selector: one
// option per Frontier technology (at the start of a game that is only "Language", so the
// dialog opens with a single option -- it widens as the Frontier does). An autoPlayer faction is
// never asked: its AI sends its own SetResearchTargetOrder, in its turn.
//
// Normally a no-op while the faction still has a valid target. `force` asks anyway: every
// discovery widens the Frontier, so the player is re-prompted after one to decide where the
// science goes now. Either way there is nothing to ask once the Frontier is empty.
void chooseResearch(int factionId, bool force)
{
    if (factionId < 0 || factionId >= techtree.factionCount())
        return;
    if (!force && !techtree.needsResearchTarget(factionId))
        return;
    if (techtree.graph(factionId).getFrontier().empty())
        return;

    if (factions[factionId]->autoPlayer)
        return;

    // Only one modal dialog fits on screen; if something else is already asking, the science of
    // this year is banked and the player is asked again next year.
    if (controller.query.active)
        return;

    std::vector<int> choices = techtree.graph(factionId).getFrontierOrdered();
    if (choices.empty())
        return;

    std::vector<std::string> options;
    for (int id : choices)
    {
        const Tech* t = techtree.graph(factionId).getTech(id);
        options.push_back(t != nullptr ? t->name : std::string("?"));
    }

    controller.query.active  = true;
    controller.query.message = "Our scholars await your direction. Which of the areas we know should we invest in?";
    controller.query.options = options;
    // The answer only PUSHES: what a faction researches is model state, so it is set in
    // processCommandOrders() like every other change rather than from a UI callback. The
    // index is resolved to a technology id here, where the list that produced it lives.
    controller.query.selected = [factionId, choices](int i)
    {
        if (i < 0 || i >= (int)choices.size())
            return;

        CommandOrder co;
        co.command = Command::SetResearchTargetOrder;
        co.parameters.factionid = factionId;
        co.parameters.techid    = choices[i];
        coordinator.push(co);
    };
}

void askTreaty(int from, int to)
{
    int offered = diplomacy[from][to].offered;

    // @NOTE: Guarded: a faction of a test world may have no song.
    if (factions[from]->song) factions[from]->song();

    // Any status up to the one offered: accepting less is what the handshake would agree on.
    std::vector<int> answers;
    std::vector<std::string> options;
    for (int status = offered; status >= CEASEFIRE; status--)
    {
        answers.push_back(status);
        options.push_back(statusName(status));
    }
    answers.push_back(NO_CONTACT);
    options.push_back("Refuse.");

    controller.query.active  = true;
    controller.query.message = std::string("An emissary from ") + factions[from]->name + " offers you " + statusName(offered) + ". What do you accept?";
    controller.query.options = options;
    controller.query.selected = [from, to, answers](int i)
    {
        CommandOrder co;
        co.command = Command::OfferTreatyOrder;
        co.parameters.factionid       = to;
        co.parameters.targetfactionid = from;
        co.parameters.status          = answers[i];
        coordinator.push(co);
    };
}

// Moves the relation of two factions to a new status, tells both and plays the sound.
static void changeStatus(int a, int b, int status)
{
    diplomacy[a][b].setStatus(status);

    char msg[256];
    if (status == PEACE)
        snprintf(msg, sizeof(msg), "%s have declared peace with %s.", factions[a]->name, factions[b]->name);
    else if (status == FOE)
        snprintf(msg, sizeof(msg), "%s are at WAR with %s.", factions[a]->name, factions[b]->name);
    else
        snprintf(msg, sizeof(msg), "%s and %s have agreed: %s.", factions[a]->name, factions[b]->name, statusName(status));

    message(year, a, "%s", msg);
    message(year, b, "%s", msg);

    if (status == FOE) war();
    else peace();
}

// A boarded Resource stack of `resourceid` aboard `transport` that still has room (< 100
// units) to top up -- or nullptr if every stack of that type already aboard is full (or
// there is none yet), meaning the caller needs a NEW cargo slot instead. Transport::findCargo
// only ever returns ONE (the first) matching stack, which isn't enough once a Transport can
// carry several separate stacks of the same resource (each capped at 100) -- see
// LoadCargoOrder/BuyResourceOrder below.
static Resource* findToppableCargo(Transport* transport, int resourceid)
{
    for (Shippable* s : transport->getCargo())
    {
        if (s->getId() != resourceid) continue;
        if (Resource* r = dynamic_cast<Resource*>(s))
            if (r->amount < 100)
                return r;
    }
    return nullptr;
}

// The Transport a cargo order addresses, or nullptr: it must belong to the faction that gives
// the order, and the resource must be a commodity or a manufactured good (never coins or food).
static Transport* orderedTransport(const CommandOrder& co)
{
    Unit* unit = units[co.parameters.spawnid];
    Transport* transport = dynamic_cast<Transport*>(unit);
    bool shippable = std::count(std::begin(ALL_COMMODITIES_AND_MFGGOODS), std::end(ALL_COMMODITIES_AND_MFGGOODS), co.parameters.resourceid) > 0;
    if (transport == nullptr || unit->faction != co.parameters.factionid || !shippable)
    {
        printf("Faction %d cannot move resource 0x%x with unit %d.\n", co.parameters.factionid, co.parameters.resourceid, unit->id);
        return nullptr;
    }
    return transport;
}

// The city to load from / unload into: one of the faction's own, where the Transport is.
static City* cargoCity(const CommandOrder& co)
{
    Unit* unit = units[co.parameters.spawnid];
    City* city = findCityAt(unit->latitude, unit->longitude);
    if (city == nullptr || city->id != co.parameters.cityid || city->faction != unit->faction)
    {
        printf("Unit %d is not in city %d, or it is not its own.\n", unit->id, co.parameters.cityid);
        return nullptr;
    }
    return city;
}

// The city to buy from / sell to: the one the Transport has an open trade with, still at peace.
static City* tradeCity(const CommandOrder& co, Transport* transport)
{
    auto it = cities.find(co.parameters.cityid);
    if (it == cities.end() || transport->tradecityid != co.parameters.cityid || !canTradeWith(co.parameters.factionid, it->second))
    {
        printf("Unit %d has no open trade with city %d.\n", co.parameters.spawnid, co.parameters.cityid);
        return nullptr;
    }
    return it->second;
}

// How many units the order asks for: one stack at most, 0 is a whole one.
static int requestedQuantity(const CommandOrder& co)
{
    return co.parameters.quantity == 0 ? 100 : std::min(100, co.parameters.quantity);
}

// Some improvements can only be built by a faction that knows their technology (SPEC.md Improvements).
bool knowsImprovement(int factionid, int improvement)
{
    switch (improvement)
    {
        case IRRIGATION: return dee.verifyDep(factionContext(factionid), TECH_AGRICULTURE);
        case MINE:       return dee.verifyDep(factionContext(factionid), TECH_MINING);
        case RAILROAD:   return dee.verifyDep(factionContext(factionid), TECH_RAILROAD);
        default:         return true;
    }
}

// See engine.h.  Verbatim from bunmei.
bool tileHasWaterOasisOrIrrigationNearby(int lat, int lon)
{
    // World Model steps, never the Map Screen Model: lat/lon here are the worker's World
    // coordinates; with the view offset irrigation was once refused next to a river whenever
    // the player had scrolled the map.
    mapcell neighbours[4] = { map.cell(map.worldStep(lat,lon,-1,0)), map.cell(map.worldStep(lat,lon,1,0)),
                              map.cell(map.worldStep(lat,lon,0,1)), map.cell(map.worldStep(lat,lon,0,-1)) };

    for (auto &n : neighbours)
    {
        if ((n.bioma & 0xf0) == RIVER) return true;
        if (n.bioma == RIVER_MOUTH_W || n.bioma == RIVER_MOUTH_S || n.bioma == RIVER_MOUTH_E || n.bioma == RIVER_MOUTH_N) return true;
        if (n.bioma == LAKE) return true;
        if (n.resource == OASIS) return true;
        if (n.hasIrrigation()) return true;
    }

    // A city with CITY_TILE_IRRIGATION (an Aqueduct) is a water source for its own tile and the 4 around it.
    coordinate around[5] = { {lat,lon}, map.worldStep(lat,lon,-1,0), map.worldStep(lat,lon,1,0),
                             map.worldStep(lat,lon,0,1), map.worldStep(lat,lon,0,-1) };
    for (auto &t : around)
    {
        City *c = findCityAt(t.lat, t.lon);
        if (c && dee.verifyDep(cityContext(c->id), CITY_TILE_IRRIGATION)) return true;
    }

    return false;
}

void processCommandOrders()
{
  while (!coordinator.empty())
  {
    CommandOrder co = coordinator.pop();
    if (record) recordCommandOrder(co);

    // The one door through which coordinates come into the engine (keys, clicks, AIs, remote
    // players): an order outside the World Model (mapmodel.h) means nothing and is refused here.
    // Orders without coordinates carry (0,0), which is always in the world.
    if (!map.inWorld(co.parameters.latitude, co.parameters.longitude))
    {
        printf("Order %d refused: (%d,%d) is not a World Model coordinate.\n", (int)co.command, co.parameters.latitude, co.parameters.longitude);
        continue;
    }

    if (co.command == Command::MoveUnitTo)
    {
        if (units.find(co.parameters.spawnid) != units.end())
        {
            printf("Lat %d Lon %d  -> (%d,%d) Land %d  Bioma  %x  \n",units[co.parameters.spawnid]->latitude,units[co.parameters.spawnid]->longitude, co.parameters.latitude,co.parameters.longitude, map.cell(co.parameters.latitude,co.parameters.longitude).code, map.cell(co.parameters.latitude,co.parameters.longitude).bioma);

            // Now move the unit if it is possible.
            moveUnit(units[co.parameters.spawnid],co.parameters.latitude,co.parameters.longitude);

            switchUnitIfNoMovesLeft();
        }
    }

    // Finalize commands apply to a TILE (carried in co.parameters), not the active unit:
    // by the time processWork() pushes one, the working unit's moves are already zeroed
    // and coordinator.a_u_id may already have moved on, so these run before the unit guard below.
    if (co.command == Command::BuildRoad)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildRoad();
        continue;
    }
    if (co.command == Command::BuildMine)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildMine();
        continue;
    }
    if (co.command == Command::BuildIrrigation)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildIrrigation();
        continue;
    }
    if (co.command == Command::BuildRailroad)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildRailroad();
        continue;
    }
    if (co.command == Command::BuildQuarry)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildQuarry();
        continue;
    }
    if (co.command == Command::BuildCamp)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildCamp();
        continue;
    }
    if (co.command == Command::BuildDerrick)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildDerrick();
        continue;
    }
    if (co.command == Command::BuildPlantation)
    {
        map.cell(co.parameters.latitude, co.parameters.longitude).buildPlantation();
        continue;
    }
    if (co.command == Command::BuildClean)
    {
        cleanTile(map, co.parameters.latitude, co.parameters.longitude);
        continue;
    }
    if (co.command == Command::AssignWorkTileOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit, same as the tile
        // commands above -- must run before the active-unit guard below.
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt != cities.end())
            cityIt->second->assignWorkingTile(coordinate(co.parameters.latitude, co.parameters.longitude));
        continue;
    }
    if (co.command == Command::AssignTileOrder || co.command == Command::DeAssignTileOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit, same as the tile
        // commands above -- must run before the active-unit guard below. Both are no-ops
        // when the outcome they ask for already holds (City::assignTile/deAssignTile), so
        // nothing here needs to know the tile's current state.
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt != cities.end())
        {
            coordinate tile(co.parameters.latitude, co.parameters.longitude);
            City* city = cityIt->second;

            bool changed = (co.command == Command::AssignTileOrder)
                         ? city->assignTile(tile)
                         : city->deAssignTile(tile);

            printf("%s tile (%d,%d) of city %s: %s\n",
                   co.command == Command::AssignTileOrder ? "Assign" : "Deassign",
                   tile.lat, tile.lon, city->name, changed ? "done" : "no change");
        }
        continue;
    }
    if (co.command == Command::DeAssignWorkTileOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit, same as the tile
        // commands above -- must run before the active-unit guard below. No tile is named:
        // the city itself picks which surplus tile to give up (see the enum comment).
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt != cities.end())
            cityIt->second->deAssignWorkingTile();
        continue;
    }
    if (co.command == Command::SetResourceUsageOrder)
    {
        // Addresses a CITY (parameters.cityid) -- before the unit guard. Only its own faction,
        // and only a resource the city knows (find: [] would insert the unknown id).
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt != cities.end() && cityIt->second->faction == co.parameters.factionid)
        {
            auto use = cityIt->second->useresource.find(co.parameters.resourceid);
            if (use != cityIt->second->useresource.end())
                use->second = co.parameters.enabled;
        }
        continue;
    }
    if (co.command == Command::ChangeProductionOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit -- before the unit guard.
        //
        // The city's OWN buildable list is the authority on what it may build: a name that is
        // not in it is refused outright, which is the check that makes a name safe to accept
        // from a caller. Nothing else here trusts the sender.
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt == cities.end())
        {
            printf("ChangeProductionOrder: city %d does not exist.\n", co.parameters.cityid);
            continue;
        }

        City* city = cityIt->second;

        // The city's OWN buildable list is the authority: an id the registry knows but this
        // city cannot currently build (wrong tech, a building it already has) is refused just
        // the same as an id that does not exist at all.
        BuildableFactory* chosen = nullptr;
        for (BuildableFactory* bf : city->buildable)
            if (bf->getId() == co.parameters.selectedbuildableid)
            {
                chosen = bf;
                break;
            }

        if (chosen == nullptr)
        {
            printf("ChangeProductionOrder: %s cannot build buildable id %d.\n",
                   city->name, co.parameters.selectedbuildableid);
            continue;
        }

        // Replaces the whole queue: AddProductionOrder is the one that appends.
        while (!city->productionQueue.empty()) city->productionQueue.pop();
        city->productionQueue.push(chosen);

        message(year, city->faction, "%s is now building %s.", city->name, chosen->name);
        continue;
    }
    if (co.command == Command::AddProductionOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit -- before the unit guard.
        // Whether the city can build it is only checked when its turn comes (startNextProduction()).
        auto cityIt = cities.find(co.parameters.cityid);
        BuildableFactory* chosen = buildableFactoryById(co.parameters.selectedbuildableid);
        if (cityIt == cities.end() || chosen == nullptr)
        {
            printf("AddProductionOrder: no city %d or no buildable id %d.\n",
                   co.parameters.cityid, co.parameters.selectedbuildableid);
            continue;
        }

        City* city = cityIt->second;
        city->productionQueue.push(chosen);

        if (city->productionQueue.size() == 1)
            startNextProduction(city);          // Nothing was being built: its turn is now.
        else
            message(year, city->faction, "%s will build %s later.", city->name, chosen->name);
        continue;
    }
    if (co.command == Command::PopulateBuildableOrder)
    {
        // Addresses a CITY (parameters.cityid), not the active unit, same as the tile
        // commands above -- must run before the active-unit guard below.
        auto cityIt = cities.find(co.parameters.cityid);
        if (cityIt != cities.end())
        {
            cityIt->second->buildable.clear(); //@TODO: Add all the checks to see what can be built based on science and resources.
            populateCityBuildables(cityIt->second);
        }
        continue;
    }

    if (co.command == Command::NewFactionOrder)
    {
        // Addresses no unit -- before the unit guard below. A civilization that is not in
        // play right now (a lost one may return this way, under a new id).
        std::vector<int> candidates;
        for (int d = 0; d < numberOfFactionDefinitions(); d++)
        {
            bool inplay = false;
            for (auto& f : factions)
                if (f->definition == d)
                    inplay = true;
            if (!inplay)
                candidates.push_back(d);
        }
        int definition = candidates.empty()
                            ? getRandomInteger(0, numberOfFactionDefinitions() - 1)
                            : candidates[getRandomInteger(0, (int)candidates.size() - 1)];

        // A land tile nobody holds and nothing stands on.
        bool found = false;
        coordinate start(0,0);
        for (coordinate c : pickFactionStartTiles(100))
        {
            if (!map.cell(c.lat, c.lon).isFreeLand() || findCityAt(c.lat, c.lon) != nullptr)
                continue;
            if (!unitsAt(c).empty())
                continue;
            start = c;
            found = true;
            break;
        }
        if (!found)
        {
            printf("NewFactionOrder: no free land for a new civilization.\n");
            continue;
        }

        Faction* f = createFaction(definition);
        int id = factions.push_back(f);

        // The per-id tables follow the new id: ids are continuous, so each one grows by a row.
        growDiplomacy(diplomacy, factions.nextId());
        addFactionTechnologies(techtree, id, dee);
        setGovernment(f, GOVERNMENT_DESPOTISM, dee);
        registerCivilization(f);

        placeFactionUnits(f, start);
        for (auto& [k, u] : units)
            if (u->faction == id)
                revealAround(u);

        for (auto& g : factions)
            message(year, g->id, "Travellers report of a new nation under the sun: the %s.", f->name);
        welcomeFaction(f);
        continue;
    }

    if (co.command == Command::RemoveFactionOrder)
    {
        // Addresses a FACTION -- before the unit guard below.
        const int id = co.parameters.factionid;
        if (!factions.has(id) || !factionIsLost(id))
        {
            printf("RemoveFactionOrder: faction %d does not exist or is not lost.\n", id);
            continue;
        }
        if (factions.size() == 1)
        {
            printf("RemoveFactionOrder: faction %d is the last one, it stays.\n", id);
            continue;
        }

        Faction* f = factions[id];

        // Land it still holds goes free: nobody is left to hold it, or to draw it.
        for (int lat = map.minlat; lat < map.maxlat; lat++)
            for (int lon = map.minlon; lon < map.maxlon; lon++)
            {
                mapcell &cell = map.cell(lat, lon);
                if (cell.isOwnedBy(id))
                {
                    cell.f_id_owner = FREE_LAND;
                    cell.owners = 0;
                    cell.c_id_owner = UNASSIGNED_LAND;
                }
            }

        for (auto& g : factions)
            message(year, g->id, "%s civilization has been lost, but his leader may return.", f->name);

        // If it was its turn, the turn passes on as switchFaction() would pass it. When it was
        // the last in the turn order everybody else is already done, and the year closes.
        int nextid = factions.next(id);
        factions.erase(id);
        delete f;

        if (coordinator.a_f_id == id)
        {
            coordinator.a_f_id = (nextid != -1) ? nextid : factions.first();
            setUpFaction();
            if (factions[coordinator.a_f_id]->autoPlayer)
                miraPlayerTurn();
        }
        if (coordinator.v_f_id == id)
            coordinator.v_f_id = coordinator.a_f_id;
        continue;
    }

    if (co.command == Command::SetFundamentalRatesOrder)
    {
        // Addresses a FACTION (parameters.factionid), not the active unit -- so, like the tile
        // and city commands above, it must run BEFORE the active-unit guard below (the
        // /fundamental teletype command has no unit behind it, so spawnid is meaningless).
        // Sets how much of a city's TRADE turns into COINS / SCIENCE / CULTURE / LUXURY each
        // year (bunmei.cpp:endOfYear).
        if (factions.has(co.parameters.factionid))
        {
            Faction* f = factions[co.parameters.factionid];
            for (int i=0;i<FUNDAMENTAL_RATES;i++)
                f->rates[i] = co.parameters.rates[i];

            message(year, co.parameters.factionid,
                    "%s fundamental rates set to coins %.2f, science %.2f, culture %.2f, luxury %.2f.",
                    f->name, f->rates[0], f->rates[1], f->rates[2], f->rates[3]);
        }
        continue;
    }

    if (co.command == Command::SetCityTaxOrder)
    {
        // Addresses a FACTION, not the active unit -- before the unit guard below.
        const int id = co.parameters.factionid;
        const float tax = co.parameters.rates[0];

        if (!factions.has(id) || !(tax >= 0.0f && tax <= 1.0f))
        {
            printf("SetCityTaxOrder: faction %d cannot set a city tax of %f.\n", id, tax);
        }
        else
        {
            factions[id]->citytax = tax;
            message(year, id, "%s city tax set to %.2f.", factions[id]->name, tax);
        }
        continue;
    }

    // A faction id is only usable once it is known to be one. Every faction-addressed
    // handler below re-checks its own inputs even when the pusher already did: the pusher is
    // the local UI today and a remote client tomorrow, and only this side is the authority.
    auto knownFaction = [&](int f) { return factions.has(f); };

    if (co.command == Command::SetAutoPlayerOrder)
    {
        // Addresses a FACTION, not the active unit -- before the unit guard below.
        if (knownFaction(co.parameters.factionid))
        {
            Faction* f = factions[co.parameters.factionid];
            f->autoPlayer = co.parameters.enabled;
            message(year, co.parameters.factionid, "%s is now played by %s.",
                    f->name, f->autoPlayer ? "the computer" : "a human");
        }
        else
        {
            printf("SetAutoPlayerOrder: faction %d does not exist.\n", co.parameters.factionid);
        }
        continue;
    }

    if (co.command == Command::EndTurnOrder)
    {
        // Addresses a FACTION, not the active unit -- before the unit guard below.
        if (co.parameters.factionid != coordinator.a_f_id)
            printf("EndTurnOrder: it is not the turn of faction %d.\n", co.parameters.factionid);
        else
            coordinator.endofturn = true;
        continue;
    }

    if (co.command == Command::SetGovernmentOrder)
    {
        // Addresses a FACTION, not the active unit -- before the unit guard below.
        const int id = co.parameters.factionid;
        const int type = co.parameters.governmentid;

        if (!knownFaction(id))
        {
            printf("SetGovernmentOrder: faction %d does not exist.\n", id);
        }
        else if (!canAdoptGovernment(id, type, dee))
        {
            printf("SetGovernmentOrder: faction %d cannot adopt government %d.\n", id, type);
        }
        else if (factions[id]->gvt != type)
        {
            setGovernment(factions[id], type, dee);
            message(year, id, "Long live the %s!", governmentTitle(factions[id]).c_str());
        }
        continue;
    }

    if (co.command == Command::SetStateReligionOrder)
    {
        // Addresses a FACTION, not the active unit -- before the unit guard below.
        const int id = co.parameters.factionid;
        const int type = co.parameters.religionid;

        if (!knownFaction(id))
        {
            printf("SetStateReligionOrder: faction %d does not exist.\n", id);
        }
        else if (!canAdoptReligion(type, dee))
        {
            printf("SetStateReligionOrder: faction %d cannot adopt religion %d.\n", id, type);
        }
        else if (factions[id]->religion != type)
        {
            factions[id]->religion = (ReligionType)type;
            if (type == RELIGION_NONE)
                message(year, id, "The %s have no state religion any more.", factions[id]->name);
            else
            {
                message(year, id, "%s is now the state religion of the %s.", getReligion(type)->name, factions[id]->name);
                // Only for the faction on screen, the one that sees the message (hud.cpp).
                if (id == coordinator.v_f_id)
                    getReligion(type)->song();
            }
        }
        continue;
    }

    if (co.command == Command::SetDiplomacyOrder)
    {
        // Addresses TWO factions. This changes state that belongs to the other faction as
        // much as to the sender, so everything the caller checked is checked again here.
        const int a = co.parameters.factionid;
        const int b = co.parameters.targetfactionid;
        const int status = co.parameters.status;

        if (!knownFaction(a) || !knownFaction(b))
        {
            printf("SetDiplomacyOrder: faction %d or %d does not exist.\n", a, b);
        }
        else if (a == b)
        {
            printf("SetDiplomacyOrder: a faction cannot set a relation with itself (%d).\n", a);
        }
        else if (status != FOE)
        {
            printf("SetDiplomacyOrder: status %d cannot be imposed, only war: offer it (OfferTreatyOrder).\n", status);
        }
        else if (diplomacy[a][b].status != FOE)
        {
            changeStatus(a, b, FOE);
        }
        continue;
    }

    if (co.command == Command::OfferTreatyOrder)
    {
        // Addresses TWO factions. See the enum: an offer waits for the other side's own offer, and
        // they agree on the lower one.
        const int a = co.parameters.factionid;
        const int b = co.parameters.targetfactionid;
        const int status = co.parameters.status;

        if (!knownFaction(a) || !knownFaction(b) || a == b ||
            (status != NO_CONTACT && (status < CEASEFIRE || status > VASSALAGE)))
        {
            printf("OfferTreatyOrder: faction %d cannot offer status %d to faction %d.\n", a, status, b);
            continue;
        }

        Diplomacy &relation = diplomacy[a][b];
        bool answering = relation.hasOfferFrom(b, year);

        if (answering && status != NO_CONTACT)
        {
            changeStatus(a, b, std::min(status, relation.offered));
        }
        else if (answering)
        {
            message(year, a, "We have refused the offer of %s.", factions[b]->name);
            message(year, b, "%s have refused our offer.", factions[a]->name);
            relation.clearOffer();

            // Refusing the first emissary makes them foes: there is contact now.
            if (relation.status == NO_CONTACT)
                changeStatus(a, b, FOE);
        }
        else if (status == NO_CONTACT)
        {
            if (relation.offeredby == a)
                relation.clearOffer();
        }
        // Several units may meet the other faction in the same year: one emissary is enough.
        else if (!(relation.offeredby == a && relation.offered == status && relation.offeryear == year))
        {
            relation.setOffer(a, status, year);
            message(year, a, "We have offered %s to %s.", statusName(status), factions[b]->name);
            message(year, b, "%s offer us %s.", factions[a]->name, statusName(status));

            // An AI or a remote player answers with its own order. A human is asked; if another
            // dialog is open, the 'k' key answers later.
            if (!factions[b]->autoPlayer && !controller.query.active)
                askTreaty(a, b);
        }
        continue;
    }


    if (co.command == Command::RegisterDependencyOrder)
    {
        // The command carries a SCOPE, never a pre-encoded dee context id -- the encoding is
        // built here, so a caller cannot hand in a context that means something else.
        if (co.parameters.codeid == 0)
        {
            printf("RegisterDependencyOrder: code 0 registers nothing.\n");
        }
        else if (co.parameters.scope == DEP_SCOPE_WORLD)
        {
            dee.regDep(worldContext(), co.parameters.codeid);
            message(year, co.parameters.factionid, "Enabled code 0x%x for the WORLD.", co.parameters.codeid);
        }
        else if (co.parameters.scope == DEP_SCOPE_FACTION)
        {
            if (knownFaction(co.parameters.factionid))
            {
                dee.regDep(factionContext(co.parameters.factionid), co.parameters.codeid);
                message(year, co.parameters.factionid, "Enabled code 0x%x for faction %s.",
                        co.parameters.codeid, factions[co.parameters.factionid]->name);
            }
            else
            {
                printf("RegisterDependencyOrder: faction %d does not exist.\n", co.parameters.factionid);
            }
        }
        else if (co.parameters.scope == DEP_SCOPE_CITY)
        {
            auto cityIt = cities.find(co.parameters.cityid);
            if (cityIt != cities.end())
            {
                dee.regDep(cityContext(cityIt->second->id), co.parameters.codeid);
                updateGrowthFactor(cityIt->second);
                message(year, co.parameters.factionid, "Enabled code 0x%x for city %s.",
                        co.parameters.codeid, cityIt->second->name);
            }
            else
            {
                printf("RegisterDependencyOrder: city %d does not exist.\n", co.parameters.cityid);
            }
        }
        else
        {
            printf("RegisterDependencyOrder: unknown scope %d.\n", co.parameters.scope);
        }
        continue;
    }

    if (co.command == Command::SetResearchTargetOrder)
    {
        // Addresses a FACTION -- before the unit guard below.
        //
        // setResearchTarget() only accepts a technology in that faction's Frontier (you
        // cannot research what you do not know yet), so the rule already existed; what was
        // missing was any way to reach it other than the selector dialog's own callback.
        if (!knownFaction(co.parameters.factionid) || co.parameters.factionid >= techtree.factionCount())
        {
            printf("SetResearchTargetOrder: faction %d does not exist.\n", co.parameters.factionid);
        }
        else if (!techtree.setResearchTarget(co.parameters.factionid, co.parameters.techid))
        {
            printf("SetResearchTargetOrder: faction %d cannot research technology 0x%x right now.\n",
                   co.parameters.factionid, co.parameters.techid);
        }
        continue;
    }

    if (co.command == Command::DiscoverTechOrder)
    {
        // Addresses a FACTION -- before the unit guard below.
        const int f_id = co.parameters.factionid;
        if (!knownFaction(f_id) || f_id >= techtree.factionCount())
        {
            printf("DiscoverTechOrder: faction %d does not exist.\n", f_id);
            continue;
        }
        const Tech* t = techtree.graph(f_id).getTech(co.parameters.techid);
        if (t == nullptr)
            message(year, f_id, "There is no technology 0x%02x.", co.parameters.techid);
        else if (!techtree.discover(f_id, co.parameters.techid, dee))
            message(year, f_id, "We already know %s.", t->name.c_str());
        else
        {
            message(year, f_id, "Our scholars have discovered %s.", t->name.c_str());
            // As after any discovery: the Frontier changed, so the faction picks its research again.
            chooseResearch(f_id, true);
            foundReligions(dee);
        }
        continue;
    }


    if (units.find(co.parameters.spawnid) == units.end())
    {
        continue;
    }

    if (co.command == Command::BuildCityOrder)
    {
        // You cannot build a city in a land CLAIMED already by another city.
        if (!map.cell(units[co.parameters.spawnid]->latitude,units[co.parameters.spawnid]->longitude).isUnassignedLand())
        {
            message(year, co.parameters.factionid, "City cannot be built here.  The land is already claimed by another city.");
            continue;       // A refused order is ignored; the rest of the queue goes on.
        }


        City *city = new City(&map, units[co.parameters.spawnid]->faction,getNextCityId(),units[co.parameters.spawnid]->latitude,units[co.parameters.spawnid]->longitude);
        // City names belong to the civilization (table row), not to the faction id.
        // A pool can run out (CITY_NAMES_PER_CIVILIZATION), and a faction made by hand has none:
        // front() on an empty queue is undefined, so such a city is named after its faction.
        int civ = factions[co.parameters.factionid]->definition;
        if (!citynames[civ].empty())
        {
            city->setName(citynames[civ].front().c_str());
            citynames[civ].pop();
        }
        else
        {
            char name[300];
            snprintf(name, sizeof(name), "%s %d", factions[co.parameters.factionid]->name, city->id);
            city->setName(name);
        }

        // @NOTE: When the population is zero, the first city is the capital city.
        if (factions[co.parameters.factionid]->pop==0)
        {
            city->setCapitalCity();
            // Buildings already built in the city
            city->buildings.push_back(new Palace());

            // @FIXME: This is the momento to make the song of the faction.
            //russians();

        }

        city->foundedyear = year;

        // city->buildable starts empty: it is only filled the first time the player opens
        // the city's Change screen (see cityscreenui.cpp's changeIsActive, which pushes
        // Command::PopulateBuildableOrder).

        // We add the Warrior as the first thing to build in the city.
        city->productionQueue.push(new WarriorFactory());


        cities[city->id] = city;

        // @FIXME: Disband the settler unit.
        Unit *settler = units[co.parameters.spawnid];
        map.cell(settler->latitude,settler->longitude).releaseOwner();
        units.erase(co.parameters.spawnid);
        delete settler;

        coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);

        message(year, co.parameters.factionid, "City %s %shas been founded.",city->name, city->isCapitalCity()?"(Capital) ":"");

        // First city == the first time this faction produces any SCIENCE, so this is where it
        // is asked what to research. Afterwards endOfYear() re-asks whenever the current
        // target drops out of the Frontier.
        chooseResearch(co.parameters.factionid);


    }
    else if (co.command == Command::DisbandUnitOrder)
    {
        Unit *unit = units[co.parameters.spawnid];
        sinkPassengers(unit);
        leaveShip(unit);
        map.cell(unit->latitude,unit->longitude).releaseOwner();
        int f_id = unit->faction;
        units.erase(co.parameters.spawnid);
        delete unit;

        checkFactionLost(f_id);

        coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);  //@FIXME: There could be the case that there are no more units.
    }
    else if (co.command == Command::JoinCityOrder)
    {
        Unit *unit = units[co.parameters.spawnid];
        City *city = findCityAt(unit->latitude, unit->longitude);

        if (unit->faction != co.parameters.factionid)
        {
            printf("Faction %d cannot order unit %d, which belongs to faction %d.\n",
                   co.parameters.factionid, unit->id, unit->faction);
        }
        else if (!city || city->faction != unit->faction)
        {
            message(year, co.parameters.factionid, "%s can only join a city of its own.", unit->name);
        }
        else
        {
            // @FIXME: This is a loophole to grow population out of nothing. reduceHeadCount()
            // never takes a pop 1 city under CITY_BASE_HEADCOUNT, so such a city can build a
            // Settler (500) for free, join it back here and gain 500 people. Lift that floor
            // condition (adjusting the constants) so a city cannot go beyond the 500 limit this way.
            city->increaseHeadCount(unit->getHeadCount());

            message(year, co.parameters.factionid, "%s has joined %s.", unit->name, city->name);

            // Disbanded the same way a Settler is when it founds a city (BuildCityOrder).
            leaveShip(unit);
            map.cell(unit->latitude,unit->longitude).releaseOwner();
            units.erase(co.parameters.spawnid);
            delete unit;

            coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
        }
    }
    else if (co.command == Command::SetUnitDestinationOrder)
    {
        // The unit-existence guard above already ran; ownership is the part still to check,
        // for the same reason ActivateUnitOrder checks it -- a destination is an order given
        // to somebody's army.
        Unit *unit = units[co.parameters.spawnid];

        if (unit->faction != co.parameters.factionid)
        {
            printf("Faction %d cannot send unit %d, which belongs to faction %d.\n",
                   co.parameters.factionid, unit->id, unit->faction);
        }
        else
        {
            // goTo() normalizes the target through map.worldStep(), so a destination off the
            // edge of the map wraps rather than being stored out of range.
            unit->goTo(co.parameters.latitude, co.parameters.longitude);
        }
    }
    else if (co.command == Command::ActivateUnitOrder)
    {
        // The unit-existence guard above already ran, so it is here rather than with the
        // city/faction commands. What it still has to establish is OWNERSHIP: a unit is only
        // selectable by the faction that owns it, and by a faction whose turn it is.
        Unit *unit = units[co.parameters.spawnid];

        if (unit->faction != co.parameters.factionid)
        {
            printf("Faction %d cannot activate unit %d, which belongs to faction %d.\n",
                   co.parameters.factionid, unit->id, unit->faction);
        }
        else if (unit->availablemoves <= 0 && !unit->isWorking())
        {
            // A working unit's availablemoves is zeroed every turn by processWork(), so it
            // has to stay selectable on that alone -- same as a fortified or sentried one,
            // whose moves also just sit at whatever they were.
            printf("Unit %d has nothing left to do this turn.\n", unit->id);
        }
        else
        {
            activateUnit(unit);
        }
    }
    else if (co.command == Command::FortifyUnitOrder)
    {
        Unit *unit = units[co.parameters.spawnid];
        unit->fortify();
        unit->availablemoves = 0;

        coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
    }
    else if (co.command == Command::BoardShipOrder)
    {
        Unit *unit = units[co.parameters.spawnid];
        Ship *ship = findShipToBoard(unit, unit->latitude, unit->longitude);

        if (unit->faction != co.parameters.factionid)
        {
            printf("Faction %d cannot board unit %d, which belongs to faction %d.\n",
                   co.parameters.factionid, unit->id, unit->faction);
        }
        else if (unit->availablemoves <= 0 || shipCarrying(unit) != nullptr)
        {
            printf("Unit %d cannot board now: no moves left, or already aboard.\n", unit->id);
        }
        else if (ship == nullptr)
        {
            message(year, co.parameters.factionid, "There is no ship here with room for the %s.", unit->name);
        }
        else if (moveOntoNavalUnit(unit, ship, unit->latitude, unit->longitude))
        {
            message(year, co.parameters.factionid, "%s has boarded the %s.", unit->name, ship->name);
            coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
        }
    }
    else if (co.command == Command::SentryUnitOrder)
    {
        Unit *unit = units[co.parameters.spawnid];
        unit->sentry();
        unit->availablemoves = 0;

        coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
    } else if (co.command == Command::BuildRoadOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (map.cell(worker->latitude,worker->longitude).hasRoad())
            {
                message(year, co.parameters.factionid, "Cannot build a road here: already built.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, ROAD, map.cell(worker->latitude,worker->longitude).bioma);
                worker->roading(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildIrrigationOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (!knowsImprovement(worker->faction, IRRIGATION))
            {
                message(year, co.parameters.factionid, "Cannot build an irrigation: Agriculture has not been discovered.");
            }
            else if (map.cell(worker->latitude,worker->longitude).hasIrrigation())
            {
                message(year, co.parameters.factionid, "Cannot build an irrigation here: already irrigated.");
            }
            else if (!tileBiomaAllowsImprovement(improvementbiomarestrictions, IRRIGATION, map.cell(worker->latitude,worker->longitude).bioma))
            {
                message(year, co.parameters.factionid, "Cannot build an irrigation here: unsuitable terrain.");
            }
            else if (!tileHasWaterOasisOrIrrigationNearby(worker->latitude, worker->longitude))
            {
                message(year, co.parameters.factionid, "Cannot build an irrigation here: no river, oasis, lake or irrigated tile nearby.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, IRRIGATION, map.cell(worker->latitude,worker->longitude).bioma);
                worker->irrigating(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildMineOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (!knowsImprovement(worker->faction, MINE))
            {
                message(year, co.parameters.factionid, "Cannot build a mine: Mining has not been discovered.");
            }
            else if (map.cell(worker->latitude,worker->longitude).hasMine())
            {
                message(year, co.parameters.factionid, "Cannot build a mine here: already built.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, MINE, map.cell(worker->latitude,worker->longitude).bioma);
                worker->mining(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildRailroadOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (!knowsImprovement(worker->faction, RAILROAD))
            {
                message(year, co.parameters.factionid, "Cannot build a railroad: Railroad has not been discovered.");
            }
            else if (map.cell(worker->latitude,worker->longitude).hasRailroad())
            {
                message(year, co.parameters.factionid, "Cannot build a railroad here: already built.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, RAILROAD, map.cell(worker->latitude,worker->longitude).bioma);
                worker->railroading(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildQuarryOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (map.cell(worker->latitude,worker->longitude).hasQuarry())
            {
                message(year, co.parameters.factionid, "Cannot build a quarry here: already built.");
            }
            else if (!tileHasRequiredResource(improvementresources, QUARRY, map.cell(worker->latitude,worker->longitude).resource))
            {
                message(year, co.parameters.factionid, "Cannot build a quarry here: no marble.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, QUARRY, map.cell(worker->latitude,worker->longitude).bioma);
                worker->quarrying(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildCampOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (map.cell(worker->latitude,worker->longitude).hasCamp())
            {
                message(year, co.parameters.factionid, "Cannot build a camp here: already built.");
            }
            else if (!tileHasRequiredResource(improvementresources, CAMP, map.cell(worker->latitude,worker->longitude).resource))
            {
                message(year, co.parameters.factionid, "Cannot build a camp here: no doe, game or seal.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, CAMP, map.cell(worker->latitude,worker->longitude).bioma);
                worker->camping(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildDerrickOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (map.cell(worker->latitude,worker->longitude).hasDerrick())
            {
                message(year, co.parameters.factionid, "Cannot build a derrick here: already built.");
            }
            else if (!tileHasRequiredResource(improvementresources, DERRICK, map.cell(worker->latitude,worker->longitude).resource))
            {
                message(year, co.parameters.factionid, "Cannot build a derrick here: no oil.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, DERRICK, map.cell(worker->latitude,worker->longitude).bioma);
                worker->derricking(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildPlantationOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (map.cell(worker->latitude,worker->longitude).hasPlantation())
            {
                message(year, co.parameters.factionid, "Cannot build a plantation here: already built.");
            }
            else if (!tileHasRequiredResource(improvementresources, PLANTATION, map.cell(worker->latitude,worker->longitude).resource))
            {
                message(year, co.parameters.factionid, "Cannot build a plantation here: no grapes, sugar, tobacco or cotton.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, PLANTATION, map.cell(worker->latitude,worker->longitude).bioma);
                worker->planting(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::BuildCleanOrder)
    {
        if(Worker* worker = dynamic_cast<Worker*>(units[co.parameters.spawnid]))
        {
            if (cleanedBioma(map.cell(worker->latitude,worker->longitude).bioma) == 0)
            {
                message(year, co.parameters.factionid, "Cannot clean here: only swamp, jungle or forest.");
            }
            else
            {
                int effort = getImprovementEffort(improvementeffort, CLEAN, map.cell(worker->latitude,worker->longitude).bioma);
                worker->cleaning(effort);
                worker->availablemoves = 0;

                coordinator.a_u_id = nextMovableUnitId(co.parameters.factionid);
            }
        }
    } else if (co.command == Command::LoadCargoOrder)
    {
        // Addresses a Transport AND a city (parameters.cityid, where the resource comes from):
        // the Transport must be docked/stationed there, or this is a no-op.
        Transport* transport = orderedTransport(co);
        City* city = transport != nullptr ? cargoCity(co) : nullptr;
        if (city != nullptr)
        {
            int resourceid = co.parameters.resourceid;
            bool ismfggood = resourceid >= rum;   // MFGOODS start at 0x301 (rum), COMMODITIES at 0x201.
            std::unordered_map<int,int>& stockpile = city->resources;

            // A stack of this resource that's not yet at the 100 cap tops up; only when
            // every boarded stack of it is full (or there is none) does this take a new
            // cargo slot -- so a second, third, ... stack of the SAME resource is possible
            // once earlier ones fill up, instead of silently refusing once any exists.
            Resource* existing = findToppableCargo(transport, resourceid);
            if (existing != nullptr)
            {
                int toload = std::min({100 - existing->amount, stockpile[resourceid], requestedQuantity(co)});
                if (toload > 0)
                {
                    existing->amount += toload;
                    stockpile[resourceid] -= toload;
                }
            }
            else
            {
                int toload = std::min(requestedQuantity(co), stockpile[resourceid]);
                if (toload > 0)
                {
                    Resource* cargoitem = ismfggood
                        ? (Resource*) new MfgGood(resourceid, tiles[resourceid].c_str(), "MfgGood")
                        : (Resource*) new Commodity(resourceid, tiles[resourceid].c_str(), "Commodity");
                    cargoitem->amount = toload;

                    if (transport->board(dynamic_cast<Shippable*>(cargoitem)))
                    {
                        stockpile[resourceid] -= toload;
                    }
                    else
                    {
                        delete cargoitem;
                        message(year, co.parameters.factionid, "No room aboard to load more cargo.");
                    }
                }
            }
        }
    } else if (co.command == Command::UnloadCargoOrder)
    {
        Transport* transport = orderedTransport(co);
        City* city = transport != nullptr ? cargoCity(co) : nullptr;
        if (city != nullptr)
        {
            Shippable* cargo = transport->findCargo(co.parameters.resourceid);
            if (Resource* r = dynamic_cast<Resource*>(cargo))
            {
                bool ismfggood = co.parameters.resourceid >= rum;
                std::unordered_map<int,int>& stockpile = city->resources;

                int qty = std::min(r->amount, requestedQuantity(co));
                if (qty > 0)
                {
                    stockpile[co.parameters.resourceid] += qty;
                    r->amount -= qty;
                    if (r->amount <= 0)
                    {
                        transport->removeCargo(co.parameters.resourceid);
                        delete r;
                    }
                }
            }
        }
    } else if (co.command == Command::BuyResourceOrder)
    {
        // Commerce screen "buy": like LoadCargoOrder, plus the coin transfer. Quantity is
        // one stack (<=100), capped by the city's stock, room aboard, and what the buying
        // faction's treasury can afford at prices[resourceid]. There is no persistent
        // per-faction coin pot (Faction::coins is rebuilt every frame from city COINS in
        // reSetCities), so "the faction pays" == its capital city's resources[COINS] pays.
        Transport* transport = orderedTransport(co);
        City* city = transport != nullptr ? tradeCity(co, transport) : nullptr;
        City* treasury = factionTreasury(co.parameters.factionid);
        if (city != nullptr && treasury != nullptr)
        {
            int resourceid = co.parameters.resourceid;
            int price = prices.count(resourceid) ? prices[resourceid] : 1;
            bool ismfggood = resourceid >= rum;
            std::unordered_map<int,int>& stockpile = city->resources;

            // Same "top up a non-full stack, else take a new slot" rule as LoadCargoOrder:
            // a Transport with 2+ free slots can buy several separate 100-stacks of the same
            // resource (e.g. 230 elephants in the city -> 100 into slot 1, then 100 more into
            // slot 2), instead of being capped at 100 total the moment any stack exists.
            Resource* existing = findToppableCargo(transport, resourceid);
            int roomAboard;
            if (existing != nullptr)
                roomAboard = 100 - existing->amount;
            else
                roomAboard = (transport->manifest() < transport->capacity()) ? 100 : 0;

            int qty = std::min({requestedQuantity(co), stockpile[resourceid], roomAboard});
            if (price > 0) qty = std::min(qty, treasury->resources[COINS] / price);

            if (qty > 0)
            {
                bool loaded = true;
                if (existing != nullptr)
                {
                    existing->amount += qty;
                }
                else
                {
                    Resource* cargoitem = ismfggood
                        ? (Resource*) new MfgGood(resourceid, tiles[resourceid].c_str(), "MfgGood")
                        : (Resource*) new Commodity(resourceid, tiles[resourceid].c_str(), "Commodity");
                    cargoitem->amount = qty;
                    loaded = transport->board(dynamic_cast<Shippable*>(cargoitem));
                    if (!loaded) { delete cargoitem; message(year, co.parameters.factionid, "No room aboard to buy more cargo."); }
                }

                if (loaded)
                {
                    int cost = qty * price;
                    stockpile[resourceid]          -= qty;
                    treasury->resources[COINS] -= cost;
                    city->resources[COINS]     += cost;
                }
            }
        }
    } else if (co.command == Command::SellResourceOrder)
    {
        // Commerce screen "sell": like UnloadCargoOrder, plus the coin transfer. Sells the
        // boarded stack (or parameters.quantity of it), capped by what the city can pay at prices[resourceid]; the
        // proceeds go to the seller faction's capital-city treasury (see BuyResourceOrder).
        Transport* transport = orderedTransport(co);
        City* city = transport != nullptr ? tradeCity(co, transport) : nullptr;
        City* treasury = factionTreasury(co.parameters.factionid);
        if (city != nullptr && treasury != nullptr)
        {
            int resourceid = co.parameters.resourceid;
            int price = prices.count(resourceid) ? prices[resourceid] : 1;

            if (Resource* r = dynamic_cast<Resource*>(transport->findCargo(resourceid)))
            {
                int qty = std::min(r->amount, requestedQuantity(co));
                if (price > 0) qty = std::min(qty, city->resources[COINS] / price);

                if (qty > 0)
                {
                    int proceeds = qty * price;
                    bool ismfggood = resourceid >= rum;
                    std::unordered_map<int,int>& stockpile = city->resources;

                    stockpile[resourceid]          += qty;
                    city->resources[COINS]     -= proceeds;
                    treasury->resources[COINS] += proceeds;

                    r->amount -= qty;
                    if (r->amount <= 0)
                    {
                        transport->removeCargo(resourceid);
                        delete r;
                    }
                }
            }
        }
    }
  }
}

// Building a road/mine/irrigation takes several turns (BuildRoadOrder etc. only put the
// worker into the corresponding working state, with the effort looked up from
// improvementeffort).  Every turn the working unit is reactivated, instead of moving it
// spends its moves performing the task: this drives that, mirroring how processGoTo()
// drives an isAuto() unit's movement without further player input.  When the effort
// reaches zero, work() already clears the unit's working flag, so which improvement to
// finalize is captured BEFORE calling it; the finalize command carries the tile's
// coordinates (not coordinator.a_u_id, which may already have moved on by the time
// processCommandOrders handles it).
// Which working state (Unit::isRoading() etc.) maps to which finalize command: a table
// instead of a nested ternary so a future improvement (per the user: more are coming)
// only needs one row here.
static const struct { bool (Unit::*isKind)(); Command finalize; } workKinds[] = {
    { &Unit::isRoading,     Command::BuildRoad },
    { &Unit::isMining,      Command::BuildMine },
    { &Unit::isIrrigating,  Command::BuildIrrigation },
    { &Unit::isRailroading, Command::BuildRailroad },
    { &Unit::isQuarrying,   Command::BuildQuarry },
    { &Unit::isCamping,     Command::BuildCamp },
    { &Unit::isDerricking,  Command::BuildDerrick },
    { &Unit::isPlanting,    Command::BuildPlantation },
    { &Unit::isCleaning,    Command::BuildClean },
};

// Process the work of the active unit if it is working....
void processWork()
{
    if (units.find(coordinator.a_u_id) == units.end())
        return;

    Unit* unit = units[coordinator.a_u_id];

    if (!unit->isWorking())
        return;

    Command finalize = Command::None;
    for (const auto& kind : workKinds)
    {
        if ((unit->*(kind.isKind))())
        {
            finalize = kind.finalize;
            break;
        }
    }

    unit->work();
    unit->availablemoves = 0;

    if (unit->workCompleted())
    {
        CommandOrder co;
        co.parameters.latitude = unit->latitude;
        co.parameters.longitude = unit->longitude;
        co.command = finalize;
        coordinator.push(co);
    }

    coordinator.a_u_id = nextMovableUnitId(coordinator.a_f_id);
}

// Go through all the things a city can build and check all the dependencies.
// Every buildable the game knows, keyed by its BuildableId (buildable.h). Built once, on
// first use: a factory is stateless, so one instance each is all anyone needs -- city->buildable
// holds pointers INTO this registry rather than copies.
//
// This is the single list of what exists. Before it there were two hardcoded lists that had
// already drifted (populateCityBuildables offered 24 of these, savegame.cpp's loadCities
// pushed a different 11), and nothing tied a factory to a stable number at all.
static std::unordered_map<int, BuildableFactory*>& buildableRegistry()
{
    static std::unordered_map<int, BuildableFactory*> registry;

    if (registry.empty())
    {
        BuildableFactory* all[] = {
            // Units
            new SettlerFactory(),   new WorkerFactory(),      new WarriorFactory(),
            new ScoutFactory(),     new ArcherFactory(),      new SpearmanFactory(),
            new SwordmanFactory(),  new AxemanFactory(),      new PretorianFactory(),
            new HorsemanFactory(),  new HorsearcherFactory(), new ChariotFactory(),
            new WarelephantFactory(), new WagonFactory(),     new TriremeFactory(),
            new GalleyFactory(),    new GalleonFactory(),     new CavalryFactory(),
            new PhalanxFactory(),      new HoplitaFactory(),      new CatapultFactory(),
            new TrebuchetFactory(),    new MusketmanFactory(),    new RedcoatFactory(),
            new GranadierFactory(),    new CannonFactory(),       new DiplomatFactory(),
            new TroopshipFactory(),    new RiflemanFactory(),     new MarineFactory(),
            new RocketLauncherFactory(), new MissileFactory(),      new NuclearFactory(),
            new DroneFactory(),        new FighterFactory(),      new BomberFactory(),
            new SpyFactory(),          new MacemanFactory(),      new ConquistadorFactory(),
            new ImpiFactory(),
            // Buildings
            new PalaceFactory(),    new BarracksFactory(),    new GranaryFactory(),
            new MarketFactory(),    new CollosseumFactory(),  new FactoryFactory(),
            new ObservatoryFactory(), new ArmoryFactory(),   new ForgeFactory(),
            new WarehouseFactory(),  new DepotFactory(),
            new RollingHouseFactory(), new ProcessingPlantFactory(), new TextileMillFactory(),
            new SteelworksFactory(),  new AssemblyPlantFactory(), new OilRefineryFactory(),
            new PharmaFactory(),      new SemiconductorFabFactory(), new GigafactoryFactory(),
            new SupermarketFactory(), new HospitalFactory(),   new AqueductFactory(),
            new StableFactory()
        };

        for (BuildableFactory* bf : all)
        {
            // A factory that forgot to set its id in its constructor, or that collides with
            // one already registered, is a build-time mistake -- say so loudly rather than
            // silently shadowing an entry and making a command target the wrong thing.
            if (bf->getId() == BUILDABLE_NONE)
            {
                printf("BUILDABLE REGISTRY: '%s' has no BuildableId -- its constructor must set one.\n", bf->name);
                continue;
            }
            if (registry.find(bf->getId()) != registry.end())
            {
                printf("BUILDABLE REGISTRY: id %d is claimed by both '%s' and '%s'.\n",
                       bf->getId(), registry[bf->getId()]->name, bf->name);
                continue;
            }
            registry[bf->getId()] = bf;
        }
    }

    return registry;
}

BuildableFactory* buildableFactoryById(int id)
{
    auto& registry = buildableRegistry();
    auto it = registry.find(id);
    return it == registry.end() ? nullptr : it->second;
}

std::vector<BuildableFactory*> allBuildableFactories()
{
    std::vector<BuildableFactory*> out;
    for (auto& [id, bf] : buildableRegistry())
        out.push_back(bf);
    return out;
}

bool canCityBuild(City* city, BuildableFactory* buildableFactory)
{
    if (!dee.verifyDepAll(factionContext(city->faction), buildableFactory->getDependencyCodes()))
        return false;
    if (!dee.verifyDepAll(cityContext(city->id), buildableFactory->getCityDependencyCodes()))
        return false;

    // Buildings can only be built once per city (units have no such limit, and
    // city->buildings only ever holds Buildings, never Units, so this check is a
    // no-op for unit factories). Factory and instance share the same name (e.g.
    // GranaryFactory/Granary are both "Granary"), so a name match is enough to tell
    // a building has already been built here.
    for (auto& b : city->buildings)
        if (strcmp(b->name, buildableFactory->name) == 0)
            return false;

    return true;
}

void populateCityBuildables(City* city)
{
    for (auto& buildableFactory : allBuildableFactories())
        if (canCityBuild(city, buildableFactory))
            city->buildable.push_back(buildableFactory);
}

void startNextProduction(City* city)
{
    while (!city->productionQueue.empty() && !canCityBuild(city, city->productionQueue.front()))
        city->productionQueue.pop();

    if (!city->productionQueue.empty())
        message(year, city->faction, "%s is now building %s.", city->name, city->productionQueue.front()->name);
}

std::vector<int> buildingInputs(City* c, Building* building, bool& enough, bool* disabled)
{
    std::vector<int> chosen;
    std::vector<int> alternatives = building->getAlternativeInputs();
    bool off = false;       // An input the player does not let the buildings use.
    enough = true;

    // @NOTE: Inputs are commodities or mfg goods (an Armory turns tools into guns).
    std::vector<int> inputs(std::begin(ALL_COMMODITIES), std::end(ALL_COMMODITIES));
    inputs.insert(inputs.end(), std::begin(ALL_MFG_GOODS), std::end(ALL_MFG_GOODS));

    // Required inputs: all of them must be in stock.
    for (int r_id : inputs)
    {
        int cr = building->getConsumptionRate(r_id);
        if (cr <= 0) continue;
        if (std::find(alternatives.begin(), alternatives.end(), r_id) != alternatives.end()) continue;
        if (c->resources[r_id] < cr) enough = false;
        if (!c->useresource[r_id]) off = true;
        chosen.push_back(r_id);
    }

    // Either-of inputs: the first usable one in stock. When none is, the first one the player
    // disabled (that is why the building is stopped), or else the first one listed.
    if (!alternatives.empty())
    {
        int pick = -1;
        for (int r_id : alternatives)
        {
            // @NOTE: An alternative without a consumption rate is a typo in the building.
            assert(building->getConsumptionRate(r_id) > 0);
            if (c->useresource[r_id] && c->resources[r_id] >= building->getConsumptionRate(r_id)) { pick = r_id; break; }
        }
        if (pick == -1)
        {
            enough = false;
            pick = alternatives[0];
            for (int r_id : alternatives)
                if (!c->useresource[r_id]) { pick = r_id; off = true; break; }
        }
        chosen.push_back(pick);
    }

    if (off) enough = false;
    if (disabled != nullptr) *disabled = off;
    return chosen;
}

void operateCityBuildings(City* c)
{
    for (Building* building : c->buildings)
    {

        for (int r_id : ALL_CORE_RESOURCES)
        {
            int cr = building->getConsumptionRate(r_id);
            if (cr > 0)
            {
                c->resources[r_id] -= cr;   // Cost deduction
            }
        }


        bool enoughResources = true, disabled = false;
        std::vector<int> consumedResources = buildingInputs(c, building, enoughResources, &disabled);

        // Stopped by the player: not a shortage, so there is nothing to report every year.
        if (disabled)
            continue;

        if (!enoughResources)
        {
            message(year, c->faction, "City %s does not have enough resources to operate %s.", c->name, building->name);
            continue;
        }

        // Output is gated on the PRODUCTION rate (getConsumptionRate is 0 for a building's
        // outputs -- a Factory consumes iron, produces tools). An output can be a commodity too:
        // a Stable makes horses.
        for (int r_id : ALL_COMMODITIES_AND_MFGGOODS)
        {
            int pr = building->getProductionRate(r_id);
            if (pr > 0)
                c->resources[r_id] += pr;
        }

        for (int r_id : consumedResources)
            c->resources[r_id] -= building->getConsumptionRate(r_id);
    }
}

void produceLuxury(City* c)
{
    for (int r_id : ALL_LUXURY_RESOURCES)
        if (c->useresource[r_id] && c->resources[r_id] > 0)
        {
            c->resources[r_id]--;
            c->resources[LUXURY]++;
        }
}

bool luxuryResourceAvailable(City* c, int r_id)
{
    int amount = c->resources[r_id] + c->getCommodityProductionRate(r_id);
    for (Building* building : c->buildings)
    {
        bool enough;
        std::vector<int> inputs = buildingInputs(c, building, enough);
        if (!enough) continue;
        amount += building->getProductionRate(r_id);
        if (std::find(inputs.begin(), inputs.end(), r_id) != inputs.end())
            amount -= building->getConsumptionRate(r_id);
    }
    return amount > 0;
}

int cityLuxuryConversionRate(City* c)
{
    int rate = 0;
    for (int r_id : ALL_LUXURY_RESOURCES)
        if (c->useresource[r_id] && luxuryResourceAvailable(c, r_id))
            rate++;
    return rate;
}

void reSetCities()
{
    for(auto& f:factions)
    {
        //printf("Faction %d - %s red %d\n",f->id,factions[f->id]->name,f->red);

        // @NOTE: Pop and coins are reset here and recalculated later.
        f->pop = 0;
        f->coins = 0;
    }

    // Update all the time if the city is or not defended...
    for(auto& [cid,c]:cities)
    {
        factions[c->faction]->pop += c->getCityPop();
        c->noDefense(); // Set the city as defenseless, and then check if there are units defending it.

        for (Unit* u : unitsAt(c->getCoordinate()))
        {
            // Only units of the city's own faction that can actually fight defend the city:
            // a settler (defense 0) cannot hold a city, it is captured with it.
            if (u->faction == c->faction && u->getDefense() > 0)
            {
                c->setDefense();
                break;
            }
        }

        // @FIXME: This is a workaround
        if (!c->workingOn(0,0))
        {
            map.cell(c->latitude, c->longitude).setCityOwnership(c->faction, c->id);
        }
        c->deAssignWorkingTile();

        // @NOTE: Faction->coins are DELETED every time so effective coins remain in cities.
        factions[c->faction]->coins += c->resources[COINS];

        // @FIXME: Spread culture

        // @FIXME: Collect science.

    }    
}

void capResources(City* c)
{
    // Storage for each commodity and mfg good: 300, +300 with a Warehouse (STORAGE_EXPANSION_1),
    // +300 with a Depot (STORAGE_EXPANSION_2). 900 is the limit.
    int cap = CITY_STORAGE_BASE;
    if (dee.verifyDep(cityContext(c->id), STORAGE_EXPANSION_1))
        cap += CITY_STORAGE_STEP;
    if (dee.verifyDep(cityContext(c->id), STORAGE_EXPANSION_2))
        cap += CITY_STORAGE_STEP;
    assert(cap <= CITY_STORAGE_MAX);

    for(int r_id : ALL_COMMODITIES_AND_MFGGOODS)
    {
        if (c->resources[r_id] > cap)
            c->resources[r_id] = cap;
    }
}

void noFogForAll()
{
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for (int lon=map.minlon;lon<map.maxlon;lon++)
        {
            for (auto& f : factions)
                map.cell(lat,lon).setVisible(f->id);
        }    
}
