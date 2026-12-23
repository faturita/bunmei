#include "../Faction.h"
#include "../codes.h"
#include "Rifleman.h"

extern Factions factions;

Rifleman::Rifleman()
{
    strcpy(name,"Rifleman");
    strcpy(assetname,"assets/assets/units/rifleman.png");
    moves = 1;
    aw = 7;
    dw = 10;
}

int Rifleman::getSubType()
{
    return UNIT_RIFLEMAN;
}

int Rifleman::getId()
{
    return id;
}

const char* Rifleman::getName()
{
    return name;
}


Rifleman* RiflemanFactory::create()
{
    return new Rifleman();
}

RiflemanFactory::RiflemanFactory()
{
    id = BUILDABLE_RIFLEMAN;
    strncpy(this->name,"Rifleman",256);
    addDependencyCode(TECH_ELECTRICITY);
    addRequiredAmount(SHIELDS, 50);
}

// Rifleman requires 50 shields.
std::vector<int> RiflemanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> RiflemanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return fulfilledResources;
}
