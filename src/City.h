#ifndef CITY_H
#define CITY_H

#include <unordered_map>
#include <queue>
#include <iostream>
#include <string.h>
#include "coordinate.h"
#include "buildings/Building.h"
#include "mapmodel.h"
#include "Faction.h"
#include "religion.h"

// People in a newly founded city, and the least a city can ever hold (see getHeadCount).
#define CITY_BASE_HEADCOUNT 500

int getPopulationThresshold(int pop);

class City
{
protected:
    //std::unordered_map<coordinate, int> tiles;

    bool isCapital;
    bool isDefended=false;

    int pop;
    int hc;                                                     // Headcount, see getHeadCount().


    Map *map;

public:

    std::queue<BuildableFactory*> productionQueue;              // List of things that are currently being built within THIS particular city.
    std::vector<BuildableFactory*> buildable;                   // List of things that can be built within THIS particular city.
    std::vector<Building*> buildings;                           // List of Buildings that are already BUILT in this particular city.

    // One stockpile for ALL three resource classes -- core resources (CORE_RESOURCES ids,
    // worked from tiles), commodities (COMMODITIES ids, gathered from special resources in
    // range) and manufactured goods (MFGOODS ids, produced by buildings). The id ranges are
    // disjoint (0x0x / 0x2xx / 0x3xx) so callers still iterate ALL_CORE_RESOURCES /
    // ALL_COMMODITIES / ALL_MFG_GOODS / ALL_COMMODITIES_AND_MFGGOODS to pick a class.
    std::unordered_map<int, int> resources;

    // Same ids as `resources`: may the city use this resource, to manufacture something in its
    // buildings or to make LUXURY?
    // All true at first; false keeps the stock (e.g. to sell it). See Command::SetResourceUsageOrder.
    std::unordered_map<int, bool> useresource;

    // How much the people agree with each religion, by ReligionType: a convex sum (they add up to 1).
    // A new city has no religion. Changed by religion.cpp:convertCity().
    std::vector<float> religion;

    // The religion founded in this city (ReligionType): the city is its source. RELIGION_NONE for the rest.
    int sourceof = RELIGION_NONE;

    // @NOTE: default people is just content, middle class.  No poverty, no wealthy.
    float st=0.0f;                                                   // Subsistence level, determines the threshold for Indigent > Content
    float at=1.0f;                                                   // Affluence threshold, determines the threshold for Content > Wealthy       

    // Share of getPopulationThresshold(pop) the city needs to grow: each food perk (Granary,
    // Supermarket, Hospital) halves it -- 1, 1/2, 1/4, 1/8. Set by engine.cpp:updateGrowthFactor().
    float growthfactor = 1.0f;

    City(Map *map, int faction, int id, int latitude, int longitude);
    int latitude;
    int longitude;
    int faction;
    int id;
    char name[256];
    int foundedyear;

    int shields;
    int food;

    int  getCityPop();
    void increaseCityPop();
    void decreaseCityPop();
    void setCityPop(int p);                                     // Restoring a saved city, or a testcase scenario.
    // The Food Storage box holds getPopulationThresshold(pop) food: first the RESERVE (stored food,
    // no people), then the GROWTH part (thresshold x growthfactor), whose food are people. The
    // city grows when the box is full, and then loses only the growth part.
    int  getFoodToGrow();        // the growth part: thresshold x growthfactor (the whole box with no perk)
    int  getFoodReserve();       // the reserve: thresshold - getFoodToGrow() (where the blue line is)
    // The people actually living in the city: every food point stored towards the next
    // population point is one more inhabitant (see getPopulationThresshold).
    int  getHeadCount();
    // Takes `amount` people out of the city (e.g. the crew of a unit it just built), see City.cpp.
    void reduceHeadCount(int amount);
    // Brings `amount` people into the city (e.g. a unit joining it back), see City.cpp.
    void increaseHeadCount(int amount);

    void setName(const char* name);
    // @NOTE: bunmei's draw() is maprenderer.cpp:drawCity() (the renderer), as Unit::draw().

    bool workingOn(int lat, int lon);
    void assignWorkingTile();
    // TOGGLE: assigns the tile if it is free, releases it if this city already works it.
    // Right for a UI click; prefer assignTile/deAssignTile when the caller knows what it
    // wants (the AI, a remote player).
    void assignWorkingTile(coordinate c);
    // Gives up one tile the city is over its allowance on; nothing if it is within it.
    void deAssignWorkingTile();
    void reAssignWorkingTiles(int new_f_id);

    // How many tiles this city may work in total, the centre included (pop+1).
    int  workingTileAllowance();
    // Explicit, non-toggling counterparts to assignWorkingTile(coordinate). Each does
    // nothing and returns false when its outcome already holds -- see City.cpp.
    bool assignTile(coordinate c);
    bool deAssignTile(coordinate c);
    bool isCapitalCity();
    void setCapitalCity(bool capital = true);
    int getProductionRate(int r_id);
    // What the city gets from one tile (relative to it) if it works it: its government can waste a part.
    int getTileProductionRate(int lat, int lon, int r_id);
    int getConsumptionRate(int r_id);
    // Total upkeep of resource r_id across every Building already built in this city
    // (sum of Building::getConsumptionRate). Kept SEPARATE from getConsumptionRate() (which
    // is pop/tile upkeep) because endOfYear deducts building upkeep via operateCityBuildings()
    // instead -- folding it into getConsumptionRate() would double-charge it.
    int getBuildingConsumptionRate(int r_id);
    int getCommodityProductionRate(int commodity_id);
    int numberOfWorkingTiles();
    bool occupied(int lat, int lon);
    void setDefense();
    void noDefense();
    bool isDefendedCity();
    coordinate getCoordinate();


};

#endif // CITY_H