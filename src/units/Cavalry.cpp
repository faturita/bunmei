#include "../Faction.h"
#include "../codes.h"
#include "Cavalry.h"

extern Factions factions;

Cavalry::Cavalry()
{
    strcpy(name,"Cavalry");
    strcpy(assetname,"assets/assets/units/cavalry.png");
    moves = 3;
    aw = 6;
    dw = 3;
}

int Cavalry::getSubType()
{
    return UNIT_CAVALRY;
}

int Cavalry::getId()
{
    return id;
}

const char* Cavalry::getName()
{
    return name;
}
// ----------------------------

Cavalry* CavalryFactory::create()
{
    return new Cavalry();
}

CavalryFactory::CavalryFactory()
{
    id = BUILDABLE_CAVALRY;
    strncpy(this->name,"Cavalry",256);
    addDependencyCode(TECH_MILITARY_TRADITION);
    addRequiredAmount(SHIELDS, 60);
    addRequiredAmount(horses, 50);
    addRequiredAmount(guns, 50);
}

std::vector<int> CavalryFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(horses);
    requiredResources.push_back(guns);
    return requiredResources;
}

std::vector<Resource*> CavalryFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;

    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[horses] && availableResources[horses]->amount >= getRequiredAmount(horses) &&
        availableResources[guns] && availableResources[guns]->amount >= getRequiredAmount(guns))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{horses, getRequiredAmount(horses)});
        consumedResources.push_back(new Resource{guns, getRequiredAmount(guns)});
    }
    return consumedResources;
}
