#include "../codes.h"
#include "../resources.h"
#include "OilRefinery.h"

OilRefinery::OilRefinery()
{
    strcpy(name,"Oil Refinery");
    strncpy(this->assetname,"assets/assets/city/oilrefinery.png",256);
}

int OilRefinery::getSubType()
{
    return BUILDING_OILREFINERY;
}

int OilRefinery::getProductionRate(int r_id)
{
    if (r_id == plastics)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int OilRefinery::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case oil:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
OilRefineryFactory::OilRefineryFactory()
{
    id = BUILDABLE_OILREFINERY;
    strncpy(this->name,"Oil Refinery",256);
    addDependencyCode(TECH_PLASTICS);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* OilRefineryFactory::create()
{
    OilRefinery* b = new OilRefinery();
    return b;
}

std::vector<int> OilRefineryFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> OilRefineryFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[tools]   && availableResources[tools]->amount   >= getRequiredAmount(tools))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{tools, getRequiredAmount(tools)});
    }
    return consumedResources;
}
