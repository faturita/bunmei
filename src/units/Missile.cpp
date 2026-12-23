#include "../Faction.h"
#include "../codes.h"
#include "Missile.h"

extern Factions factions;

Missile::Missile()
{
    // @TODO: Air unit (AIRTYPE) and one-shot attack not implemented: it moves as a land unit for now.
    strcpy(name,"Missile");
    strcpy(assetname,"assets/assets/units/missile.png");
    moves = 10;
    aw = 20;
}

int Missile::getSubType()
{
    return UNIT_MISSILE;
}

int Missile::getId()
{
    return id;
}

const char* Missile::getName()
{
    return name;
}


Missile* MissileFactory::create()
{
    return new Missile();
}

MissileFactory::MissileFactory()
{
    id = BUILDABLE_MISSILE;
    strncpy(this->name,"Missile",256);
    addDependencyCode(TECH_ROCKETRY);
    addDependencyCode(TECH_ELECTRONICS);
    addRequiredAmount(SHIELDS, 500);
    addRequiredAmount(aluminium, 50);
}

// Missile requires 500 shields + 50 aluminium.
std::vector<int> MissileFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(aluminium);
    return requiredResources;
}

std::vector<Resource*> MissileFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[aluminium] && availableResources[aluminium]->amount >= getRequiredAmount(aluminium))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{aluminium, getRequiredAmount(aluminium)});
    }
    return fulfilledResources;
}
