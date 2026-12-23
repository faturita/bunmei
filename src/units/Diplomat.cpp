#include "../Faction.h"
#include "../codes.h"
#include "Diplomat.h"

extern Factions factions;

Diplomat::Diplomat()
{
    // @TODO: Diplomat special abilities (embassy, sabotage, ...) are not implemented yet.
    strcpy(name,"Diplomat");
    strcpy(assetname,"assets/assets/units/diplomat.png");
    moves = 3;
}

int Diplomat::getSubType()
{
    return UNIT_DIPLOMAT;
}

int Diplomat::getId()
{
    return id;
}

const char* Diplomat::getName()
{
    return name;
}


Diplomat* DiplomatFactory::create()
{
    return new Diplomat();
}

DiplomatFactory::DiplomatFactory()
{
    id = BUILDABLE_DIPLOMAT;
    strncpy(this->name,"Diplomat",256);
    addDependencyCode(TECH_PHILOSOPHY);
    addRequiredAmount(SHIELDS, 40);
}

// Diplomat requires 40 shields.
std::vector<int> DiplomatFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> DiplomatFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return fulfilledResources;
}
