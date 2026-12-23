#include "../Faction.h"
#include "../codes.h"
#include "Redcoat.h"

extern Factions factions;

Redcoat::Redcoat()
{
    strcpy(name,"Redcoat");
    strcpy(assetname,"assets/assets/units/redcoat.png");
    moves = 1;
    aw = 7;
    dw = 6;
}

int Redcoat::getSubType()
{
    return UNIT_REDCOAT;
}

int Redcoat::getId()
{
    return id;
}

const char* Redcoat::getName()
{
    return name;
}


Redcoat* RedcoatFactory::create()
{
    return new Redcoat();
}

RedcoatFactory::RedcoatFactory()
{
    id = BUILDABLE_REDCOAT;
    strncpy(this->name,"Redcoat",256);
    addDependencyCode(TECH_GUNPOWDER);
    addDependencyCode(ENGLISH_CIVILIZATION);
    addRequiredAmount(SHIELDS, 50);
    addRequiredAmount(guns, 30);
}

// Redcoat requires 50 shields + 30 guns.
std::vector<int> RedcoatFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(guns);
    return requiredResources;
}

std::vector<Resource*> RedcoatFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[guns] && availableResources[guns]->amount >= getRequiredAmount(guns))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{guns, getRequiredAmount(guns)});
    }
    return fulfilledResources;
}
