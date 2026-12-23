#include "../Faction.h"
#include "../codes.h"
#include "Trebuchet.h"

extern Factions factions;

Trebuchet::Trebuchet()
{
    strcpy(name,"Trebuchet");
    strcpy(assetname,"assets/assets/units/trebuchet.png");
    moves = 1;
    aw = 7;
}

int Trebuchet::getSubType()
{
    return UNIT_TREBUCHET;
}

int Trebuchet::getId()
{
    return id;
}

const char* Trebuchet::getName()
{
    return name;
}


Trebuchet* TrebuchetFactory::create()
{
    return new Trebuchet();
}

TrebuchetFactory::TrebuchetFactory()
{
    id = BUILDABLE_TREBUCHET;
    strncpy(this->name,"Trebuchet",256);
    addDependencyCode(TECH_METAL_CASTING);
    addRequiredAmount(SHIELDS, 80);
    addRequiredAmount(iron, 10);
    addRequiredAmount(copper, 10);
}

// Trebuchet requires 80 shields + 10 iron OR 10 copper.
std::vector<int> TrebuchetFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);
    return requiredResources;
}

std::vector<Resource*> TrebuchetFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
