#include "../Faction.h"
#include "../codes.h"
#include "Swordman.h"

extern Factions factions;

Swordman::Swordman()
{
    strcpy(name,"Swordman");
    strcpy(assetname,"assets/assets/units/swordman.png");
    moves = 1;
    aw = 4;
}

int Swordman::getSubType()
{
    return UNIT_SWORDMAN;
}

int Swordman::getId()
{
    return id;
}

const char* Swordman::getName()
{
    return name;
}


Swordman* SwordmanFactory::create()
{
    return new Swordman();
}

SwordmanFactory::SwordmanFactory()
{
    id = BUILDABLE_SWORDMAN;
    strncpy(this->name,"Swordman",256);
    addDependencyCode(TECH_IRON_WORKING);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(iron, 25);
    addRequiredAmount(copper, 25);
}

// Swordman requires 40 shields, plus 25 iron OR 25 copper.
std::vector<int> SwordmanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;

    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);

    return requiredResources;
}

std::vector<Resource*> SwordmanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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

