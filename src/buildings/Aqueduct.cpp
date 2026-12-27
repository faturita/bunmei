#include "../codes.h"
#include "Aqueduct.h"

Aqueduct::Aqueduct()
{
    strcpy(name,"Aqueduct");
    strncpy(this->assetname,"assets/assets/city/aqueduct.png",256);
    perkCodes.push_back(CITY_TILE_IRRIGATION);
}

int Aqueduct::getSubType()
{
    return BUILDING_AQUEDUCT;
}

// --------------------------------------------------------
AqueductFactory::AqueductFactory()
{
    id = BUILDABLE_AQUEDUCT;
    strncpy(this->name,"Aqueduct",256);
    addDependencyCode(TECH_CONSTRUCTION);
    addRequiredAmount(SHIELDS, 200);
}

Buildable* AqueductFactory::create()
{
    Aqueduct* b = new Aqueduct();
    return b;
}

std::vector<int> AqueductFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> AqueductFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

