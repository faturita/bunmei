/* opus5_5.cpp -- Mira's automatic player.
 *
 * The plan, in the order it matters on this map:
 *   1. Food is what makes a city grow, and unimproved land feeds a pop 2 city at most: Workers
 *      irrigate (then road, mine and railroad) the tiles the cities work, and open the mines,
 *      camps, plantations... of the commodities around.
 *   2. Settlers go to the BEST spot within reach (food, water, shields), not the closest one.
 *   3. Every city keeps defenders, the best ones it can build with what it has in stock.
 *   4. Buildings: food, trade, science, shields, and the factories that have what they need.
 *   5. The rates and the city tax pay the salaries and the buildings; the rest goes to science.
 *   6. Research steered by a list, along the cheapest way to each technology.
 *   7. Diplomacy, war, research, government and rates change with the Personality: the Zulus are
 *      warmongers, the Indians pacifists, and everybody else plays the basic one.
 *
 * @NOTE: Everything it does goes through CommandOrders (nothing in the model is written here),
 *   as a remote player would play.  It reads the whole model, as faturita.cpp does.
 */
#include <map>
#include <vector>
#include <queue>
#include <set>
#include <algorithm>

#include "mapmodel.h"
#include "units/Unit.h"
#include "units/Settler.h"
#include "units/Worker.h"
#include "units/Ship.h"
#include "City.h"
#include "Faction.h"
#include "engine.h"
#include "tiles.h"
#include "diplomacy.h"
#include "dee.h"
#include "codes.h"
#include "buildable.h"
#include "coordinator.h"
#include "technologies.h"
#include "commandorder.h"
#include "automation.h"
#include "government.h"
#include "religion.h"
#include "buildings/Building.h"
#include "opus5_5.h"

extern Map map;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Factions factions;
extern Coordinator coordinator;
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;
extern int year;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;
extern ImprovementResources improvementresources;

// How far (in steps) a Settler looks for the best spot before settling for the closest one.
#define MIRA_SPOT_SEARCH 12
// A unit active this many times in one year is stuck: it is put to rest (see stuck()).
#define MIRA_STUCK_CALLS 40
// Years between two looks at what is slow to change or expensive to search (rates, garrisons, targets).
#define MIRA_REVIEW_YEARS 10
// Soldiers a warmonger wants before it declares a war.
#define MIRA_WAR_PARTY 3
// How far from the city its spare defenders go to meet an enemy unit.
#define MIRA_SORTIE 4

// The Worker -> tile it is going to improve, so two Workers never pick the same tile.
static std::map<int, coordinate> workerTarget;
// Unit -> (year, times it was the active unit that year), for stuck().
static std::map<int, std::pair<int,int>> activity;
// Faction pair -> last year a peace offer was sent, so offers are not repeated every turn.
static std::map<std::pair<int,int>, int> lastOffer;

// ---- Personalities ------------------------------------------------------------------------

struct Personality
{
    bool warmonger;                 // Declares wars, raises an army and signs nothing while it has one.
    bool pacifist;                  // Never attacks a unit nor takes a city, not even an empty one.
    int treaty;                     // The highest relation it offers and accepts.
    float culture, luxury;          // Shares of the trade, when there are coins to spare.
    std::vector<int> research;      // Wanted technologies, in order. After them, the cheapest one.
    std::vector<int> governments;   // The first one available rules.
};

static const Personality BASIC = {
    false, false, PEACE, 0.0f, 0.0f,
    { TECH_POTTERY, TECH_WARRIOR_CODE, TECH_MAP_MAKING, TECH_BRONZE_WORKING, TECH_ALPHABET, TECH_CURRENCY,
      TECH_CONSTRUCTION, TECH_FEUDALISM, TECH_ASTRONOMY, TECH_GUNPOWDER, TECH_ELECTRICITY },
    { GOVERNMENT_DEMOCRACY, GOVERNMENT_REPUBLIC, GOVERNMENT_MONARCHY, GOVERNMENT_DESPOTISM }
};

static const Personality WARMONGER = {
    true, false, CEASEFIRE, 0.0f, 0.0f,
    // What arms the army: better units, and the Forge, Factory and Armory that make their guns.
    { TECH_WARRIOR_CODE, TECH_POTTERY, TECH_MINING, TECH_BRONZE_WORKING, TECH_IRON_WORKING, TECH_MAP_MAKING, TECH_CONSTRUCTION,
      TECH_METAL_CASTING, TECH_FEUDALISM, TECH_SHIP_BUILDING, TECH_GUNPOWDER, TECH_CHEMISTRY, TECH_METALLURGY,
      TECH_MILITARY_TRADITION, TECH_ELECTRICITY, TECH_FASCISM, TECH_FLIGHT, TECH_LUFTWAFFE, TECH_ELECTRONICS,
      TECH_ROCKETRY, TECH_NUCLEAR_ENERGY },
    { GOVERNMENT_FASCISM, GOVERNMENT_MONARCHY, GOVERNMENT_DESPOTISM }
};

static const Personality PACIFIST = {
    false, true, COALITION, 0.0f, 0.0f,
    // Knowledge: some food, a defender and the Market (trade is what makes science), then the sciences.
    { TECH_POTTERY, TECH_ALPHABET, TECH_WARRIOR_CODE, TECH_MINING, TECH_CURRENCY, TECH_WRITING, TECH_PHILOSOPHY,
      TECH_LITERATURE, TECH_CODE_OF_LAWS, TECH_EDUCATION, TECH_ASTRONOMY, TECH_FEUDALISM, TECH_PHYSICS, TECH_MEDICINE, TECH_SCIENTIFIC_METHOD,
      TECH_ELECTRICITY, TECH_ATOMIC_THEORY, TECH_ELECTRONICS, TECH_COMPUTERS, TECH_ARTIFICIAL_INTELLIGENCE },
    { GOVERNMENT_LIBERAL, GOVERNMENT_DEMOCRACY, GOVERNMENT_REPUBLIC, GOVERNMENT_MONARCHY, GOVERNMENT_DESPOTISM }
};

// By the civilization's own perk (registered when the faction is created, and saved), not by its name.
static const Personality& personality(int faction)
{
    if (dee.verifyDep(factionContext(faction), ZULU_CIVILIZATION))
        return WARMONGER;
    if (dee.verifyDep(factionContext(faction), INDIAN_CIVILIZATION))
        return PACIFIST;
    return BASIC;
}

// ---- Orders -------------------------------------------------------------------------------

static void unitOrder(Command command, Unit* u)
{
    CommandOrder co;
    co.command = command;
    co.parameters.spawnid = u->id;
    co.parameters.factionid = u->faction;
    coordinator.push(co);
}

static void goTo(Unit* u, coordinate c)
{
    CommandOrder co;
    co.command = Command::SetUnitDestinationOrder;
    co.parameters.spawnid = u->id;
    co.parameters.factionid = u->faction;
    co.parameters.latitude = c.lat;
    co.parameters.longitude = c.lon;
    coordinator.push(co);
}

// ---- What the model looks like to the faction ----------------------------------------------

static bool isDefender(Unit* u)
{
    return u->getMovementType() == LANDTYPE && u->getDefense() > 0 && !u->isDying();
}

// Steps between two tiles, as units walk (the longitude wraps).
static int steps(coordinate a, coordinate b)
{
    int width = map.maxlon - map.minlon;
    int dlat = abs(a.lat - b.lat);
    int dlon = abs(a.lon - b.lon);
    if (dlon > width/2) dlon = width - dlon;
    return std::max(dlat, dlon);
}

// Defenders in the city that stay there, plus the ones already walking to it.
static int garrison(City* c)
{
    int n = 0;
    for (auto& [uid, u] : units)
        if (u->faction == c->faction && isDefender(u) &&
            (u->isAuto() ? u->target == c->getCoordinate() : u->getCoordinate() == c->getCoordinate()))
            n++;
    return n;
}

static bool atWar(int me)
{
    for (auto& f : factions)
        if (f->id != me && diplomacy[me][f->id].status == FOE)
            return true;
    return false;
}

// How many defenders a city should have.
static int wantedGarrison(City* c)
{
    if (personality(c->faction).warmonger)
        return 1;       // Its army is somewhere else.
    return atWar(c->faction) ? 3 : 2;
}

static bool warriorOf(Unit* u, int faction)
{
    return u->faction == faction && isDefender(u) && u->getAttack() > 0;
}

// The soldiers of a warmonger: every armed unit but one per city.
static int armySize(int me)
{
    int n = 0;
    for (auto& [uid, u] : units)
        if (warriorOf(u, me))
            n++;
    return std::max(0, n - getNumberOfCities(me));
}

static int countUnits(int faction, int subtype)
{
    int n = 0;
    for (auto& [uid, u] : units)
        if (u->faction == faction && u->getSubType() == subtype)
            n++;
    return n;
}

// The improvement a Worker should build on this tile now, or None.  First what the special
// resource of the tile needs to give its commodity.  Then, for the tiles a city works: irrigation
// (food is what grows a city), roads (+1 shield, trade and coin), mines where there are shields,
// railroads.  For the ones nobody works yet, only the irrigation that will make them worth it.
// Never one whose technology the faction does not know.
static Command wantedImprovement(int faction, int lat, int lon, bool worked)
{
    mapcell &cell = map.cell(lat, lon);
    if (cell.code != LAND)
        return Command::None;

    int required = cell.resource != 0 ? getRequiredImprovement(improvementresources, cell.resource) : 0;
    if (required != 0 && (cell.improvements & required) != required && knowsImprovement(faction, required))
        switch (required)
        {
            case MINE:       return Command::BuildMineOrder;
            case QUARRY:     return Command::BuildQuarryOrder;
            case CAMP:       return Command::BuildCampOrder;
            case DERRICK:    return Command::BuildDerrickOrder;
            case PLANTATION: return Command::BuildPlantationOrder;
        }

    if (knowsImprovement(faction, IRRIGATION) && !cell.hasIrrigation() && tileHasWaterOasisOrIrrigationNearby(lat, lon))
    {
        if (tileBiomaAllowsImprovement(improvementbiomarestrictions, IRRIGATION, cell.bioma))
            return Command::BuildIrrigationOrder;
        // A swamp cannot be irrigated: it is cleaned first.
        if ((cell.bioma & 0xf0) == SWAMP && cell.resource == 0)
            return Command::BuildCleanOrder;
    }

    if (!worked)
        return Command::None;

    if (!cell.hasRoad())
        return Command::BuildRoadOrder;
    if (knowsImprovement(faction, MINE) && !cell.hasMine() && cell.getResourceProductionRate(SHIELDS) > 1)     // The road is one of them.
        return Command::BuildMineOrder;
    if (knowsImprovement(faction, RAILROAD) && !cell.hasRailroad())
        return Command::BuildRailroadOrder;

    return Command::None;
}

// Is the tile already somebody else's (another Worker's) job?
static bool reserved(coordinate c, int workerid)
{
    for (auto& [uid, t] : workerTarget)
        if (uid != workerid && t == c && units.find(uid) != units.end())
            return true;
    return false;
}

// The closest tile of the faction's cities that still needs an improvement.  The ones they do not
// work yet wait: they count as if they were farther.
static bool findWork(Unit* w, coordinate &found)
{
    const int UNWORKED = 6;
    int best = 1 << 30;
    for (auto& [cid, c] : cities)
    {
        if (c->faction != w->faction || steps(c->getCoordinate(), w->getCoordinate()) - 3 >= best)
            continue;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
            {
                bool worked = c->workingOn(i, j);
                if (!worked && c->occupied(i, j))
                    continue;
                coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
                int d = steps(t, w->getCoordinate()) + (worked ? 0 : UNWORKED);
                if (d >= best || wantedImprovement(w->faction, t.lat, t.lon, worked) == Command::None || reserved(t, w->id))
                    continue;
                best = d;
                found = t;
            }
    }
    return best < (1 << 30);
}

// What a city founded here would have to work with: free tiles within its 7x7, food counting
// double (and double again where it can be irrigated), plus shields and trade.
static int spotValue(coordinate s)
{
    int value = 0;
    for (int i = -3; i <= 3; i++)
        for (int j = -3; j <= 3; j++)
        {
            coordinate t = map.worldStep(s.lat, s.lon, i, j);
            mapcell &cell = map.cell(t.lat, t.lon);
            if (cell.belongsToCity())
                continue;

            int food = cell.getResourceProductionRate(FOOD);
            if (cell.code == LAND && tileBiomaAllowsImprovement(improvementbiomarestrictions, IRRIGATION, cell.bioma)
                && tileHasWaterOasisOrIrrigationNearby(t.lat, t.lon))
                food *= 2;

            value += 2*food + cell.getResourceProductionRate(SHIELDS) + cell.getResourceProductionRate(TRADE);
        }
    return value;
}

// Can a city founded here feed itself?  At pop 1 it eats 2 food and works its centre plus the
// best free tile: with less than 2 it is abandoned in a year (Workers make it grow later).
static bool feeds(coordinate s)
{
    int best = 0;
    for (int i = -3; i <= 3; i++)
        for (int j = -3; j <= 3; j++)
        {
            coordinate t = map.worldStep(s.lat, s.lon, i, j);
            if ((i != 0 || j != 0) && !map.cell(t.lat, t.lon).belongsToCity())
                best = std::max(best, map.cell(t.lat, t.lon).getResourceProductionRate(FOOD));
        }
    coordinate c = map.toCenterInZeroZero(s.lat, s.lon);
    return map.cell(c.lat, c.lon).getResourceProductionRate(FOOD) + best >= 2;
}

// Is there any shield around?  A city with none never builds anything, not even the Worker whose
// roads would give it some.
static bool hasShields(coordinate s)
{
    for (int i = -3; i <= 3; i++)
        for (int j = -3; j <= 3; j++)
        {
            coordinate t = map.worldStep(s.lat, s.lon, i, j);
            if (!map.cell(t.lat, t.lon).belongsToCity() && map.cell(t.lat, t.lon).getResourceProductionRate(SHIELDS) > 0)
                return true;
        }
    return false;
}

// The best city spot within MIRA_SPOT_SEARCH steps over land the faction may enter, worth its
// value minus two points per step.  A spot is returned only if a path to it exists.
static bool bestCitySpot(Unit* s, coordinate &spot)
{
    std::map<std::pair<int,int>, int> dist;
    std::queue<coordinate> q;
    coordinate start = map.toCenterInZeroZero(s->latitude, s->longitude);
    q.push(start);
    dist[{start.lat, start.lon}] = 0;

    std::vector<std::pair<int, coordinate>> candidates;
    while (!q.empty())
    {
        coordinate c = q.front(); q.pop();
        int d = dist[{c.lat, c.lon}];

        if (isGoodCitySpot(c.lat, c.lon) && feeds(c) && hasShields(c))
            candidates.push_back({spotValue(c) - 2*d, c});

        if (d >= MIRA_SPOT_SEARCH)
            continue;

        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++)
            {
                coordinate n = map.worldStep(c.lat, c.lon, i, j);
                if (dist.count({n.lat, n.lon}))
                    continue;
                mapcell &cell = map.cell(n.lat, n.lon);
                if (cell.code != LAND || evaluateLandEntry(s->faction, cell) == LandEntry::BLOCKED)
                    continue;
                dist[{n.lat, n.lon}] = d + 1;
                q.push(n);
            }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const std::pair<int, coordinate> &a, const std::pair<int, coordinate> &b) { return a.first > b.first; });

    // Only the first few: findPath is the expensive part.
    for (int k = 0; k < (int)candidates.size() && k < 3; k++)
    {
        coordinate c = candidates[k].second;
        if (c == s->getCoordinate() || !findPath(s, c.lat, c.lon).empty())
        {
            spot = c;
            return true;
        }
    }

    // Nothing good nearby: the closest spot anywhere on the landmass, as ai.cpp does.
    bool found = false;
    spot = findCitySpot(s->getCoordinate(), s->faction, found);
    return found && !(spot == s->getCoordinate()) && feeds(spot);
}

// The closest own city (Chebyshev), optionally only the ones short of defenders.
static City* closestCity(Unit* u, bool needingDefense)
{
    City* best = nullptr;
    int bestd = 1 << 30;
    int width = map.maxlon - map.minlon;
    for (auto& [cid, c] : cities)
    {
        if (c->faction != u->faction || (needingDefense && garrison(c) > 0))
            continue;
        int dlat = abs(c->latitude - u->latitude);
        int dlon = abs(c->longitude - u->longitude);
        if (dlon > width/2) dlon = width - dlon;
        int d = std::max(dlat, dlon);
        if (d < bestd && (d == 0 || !findPath(u, c->latitude, c->longitude).empty()))
        {
            bestd = d;
            best = c;
        }
    }
    return best;
}

// A unit that was the active one too many times this year cannot do what it was told (no path,
// a refused order): it rests, so the turn can end.
static bool stuck(Unit* u)
{
    auto &a = activity[u->id];
    if (a.first != year)
        a = {year, 0};
    return ++a.second > MIRA_STUCK_CALLS;
}

// How a unit was when it got its last order: the same unit, active again in the same year with
// nothing changed, was refused (no path, a closed border, an enemy it cannot fight).
struct LastOrder { int year, lat, lon; float moves; int cargo; };
static std::map<int, LastOrder> lastOrder;

static bool refused(Unit* u)
{
    Ship* ship = dynamic_cast<Ship*>(u);        // Landing somebody changes only the cargo.
    LastOrder now = { year, u->latitude, u->longitude, (float)u->availablemoves, ship != nullptr ? ship->manifest() : 0 };
    auto it = lastOrder.find(u->id);
    bool same = it != lastOrder.end() && it->second.year == now.year && it->second.lat == now.lat && it->second.lon == now.lon
                && it->second.moves == now.moves && it->second.cargo == now.cargo;
    lastOrder[u->id] = now;
    return same;
}

// ---- Overseas ----------------------------------------------------------------------------

// Every land tile connected to this one (the 8 neighbours, as units walk).
static std::set<std::pair<int,int>> landmass(coordinate from)
{
    std::set<std::pair<int,int>> seen;
    std::queue<coordinate> q;
    coordinate start = map.toCenterInZeroZero(from.lat, from.lon);
    if (map.cell(start.lat, start.lon).code != LAND)
        return seen;
    q.push(start);
    seen.insert({start.lat, start.lon});
    while (!q.empty())
    {
        coordinate c = q.front(); q.pop();
        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++)
            {
                coordinate n = map.worldStep(c.lat, c.lon, i, j);
                if (map.cell(n.lat, n.lon).code == LAND && seen.insert({n.lat, n.lon}).second)
                    q.push(n);
            }
    }
    return seen;
}

static bool coastal(coordinate c)
{
    for (int i = -1; i <= 1; i++)
        for (int j = -1; j <= 1; j++)
        {
            coordinate n = map.worldStep(c.lat, c.lon, i, j);
            if (map.cell(n.lat, n.lon).code == OCEAN)
                return true;
        }
    return false;
}

// The closest good city spot on the coast of ANOTHER landmass than `from`'s, free land so a ship
// can land a settler on it.
static bool overseasSpot(coordinate from, coordinate &spot)
{
    std::set<std::pair<int,int>> home = landmass(from);
    int width = map.maxlon - map.minlon;
    int best = 1 << 30;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            if (home.count({lat, lon}) || map.cell(lat, lon).code != LAND || !map.cell(lat, lon).isFreeLand())
                continue;
            int dlat = abs(lat - from.lat);
            int dlon = abs(lon - from.lon);
            if (dlon > width/2) dlon = width - dlon;
            int d = std::max(dlat, dlon);
            if (d < best && coastal(coordinate(lat, lon)) && isGoodCitySpot(lat, lon) && feeds(coordinate(lat, lon)))
            {
                best = d;
                spot = coordinate(lat, lon);
            }
        }
    return best < (1 << 30);
}

// The search above looks at the whole map: each faction keeps its answer some years, good or bad.
static bool knownOverseasSpot(int faction, coordinate from, coordinate &spot)
{
    struct Answer { int year; bool found; coordinate spot; };
    static std::map<int, Answer> answers;

    auto it = answers.find(faction);
    bool fresh = it != answers.end() && year >= it->second.year && year - it->second.year < MIRA_REVIEW_YEARS;
    if (fresh && it->second.found)      // Somebody may have settled there, or walked over it.
        fresh = map.cell(it->second.spot.lat, it->second.spot.lon).isFreeLand() && isGoodCitySpot(it->second.spot.lat, it->second.spot.lon);
    if (!fresh)
    {
        coordinate s(0,0);
        bool found = overseasSpot(from, s);
        it = answers.insert_or_assign(faction, Answer{year, found, s}).first;
    }
    spot = it->second.spot;
    return it->second.found;
}

static Ship* factionShip(int faction)
{
    for (auto& [uid, u] : units)
        if (u->faction == faction && u->getMovementType() == OCEANTYPE && !u->isDying())
            if (Ship* ship = dynamic_cast<Ship*>(u))
                return ship;
    return nullptr;
}

// The first person aboard (there may be resources too), or nullptr.
static Unit* firstPassenger(Ship* ship)
{
    for (Shippable* s : ship->getCargo())
        if (Unit* passenger = dynamic_cast<Unit*>(s))
            return passenger;
    return nullptr;
}

// ---- War ---------------------------------------------------------------------------------

// Does this unit beat everybody standing there?  @NOTE: As attack(): the higher one wins, a tie is
// a coin.  Only a warmonger flips it.
static bool beats(Unit* u, coordinate c)
{
    for (Unit* e : unitsAt(c))
        if (e->faction != u->faction &&
            (e->getDefense() > u->getAttack() || (e->getDefense() == u->getAttack() && !personality(u->faction).warmonger)))
            return false;
    return true;
}

// Where a warmonger goes next: the closest foreign city its cities can walk to, or else the closest
// one across the sea with a free coast by its side to land on.
struct WarPlan
{
    int year = 0;
    int cityid = -1;
    bool overseas = false;
    coordinate landing = coordinate(0,0);
};

static bool freeCoast(coordinate c)
{
    return map.cell(c.lat, c.lon).code == LAND && map.cell(c.lat, c.lon).isFreeLand() && coastal(c);
}

// The landing tile next to a city: free coast, as close to it as possible.
static bool landingNear(City* target, coordinate &landing)
{
    for (int r = 1; r <= 5; r++)
        for (int i = -r; i <= r; i++)
            for (int j = -r; j <= r; j++)
            {
                if (std::max(abs(i), abs(j)) != r)
                    continue;
                coordinate t = map.worldStep(target->latitude, target->longitude, i, j);
                if (freeCoast(t))
                {
                    landing = t;
                    return true;
                }
            }
    return false;
}

static WarPlan makeWarPlan(int me)
{
    WarPlan plan;
    plan.year = year;

    // One search from every city at once, over any land: a war opens the borders.
    std::set<std::pair<int,int>> seen;
    std::queue<coordinate> q;
    std::vector<City*> mine, foreign;
    std::map<std::pair<int,int>, int> foreignAt;
    for (auto& [cid, c] : cities)
    {
        coordinate t = c->getCoordinate();
        if (c->faction != me)
        {
            foreign.push_back(c);
            foreignAt[{t.lat, t.lon}] = cid;
            continue;
        }
        mine.push_back(c);
        q.push(t);
        seen.insert({t.lat, t.lon});
    }
    if (mine.empty() || foreign.empty())
        return plan;

    while (!q.empty())
    {
        coordinate c = q.front(); q.pop();
        auto it = foreignAt.find({c.lat, c.lon});
        if (it != foreignAt.end())
        {
            plan.cityid = it->second;
            return plan;
        }
        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++)
            {
                coordinate n = map.worldStep(c.lat, c.lon, i, j);
                if (map.cell(n.lat, n.lon).code == LAND && seen.insert({n.lat, n.lon}).second)
                    q.push(n);
            }
    }

    // Nobody on this land: across the sea.
    int best = 1 << 30;
    for (City* c : foreign)
        for (City* m : mine)
        {
            coordinate landing(0,0);
            int d = steps(c->getCoordinate(), m->getCoordinate());
            if (d < best && landingNear(c, landing))
            {
                best = d;
                plan.cityid = c->id;
                plan.overseas = true;
                plan.landing = landing;
            }
        }
    return plan;
}

// The plan is kept some years, unless its city fell or its beach was taken.
static WarPlan& warPlan(int me)
{
    static std::map<int, WarPlan> plans;

    WarPlan &plan = plans[me];
    auto target = cities.find(plan.cityid);
    bool good = year >= plan.year && year - plan.year < MIRA_REVIEW_YEARS
                && (plan.cityid == -1 || (target != cities.end() && target->second->faction != me))
                && (!plan.overseas || map.cell(plan.landing.lat, plan.landing.lon).isFreeLand());
    if (!good)
        plan = makeWarPlan(me);
    return plan;
}

// The cities at war with u's faction it would take: empty ones for the basic player, the ones whose
// defenders it beats for a warmonger, none for a pacifist.
static std::vector<coordinate> citiesToTake(Unit* u)
{
    std::vector<coordinate> targets;
    const Personality &p = personality(u->faction);
    if (p.pacifist || u->getAttack() <= 0)
        return targets;
    for (auto& [cid, e] : cities)
        if (e->faction != u->faction && diplomacy[u->faction][e->faction].status == FOE
            && (!e->isDefendedCity() || (p.warmonger && beats(u, e->getCoordinate()))))
            targets.push_back(e->getCoordinate());
    return targets;
}

// Enemy units in the open it beats: near one of its cities, or near the unit for a warmonger.
static std::vector<coordinate> unitsToFight(Unit* u)
{
    std::vector<coordinate> targets;
    const Personality &p = personality(u->faction);
    if (p.pacifist || u->getAttack() <= 0)
        return targets;
    for (auto& [uid, e] : units)
    {
        if (e->faction == u->faction || e->getMovementType() != LANDTYPE || e->isDying()
            || diplomacy[u->faction][e->faction].status != FOE)
            continue;
        coordinate t = e->getCoordinate();
        if (map.cell(t.lat, t.lon).code != LAND || steps(t, u->getCoordinate()) > MIRA_SORTIE)
            continue;
        if (findCityAt(t.lat, t.lon) == nullptr && beats(u, t))
            targets.push_back(t);
    }
    return targets;
}

// ---- The turn ----------------------------------------------------------------------------

static void offerTreaty(int me, int other, int status)
{
    CommandOrder co;
    co.command = Command::OfferTreatyOrder;
    co.parameters.factionid       = me;
    co.parameters.targetfactionid = other;
    co.parameters.status          = status;
    coordinator.push(co);
}

// Has any unit of the two factions seen the other's people?
static bool haveMet(int me, int other)
{
    for (auto& [uid, u] : units)
    {
        if (u->faction != me)
            continue;
        for (auto& [vid, v] : units)
            if (v->faction == other && steps(u->getCoordinate(), v->getCoordinate()) <= 5)
                return true;
        for (auto& [cid, c] : cities)
            if (c->faction == other && steps(u->getCoordinate(), c->getCoordinate()) <= 5)
                return true;
    }
    return false;
}

// Answers the offers, and offers its treaty to whoever it met and is not at peace with.  A
// warmonger with an army refuses everything and attacks the city of its plan.
static void miraDiplomacy(int me)
{
    const Personality &p = personality(me);
    bool armed = p.warmonger && armySize(me) >= MIRA_WAR_PARTY;

    for (auto& f : factions)
    {
        if (f->id == me)
            continue;

        Diplomacy &d = diplomacy[me][f->id];
        if (d.hasOfferFrom(f->id, year))
        {
            // Never below what they already have.
            offerTreaty(me, f->id, armed ? (int)NO_CONTACT : std::max(p.treaty, d.status));
            continue;
        }

        bool first = d.status == NO_CONTACT;
        if (p.warmonger || d.status >= PEACE)
            continue;

        // A year at a time for the new ones: looking for them is the expensive part.  Not for a
        // human, who expects the emissary when they meet.
        if (first && ((f->autoPlayer && year % MIRA_REVIEW_YEARS != 0) || !haveMet(me, f->id)))
            continue;

        auto last = lastOffer.find({me, f->id});
        if (last == lastOffer.end() || year - last->second >= 20 || year < last->second)
        {
            lastOffer[{me, f->id}] = year;
            offerTreaty(me, f->id, p.treaty);
        }
    }

    if (armed)
    {
        auto target = cities.find(warPlan(me).cityid);
        if (target != cities.end() && diplomacy[me][target->second->faction].status != FOE)
        {
            CommandOrder co;
            co.command = Command::SetDiplomacyOrder;
            co.parameters.factionid       = me;
            co.parameters.targetfactionid = target->second->faction;
            co.parameters.status          = FOE;
            coordinator.push(co);
        }
    }
}

// The cheapest way to an unknown technology: how much science it takes to get there from what is
// known, and the known technology to invest in now.  Science put in a parent counts by its weight,
// so a technology costs what it needs to fire / weight through each of its parents.  The essential
// parents that are missing come first, all of them.
struct ResearchPath { float cost; int invest; };

static ResearchPath researchPath(const TechGraph &g, int techid, std::map<int, ResearchPath> &known)
{
    auto it = known.find(techid);
    if (it != known.end())
        return it->second;

    ResearchPath best = { 1e30f, 0 };
    ResearchPath missing = { 0, 0 };
    const Tech* tech = g.getTech(techid);
    if (tech != nullptr)
    {
        for (const TechEdge &e : tech->inputs)
            if (e.essential && !g.isDiscovered(e.from))
            {
                ResearchPath path = researchPath(g, e.from, known);
                missing.cost += path.cost;
                if (missing.invest == 0)
                    missing.invest = path.invest;
            }

        float needed = logf(TECH_FIRING_THRESHOLD / (1.0f - TECH_FIRING_THRESHOLD)) + tech->bias;
        for (const TechEdge &e : tech->inputs)
        {
            if (e.weight <= 0)
                continue;
            ResearchPath path = g.isDiscovered(e.from) ? ResearchPath{0, e.from} : researchPath(g, e.from, known);
            path.cost += needed / e.weight;
            if (path.cost < best.cost)
                best = path;
        }
    }
    if (missing.invest != 0)
        best = { best.cost + missing.cost, missing.invest };
    known[techid] = best;
    return best;
}

static void miraResearch(int me)
{
    // As chooseResearch(): a world may have no tech graph for this faction.
    if (me < 0 || me >= techtree.factionCount())
        return;

    TechGraph &g = techtree.graph(me);
    std::map<int, ResearchPath> known;
    ResearchPath path = { 1e30f, 0 };

    for (int t : personality(me).research)
        if (g.getTech(t) != nullptr && !g.isDiscovered(t))
        {
            path = researchPath(g, t, known);
            break;
        }

    // The whole list is known: the cheapest of the rest.
    if (path.invest == 0)
        for (int t : g.getTechIds())
            if (!g.isDiscovered(t) && researchPath(g, t, known).cost < path.cost)
                path = researchPath(g, t, known);

    if (path.invest != 0 && path.invest != techtree.getResearchTarget(me) && g.getFrontier().count(path.invest) > 0)
    {
        CommandOrder co;
        co.command = Command::SetResearchTargetOrder;
        co.parameters.factionid = me;
        co.parameters.techid    = path.invest;
        coordinator.push(co);
    }
}

// ---- Economy -----------------------------------------------------------------------------

// Coins a city gathers in a year when this share of the trade goes to coins.
static int coinsAt(City* c, float rate)
{
    int trade = std::max(0, c->getProductionRate(TRADE) - c->getConsumptionRate(TRADE));
    if (dee.verifyDep(cityContext(c->id), TRADE_SURPLUS_CODE))
        trade *= 2;
    return c->getProductionRate(COINS) + cityPerkProductionBonus(c, COINS) + (int)(trade * rate);
}

static int salaries(int me)
{
    int total = 0;
    for (auto& [uid, u] : units)
        if (u->faction == me)
            total += u->getConsumptionRate(COINS);
    return total;
}

// What is left in a year with this share of the trade in coins, after paying buildings and salaries.
static int balanceAt(int me, float rate)
{
    int balance = -salaries(me);
    for (auto& [cid, c] : cities)
        if (c->faction == me)
            balance += coinsAt(c, rate) - c->getBuildingConsumptionRate(COINS);
    return balance;
}

// The largest share of the trade that goes to coins, and of the coins that go to the capital.
#define MIRA_MAX_COINS 0.8f
#define MIRA_MAX_TAX   0.9f

// The faction cannot pay everybody, and it has more than one Worker per city.
static bool tooManyWorkers(int me)
{
    return countUnits(me, UNIT_WORKER) > getNumberOfCities(me) && balanceAt(me, MIRA_MAX_COINS) < 0;
}

// The rates: the least coins that pay the bills (and the debts, in some years), then the culture and
// the luxury of the personality, then science.  The tax: what the capital needs for the salaries.
static void miraEconomy(int me)
{
    const Personality &p = personality(me);
    Faction* f = factions[me];

    int debt = 0;
    for (auto& [cid, c] : cities)
        if (c->faction == me)
            debt += std::max(0, -c->resources[COINS]);

    float coins = 0.0f;
    while (coins < MIRA_MAX_COINS && balanceAt(me, coins) < debt/50)
        coins += 0.1f;
    coins = std::min(coins, MIRA_MAX_COINS);

    bool spare = coins < 0.6f;
    float rates[FUNDAMENTAL_RATES] = { coins, 0.0f, spare ? p.culture : 0.0f, spare ? p.luxury : 0.0f };
    rates[1] = 1.0f - rates[0] - rates[2] - rates[3];

    bool changed = false;
    for (int i = 0; i < FUNDAMENTAL_RATES; i++)
        changed = changed || std::abs(rates[i] - f->rates[i]) > 0.01f;
    if (changed)
    {
        CommandOrder co;
        co.command = Command::SetFundamentalRatesOrder;
        co.parameters.factionid = me;
        for (int i = 0; i < FUNDAMENTAL_RATES; i++)
            co.parameters.rates[i] = rates[i];
        coordinator.push(co);
    }

    City* capital = factionCapital(me);
    if (capital == nullptr)
        return;

    int need = salaries(me) + capital->getBuildingConsumptionRate(COINS) - coinsAt(capital, coins) + std::max(0, -capital->resources[COINS])/50;
    float tax = 0.0f;
    auto collected = [&](float t)
    {
        int total = 0;
        for (auto& [cid, c] : cities)
            if (c->faction == me && c != capital)
                total += (int)(coinsAt(c, coins) * t);
        return total;
    };
    while (tax < MIRA_MAX_TAX && collected(tax) < need)
        tax += 0.1f;
    tax = std::min(tax, MIRA_MAX_TAX);

    if (std::abs(tax - f->citytax) > 0.01f)
    {
        CommandOrder co;
        co.command = Command::SetCityTaxOrder;
        co.parameters.factionid = me;
        co.parameters.rates[0] = tax;
        coordinator.push(co);
    }
}

// The best government it can have, and the religion most of its people follow.
static void miraSociety(int me)
{
    std::vector<int> available = availableGovernments(me, dee);
    for (int g : personality(me).governments)
    {
        if (std::find(available.begin(), available.end(), g) == available.end())
            continue;
        if (factions[me]->gvt != g)
        {
            CommandOrder co;
            co.command = Command::SetGovernmentOrder;
            co.parameters.factionid    = me;
            co.parameters.governmentid = g;
            coordinator.push(co);
        }
        break;
    }

    float people = 0;
    std::map<int, float> followers;
    for (auto& [cid, c] : cities)
        if (c->faction == me)
        {
            people += c->getCityPop();
            for (int r = 1; r < (int)c->religion.size(); r++)
                followers[r] += c->religion[r] * c->getCityPop();
        }

    int best = RELIGION_NONE;
    for (int r : availableReligions(dee))
        if (r != RELIGION_NONE && followers[r] > people/3 && followers[r] > followers[best])
            best = r;
    if (best != RELIGION_NONE && best != factions[me]->religion)
    {
        CommandOrder co;
        co.command = Command::SetStateReligionOrder;
        co.parameters.factionid  = me;
        co.parameters.religionid = best;
        coordinator.push(co);
    }
}

// ---- Production ----------------------------------------------------------------------------

// One of each buildable, never placed in the world: their numbers are read from here, so a change
// in a unit or in a building reaches the AI by itself.
static Buildable* sample(BuildableFactory* bf)
{
    static std::map<int, Buildable*> samples;
    auto it = samples.find(bf->getId());
    if (it == samples.end())
        it = samples.insert({bf->getId(), bf->create()}).first;
    return it->second;
}

// Does the city have everything but the shields and the food (those come with the years)?
static bool hasMaterials(City* c, BuildableFactory* bf)
{
    std::vector<int> required = bf->getRequiredResources();
    std::unordered_map<int, Resource*> stock;
    for (int r : required)
        stock[r] = new Resource{r, r == SHIELDS || r == FOOD ? 1 << 20 : c->resources[r]};

    std::vector<Resource*> used = bf->fullfillment(stock);
    bool enough = !used.empty();

    for (Resource* r : used) delete r;
    for (int r : required) { delete stock[r]; stock[r] = nullptr; }
    return enough;
}

static bool canBuild(City* c, int id)
{
    BuildableFactory* bf = buildableFactoryById(id);
    return bf != nullptr && canCityBuild(c, bf) && hasMaterials(c, bf);
}

// The strongest land unit the city can build now, in attack or in defense, that does not take a
// lifetime of shields.  On a tie the cheapest one, then the best at the other thing.
static Unit* bestUnit(City* c, bool attack, int &id)
{
    int patience = std::max(60, 40 * cityProductionRate(c, SHIELDS));
    Unit* best = nullptr;
    int bestcost = 0;
    id = BUILDABLE_NONE;
    for (BuildableFactory* bf : allBuildableFactories())
    {
        if (sample(bf)->getType() != BuildableType::UNIT)
            continue;
        Unit* u = static_cast<Unit*>(sample(bf));
        int cost = bf->getRequiredAmount(SHIELDS);
        if (u->getMovementType() != LANDTYPE || u->getAttack() <= 0 || u->getDefense() <= 0 || cost > patience
            || !canCityBuild(c, bf) || !hasMaterials(c, bf))
            continue;

        float value = attack ? u->getAttack() : u->getDefense();
        float other = attack ? u->getDefense() : u->getAttack();
        float bestvalue = best == nullptr ? -1 : (attack ? best->getAttack() : best->getDefense());
        float bestother = best == nullptr ? -1 : (attack ? best->getDefense() : best->getAttack());
        if (value > bestvalue || (value == bestvalue && (cost < bestcost || (cost == bestcost && other > bestother))))
        {
            best = u;
            bestcost = cost;
            id = bf->getId();
        }
    }
    return best;
}

// The buildings worth having, in order, and the population that makes them pay.
// @NOTE: The Collosseum is not here: it has no perk yet.
struct WantedBuilding { int id; int pop; };
static const WantedBuilding WANTED_BUILDINGS[] = {
    { BUILDABLE_GRANARY, 2 },     { BUILDABLE_MARKET, 3 },          { BUILDABLE_AQUEDUCT, 3 },
    { BUILDABLE_FORGE, 3 },       { BUILDABLE_OBSERVATORY, 4 },     { BUILDABLE_SUPERMARKET, 3 },
    { BUILDABLE_HOSPITAL, 3 },    { BUILDABLE_ROLLINGHOUSE, 3 },    { BUILDABLE_PROCESSINGPLANT, 3 },
    { BUILDABLE_TEXTILEMILL, 3 }, { BUILDABLE_FACTORY, 3 },         { BUILDABLE_ARMORY, 3 },
    { BUILDABLE_PHARMA, 3 },      { BUILDABLE_WAREHOUSE, 6 }
};

// What the city builds next.
static int chooseProduction(City* c)
{
    const Personality &p = personality(c->faction);
    int ncities  = getNumberOfCities(c->faction);
    int nworkers = countUnits(c->faction, UNIT_WORKER);
    int nsettlers = countUnits(c->faction, UNIT_SETTLER);
    int defender = BUILDABLE_NONE, soldier = BUILDABLE_NONE;
    Unit* strongest = bestUnit(c, false, defender);
    int ndefenders = garrison(c);

    if (ndefenders == 0)
        return defender;

    // Any tile of this city that a Worker could still improve?
    bool work = false;
    for (int i = -3; i <= 3 && !work; i++)
        for (int j = -3; j <= 3 && !work; j++)
            if (c->workingOn(i, j))
            {
                coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
                work = wantedImprovement(c->faction, t.lat, t.lon, true) != Command::None;
            }

    if (work && nworkers < ncities)
        return BUILDABLE_WORKER;

    bool found = false;
    findCitySpot(c->getCoordinate(), c->faction, found);

    if (c->getCityPop() > 1 && nsettlers < ncities/2 + 1 && canBuild(c, BUILDABLE_SETTLER) && found)
        return BUILDABLE_SETTLER;

    // The army comes before the buildings (but the Barracks), for whoever it is for.
    if (p.warmonger && armySize(c->faction) < ncities + MIRA_WAR_PARTY && balanceAt(c->faction, MIRA_MAX_COINS) > 0)
    {
        WarPlan &plan = warPlan(c->faction);
        if (plan.cityid != -1)
        {
            if (canBuild(c, BUILDABLE_BARRACKS))
                return BUILDABLE_BARRACKS;
            if (plan.overseas && coastal(c->getCoordinate()) && factionShip(c->faction) == nullptr && canBuild(c, BUILDABLE_TRIREME))
                return BUILDABLE_TRIREME;
            if (bestUnit(c, true, soldier) != nullptr)
                return soldier;
        }
    }

    // No land left here: more land across the sea, from a port.
    coordinate spot(0,0);
    if (!found && coastal(c->getCoordinate()) && knownOverseasSpot(c->faction, c->getCoordinate(), spot))
    {
        Ship* ship = factionShip(c->faction);
        if (ship == nullptr && canBuild(c, BUILDABLE_TRIREME))
            return BUILDABLE_TRIREME;
        if (ship != nullptr && ship->getCoordinate() == c->getCoordinate() && nsettlers == 0
            && c->getCityPop() > 1 && canBuild(c, BUILDABLE_SETTLER))
            return BUILDABLE_SETTLER;
    }

    // A war: a second defender before anything else, and veterans.
    if (atWar(c->faction))
    {
        if (ndefenders < 2)
            return defender;
        if (c->getCityPop() > 1 && canBuild(c, BUILDABLE_BARRACKS))
            return BUILDABLE_BARRACKS;
    }

    // The capital was lost: the city with the most shields builds the Palace.
    if (factionCapital(c->faction) == nullptr && canBuild(c, BUILDABLE_PALACE))
    {
        City* best = c;
        for (auto& [cid, o] : cities)
            if (o->faction == c->faction && cityProductionRate(o, SHIELDS) > cityProductionRate(best, SHIELDS))
                best = o;
        if (best == c)
            return BUILDABLE_PALACE;
    }

    // Each one costs a coin a year.
    if (balanceAt(c->faction, MIRA_MAX_COINS) > 0)
        for (const WantedBuilding &w : WANTED_BUILDINGS)
        {
            if (c->getCityPop() < w.pop || !canBuild(c, w.id))
                continue;
            // A factory without its materials makes nothing.  (True for the buildings that need none.)
            bool enough = false;
            buildingInputs(c, static_cast<Building*>(sample(buildableFactoryById(w.id))), enough);
            if (enough)
                return w.id;
        }

    if (work && nworkers < 2*ncities)
        return BUILDABLE_WORKER;

    if (ndefenders < wantedGarrison(c))
        return defender;

    // The garrison got old: a better one.  The old one is dismissed by miraGarrisons().
    float now = 0;
    for (Unit* u : unitsAt(c->getCoordinate()))
        if (u->faction == c->faction && isDefender(u))
            now = std::max(now, u->getDefense());
    float bonus = dee.verifyDep(cityContext(c->id), VETERAN_CODE) ? 1.0f + VETERAN_BONUS : 1.0f;
    if (strongest != nullptr && strongest->getDefense() * bonus > now)
        return defender;

    return BUILDABLE_NONE;
}

static void produce(City* c, int choice)
{
    // The city's buildable list is filled first, then the choice is checked against it.
    CommandOrder populate;
    populate.command = Command::PopulateBuildableOrder;
    populate.parameters.cityid = c->id;
    coordinator.push(populate);

    CommandOrder change;
    change.command = Command::ChangeProductionOrder;
    change.parameters.cityid = c->id;
    change.parameters.selectedbuildableid = choice;
    coordinator.push(change);
}

static void miraCities(int me)
{
    // City -> the year it found nothing to build, not to search again every year.
    static std::map<int, int> idle;

    for (auto& [cid, c] : cities)
    {
        if (c->faction != me)
            continue;

        if (!c->productionQueue.empty())
        {
            BuildableFactory* bf = c->productionQueue.front();
            Buildable* b = sample(bf);
            bool defends = b->getType() == BuildableType::UNIT && static_cast<Unit*>(b)->getDefense() > 0;

            // Changing keeps the shields, so there is nothing to lose: an empty city wants its
            // defender first, and what lost its materials (used by a factory) may never come.
            if (hasMaterials(c, bf) && (defends || garrison(c) > 0))
                continue;
        }
        else if (idle.count(cid) && year >= idle[cid] && year - idle[cid] < MIRA_REVIEW_YEARS/2 && garrison(c) > 0)
            continue;

        int choice = chooseProduction(c);
        if (choice != BUILDABLE_NONE)
            produce(c, choice);
        else
            idle[cid] = year;
    }
}

// Looks at the fortified units: the ones a city does not need go where they are useful (they are
// woken up, moveSoldier() decides), and the old ones are dismissed, they cost a coin each.
static void miraGarrisons(int me)
{
    const Personality &p = personality(me);

    bool empty = false;
    for (auto& [cid, c] : cities)
        empty = empty || (c->faction == me && garrison(c) == 0);

    for (auto& [cid, c] : cities)
    {
        if (c->faction != me)
            continue;

        std::vector<Unit*> here;
        for (Unit* u : unitsAt(c->getCoordinate()))
            if (u->faction == me && isDefender(u) && u->isFortified())
                here.push_back(u);
        if (here.size() < 2)
            continue;

        // The best defender first: that one stays.
        std::sort(here.begin(), here.end(), [](Unit* a, Unit* b) { return a->getDefense() > b->getDefense(); });

        int id = BUILDABLE_NONE;
        Unit* model = p.warmonger ? bestUnit(c, true, id) : nullptr;
        for (int i = 1; i < (int)here.size(); i++)
        {
            Unit* u = here[i];
            bool old = p.warmonger ? (model != nullptr && u->getAttack()*2 <= model->getAttack())
                                   : (i >= wantedGarrison(c) && u->getDefense() < here[0]->getDefense());
            if (u->availablemoves > 0 && (empty || !citiesToTake(u).empty() || (p.warmonger && warPlan(me).overseas)))
                unitOrder(Command::ActivateUnitOrder, u);
            else if (old)
                unitOrder(Command::DisbandUnitOrder, u);
        }
    }
}

// What a year of the city is worth with these totals: nobody starves, then some shields to build
// with (a city without them never gets a Worker nor a defender), then food to grow, then the rest.
static int tilesValue(City* c, int food, int shields, int others)
{
    int surplus = food - c->getConsumptionRate(FOOD);
    int enough = 1 + c->getCityPop()/3;
    return (surplus < 0 ? 100*surplus : 3*surplus) + 4*std::min(shields, enough) + 2*std::max(0, shields - enough) + others;
}

// The city picks its tiles on food alone, the first one on a tie.  One swap per city per turn, the
// one that improves tilesValue() the most.
static void miraTiles(int me)
{
    auto tileOrder = [](Command command, City* c, int i, int j)
    {
        CommandOrder co;
        co.command = command;
        co.parameters.cityid = c->id;
        co.parameters.latitude = i;
        co.parameters.longitude = j;
        coordinator.push(co);
    };

    struct Yield { int i, j, food, shields, others; };

    for (auto& [cid, c] : cities)
    {
        if (c->faction != me)
            continue;

        int food = 0, shields = 0, others = 0;
        std::vector<Yield> free, worked;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
            {
                bool working = c->workingOn(i, j);
                if (!working && c->occupied(i, j))
                    continue;
                coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
                mapcell &cell = map.cell(t.lat, t.lon);
                Yield y = { i, j, cell.getResourceProductionRate(FOOD), cell.getResourceProductionRate(SHIELDS),
                            cell.getResourceProductionRate(TRADE) + cell.getResourceProductionRate(COINS) };
                if (working)
                {
                    food += y.food; shields += y.shields; others += y.others;
                    if (i != 0 || j != 0)           // The centre is always worked.
                        worked.push_back(y);
                }
                else if (i != 0 || j != 0)
                    free.push_back(y);
            }

        // A worker missing (its tile was taken, or nothing had food): put it on the best one.
        bool missing = c->numberOfWorkingTiles() < c->workingTileAllowance();
        if (missing)
            worked = { Yield{0, 0, 0, 0, 0} };

        int best = tilesValue(c, food, shields, others);
        const Yield *in = nullptr, *out = nullptr;
        for (const Yield &w : worked)
            for (const Yield &f : free)
            {
                int value = tilesValue(c, food + f.food - w.food, shields + f.shields - w.shields, others + f.others - w.others);
                if (value > best)
                {
                    best = value;
                    in = &f;
                    out = &w;
                }
            }

        if (in == nullptr)
            continue;
        if (!missing)
            tileOrder(Command::DeAssignTileOrder, c, out->i, out->j);
        tileOrder(Command::AssignTileOrder, c, in->i, in->j);
    }
}

void miraPlayerTurn()
{
    int me = coordinator.a_f_id;

    // Forget the Workers that are gone.
    for (auto it = workerTarget.begin(); it != workerTarget.end(); )
        it = (units.find(it->first) == units.end()) ? workerTarget.erase(it) : std::next(it);

    miraDiplomacy(me);
    miraResearch(me);
    miraTiles(me);
    miraCities(me);
    if (year % MIRA_REVIEW_YEARS == 0)
    {
        miraEconomy(me);
        miraSociety(me);
        miraGarrisons(me);
    }

    // A ship waiting in port sails when somebody boarded it.
    for (auto& [uid, u] : units)
        if (u->faction == me && u->getMovementType() == OCEANTYPE && u->isSentry() && u->availablemoves > 0)
            if (Ship* ship = dynamic_cast<Ship*>(u))
                if (firstPassenger(ship) != nullptr)
                    unitOrder(Command::ActivateUnitOrder, u);

    // Workers resting for lack of work are woken when there is some again.
    for (auto& [uid, u] : units)
    {
        coordinate t(0,0);
        if (u->faction == me && u->getSubType() == UNIT_WORKER && u->isSentry() && u->availablemoves > 0
            && (year + uid) % 5 == 0 && (findWork(u, t) || tooManyWorkers(me)))
        {
            unitOrder(Command::ActivateUnitOrder, u);
        }
    }
}

// ---- The units -----------------------------------------------------------------------------

static void moveSettler(Unit* s)
{
    if (isGoodCitySpot(s->latitude, s->longitude) && feeds(s->getCoordinate()) && hasShields(s->getCoordinate()))
    {
        unitOrder(Command::BuildCityOrder, s);
        return;
    }

    coordinate spot(0,0);
    if (bestCitySpot(s, spot))
    {
        goTo(s, spot);
        return;
    }

    // No land left on this landmass: a ship in port with room takes it overseas.
    Ship* ship = factionShip(s->faction);
    coordinate far(0,0);
    if (ship != nullptr && knownOverseasSpot(s->faction, s->getCoordinate(), far))
    {
        if (ship->getCoordinate() == s->getCoordinate() && findShipToBoard(s, s->latitude, s->longitude) != nullptr)
        {
            unitOrder(Command::BoardShipOrder, s);
            return;
        }
        City* port = findCityAt(ship->latitude, ship->longitude);
        if (port != nullptr && port->faction == s->faction && !findPath(s, ship->latitude, ship->longitude).empty())
        {
            goTo(s, ship->getCoordinate());
            return;
        }
    }

    // No land left: the people go back home.  A faction with no home (it started on an islet
    // too small for a good spot) founds its city right here: the sea feeds it too.
    City* home = closestCity(s, false);
    if (home == nullptr && getNumberOfCities(s->faction) == 0 && map.cell(s->latitude, s->longitude).isUnassignedLand())
    {
        unitOrder(Command::BuildCityOrder, s);
        return;
    }
    if (home == nullptr)
        unitOrder(Command::SentryUnitOrder, s);
    else if (home->getCoordinate() == s->getCoordinate())
        unitOrder(Command::JoinCityOrder, s);
    else
        goTo(s, home->getCoordinate());
}

static void moveWorker(Unit* w)
{
    coordinate here = w->getCoordinate();
    auto it = workerTarget.find(w->id);

    // On its tile (or on any tile of ours that needs it): work.
    if ((it != workerTarget.end() && it->second == here) || !reserved(here, w->id))
    {
        mapcell &cell = map.cell(here.lat, here.lon);
        Command c = wantedImprovement(w->faction, here.lat, here.lon, cell.belongsToCity());
        bool sent = it != workerTarget.end() && it->second == here;
        if (c != Command::None && cell.f_id_owner == w->faction && (cell.belongsToCity() || sent))
        {
            workerTarget.insert_or_assign(w->id, here);
            unitOrder(c, w);
            return;
        }
    }

    coordinate t(0,0);
    if (findWork(w, t) && !findPath(w, t.lat, t.lon).empty())
    {
        workerTarget.insert_or_assign(w->id, t);
        goTo(w, t);
        return;
    }

    workerTarget.erase(w->id);

    // Nothing to improve and no coins for its salary: it joins the closest city.
    City* home = tooManyWorkers(w->faction) ? closestCity(w, false) : nullptr;
    if (home == nullptr)
        unitOrder(Command::SentryUnitOrder, w);
    else if (home->getCoordinate() == w->getCoordinate())
        unitOrder(Command::JoinCityOrder, w);
    else
        goTo(w, home->getCoordinate());
}

// A loaded ship sails to the closest spot overseas (or to the beach of the war plan, with soldiers)
// and lands there; an empty one goes back to the closest port of its own and waits.
static void moveShip(Ship* ship)
{
    City* here = findCityAt(ship->latitude, ship->longitude);
    coordinate spot(0,0);
    if (Unit* passenger = firstPassenger(ship))
    {
        bool found;
        if (isDefender(passenger))
        {
            WarPlan &plan = warPlan(ship->faction);
            found = plan.overseas;
            spot = plan.landing;
        }
        else
            found = knownOverseasSpot(ship->faction, here != nullptr ? here->getCoordinate() : ship->getCoordinate(), spot);
        if (found && !findPath(ship, spot.lat, spot.lon).empty())
        {
            goTo(ship, spot);
            return;
        }
    }
    else if (here == nullptr || here->faction != ship->faction)
    {
        for (auto& [cid, c] : cities)
            if (c->faction == ship->faction && coastal(c->getCoordinate()) && !findPath(ship, c->latitude, c->longitude).empty())
            {
                goTo(ship, c->getCoordinate());
                return;
            }
    }
    unitOrder(Command::SentryUnitOrder, ship);
}

static void moveSoldier(Unit* u)
{
    City* here = findCityAt(u->latitude, u->longitude);

    // Holding a city that has no one else: stay.
    if (here != nullptr && here->faction == u->faction)
    {
        int others = 0;
        for (auto& [uid, v] : units)
            if (v != u && v->faction == u->faction && isDefender(v) && !v->isAuto() && v->getCoordinate() == here->getCoordinate())
                others++;
        if (others == 0)
        {
            unitOrder(Command::FortifyUnitOrder, u);
            return;
        }
    }

    // A city of ours without defense goes first.
    City* c = closestCity(u, true);
    if (c != nullptr)
    {
        goTo(u, c->getCoordinate());
        return;
    }

    // The enemies it beats: first the ones around, then the cities.
    if (goToNearest(u, unitsToFight(u)) || goToNearest(u, citiesToTake(u)))
        return;

    // Nobody to fight on this land: by ship.
    if (personality(u->faction).warmonger && warPlan(u->faction).overseas)
    {
        City* target = cities[warPlan(u->faction).cityid];
        Ship* ship = factionShip(u->faction);
        if (ship != nullptr && diplomacy[u->faction][target->faction].status == FOE && beats(u, target->getCoordinate()))
        {
            if (ship->getCoordinate() == u->getCoordinate() && findShipToBoard(u, u->latitude, u->longitude) != nullptr)
            {
                unitOrder(Command::BoardShipOrder, u);
                return;
            }
            City* port = findCityAt(ship->latitude, ship->longitude);
            if (port != nullptr && port != here && port->faction == u->faction && !findPath(u, port->latitude, port->longitude).empty())
            {
                goTo(u, port->getCoordinate());
                return;
            }
        }
    }

    if (here == nullptr || here->faction != u->faction)
    {
        City* home = closestCity(u, false);
        if (home != nullptr && !(home->getCoordinate() == u->getCoordinate()))
        {
            goTo(u, home->getCoordinate());
            return;
        }
    }

    unitOrder(Command::FortifyUnitOrder, u);
}

void miraPlayerMoveUnits()
{
    if (units.find(coordinator.a_u_id) == units.end())
        return;

    Unit* u = units[coordinator.a_u_id];
    if (u->faction != coordinator.a_f_id || u->isWorking() || u->isAuto() || u->isDying())
        return;

    if (stuck(u))
    {
        unitOrder(isDefender(u) ? Command::FortifyUnitOrder : Command::SentryUnitOrder, u);
        return;
    }

    // It would choose the same again: it thinks again next turn.
    if (refused(u))
    {
        unitOrder(Command::SkipUnitOrder, u);
        return;
    }

    if (Ship* ship = dynamic_cast<Ship*>(u))
        moveShip(ship);
    else if (u->getMovementType() != LANDTYPE || shipCarrying(u) != nullptr)
        unitOrder(Command::SentryUnitOrder, u);
    else if (u->getSubType() == UNIT_SETTLER)
        moveSettler(u);
    else if (u->getSubType() == UNIT_WORKER)
        moveWorker(u);
    else if (isDefender(u))
        moveSoldier(u);
    else
        unitOrder(Command::SentryUnitOrder, u);
}
