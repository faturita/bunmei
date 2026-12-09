#include "../Faction.h"
#include "../codes.h"
#include "Horseman.h"

extern Factions factions;

Horseman::Horseman()
{
    strcpy(name,"Horseman");
    strcpy(assetname,"assets/assets/units/horseman.png");
    moves = 4;
    aw = 2;
}

int Horseman::getSubType()
{
    return UNIT_HORSEMAN;
}

int Horseman::getId()
{
    return id;
}

const char* Horseman::getName()
{
    return name;
}
// ----------------------------

Horseman* HorsemanFactory::create()
{
    return new Horseman();
}

HorsemanFactory::HorsemanFactory()
{
    id = BUILDABLE_HORSEMAN;
    strncpy(this->name,"Horseman",256);
    addDependencyCode(TECH_HORSEBACK_RIDING);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(horses, 25);
}

std::vector<int> HorsemanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(horses);
    return requiredResources;
}

std::vector<Resource*> HorsemanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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

