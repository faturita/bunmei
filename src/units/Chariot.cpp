#include "../Faction.h"
#include "../codes.h"
#include "Chariot.h"

extern Factions factions;

Chariot::Chariot()
{
    strcpy(name,"Chariot");
    strcpy(assetname,"assets/assets/units/chariot.png");
    moves = 4;
    dw = 1;
    aw = 3;
}

int Chariot::getSubType()
{
    return UNIT_CHARIOT;
}

int Chariot::getId()
{
    return id;
}

const char* Chariot::getName()
{
    return name;
}

Chariot* ChariotFactory::create()
{
    return new Chariot();
}

ChariotFactory::ChariotFactory()
{
    id = BUILDABLE_CHARIOT;
    strncpy(this->name,"Chariot",256);
    addDependencyCode(TECH_THE_WHEEL);
    addRequiredAmount(SHIELDS, 50);
    addRequiredAmount(horses, 25);
}

std::vector<int> ChariotFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(horses);
    return requiredResources;
}

std::vector<Resource*> ChariotFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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



