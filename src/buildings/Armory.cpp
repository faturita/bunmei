#include "../codes.h"
#include "../resources.h"
#include "Armory.h"

Armory::Armory()
{
    strcpy(name,"Armory");
    strncpy(this->assetname,"assets/assets/city/armory.png",256);
}

int Armory::getSubType()
{
    return BUILDING_ARMORY;
}

int Armory::getProductionRate(int r_id)
{
    if (r_id == guns)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int Armory::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case tools:
            return 1;
        case gunpowder:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
ArmoryFactory::ArmoryFactory()
{
    id = BUILDABLE_ARMORY;
    strncpy(this->name,"Armory",256);
    addDependencyCode(TECH_GUNPOWDER);
    addRequiredAmount(SHIELDS, 200);
    addRequiredAmount(tools, 50);
}

Buildable* ArmoryFactory::create()
{
    Armory* b = new Armory();
    return b;
}

std::vector<int> ArmoryFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> ArmoryFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
