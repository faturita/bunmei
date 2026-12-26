/* ai_mira.cpp -- Mira's automatic player.
 *
 * The plan, in the order it matters on this map:
 *   1. Food is what makes a city grow, and unimproved land feeds a pop 2 city at most: Workers
 *      irrigate (then road, then mine) the tiles the cities work.
 *   2. Settlers go to the BEST spot within reach (food, water, shields), not the closest one.
 *   3. Every city keeps one defender; extra units take undefended enemy cities when allowed.
 *   4. Buildings when there is nothing better: Granary, Market, Observatory.
 *   5. Peace with everybody it meets, and research steered towards what it builds.
 *
 * @NOTE: Everything it does goes through CommandOrders (nothing in the model is written here),
 *   as a remote player would play.  It reads the whole model, as ai.cpp does.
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

// How far (in steps) a Settler looks for the best spot before settling for the closest one.
#define MIRA_SPOT_SEARCH 12
// A unit active this many times in one year is stuck: it is put to rest (see stuck()).
#define MIRA_STUCK_CALLS 40

// The Worker -> tile it is going to improve, so two Workers never pick the same tile.
static std::map<int, coordinate> workerTarget;
// Unit -> (year, times it was the active unit that year), for stuck().
static std::map<int, std::pair<int,int>> activity;
// Faction pair -> last year a peace offer was sent, so offers are not repeated every turn.
static std::map<std::pair<int,int>, int> lastOffer;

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

// Defenders in the city, plus the ones already walking to it.
static int garrison(City* c)
{
    int n = 0;
    for (auto& [uid, u] : units)
        if (u->faction == c->faction && isDefender(u) &&
            (u->getCoordinate() == c->getCoordinate() || (u->isAuto() && u->target == c->getCoordinate())))
            n++;
    return n;
}

static int countUnits(int faction, int subtype)
{
    int n = 0;
    for (auto& [uid, u] : units)
        if (u->faction == faction && u->getSubType() == subtype)
            n++;
    return n;
}

// The improvement a Worker should build on this tile now, or None.  Irrigation first (food is
// what grows a city), mines on hills and mountains, roads everywhere (+1 shield, +1 trade).
static Command wantedImprovement(int lat, int lon)
{
    mapcell &cell = map.cell(lat, lon);
    if (cell.code != LAND)
        return Command::None;

    if (!cell.hasIrrigation() && tileBiomaAllowsImprovement(improvementbiomarestrictions, IRRIGATION, cell.bioma)
        && tileHasWaterOasisOrIrrigationNearby(lat, lon))
        return Command::BuildIrrigationOrder;

    int base = cell.bioma & 0xf0;
    if (!cell.hasMine() && (base == HILLS || base == MOUNTAINS))
        return Command::BuildMineOrder;

    if (!cell.hasRoad())
        return Command::BuildRoadOrder;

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

// The closest tile worked by one of the faction's cities that still needs an improvement.
static bool findWork(Unit* w, coordinate &found)
{
    int best = 1 << 30;
    int width = map.maxlon - map.minlon;
    for (auto& [cid, c] : cities)
    {
        if (c->faction != w->faction)
            continue;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
            {
                if (!c->workingOn(i, j))
                    continue;
                coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
                if (wantedImprovement(t.lat, t.lon) == Command::None || reserved(t, w->id))
                    continue;

                int dlat = abs(t.lat - w->latitude);
                int dlon = abs(t.lon - w->longitude);
                if (dlon > width/2) dlon = width - dlon;
                int d = std::max(dlat, dlon);
                if (d < best)
                {
                    best = d;
                    found = t;
                }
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

        if (isGoodCitySpot(c.lat, c.lon) && feeds(c))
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

static Ship* factionShip(int faction)
{
    for (auto& [uid, u] : units)
        if (u->faction == faction && !u->isDying())
            if (Ship* ship = dynamic_cast<Ship*>(u))
                return ship;
    return nullptr;
}

static bool carriesPassengers(Ship* ship)
{
    for (auto& [uid, u] : units)
        if (shipCarrying(u) == ship)
            return true;
    return false;
}

// ---- The turn ----------------------------------------------------------------------------

// Answers every offer up to peace, and offers peace to whoever it met and is not at peace with.
static void miraDiplomacy(int me)
{
    for (auto& f : factions)
    {
        if (f->id == me)
            continue;

        Diplomacy &d = diplomacy[me][f->id];
        if (d.hasOfferFrom(f->id, year))
        {
            CommandOrder co;
            co.command = Command::OfferTreatyOrder;
            co.parameters.factionid       = me;
            co.parameters.targetfactionid = f->id;
            co.parameters.status          = std::max((int)PEACE, d.status);
            coordinator.push(co);
        }
        else if (d.status != NO_CONTACT && d.status < PEACE)
        {
            int &last = lastOffer[{me, f->id}];
            if (last == 0 || year - last >= 20)
            {
                last = year;
                CommandOrder co;
                co.command = Command::OfferTreatyOrder;
                co.parameters.factionid       = me;
                co.parameters.targetfactionid = f->id;
                co.parameters.status          = PEACE;
                coordinator.push(co);
            }
        }
    }
}

// Research towards what the cities build: the first wanted technology not known yet, through
// the parent of it that is in the Frontier (science goes into a known technology and feeds its
// children).  When none applies the engine keeps picking at random.
static void miraResearch(int me)
{
    static const int wanted[] = { TECH_POTTERY, TECH_WARRIOR_CODE, TECH_MAP_MAKING, TECH_BRONZE_WORKING, TECH_ALPHABET,
                                  TECH_CURRENCY, TECH_ASTRONOMY };

    // As chooseResearch(): a world may have no tech graph for this faction.
    if (me < 0 || me >= techtree.factionCount())
        return;

    TechGraph &g = techtree.graph(me);
    for (int t : wanted)
    {
        const Tech* tech = g.getTech(t);
        if (tech == nullptr || g.isDiscovered(t))
            continue;

        for (const TechEdge &e : tech->inputs)
        {
            if (g.getFrontier().count(e.from) == 0)
                continue;
            if (techtree.getResearchTarget(me) != e.from)
            {
                CommandOrder co;
                co.command = Command::SetResearchTargetOrder;
                co.parameters.factionid = me;
                co.parameters.techid    = e.from;
                coordinator.push(co);
            }
            return;
        }
    }
}

// What the city builds next.
static int chooseProduction(City* c)
{
    auto canBuild = [&](int id)
    {
        BuildableFactory* bf = buildableFactoryById(id);
        return bf != nullptr && dee.verifyDepAll(factionContext(c->faction), bf->getDependencyCodes());
    };
    auto bestDefender = [&]()
    {
        for (int id : { BUILDABLE_SPEARMAN, BUILDABLE_ARCHER, BUILDABLE_WARRIOR })
            if (canBuild(id))
                return id;
        return (int)BUILDABLE_NONE;
    };
    auto hasPerk = [&](int code) { return dee.verifyDep(cityContext(c->id), code); };

    int ncities  = getNumberOfCities(c->faction);
    int nworkers = countUnits(c->faction, UNIT_WORKER);
    int nsettlers = countUnits(c->faction, UNIT_SETTLER);

    // Any tile of this city that a Worker could still improve?
    bool work = false;
    for (int i = -3; i <= 3 && !work; i++)
        for (int j = -3; j <= 3 && !work; j++)
            if (c->workingOn(i, j))
            {
                coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
                work = wantedImprovement(t.lat, t.lon) != Command::None;
            }

    if (garrison(c) == 0)
        return bestDefender();

    if (work && nworkers < ncities)
        return BUILDABLE_WORKER;

    bool found = false;
    findCitySpot(c->getCoordinate(), c->faction, found);

    if (c->getCityPop() > 1 && nsettlers < ncities/2 + 1 && canBuild(BUILDABLE_SETTLER) && found)
        return BUILDABLE_SETTLER;

    // No land left here: more land across the sea, from a port.
    coordinate spot(0,0);
    if (!found && coastal(c->getCoordinate()) && overseasSpot(c->getCoordinate(), spot))
    {
        Ship* ship = factionShip(c->faction);
        if (ship == nullptr && canBuild(BUILDABLE_TRIREME))
            return BUILDABLE_TRIREME;
        if (ship != nullptr && ship->getCoordinate() == c->getCoordinate() && nsettlers == 0
            && c->getCityPop() > 1 && canBuild(BUILDABLE_SETTLER))
            return BUILDABLE_SETTLER;
    }

    if (c->getCityPop() > 1 && !hasPerk(HALF_POPULATION_CODE_1) && canBuild(BUILDABLE_GRANARY))
        return BUILDABLE_GRANARY;
    if (c->getCityPop() > 2 && !hasPerk(TRADE_SURPLUS_CODE) && canBuild(BUILDABLE_MARKET))
        return BUILDABLE_MARKET;
    if (c->getCityPop() > 3 && !hasPerk(SCIENCE_SURPLUS_CODE) && canBuild(BUILDABLE_OBSERVATORY))
        return BUILDABLE_OBSERVATORY;

    if (work && nworkers < 2*ncities)
        return BUILDABLE_WORKER;

    if (garrison(c) < 2)
        return bestDefender();

    return BUILDABLE_NONE;
}

static void miraCities(int me)
{
    for (auto& [cid, c] : cities)
    {
        if (c->faction != me || c->productionQueue.size() > 0)
            continue;

        int choice = chooseProduction(c);
        if (choice == BUILDABLE_NONE)
            continue;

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
}

// The city picks its tiles on food alone, the first one on a tie: a grassland next to a forest
// (same food, two shields) leaves it with nothing to build with.  One swap per city per turn
// to a free tile that has at least the food and more shields and trade, or more food.
static void miraTiles(int me)
{
    auto yield = [](City* c, int i, int j, int r)
    {
        coordinate t = map.worldStep(c->latitude, c->longitude, i, j);
        return map.cell(t.lat, t.lon).getResourceProductionRate(r);
    };
    auto better = [&](City* c, int ui, int uj, int wi, int wj)
    {
        int fu = yield(c, ui, uj, FOOD), fw = yield(c, wi, wj, FOOD);
        int ou = yield(c, ui, uj, SHIELDS) + yield(c, ui, uj, TRADE);
        int ow = yield(c, wi, wj, SHIELDS) + yield(c, wi, wj, TRADE);
        return fu > fw || (fu == fw && ou > ow);
    };
    auto tileOrder = [](Command command, City* c, int i, int j)
    {
        CommandOrder co;
        co.command = command;
        co.parameters.cityid = c->id;
        co.parameters.latitude = i;
        co.parameters.longitude = j;
        coordinator.push(co);
    };

    for (auto& [cid, c] : cities)
    {
        if (c->faction != me)
            continue;

        // The best free tile, and the worst worked one (the centre is always worked).
        int bi = 0, bj = 0, wi = 0, wj = 0;
        bool free = false, worked = false;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
            {
                if (i == 0 && j == 0)
                    continue;
                if (c->workingOn(i, j))
                {
                    if (!worked || better(c, wi, wj, i, j)) { wi = i; wj = j; worked = true; }
                }
                else if (!c->occupied(i, j))
                {
                    if (!free || better(c, i, j, bi, bj)) { bi = i; bj = j; free = true; }
                }
            }

        if (!free)
            continue;

        // A worker missing (its tile was taken, or nothing had food): put it on the best one.
        if (c->numberOfWorkingTiles() < c->workingTileAllowance())
            tileOrder(Command::AssignTileOrder, c, bi, bj);
        else if (worked && better(c, bi, bj, wi, wj))
        {
            tileOrder(Command::DeAssignTileOrder, c, wi, wj);
            tileOrder(Command::AssignTileOrder, c, bi, bj);
        }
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

    // A ship waiting in port sails when somebody boarded it.
    for (auto& [uid, u] : units)
        if (u->faction == me && u->isSentry() && u->availablemoves > 0)
            if (Ship* ship = dynamic_cast<Ship*>(u))
                if (carriesPassengers(ship))
                    unitOrder(Command::ActivateUnitOrder, u);

    // Workers resting for lack of work are woken when there is some again.
    for (auto& [uid, u] : units)
    {
        coordinate t(0,0);
        if (u->faction == me && u->getSubType() == UNIT_WORKER && u->isSentry() && u->availablemoves > 0
            && findWork(u, t))
        {
            unitOrder(Command::ActivateUnitOrder, u);
        }
    }
}

// ---- The units -----------------------------------------------------------------------------

static void moveSettler(Unit* s)
{
    if (isGoodCitySpot(s->latitude, s->longitude) && feeds(s->getCoordinate()))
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
    if (ship != nullptr && overseasSpot(s->getCoordinate(), far))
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
        Command c = wantedImprovement(here.lat, here.lon);
        mapcell &cell = map.cell(here.lat, here.lon);
        if (c != Command::None && cell.f_id_owner == w->faction && cell.belongsToCity())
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
    unitOrder(Command::SentryUnitOrder, w);
}

// A loaded ship sails to the closest spot overseas and lands there; an empty one goes back to
// the closest port of its own and waits.
static void moveShip(Ship* ship)
{
    City* here = findCityAt(ship->latitude, ship->longitude);
    coordinate spot(0,0);
    if (carriesPassengers(ship))
    {
        if (overseasSpot(here != nullptr ? here->getCoordinate() : ship->getCoordinate(), spot)
            && !findPath(ship, spot.lat, spot.lon).empty())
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

static void moveDefender(Unit* u)
{
    City* here = findCityAt(u->latitude, u->longitude);

    // Holding a city that has no one else: stay.
    if (here != nullptr && here->faction == u->faction)
    {
        int others = 0;
        for (auto& [uid, v] : units)
            if (v != u && v->faction == u->faction && isDefender(v) && v->getCoordinate() == here->getCoordinate())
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

    // A spare unit with some attack: an undefended enemy city it may seize.
    if (u->getAttack() > 0)
    {
        std::vector<coordinate> open;
        for (auto& [cid, e] : cities)
            if (e->faction != u->faction && !e->isDefendedCity() && diplomacy[u->faction][e->faction].landSeizure
                && diplomacy[u->faction][e->faction].status != NO_CONTACT)
                open.push_back(e->getCoordinate());
        if (goToNearest(u, open))
            return;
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

    if (Ship* ship = dynamic_cast<Ship*>(u))
        moveShip(ship);
    else if (u->getMovementType() != LANDTYPE || shipCarrying(u) != nullptr)
        unitOrder(Command::SentryUnitOrder, u);
    else if (u->getSubType() == UNIT_SETTLER)
        moveSettler(u);
    else if (u->getSubType() == UNIT_WORKER)
        moveWorker(u);
    else if (isDefender(u))
        moveDefender(u);
    else
        unitOrder(Command::SentryUnitOrder, u);
}
