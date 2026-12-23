#include "../codes.h"
#include "../resources.h"
#include "Steelworks.h"

Steelworks::Steelworks()
{
    strcpy(name,"Steelworks");
    strncpy(this->assetname,"assets/assets/city/steelworks.png",256);
}

int Steelworks::getSubType()
{
    return BUILDING_STEELWORKS;
}

int Steelworks::getProductionRate(int r_id)
{
    if (r_id == steel)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int Steelworks::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case tools:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
SteelworksFactory::SteelworksFactory()
{
    id = BUILDABLE_STEELWORKS;
    strncpy(this->name,"Steelworks",256);
    addDependencyCode(TECH_STEEL);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* SteelworksFactory::create()
{
    Steelworks* b = new Steelworks();
    return b;
}

std::vector<int> SteelworksFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> SteelworksFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
