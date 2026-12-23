#include "../codes.h"
#include "../resources.h"
#include "RollingHouse.h"

RollingHouse::RollingHouse()
{
    strcpy(name,"Rolling House");
    strncpy(this->assetname,"assets/assets/city/rollinghouse.png",256);
}

int RollingHouse::getSubType()
{
    return BUILDING_ROLLINGHOUSE;
}

int RollingHouse::getProductionRate(int r_id)
{
    if (r_id == cigars)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int RollingHouse::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case tobacco:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
RollingHouseFactory::RollingHouseFactory()
{
    id = BUILDABLE_ROLLINGHOUSE;
    strncpy(this->name,"Rolling House",256);
    addDependencyCode(TECH_CHARTERS);
    addRequiredAmount(SHIELDS, 100);
}

Buildable* RollingHouseFactory::create()
{
    RollingHouse* b = new RollingHouse();
    return b;
}

std::vector<int> RollingHouseFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> RollingHouseFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}
