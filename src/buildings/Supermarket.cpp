#include "../codes.h"
#include "../resources.h"
#include "Supermarket.h"

Supermarket::Supermarket()
{
    strcpy(name,"Supermarket");
    strncpy(this->assetname,"assets/assets/city/supermarket.png",256);
    perkCodes.push_back(HALF_POPULATION_CODE_2);
}

int Supermarket::getSubType()
{
    return BUILDING_SUPERMARKET;
}

// --------------------------------------------------------
SupermarketFactory::SupermarketFactory()
{
    id = BUILDABLE_SUPERMARKET;
    strncpy(this->name,"Supermarket",256);
    addDependencyCode(TECH_REFRIGERATION);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(oil, 20);
}

Buildable* SupermarketFactory::create()
{
    Supermarket* b = new Supermarket();
    return b;
}

std::vector<int> SupermarketFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(oil);
    return requiredResources;
}

std::vector<Resource*> SupermarketFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[oil] && availableResources[oil]->amount >= getRequiredAmount(oil))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{oil, getRequiredAmount(oil)});
    }
    return consumedResources;
}
