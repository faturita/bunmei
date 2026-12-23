#include "../Faction.h"
#include "../codes.h"
#include "Spy.h"

extern Factions factions;

Spy::Spy()
{
    strcpy(name,"Spy");
    strcpy(assetname,"assets/assets/units/spy.png");
    moves = 3;
    // @TODO: Spy special abilities (steal tech, sabotage, ...) are not implemented yet.
}

int Spy::getSubType()
{
    return UNIT_SPY;
}

int Spy::getId()
{
    return id;
}

const char* Spy::getName()
{
    return name;
}

Spy* SpyFactory::create()
{
    return new Spy();
}

SpyFactory::SpyFactory()
{
    id = BUILDABLE_SPY;
    strncpy(this->name,"Spy",256);  
    addDependencyCode(TECH_FASCISM);
    addRequiredAmount(SHIELDS, 80);
}

std::vector<int> SpyFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> SpyFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}



