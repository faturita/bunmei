#include "../Faction.h"
#include "../codes.h"
#include "Horsearcher.h"

extern Factions factions;

Horsearcher::Horsearcher()
{
    strcpy(name,"Horsearcher");
    strcpy(assetname,"assets/assets/units/horsearcher.png");
    moves = 4;
    aw = 2;
}

int Horsearcher::getSubType()
{
    return UNIT_HORSEARCHER;
}

int Horsearcher::getId()
{
    return id;
}

const char* Horsearcher::getName()
{
    return name;
}

// ----------------------------

Horsearcher* HorsearcherFactory::create()
{
    return new Horsearcher();
}

HorsearcherFactory::HorsearcherFactory()
{
    id = BUILDABLE_HORSEARCHER;
    strncpy(this->name,"Horsearcher",256);
    addDependencyCode(TECH_ANIMAL_HUSBANDRY);
    addDependencyCode(TECH_HORSEBACK_RIDING);
    addRequiredAmount(SHIELDS, 200);
    addRequiredAmount(horses, 25);
}

std::vector<int> HorsearcherFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(horses);
    return requiredResources;
}

std::vector<Resource*> HorsearcherFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[horses] && availableResources[horses]->amount >= getRequiredAmount(horses))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{horses, getRequiredAmount(horses)});
    }
    return consumedResources;
}

