#include "../Faction.h"
#include "../codes.h"
#include "Phalanx.h"

extern Factions factions;

Phalanx::Phalanx()
{
    strcpy(name,"Phalanx");
    strcpy(assetname,"assets/assets/units/phalanx.png");
    moves = 1;
    aw = 3;
    dw = 2;
}

int Phalanx::getSubType()
{
    return UNIT_PHALANX;
}

int Phalanx::getId()
{
    return id;
}

const char* Phalanx::getName()
{
    return name;
}


Phalanx* PhalanxFactory::create()
{
    return new Phalanx();
}

PhalanxFactory::PhalanxFactory()
{
    id = BUILDABLE_PHALANX;
    strncpy(this->name,"Phalanx",256);
    addDependencyCode(TECH_BRONZE_WORKING);
    addRequiredAmount(SHIELDS, 40);
}

// Phalanx requires 40 shields.
std::vector<int> PhalanxFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> PhalanxFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return fulfilledResources;
}
