#include "../codes.h"
#include "../resources.h"
#include "Stable.h"

Stable::Stable()
{
    strcpy(name,"Stable");
    strncpy(this->assetname,"assets/assets/city/stable.png",256);
    perkCodes.push_back(VETERAN_RIDER);
}

int Stable::getSubType()
{
    return BUILDING_STABLE;
}

// Breeding: one horse in, two out.
int Stable::getProductionRate(int r_id)
{
    if (r_id == horses)
    {
        return 2;
    }
    return 0; // Default production rate for other resources
}

int Stable::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case horses:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
StableFactory::StableFactory()
{
    id = BUILDABLE_STABLE;
    strncpy(this->name,"Stable",256);
    addDependencyCode(TECH_HORSEBACK_RIDING);
    addRequiredAmount(SHIELDS, 60);
}

Buildable* StableFactory::create()
{
    Stable* b = new Stable();
    return b;
}

std::vector<int> StableFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> StableFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}
