#include "../Faction.h"
#include "../codes.h"
#include "Marine.h"

extern Factions factions;

Marine::Marine()
{
    // @TODO: Marine special abilities (attack from a ship) are not implemented yet.
    strcpy(name,"Marine");
    strcpy(assetname,"assets/assets/units/marine.png");
    moves = 1;
    aw = 9;
    dw = 10;
}

int Marine::getSubType()
{
    return UNIT_MARINE;
}

int Marine::getId()
{
    return id;
}

const char* Marine::getName()
{
    return name;
}


Marine* MarineFactory::create()
{
    return new Marine();
}

MarineFactory::MarineFactory()
{
    id = BUILDABLE_MARINE;
    strncpy(this->name,"Marine",256);
    addDependencyCode(TECH_ELECTRICITY);
    addDependencyCode(AMERICAN_CIVILIZATION);
    addRequiredAmount(SHIELDS, 50);
}

// Marine requires 50 shields.
std::vector<int> MarineFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> MarineFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return fulfilledResources;
}
