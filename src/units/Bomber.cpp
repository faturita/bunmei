#include "../Faction.h"
#include "../codes.h"
#include "Bomber.h"

extern Factions factions;

Bomber::Bomber()
{
    // @TODO: Air unit (AIRTYPE) not implemented: it moves as a land unit for now.
    strcpy(name,"Bomber");
    strcpy(assetname,"assets/assets/units/bomber.png");
    moves = 20;
    aw = 20;
}

int Bomber::getSubType()
{
    return UNIT_BOMBER;
}

int Bomber::getId()
{
    return id;
}

const char* Bomber::getName()
{
    return name;
}


Bomber* BomberFactory::create()
{
    return new Bomber();
}

BomberFactory::BomberFactory()
{
    id = BUILDABLE_BOMBER;
    strncpy(this->name,"Bomber",256);
    addDependencyCode(TECH_LUFTWAFFE);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(aluminium, 20);
    addRequiredAmount(oil, 20);
}

// Bomber requires 100 shields + 20 aluminium + 20 oil.
std::vector<int> BomberFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(aluminium);
    requiredResources.push_back(oil);
    return requiredResources;
}

std::vector<Resource*> BomberFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[aluminium] && availableResources[aluminium]->amount >= getRequiredAmount(aluminium) &&
        availableResources[oil] && availableResources[oil]->amount >= getRequiredAmount(oil))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{aluminium, getRequiredAmount(aluminium)});
        fulfilledResources.push_back(new Resource{oil, getRequiredAmount(oil)});
    }
    return fulfilledResources;
}
