#ifndef BUILDING_H
#define BUILDING_H

#include <iostream>
#include <unordered_map>
#include <vector>
#include <cstring>
#include "../buildable.h"

enum BUILDING_SUBTYPE
{
    BUILDING_PALACE = 0,
    BUILDING_BARRACKS = 1,
    BUILDING_GRANARY = 2,
    BUILDING_COLLOSSEUM = 3,
    BUILDING_MARKET = 4,
    BUILDING_TEMPLE = 5,
    BUILDING_LIBRARY = 6,
    BUILDING_WALLS = 7,
    BUILDING_HARBOR = 8,
    BUILDING_WAREHOUSE = 9,
    BUILDING_DEPOT = 10,
    BUILDING_FACTORY = 11,
    BUILDING_OBSERVATORY = 12,
    BUILDING_ARMORY = 13,
    BUILDING_FORGE = 14,
    BUILDING_ROLLINGHOUSE = 15,
    BUILDING_PROCESSINGPLANT = 16,
    BUILDING_TEXTILEMILL = 17,
    BUILDING_STEELWORKS = 18,
    BUILDING_ASSEMBLYPLANT = 19,
    BUILDING_OILREFINERY = 20,
    BUILDING_PHARMA = 21,
    BUILDING_SEMICONDUCTORFAB = 22,
    BUILDING_GIGAFACTORY = 23,
    BUILDING_SUPERMARKET = 24,
    BUILDING_HOSPITAL = 25,
    BUILDING_AQUEDUCT = 26,
    BUILDING_STABLE = 27
    
};

class Building : public Buildable
{
    protected:
        std::vector<int> perkCodes;
    public:
    Building();
    int faction;
    char name[256];
    char assetname[256];
    void setName(const char* name);
    BuildableType getType();
    int virtual getSubType();
    std::vector<int>& getPerkCodes();

    int virtual getProductionRate(int r_id);
    int virtual getConsumptionRate(int r_id);

    // Inputs of which ONE is enough (README "Iron/Copper"): each turn the building uses the
    // first one in this order that the city stocks. Their rates still come from getConsumptionRate().
    virtual std::vector<int> getAlternativeInputs();
};

#endif   //BUILDING_H