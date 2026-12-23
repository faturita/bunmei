#include "../Faction.h"
#include "../codes.h"
#include "Cannon.h"

extern Factions factions;

Cannon::Cannon()
{
    strcpy(name,"Cannon");
    strcpy(assetname,"assets/assets/units/cannon.png");
    moves = 1;
    aw = 8;
    dw = 2;
}

int Cannon::getSubType()
{
    return UNIT_CANNON;
}

int Cannon::getId()
{
    return id;
}

const char* Cannon::getName()
{
    return name;
}


Cannon* CannonFactory::create()
{
    return new Cannon();
}

CannonFactory::CannonFactory()
{
    id = BUILDABLE_CANNON;
    strncpy(this->name,"Cannon",256);
    addDependencyCode(TECH_METALLURGY);
    addRequiredAmount(SHIELDS, 20);
    addRequiredAmount(iron, 100);
}

// Cannon requires 20 shields + 100 iron.
std::vector<int> CannonFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    return requiredResources;
}

std::vector<Resource*> CannonFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[iron] && availableResources[iron]->amount >= getRequiredAmount(iron))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{iron, getRequiredAmount(iron)});
    }
    return fulfilledResources;
}
