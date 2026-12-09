#include "../Faction.h"
#include "../codes.h"
#include "Scout.h"

extern Factions factions;

Scout::Scout()
{
    strcpy(name,"Scout");
    strcpy(assetname,"assets/assets/units/scout.png");
    moves = 3;
    visionRange = 2;      // scouting is the point of it: it sees twice as far as anything else
    dw = 0;
    aw = 0;
}

int Scout::getSubType()
{
    return UNIT_SCOUT;
}

int Scout::getId()
{
    return id;
}

const char* Scout::getName()
{
    return name;
}

Scout* ScoutFactory::create()
{
    return new Scout();
}

ScoutFactory::ScoutFactory()
{
    id = BUILDABLE_SCOUT;
    strncpy(this->name,"Scout",256);  
    addDependencyCode(TECH_ANIMAL_HUSBANDRY);
    addRequiredAmount(SHIELDS, 40);
}

std::vector<int> ScoutFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> ScoutFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}



