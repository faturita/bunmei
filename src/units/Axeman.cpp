#include "../Faction.h"
#include "../codes.h"
#include "Axeman.h"

extern Factions factions;

Axeman::Axeman()
{
    strcpy(name,"Axeman");
    strcpy(assetname,"assets/assets/units/axeman.png");
    moves = 1;
    dw = 1;
    aw = 3;
}

int Axeman::getSubType()
{
    return UNIT_AXEMAN;
}

int Axeman::getId()
{
    return id;
}

const char* Axeman::getName()
{
    return name;
}


Axeman* AxemanFactory::create()
{
    return new Axeman();
}

AxemanFactory::AxemanFactory()
{
    id = BUILDABLE_AXEMAN;
    strncpy(this->name,"Axeman",256);
    addDependencyCode(TECH_IRON_WORKING);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(iron, 25);
    addRequiredAmount(copper, 25);
}

std::vector<int> AxemanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);
    return requiredResources;
}

std::vector<Resource*> AxemanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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

