#include "../Faction.h"
#include "../codes.h"
#include "Impi.h"

extern Factions factions;

Impi::Impi()
{
    strcpy(name,"Impi");
    strcpy(assetname,"assets/assets/units/impi.png");
    moves = 2;
    aw = 3;
    dw = 3;
}

int Impi::getSubType()
{
    return UNIT_IMPI;
}

int Impi::getId()
{
    return id;
}

const char* Impi::getName()
{
    return name;
}

Impi* ImpiFactory::create()
{
    return new Impi();
}

ImpiFactory::ImpiFactory()
{
    id = BUILDABLE_IMPI;
    strncpy(this->name,"Impi",256);
    addDependencyCode(ZULU_CIVILIZATION);
    addRequiredAmount(SHIELDS, 40);
}

std::vector<int> ImpiFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> ImpiFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}


