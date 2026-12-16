/* automation.cpp -- the automatic player and the path search.
 *
 * @NOTE: Units search their way with searchPath(), a Dijkstra over the map cells themselves.  Only
 *   determineLandMass() still builds a Boost Graph (../boost).
 */
#include "automation.h"

#include "boost/mpl/and.hpp"

namespace mpl=boost::mpl;

#include "boost/graph/adjacency_list.hpp"
#include "boost/graph/topological_sort.hpp"

#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/graph_utility.hpp>
#include <boost/graph/properties.hpp>
#include <boost/range/algorithm.hpp>

#include <boost/property_map/property_map.hpp>
#include <boost/graph/dijkstra_shortest_paths.hpp>
#include <boost/graph/named_function_params.hpp>
#include <boost/property_map/transform_value_property_map.hpp>

#include <boost/phoenix.hpp>

#include <iostream>
#include <fstream>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <iostream>
#include <deque>
#include <iterator>
#include <set>
#include <queue>


using boost::phoenix::arg_names::arg1;

#include <iostream>

#include "mapmodel.h"
#include "units/Unit.h"
#include "City.h"
#include "Faction.h"
#include "resources.h"
#include "mapmodel.h"
#include "units/Settler.h"
#include "engine.h"
#include "tiles.h"
#include "diplomacy.h"
#include "dee.h"
#include "buildable.h"
#include "coordinator.h"
#include "units/Transport.h"

extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern Coordinator coordinator;

struct CoordinateVertex {
    int lat;
    int lon;

    int pred;

    double dist;        // Dijkstra distances are movement costs (fractional with roads).

};

struct Edge {
    double cost = 0;

    double getWeight(int i) const
    {
        return i*cost;
    }
};

using Tree = 
    boost::adjacency_list<boost::vecS, boost::vecS, boost::bidirectionalS, CoordinateVertex, Edge>; // vectors for vertex and edges, bidirectional graph, vertex property and edge property


extern Map map;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Factions factions;


template<typename Condition>
Tree buildGenericTraversalTree(Condition condition)
{
    Tree tree;

    // (lat,lon) -> vertex descriptor index: the per-tile find_if lookups made this
    // function O(V^2) and dominated the cost of every goTo call on big maps.
    std::unordered_map<int, Tree::vertex_descriptor> index;
    int width = map.maxlon - map.minlon;
    auto key = [width](int lat, int lon) { return (lat - map.minlat)*width + (lon - map.minlon); };

    // Add all the land vertices into the graph.
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (condition(lat, lon))
            {
                auto v = add_vertex({lat,lon,0,0}, tree);
                index[key(lat,lon)] = v;
            }
        }

    // Now, map all the connections between land mapcells.  This allow a unit to move from one land cell to another.
    for(int lat=map.minlat;lat<map.maxlat;lat++ )
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (condition(lat, lon))
            {
                auto start = index[key(lat,lon)];

                for(int i=-1;i<=1;i++)
                    for(int j=-1;j<=1;j++)
                    {
                        if (i==0 && j==0)
                            continue;

                        coordinate s = map.adjust(lat,lon,i,j);

                        int latt = s.lat;
                        int lonn = s.lon;

                        if (condition(latt, lonn))
                        {
                            auto end = index.find(key(latt,lonn));

                            if (end != index.end())
                            {
                                // The edge weight is the cost of ENTERING the destination
                                // tile: its bioma, adjusted by roads/railroads (travelCost).
                                add_edge(start, end->second, Edge{travelCost(lat,lon,latt,lonn)}, tree);
                            }
                        }
                    }
            }
        }

    return tree;
}

int determineLandMass(coordinate c)
{

    Tree tree = buildGenericTraversalTree([](int lat, int lon) {
        return map.peek(lat,lon).code == LAND;
    });

    // Ok, now with the Tree I can start on the coordinate c and count how many nodes are reachable.
    auto vv = boost::make_iterator_range(vertices(tree));
    int lat = c.lat;
    int lon = c.lon;
    auto source = find_if(vv, [&, lat,lon](auto vd) {
        return tree[vd].lat == lat && tree[vd].lon == lon;
    });

    if (source == vv.end())
        return 0;

    dijkstra_shortest_paths(tree, *source, predecessor_map( get(&CoordinateVertex::pred, tree)).weight_map(get(&Edge::cost, tree)).distance_map(get(&CoordinateVertex::dist, tree)));

    int reachablecount = 0;
    for(auto iter=vv.begin(); iter!=vv.end(); iter++)
    {
        auto vd = *iter;
        if (tree[vd].dist < std::numeric_limits<double>::max())
            reachablecount++;
    }
    return reachablecount;

}

Tree buildTraversalTree(int faction)
{
    Tree tree;

    // Add all the land vertices into the graph.
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (map.peek(lat,lon).code == LAND &&
                (
                map.peek(lat,lon).isUnassignedLand() ||
                map.peek(lat,lon).getOwnedBy() == faction ||
                (map.peek(lat,lon).getOwnedBy() != faction && diplomacy[faction][map.peek(lat,lon).getOwnedBy()].landSeizure)
                ) )
                auto v = add_vertex({lat,lon,0,0}, tree);
        }

    auto vv = boost::make_iterator_range(vertices(tree));

    // Now, map all the connections between land mapcells.  This allow a unit to move from one land cell to another.
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (map.peek(lat,lon).code == LAND &&
                (
                map.peek(lat,lon).isUnassignedLand() ||
                map.peek(lat,lon).getOwnedBy() == faction ||
                (map.peek(lat,lon).getOwnedBy() != faction && diplomacy[faction][map.peek(lat,lon).getOwnedBy()].landSeizure)
                ) )
            {
                auto start = find_if(vv, [&, lat,lon](auto vd) { return tree[vd].lat == lat && tree[vd].lon == lon; });
                
                for(int i=-1;i<=1;i++)
                    for(int j=-1;j<=1;j++)
                    {
                        if (i==0 && j==0)
                            continue;

                        coordinate s = map.adjust(lat,lon,i,j);

                        int latt = s.lat;
                        int lonn = s.lon;

                        if (map.peek(latt,lonn).code == LAND &&
                        (
                        map.peek(latt,lonn).isUnassignedLand() ||
                        map.peek(latt,lonn).getOwnedBy() == faction ||
                        (map.peek(latt,lonn).getOwnedBy() != faction && diplomacy[faction][map.peek(latt,lonn).getOwnedBy()].landSeizure)
                        ) )
                        {
                            auto end = find_if(vv, [&, latt,lonn,i,j](auto vd) { return tree[vd].lat == latt && tree[vd].lon == lonn; });
                            // @FIXME: Add terrain cost here on the edge.
                            if (end != vv.end())
                            {
                                add_edge(*start, *end, Edge{1}, tree);
                            }
                        }
                    }
            }
        }

    return tree;
}



// Which tiles a unit can step onto: the same answer moveUnit() gives when the step is executed.
struct StepRule
{
    int faction;
    int terrain;
    std::set<std::pair<int,int>> guarded;   // Tiles with somebody else's unit or city, only for unarmed units.

    bool operator()(int lat, int lon) const
    {
        mapcell &cell = map.peek(lat,lon);
        if (cell.code != terrain || evaluateLandEntry(faction, cell) == LandEntry::BLOCKED)
            return false;

        // An unarmed unit walks over empty hostile land, but it cannot fight whoever stands there.
        bool hostile = !cell.isFreeLand() && !cell.isOwnedBy(faction) && diplomacy[faction][cell.getOwnedBy()].landSeizure;
        return !(hostile && guarded.count({lat,lon}));
    }
};

StepRule stepRule(int faction, int terrain, bool armed)
{
    StepRule rule{faction, terrain, {}};
    if (!armed)
    {
        for (auto& [k, u] : units)
            if (u->faction != faction) rule.guarded.insert({u->latitude, u->longitude});
        for (auto& [k, c] : cities)
            if (c->faction != faction) rule.guarded.insert({c->latitude, c->longitude});
    }
    return rule;
}

StepRule stepRule(Unit* unit)
{
    return stepRule(unit->faction, unit->getMovementType() == OCEANTYPE ? OCEAN : LAND, unit->getAttack() != 0);
}

// Targets that are acted upon from the tile next to them, so StepRule does not apply: the coast or
// city a ship lands or docks at, and the foreign city a human Transport trades with (engageTrade()).
bool isOneShotTarget(Unit* unit, coordinate target)
{
    if (unit->getMovementType() == OCEANTYPE && map.peek(target.lat,target.lon).code == LAND)
        return true;

    City* city = findCityAt(target.lat, target.lon);
    return city != nullptr && city->faction != unit->faction && dynamic_cast<Transport*>(unit) != nullptr &&
           !factions[unit->faction]->autoPlayer && diplomacy[unit->faction][city->faction].status >= PEACE;
}

// Cheapest path (Dijkstra over travelCost()) from the unit to the closest of the goals, as the list
// of steps in REVERSE order: the next one is at the back.  Empty when none can be reached.
// @NOTE: The unit's own tile is never a goal.  Only the area up to the closest goal is explored.
template<typename Condition>
std::vector<coordinate> searchPath(Unit* unit, const std::vector<coordinate> &goals, Condition canEnter)
{
    int width = map.maxlon - map.minlon;
    int size  = width * (map.maxlat - map.minlat);
    auto key  = [width](coordinate c) { return (c.lat - map.minlat)*width + (c.lon - map.minlon); };
    auto tile = [width](int k) { return coordinate(k/width + map.minlat, k%width + map.minlon); };

    std::vector<double> dist(size, std::numeric_limits<double>::max());
    std::vector<int> pred(size, -1);
    std::vector<bool> goal(size, false);
    for (auto &c : goals)
        goal[key(map.adjust(c.lat,c.lon,0,0))] = true;

    std::priority_queue<std::pair<double,int>, std::vector<std::pair<double,int>>, std::greater<std::pair<double,int>>> open;
    int source = key(unit->getCoordinate());
    dist[source] = 0;
    open.push({0, source});

    std::vector<coordinate> path;
    while (!open.empty())
    {
        auto [d, k] = open.top();
        open.pop();
        if (d > dist[k]) continue;

        if (goal[k] && k != source)
        {
            for (; k != source; k = pred[k])
                path.push_back(tile(k));
            break;
        }

        coordinate t = tile(k);
        for (int i=-1; i<=1; i++)
            for (int j=-1; j<=1; j++)
            {
                coordinate n = map.adjust(t.lat,t.lon,i,j);
                int nk = key(n);
                if (nk == k || !canEnter(n.lat,n.lon)) continue;

                double nd = d + travelCost(t.lat,t.lon,n.lat,n.lon);
                if (nd < dist[nk])
                {
                    dist[nk] = nd;
                    pred[nk] = k;
                    open.push({nd, nk});
                }
            }
    }
    return path;
}

// The steps from the unit to the target, the next one at the back; empty when there is no way.
// @NOTE: Who owns the tile the unit is STANDING on does not matter: land can flip owner under a
//   unit, and it must be able to walk out.
std::vector<coordinate> findPath(Unit* unit, int targetlat, int targetlon)
{
    StepRule rule = stepRule(unit);
    if (map.peek(unit->latitude,unit->longitude).code != rule.terrain)
        return {};

    // Normalize the target into real map coordinates (the spheroid wraps).
    coordinate target = map.adjust(targetlat,targetlon,0,0);
    bool oneshot = isOneShotTarget(unit, target);

    auto canEnter = [&](int lat, int lon) {
        return (oneshot && lat == target.lat && lon == target.lon) || rule(lat,lon);
    };

    // An unreachable target would flood the whole landmass for nothing.
    if (!canEnter(target.lat,target.lon))
        return {};

    return searchPath(unit, {target}, canEnter);
}

// Send the unit towards the CLOSEST reachable candidate with a single search.
// Returns false when no candidate is reachable.
bool goToNearest(Unit* unit, const std::vector<coordinate> &candidates)
{
    if (candidates.empty())
        return false;

    StepRule rule = stepRule(unit);
    if (map.peek(unit->latitude,unit->longitude).code != rule.terrain)
        return false;

    std::vector<coordinate> path = searchPath(unit, candidates, rule);
    if (path.empty())
        return false;

    coordinate best = path.front();     // Reversed: the first element is the goal.

    // Through the command queue, like every other change to the model. The destination is set
    // when the queue is processed, later this same frame -- so unit->isAuto() is still false
    // for the rest of this call; callers use the return value, not isAuto(), to know.
    CommandOrder co;
    co.command = Command::SetUnitDestinationOrder;
    co.parameters.spawnid = unit->id;
    co.parameters.factionid = unit->faction;
    co.parameters.latitude = best.lat;
    co.parameters.longitude = best.lon;
    coordinator.push(co);
    return true;
}

#include "Faction.h"
#include "usercontrols.h"
#include "coordinator.h"
#include "units/Warrior.h"
#include "units/Settler.h"
#include "units/Horseman.h"
#include "units/Archer.h"
#include "units/Swordman.h"


extern Coordinator coordinator;
extern Controller controller;

#include <cmath>

bool isNearbyOrSameContinent(Unit* a, Unit* b, float maxDistance = 3.0f) {
    float dx = static_cast<float>(a->latitude - b->latitude);
    float dz = static_cast<float>(a->longitude - b->longitude);
    float dist = std::sqrt(dx * dx + dz * dz);
    // TODO: Replace with continent check if available
    return dist <= maxDistance;
}


int getNumberOfCities(int f_id)
{
    int count = 0;
    for(auto& [cid,c]:cities)
    {
        if (c->faction == f_id)
            count++;
    }
    return count;
}

#define CITY_SPACING 3          // Chebyshev distance to any other city must exceed this (cities work a 7x7 area).
#define MIN_FREE_LAND 6         // Minimum unassigned land tiles around a spot for the new city to grow.

// Check if any city is closer than (or at) mindist, considering the longitude wrap.
bool cityCloserThan(int lat, int lon, int mindist)
{
    int width = map.maxlon - map.minlon;
    for(auto& [cid,c]:cities)
    {
        int dlat = abs(c->latitude - lat);
        int dlon = abs(c->longitude - lon);
        if (dlon > width/2) dlon = width - dlon;
        if (std::max(dlat,dlon) <= mindist)
            return true;
    }
    return false;
}

// A good spot for a new city: free land, far enough from other cities, and with enough free land around to grow.
bool isGoodCitySpot(int lat, int lon)
{
    coordinate n = map.adjust(lat,lon,0,0);

    if (map.peek(n.lat,n.lon).code != LAND || !map.peek(n.lat,n.lon).isUnassignedLand())
        return false;

    if (cityCloserThan(n.lat,n.lon,CITY_SPACING))
        return false;

    int freeland = 0;
    for(int i=-3;i<=3;i++)
        for(int j=-3;j<=3;j++)
        {
            coordinate s = map.adjust(n.lat,n.lon,i,j);
            if (map.peek(s.lat,s.lon).code == LAND && map.peek(s.lat,s.lon).isUnassignedLand())
                freeland++;
        }

    return freeland >= MIN_FREE_LAND;
}

// Find the closest good spot for a new city on the same landmass, reachable overland by a
// settler of `faction`: BFS from the starting coordinate with the StepRule of an unarmed land
// unit, the same one findPath() uses, so a spot it returns always has a path to it.
coordinate findCitySpot(coordinate from, int faction, bool &found)
{
    std::set<std::pair<int,int>> visited;
    std::queue<coordinate> q;
    StepRule canEnter = stepRule(faction, LAND, false);

    coordinate start = map.adjust(from.lat,from.lon,0,0);
    q.push(start);
    visited.insert({start.lat,start.lon});

    while(!q.empty())
    {
        coordinate c = q.front(); q.pop();

        if (isGoodCitySpot(c.lat,c.lon))
        {
            found = true;
            return c;
        }

        for(int i=-1;i<=1;i++)
            for(int j=-1;j<=1;j++)
            {
                if (i==0 && j==0)
                    continue;

                coordinate s = map.adjust(c.lat,c.lon,i,j);

                if (canEnter(s.lat,s.lon) && visited.count({s.lat,s.lon})==0)
                {
                    visited.insert({s.lat,s.lon});
                    q.push(s);
                }
            }
    }

    found = false;
    return from;
}



void autoPlayerCities()
{
    // Control city production.
    for(auto& [k,c]:cities)
    {
        if (c->faction == coordinator.a_f_id)
        {
            if (c->productionQueue.size()==0)
            {
                if (c->getCityPop()>1)
                {
                    // Populate the world first: as long as there is room for a new city
                    // on this city's landmass, keep building settlers.
                    // Only what this faction can build: the same DEE rule populateCityBuildables()
                    // applies, which is what ChangeProductionOrder checks against.
                    auto canBuild = [&](int id)
                    {
                        BuildableFactory* bf = buildableFactoryById(id);
                        return bf != nullptr && dee.verifyDepAll(factionContext(c->faction), bf->getDependencyCodes());
                    };

                    bool found = false;
                    findCitySpot(c->getCoordinate(), c->faction, found);

                    int choice = BUILDABLE_NONE;
                    if (found && getNumberOfCities(c->faction)<50 && canBuild(BUILDABLE_SETTLER))
                    {
                        choice = BUILDABLE_SETTLER;
                    }
                    else
                    {
                        std::vector<int> military;
                        for (int id : { BUILDABLE_WARRIOR, BUILDABLE_HORSEMAN, BUILDABLE_SWORDMAN, BUILDABLE_ARCHER })
                            if (canBuild(id))
                                military.push_back(id);
                        if (!military.empty())
                            choice = military[getRandomInteger(0, (int)military.size() - 1)];
                    }

                    if (choice != BUILDABLE_NONE)
                    {
                        // Through the command queue: the city's buildable list is filled first,
                        // then the choice is checked against it (both handled in order, later
                        // this frame).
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
            }
        }
    }    
}

void autoPlayer()
{
    autoPlayerMoveUnits();

    autoPlayerCities();
}

void autoPlayerMoveUnits()
{
    if (units.find(coordinator.a_u_id)!=units.end())
    {
        Unit *unit = units[coordinator.a_u_id];
        if(Settler* s = dynamic_cast<Settler*>(units[coordinator.a_u_id]))
        {
            if (!s->isAuto())
            {
                // If the settler is standing on a good spot, build the city here.
                // Otherwise walk to the closest good spot on this landmass.
                if (isGoodCitySpot(s->latitude, s->longitude) && s->canBuildCity())
                {
                    CommandOrder co;
                    co.command = Command::BuildCityOrder;
                    co.parameters.spawnid = s->id;
                    co.parameters.factionid = s->faction;
                    coordinator.push(co);
                }
                else
                {
                    bool found = false;
                    coordinate spot = findCitySpot(s->getCoordinate(), s->faction, found);

                    if (found)
                    {
                        CommandOrder co;
                        co.command = Command::SetUnitDestinationOrder;
                        co.parameters.spawnid = s->id;
                        co.parameters.factionid = s->faction;
                        co.parameters.latitude = spot.lat;
                        co.parameters.longitude = spot.lon;
                        coordinator.push(co);
                    }
                    else
                    {
                        // No place left to settle on this landmass: disband the settler.
                        // The DisbandUnitOrder handler also advances coordinator.a_u_id to the
                        // next movable unit; without it the AI kept re-processing this settler
                        // every tick (blinking) until the user pressed a movement key.
                        s->availablemoves = 0;
                        printf("Settler %d (faction %d) disbanded: no good city spot left on this landmass.\n", s->id, s->faction);

                        CommandOrder co;
                        co.command = Command::DisbandUnitOrder;
                        co.parameters.spawnid = s->id;
                        co.parameters.factionid = s->faction;
                        coordinator.push(co);
                    }
                }
            }

        }
        else
        {
            // If the unit is already in a city, fortify it.
            City* nc = nullptr;
            if (Warrior* w = dynamic_cast<Warrior*>(units[coordinator.a_u_id]))
            for(auto& [cid,c]:cities)
            {
                if (c->faction == unit->faction && c->getCoordinate()==unit->getCoordinate())
                {
                    nc = c;
                    CommandOrder co;
                    co.command = Command::FortifyUnitOrder;
                    co.parameters.spawnid = unit->id;
                    co.parameters.factionid = unit->faction;
                    coordinator.push(co);
                }
            }

            if (Archer* w = dynamic_cast<Archer*>(units[coordinator.a_u_id]))
            for(auto& [cid,c]:cities)
            {
                if (c->faction == unit->faction && c->getCoordinate()==unit->getCoordinate())
                {
                    nc = c;
                    CommandOrder co;
                    co.command = Command::FortifyUnitOrder;
                    co.parameters.spawnid = unit->id;
                    co.parameters.factionid = unit->faction;
                    coordinator.push(co);
                }
            }

            // Pick a target only when the unit does not have one already (isAuto),
            // and pick the CLOSEST reachable enemy with a single search:
            // one search per enemy unit on every tick froze the game (sub-1 FPS) as
            // soon as a military unit was active with many units alive.
            // goToNearest() only QUEUES the destination (isAuto() stays false until the queue
            // is processed), so this remembers that one was already given this call.
            bool targeted = false;

            if (Swordman* w = dynamic_cast<Swordman*>(units[coordinator.a_u_id]))
            if (!unit->isAuto())
            {
                // Attack the closest enemy unit (not the dying ones: corpses stay
                // in the units map until their death animation completes).
                std::vector<coordinate> enemies;
                for(auto& [uid,u]:units)
                    if (u->faction != unit->faction && !u->isDying())
                        enemies.push_back(u->getCoordinate());

                targeted = goToNearest(unit, enemies);
            }

            if (Horseman* w = dynamic_cast<Horseman*>(units[coordinator.a_u_id]))
            if (!unit->isAuto())
            {
                // Attack the closest enemy unit (not the dying ones: corpses stay
                // in the units map until their death animation completes).
                std::vector<coordinate> enemies;
                for(auto& [uid,u]:units)
                    if (u->faction != unit->faction && !u->isDying())
                        enemies.push_back(u->getCoordinate());

                targeted = goToNearest(unit, enemies);
            }

            if (nc == nullptr && !unit->isAuto() && !targeted)
            {
                // If there is a defenseless enemy city, capture the closest one (single Dijkstra).
                std::vector<coordinate> opencities;
                for(auto& [cid,c]:cities)
                {
                    if (c->faction != unit->faction && !c->isDefendedCity() && diplomacy[unit->faction][c->faction].landSeizure)
                        opencities.push_back(c->getCoordinate());
                }

                if (!goToNearest(unit, opencities))
                {
                    int direction = getRandomInteger(0,8);

                    int dlat = 0;
                    int dlon = 0;

                    switch(direction)
                    {
                        case 0: dlat = -1; dlon = -1; break;
                        case 1: dlat = -1; dlon =  0; break;
                        case 2: dlat = -1; dlon =  1; break;
                        case 3: dlat =  0; dlon = -1; break;
                        case 4: dlat =  0; dlon =  0; break; // no move
                        case 5: dlat =  0; dlon =  1; break;
                        case 6: dlat =  1; dlon = -1; break;
                        case 7: dlat =  1; dlon =  0; break;
                        case 8: dlat =  1; dlon =  1; break;
                    }

                    if (dlat == 0 && dlon == 0)
                    {
                        unit->availablemoves = 0;
                    }
                    else
                    {
                        coordinate c = map.adjust(unit->latitude, unit->longitude, dlat, dlon);

                        CommandOrder co;
                        co.command = Command::MoveUnitTo;
                        co.parameters.spawnid = unit->id;
                        co.parameters.factionid = unit->faction;
                        co.parameters.latitude = c.lat;
                        co.parameters.longitude = c.lon;
                        coordinator.push(co);
                    }
                }
            }
        }

    }    
}

// Can the unit take this step now?  It is next to it, and StepRule (or a one-shot target) allows it.
bool canTakeStep(Unit* unit, coordinate step)
{
    bool neighbour = false;
    for (int i=-1; i<=1; i++)
        for (int j=-1; j<=1; j++)
            if (map.adjust(unit->latitude,unit->longitude,i,j) == step) neighbour = true;

    if (!neighbour) return false;
    if (step == unit->target && isOneShotTarget(unit, step)) return true;
    return stepRule(unit)(step.lat, step.lon);
}

// Walks the active unit one step along its path.  The path is searched once and kept in the unit:
// it is searched again only when the next step is no longer possible (a border, an enemy, a battle).
void processGoTo()
{
    if (units.find(coordinator.a_u_id)==units.end() || !units[coordinator.a_u_id]->isAuto())
        return;

    Unit* unit = units[coordinator.a_u_id];

    if (unit->arrived())
        return;

    // Nothing to walk with this turn: the next unit goes.
    if (unit->availablemoves <= 0)
    {
        switchUnitIfNoMovesLeft();
        return;
    }

    // The last step was taken.  (A costly one stays pending until the next year, so it is dropped here.)
    if (!unit->path.empty() && unit->path.back() == unit->getCoordinate())
        unit->path.pop_back();

    if (unit->path.empty() || !canTakeStep(unit, unit->path.back()))
        unit->path = findPath(unit, unit->target.lat, unit->target.lon);

    if (unit->path.empty())
    {
        printf("Unit %d: there is no way from (%d,%d) to (%d,%d).\n", unit->id, unit->latitude, unit->longitude, unit->target.lat, unit->target.lon);
        unit->resetGoTo();

        // The AI would choose the same target again on every tick: it thinks again next turn.
        if (factions[unit->faction]->autoPlayer)
            unit->availablemoves = 0;
        return;
    }

    coordinate c = unit->path.back();

    CommandOrder co;
    co.command = Command::MoveUnitTo;
    co.parameters.spawnid = unit->id;
    co.parameters.factionid = unit->faction;
    co.parameters.latitude = c.lat;
    co.parameters.longitude = c.lon;
    coordinator.push(co);

    // Landing or trading does not move the unit onto its target, so arrived() would never end
    // the GoTo and it would be tried on every tick.
    if (c == unit->target && isOneShotTarget(unit, c))
        unit->resetGoTo();
}

// `count` DISTINCT random LAND tiles, one per faction start, so two civilizations never
// begin on the same tile.  Returns fewer than `count` only when the map has fewer land
// tiles than that (degenerate: far more civs than land).  Used by gamekernel.cpp's
// initUnits() (bunmei2's simulator links gamekernel.cpp, so there is one copy only).
std::vector<coordinate> pickFactionStartTiles(int count)
{
    std::vector<coordinate> land;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
            if (map.set(lat, lon).code == LAND)
                land.push_back(coordinate(lat, lon));

    std::vector<coordinate> starts;
    while ((int)starts.size() < count && !land.empty())
    {
        int r = getRandomInteger(0, (int)land.size() - 1);
        starts.push_back(land[r]);
        land[r] = land.back();     // swap-remove: keeps picks distinct, O(1) per pick
        land.pop_back();
    }
    return starts;
}