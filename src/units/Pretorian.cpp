#include "../Faction.h"
#include "../codes.h"
#include "Pretorian.h"

extern Factions factions;

Pretorian::Pretorian()
{
    strcpy(name,"Pretorian");
    strcpy(assetname,"assets/assets/units/pretorian.png");
    moves = 1;
    aw = 5;
}

int Pretorian::getSubType()
{
    return UNIT_PRETORIAN;
}

int Pretorian::getId()
{
    return id;
}

const char* Pretorian::getName()
{
    return name;
}


Pretorian* PretorianFactory::create()
{
    return new Pretorian();
}

PretorianFactory::PretorianFactory()
{
    id = BUILDABLE_PRETORIAN;
    strncpy(this->name,"Pretorian",256);
    addDependencyCode(TECH_IRON_WORKING);
    addRequiredAmount(SHIELDS, 60);
    addRequiredAmount(iron, 25);
    addRequiredAmount(copper, 25);
}

std::vector<int> PretorianFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);
    return requiredResources;
}

std::vector<Resource*> PretorianFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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

