#include "../Faction.h"
#include "../codes.h"
#include "Archer.h"

extern Factions factions;

Archer::Archer()
{
    strcpy(name,"Archer");
    strcpy(assetname,"assets/assets/units/archer.png");
    moves = 1;
    dw = 2;
}

int Archer::getSubType()
{
    return UNIT_ARCHER;
}

int Archer::getId()
{
    return id;
}

const char* Archer::getName()
{
    return name;
}

Archer* ArcherFactory::create()
{
    return new Archer();
}

ArcherFactory::ArcherFactory()
{
    id = BUILDABLE_ARCHER;
    strncpy(this->name,"Archer",256);
    addDependencyCode(TECH_ARCHERY);
    addRequiredAmount(SHIELDS, 40);
}

std::vector<int> ArcherFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> ArcherFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

