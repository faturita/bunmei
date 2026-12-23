#include "../codes.h"
#include "Forge.h"

Forge::Forge()
{
    strcpy(name,"Forge");
    strncpy(this->assetname,"assets/assets/city/forge.png",256);
    perkCodes.push_back(SHIELD_SURPLUS_CODE);
}

int Forge::getSubType()
{
    return BUILDING_FORGE;
}

// --------------------------------------------------------
ForgeFactory::ForgeFactory()
{
    id = BUILDABLE_FORGE;
    strncpy(this->name,"Forge",256);
    addDependencyCode(TECH_FEUDALISM);
    addRequiredAmount(SHIELDS, 100);
}

Buildable* ForgeFactory::create()
{
    Forge* b = new Forge();
    return b;
}

std::vector<int> ForgeFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> ForgeFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

