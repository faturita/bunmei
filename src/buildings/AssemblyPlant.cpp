#include "../codes.h"
#include "../resources.h"
#include "AssemblyPlant.h"

AssemblyPlant::AssemblyPlant()
{
    strcpy(name,"Assembly Plant");
    strncpy(this->assetname,"assets/assets/city/assemblyplant.png",256);
}

int AssemblyPlant::getSubType()
{
    return BUILDING_ASSEMBLYPLANT;
}

int AssemblyPlant::getProductionRate(int r_id)
{
    if (r_id == automobiles)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int AssemblyPlant::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case steel:
            return 1;
        case oil:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
AssemblyPlantFactory::AssemblyPlantFactory()
{
    id = BUILDABLE_ASSEMBLYPLANT;
    strncpy(this->name,"Assembly Plant",256);
    addDependencyCode(TECH_AUTOMOBILES);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* AssemblyPlantFactory::create()
{
    AssemblyPlant* b = new AssemblyPlant();
    return b;
}

std::vector<int> AssemblyPlantFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> AssemblyPlantFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
