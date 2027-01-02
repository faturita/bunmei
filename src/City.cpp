// City.cpp -- bunmei's City.cpp.  @NOTE: City::draw() moved to the renderer
//   (maprenderer.cpp:drawCity()), as Unit::draw() did: this file is engine (SCS) and links
//   in the headless simulator.
#include <algorithm>
#include <string>
#include "Faction.h"
#include "mapmodel.h"
#include "tiles.h"
#include "City.h"
#include "governmentrules.h"

extern Factions factions;
extern std::unordered_map<int,int> commodityxresource;
extern ImprovementResources improvementresources;


// Each line is pop-thresshold. A city is founded with CITY_BASE_HEADCOUNT (500) people, which
// is also the least it can ever have; every population point adds the food it took to reach it.
// 1-100 (so now the population is 500 and it requires 100 food for the next point)
// 2-200 (so now the population is 600 and it requires 200 food for the next point)
// 3-300 (so now the population is 800 and it requires 300 food for the next point)
// 4-400 (so now the population is 1100 and it requires 400 food for the next point)
// 5-500 (so now the population is 1500 and it requires 500 food for the next point)
// 6-600 (so now the population is 2000 and it requires 600 food for the next point)
// 7-700 (so now the population is 2600 and it requires 700 food for the next point)
// 8-800 (so now the population is 3300 and it requires 800 food for the next point)
// 9-900 (so now the population is 4100 and it requires 900 food for the next point)
// 10-1000 (so now the population is 5000 and it requires 1000 food for the next point)
// 11-1100 (so now the population is 6000 and it requires 1100 food for the next point)
// 12-1200 (so now the population is 7100 and it requires 1200 food for the next point)
// 13-1300 (so now the population is 8300 and it requires 1300 food for the next point)
// 14-1400 (so now the population is 9600 and it requires 1400 food for the next point)
// 15-1500 (so now the population is 11000 and it requires 1500 food for the next point)
// 16-1600 (so now the population is 12500 and it requires 1600 food for the next point)
// 17-1700 (so now the population is 14100 and it requires 1700 food for the next point)
// 18-1800 (so now the population is 15800 and it requires 1800 food for the next point)
// 19-1900 (so now the population is 17600 and it requires 1900 food for the next point)
// 20-2000 (so now the population is 19500 and it requires 2000 food for the next point)
// 21-2100 (so now the population is 21500 and it requires 2100 food for the next point)
// 22-2200 (so now the population is 23600 and it requires 2200 food for the next point)
// 23-2300 (so now the population is 25800 and it requires 2300 food for the next point)
// 24-2400 (so now the population is 28100 and it requires 2400 food for the next point)
// 25-2500 (so now the population is 30500 and it requires 2500 food for the next point)
// 26-2600 (so now the population is 33000 and it requires 2600 food for the next point)
// 27-2700 (so now the population is 35600 and it requires 2700 food for the next point)
// 28-2800 (so now the population is 38300 and it requires 2800 food for the next point)
// 29-2900 (so now the population is 41100 and it requires 2900 food for the next point)
// 30-3000 (so now the population is 44000 and it requires 3000 food for the next point)
int getPopulationThresshold(int pop)
{
    return 100*pop;
}


City::City(Map *mn, int pfaction, int pid, int platitude, int plongitude)
{
    strncpy(name,"Kattegat",256);

    map = mn;

    resources.clear();          // Core resources, commodities and manufactured goods -- one stockpile.

    for (int i=0;i<CORE_RESOURCE_COUNT;i++)
    {
        resources[ALL_CORE_RESOURCES[i]] = 0;
    }

   for (int i=0;i<sizeof(ALL_COMMODITIES)/sizeof(int);i++)
    {
        resources[ALL_COMMODITIES[i]] = 0;
    }

    for (int i=0;i<sizeof(ALL_MFG_GOODS)/sizeof(int);i++)
    {
        resources[ALL_MFG_GOODS[i]] = 0;
    }

    // The buildings may use every resource until the player says otherwise.
    for (auto& [r_id, amount] : resources)
        useresource[r_id] = true;

    religion.assign(RELIGION_COUNT, 0.0f);
    religion[RELIGION_NONE] = 1.0f;

    isCapital = false;
    pop = 1;
    hc = CITY_BASE_HEADCOUNT;

    id = pid;
    faction = pfaction;
    latitude = platitude;
    longitude = plongitude;

    // We are working on the city location and one more
    // Assignment of the land to this city.
    map->cell(latitude, longitude).setCityOwnership(faction, id);
    assignWorkingTile();

}

int City::getCityPop()
{
    return pop;
}

void City::increaseCityPop()
{
    pop++;
}

void City::decreaseCityPop()
{
    pop--;
}

void City::setCityPop(int p)
{
    pop = p;
}

int City::getFoodToGrow()
{
    return (int)(growthfactor * (float)getPopulationThresshold(pop));
}

int City::getFoodReserve()
{
    return getPopulationThresshold(pop) - getFoodToGrow();
}

// The people the food above the reserve stands for: each food of the growth part is
// thresshold/growth-part people, so a full growth part is the whole thresshold of people.
static int growthHeads(int food, int reserve, int growth, int thresshold)
{
    if (food <= reserve) return 0;
    return std::min(thresshold, (int)((long)(food - reserve) * thresshold / growth));
}

// The food above the reserve that stands for `heads` people (rounded down: no people from nothing).
static int growthFood(int heads, int growth, int thresshold)
{
    return (int)((long)heads * growth / thresshold);
}

// Headcount follows the table above getPopulationThresshold(): CITY_BASE_HEADCOUNT, plus the
// people who reached the current pop (the sum of every thresshold below it), plus the people of
// the growth part of the food (above the reserve, see getFoodReserve()), so it climbs linearly
// from the blue line to the next population point. The reserve is stored food, not people.
int City::getHeadCount()
{
    hc = CITY_BASE_HEADCOUNT;
    for (int p=1;p<pop;p++)
        hc += getPopulationThresshold(p);

    hc += growthHeads(resources[FOOD], getFoodReserve(), getFoodToGrow(), getPopulationThresshold(pop));
    hc = std::max(CITY_BASE_HEADCOUNT, hc);                     // Never under the founding headcount.
    return hc;
}

// The people come out of the growth part of the food (above the reserve). When that is not
// enough, the city loses a population point: the smaller box's growth part is full again (the
// people of that point), and the reserve is capped to the smaller reserve -- as many times as
// needed, so the headcount drops by `amount` (a few more with food perks, rounding down). A pop 1
// city cannot go under CITY_BASE_HEADCOUNT: whatever is missing is simply not taken (a Settler
// built at pop 1 leaves the city at its founding headcount).
void City::reduceHeadCount(int amount)
{
    while (amount > 0)
    {
        int T = getPopulationThresshold(pop), g = getFoodToGrow(), R = getFoodReserve();
        int heads = growthHeads(resources[FOOD], R, g, T);
        if (amount <= heads)
        {
            resources[FOOD] = R + growthFood(heads - amount, g, T);
            return;
        }
        amount -= heads;
        int reserve = std::min(std::max(resources[FOOD], 0), R);
        if (pop <= 1)
        {
            resources[FOOD] = reserve;
            return;
        }
        decreaseCityPop();
        deAssignWorkingTile();
        resources[FOOD] = std::min(reserve, getFoodReserve()) + getFoodToGrow();
    }
}

// The mirror of reduceHeadCount(), choice (a): the people first fill whatever the reserve is
// missing (they become stored food, not people), then go into the growth part; a full box is a
// new population point (with its working tile), which keeps its reserve and starts again.
// @NOTE: food and people are tied 1:1 in the reserve for now; this may become a less direct scheme.
void City::increaseHeadCount(int amount)
{
    while (amount > 0)
    {
        int T = getPopulationThresshold(pop), g = getFoodToGrow(), R = getFoodReserve();
        if (resources[FOOD] < R)
        {
            int fill = std::min(amount, R - resources[FOOD]);
            resources[FOOD] += fill;
            amount -= fill;
            continue;
        }
        int heads = growthHeads(resources[FOOD], R, g, T);
        if (heads + amount < T)
        {
            resources[FOOD] = R + growthFood(heads + amount, g, T);
            return;
        }
        amount -= T - heads;
        resources[FOOD] = R;        // The growth part became the new population point.
        increaseCityPop();
        assignWorkingTile();
    }
}

void City::setName(const char* name)
{
    strncpy(this->name,name,256);
}   

int City::numberOfWorkingTiles()
{
    int workingTiles = 0;
    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            if (workingOn(lat,lon))
            {
                workingTiles++;
            }
        }       
    return workingTiles;
}

void City::reAssignWorkingTiles(int new_f_id)
{
    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            if (workingOn(lat,lon))
            {
                map->cell(map->worldStep(latitude, longitude, lat, lon)).setCityOwnership(new_f_id, id);
            }
        }       
}

// Gives up ONE tile the city is no longer entitled to work, and nothing when it is inside its
// pop+1 allowance. Which tile is not chosen by anything -- it is the first one the scan finds.
//
// The guard used to read `lat!=0 && lon!=0`, which skips every tile on the centre ROW OR
// COLUMN rather than just the centre: (1,0), (0,1), (2,0), (0,-3) and nine others could never
// be released, so a shrinking city whose surplus happened to sit on an axis kept working more
// than pop+1 forever. Only the centre (0,0) -- the city's own tile, always worked -- is
// exempt.
void City::deAssignWorkingTile()
{
    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            if (workingOn(lat,lon) && !(lat==0 && lon==0) && numberOfWorkingTiles()>(pop+1))
            {
                map->cell(map->worldStep(latitude, longitude, lat, lon)).releaseCityOwnership();

                return;
            }
        }
}

// The city's working-tile allowance: the centre plus one per population point. numberOfWorkingTiles()
// counts the centre, so this is the number to compare it against directly.
int City::workingTileAllowance()
{
    return pop + 1;
}

// ---- explicit, non-toggling tile assignment ------------------------------------------------
// assignWorkingTile(coordinate) is a TOGGLE: it assigns or releases depending on what the
// tile currently is, which is right for a UI click but wrong for anything that has to state
// its intent -- the AI, and a remote player whose view of the city may be a turn stale. These
// two say exactly what they want and do nothing if it is already so.

// Puts this city's workforce on one specific tile. Does NOTHING (returns false) when the tile
// is already worked, when the city has no assignment left (numberOfWorkingTiles() has reached
// its allowance), when the tile is out of the 7x7 range, when it is the centre (always worked,
// never assignable) or when another faction or city holds it.
bool City::assignTile(coordinate c)
{
    if (c.lat < -3 || c.lat > 3 || c.lon < -3 || c.lon > 3)
        return false;
    if (c.lat == 0 && c.lon == 0)
        return false;                                   // the city's own tile
    if (workingOn(c.lat, c.lon))
        return false;                                   // already assigned
    if (numberOfWorkingTiles() >= workingTileAllowance())
        return false;                                   // no assignment left
    if (occupied(c.lat, c.lon))
        return false;                                   // someone else's land

    map->cell(map->worldStep(latitude, longitude, c.lat, c.lon)).setCityOwnership(faction, id);
    return true;
}

// Takes this city's workforce off one specific tile. Does NOTHING (returns false) when the
// tile is not currently worked by this city, when it is out of range, or when it is the
// centre. Unlike assigning, this is never limited by the allowance -- giving up a tile can
// only ever bring the city further inside it.
bool City::deAssignTile(coordinate c)
{
    if (c.lat < -3 || c.lat > 3 || c.lon < -3 || c.lon > 3)
        return false;
    if (c.lat == 0 && c.lon == 0)
        return false;                                   // the city's own tile
    if (!workingOn(c.lat, c.lon))
        return false;                                   // not assigned: nothing to give up

    map->cell(map->worldStep(latitude, longitude, c.lat, c.lon)).releaseCityOwnership();
    return true;
}

void City::assignWorkingTile()
{
    // @NOTE: We are maximizing food production
    coordinate max_food_production_tile(0,0);
    int max = 0;

    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            if (!occupied(lat, lon) && !workingOn(lat,lon) && numberOfWorkingTiles()<(pop+1)) 
            {
                int production = map->cell(map->worldStep(latitude, longitude, lat, lon)).getResourceProductionRate(FOOD);
                if (production>max)
                {
                    max = production;
                    max_food_production_tile = coordinate(lat,lon);
                }
            }
        }   

    assignWorkingTile(max_food_production_tile);


    //for(int lat=-3;lat<=3;lat++)
    //    for(int lon=-3;lon<=3;lon++)
    //    {
    //        if (!occupied(lat, lon) && !workingOn(lat,lon) && numberOfWorkingTiles()<(pop+1)) 
    //        {
    //            map->cell(map->worldStep(latitude, longitude, lat, lon)).setCityOwnership(faction, id);
    //            return;   
    //        }
    //    }    
}

void City::assignWorkingTile(coordinate c)
{
    if (c.lat < -3 || c.lat > 3 || c.lon < -3 || c.lon > 3 || (c.lat == 0 && c.lon == 0))
    {
        return;
    }

    if (!occupied(c.lat, c.lon))
    {
        if (!workingOn(c.lat,c.lon) && numberOfWorkingTiles()<(pop+1))        // Everybody can work on the fields (on the available fields)
        {
            // Assignment of the land to this city.
            map->cell(map->worldStep(latitude, longitude, c.lat, c.lon)).setCityOwnership(faction, id);
        }
        else
        {
            // Release of the land from this city
            map->cell(map->worldStep(latitude, longitude, c.lat, c.lon)).releaseCityOwnership();
        }
    }
}

// Lat Lon are RELATIVE to the city here.
// bool City::workingOn(int lat, int lon)
// {
//     // @NOTE: Eventually we can add who is working (professions)
//     coordinate c(lat,lon);

//     if (tiles.find(c) != tiles.end())
//     {
//         return true;
//     }

//     return false;
// }

// Lat Lon are RELATIVE to the city here.
bool City::workingOn(int lat, int lon)
{
    return map->cell(map->worldStep(latitude, longitude, lat, lon)).belongsToCity(faction, id);
}

bool City::occupied(int lat, int lon)
{

    return map->cell(map->worldStep(latitude, longitude, lat, lon)).isOccupied(faction,id);

}


bool City::isCapitalCity()
{
    return isCapital;
}

void City::setCapitalCity(bool capital)
{
    isCapital = capital;
}

int City::getTileProductionRate(int lat, int lon, int r_id)
{
    int produced = map->cell(map->worldStep(latitude, longitude, lat, lon)).getResourceProductionRate(r_id);
    return rulesOf(faction).tileYield(r_id, produced);
}

int City::getProductionRate(int r_id)
{
    int production_rate = 0;
    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            if (workingOn(lat,lon))
            {
                production_rate += getTileProductionRate(lat, lon, r_id);
            }
        }

    //printf("Resource: %d Production Rate: %d\n",r_id,production_rate);

    return production_rate;
}

// Commodities are gathered from every tile in the city's working RANGE (same 7x7 bounds as
// getProductionRate above), regardless of whether the tile is actually assigned/worked: one
// unit of the matching commodity per special-resource tile, or zero if that resource needs
// an improvement (initImprovementResources/getRequiredImprovement, tiles.cpp) that has not
// been built on the tile yet.
int City::getCommodityProductionRate(int commodity_id)
{
    int rate = 0;
    for(int lat=-3;lat<=3;lat++)
        for(int lon=-3;lon<=3;lon++)
        {
            mapcell &cell = map->cell(map->worldStep(latitude, longitude, lat, lon));

            if (cell.resource == 0)
                continue;

            // Gather resources for this city only if it is free land, or its own faction's land that
            // is claimed by this city or by no city (culture land, or a tile its own unit stands on).
            if (!cell.isFreeLand() && !(cell.f_id_owner == faction && (cell.c_id_owner == id || cell.isUnassignedLand())))
                continue;

            auto it = commodityxresource.find(cell.resource);
            if (it == commodityxresource.end() || it->second != commodity_id)
                continue;

            int required = getRequiredImprovement(improvementresources, cell.resource);
            if (required != 0 && (cell.improvements & required) != required)
                continue;

            rate++;
        }

    return rate;
}

int City::getConsumptionRate(int r_id)
{
    // @FIXME: Add the consumption rate for each unit that belong to the city and so on.
    int consumption_rate = 0;
    switch (r_id)
    {
    case 0: // Food
        consumption_rate = pop*2;
        break;

    default:
        break;
    }

    return consumption_rate;
}

int City::getBuildingConsumptionRate(int r_id)
{
    int rate = 0;
    for (Building* b : buildings)
        rate += b->getConsumptionRate(r_id);
    return rate;
}

void City::setDefense()
{
    isDefended = true;
}

void City::noDefense()
{
    isDefended = false;
}

bool City::isDefendedCity()
{
    return isDefended;
}

coordinate City::getCoordinate()
{
    return coordinate(latitude,longitude);
}