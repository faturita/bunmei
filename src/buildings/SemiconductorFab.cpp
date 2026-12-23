#include "../codes.h"
#include "../resources.h"
#include "SemiconductorFab.h"

SemiconductorFab::SemiconductorFab()
{
    strcpy(name,"Semiconductor Fab");
    strncpy(this->assetname,"assets/assets/city/semiconductorfab.png",256);
}

int SemiconductorFab::getSubType()
{
    return BUILDING_SEMICONDUCTORFAB;
}

int SemiconductorFab::getProductionRate(int r_id)
{
    if (r_id == electronics)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int SemiconductorFab::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case aluminium:
            return 1;
        case litium:
            return 1;
        case silver:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// Electronics are made from aluminium OR litium OR silver (README Manufactured goods), in this order of preference.
std::vector<int> SemiconductorFab::getAlternativeInputs()
{
    return {aluminium, litium, silver};
}

// --------------------------------------------------------
SemiconductorFabFactory::SemiconductorFabFactory()
{
    id = BUILDABLE_SEMICONDUCTORFAB;
    strncpy(this->name,"Semiconductor Fab",256);
    addDependencyCode(TECH_ELECTRONICS);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* SemiconductorFabFactory::create()
{
    SemiconductorFab* b = new SemiconductorFab();
    return b;
}

std::vector<int> SemiconductorFabFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> SemiconductorFabFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
