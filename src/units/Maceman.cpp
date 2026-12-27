#include "../Faction.h"
#include "../codes.h"
#include "Maceman.h"

extern Factions factions;

Maceman::Maceman()
{
    strcpy(name,"Maceman");
    strcpy(assetname,"assets/assets/units/maceman.png");
    moves = 1;
    aw = 5;
    dw = 5;
}

int Maceman::getSubType()
{
    return UNIT_MACEMAN;
}

int Maceman::getId()
{
    return id;
}

const char* Maceman::getName()
{
    return name;
}


Maceman* MacemanFactory::create()
{
    return new Maceman();
}

MacemanFactory::MacemanFactory()
{
    id = BUILDABLE_MACEMAN;
    strncpy(this->name,"Maceman",256);
    addDependencyCode(TECH_FEUDALISM);
    addRequiredAmount(SHIELDS, 60);
    addRequiredAmount(iron, 30);
    addRequiredAmount(copper, 30);
}

// Maceman requires 60 shields, plus 30 iron OR 30 copper.
std::vector<int> MacemanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;

    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);

    return requiredResources;
}

std::vector<Resource*> MacemanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;

    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        if (availableResources[iron] && availableResources[iron]->amount >= getRequiredAmount(iron))
        {
            fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
            fulfilledResources.push_back(new Resource{iron, getRequiredAmount(iron)});
        }
        else if (availableResources[copper] && availableResources[copper]->amount >= getRequiredAmount(copper))
        {
            fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
            fulfilledResources.push_back(new Resource{copper, getRequiredAmount(copper)});
        }
    }

    return fulfilledResources;
}

