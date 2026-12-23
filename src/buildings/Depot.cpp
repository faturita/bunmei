#include "../codes.h"
#include "../resources.h"
#include "Depot.h"

Depot::Depot()
{
    strcpy(name,"Depot");
    strncpy(this->assetname,"assets/assets/city/depot.png",256);
    perkCodes.push_back(STORAGE_EXPANSION_2);
}

int Depot::getSubType()
{
    return BUILDING_DEPOT;
}

// --------------------------------------------------------
DepotFactory::DepotFactory()
{
    id = BUILDABLE_DEPOT;
    strncpy(this->name,"Depot",256);
    addDependencyCode(TECH_POTTERY);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
    addCityDependencyCode(STORAGE_EXPANSION_1);   // Needs a Warehouse in the city
}

Buildable* DepotFactory::create()
{
    Depot* b = new Depot();
    return b;
}

std::vector<int> DepotFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> DepotFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    // Depot requires 100 shields AND 100 tools.
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[tools]   && availableResources[tools]->amount   >= getRequiredAmount(tools))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{tools, getRequiredAmount(tools)});
    }
    return consumedResources;
}

