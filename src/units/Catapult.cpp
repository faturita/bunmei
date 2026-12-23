#include "../Faction.h"
#include "../codes.h"
#include "Catapult.h"

extern Factions factions;

Catapult::Catapult()
{
    strcpy(name,"Catapult");
    strcpy(assetname,"assets/assets/units/catapult.png");
    moves = 1;
    aw = 6;
}

int Catapult::getSubType()
{
    return UNIT_CATAPULT;
}

int Catapult::getId()
{
    return id;
}

const char* Catapult::getName()
{
    return name;
}


Catapult* CatapultFactory::create()
{
    return new Catapult();
}

CatapultFactory::CatapultFactory()
{
    id = BUILDABLE_CATAPULT;
    strncpy(this->name,"Catapult",256);
    addDependencyCode(TECH_CONSTRUCTION);
    addRequiredAmount(SHIELDS, 60);
}

// Catapult requires 60 shields.
std::vector<int> CatapultFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> CatapultFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return fulfilledResources;
}
