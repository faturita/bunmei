#include "../Faction.h"
#include "../codes.h"
#include "Fighter.h"

extern Factions factions;

Fighter::Fighter()
{
    // @TODO: Air unit (AIRTYPE) not implemented: it moves as a land unit for now.
    strcpy(name,"Fighter");
    strcpy(assetname,"assets/assets/units/fighter.png");
    moves = 10;
    aw = 13;
    dw = 2;
}

int Fighter::getSubType()
{
    return UNIT_FIGHTER;
}

int Fighter::getId()
{
    return id;
}

const char* Fighter::getName()
{
    return name;
}


Fighter* FighterFactory::create()
{
    return new Fighter();
}

FighterFactory::FighterFactory()
{
    id = BUILDABLE_FIGHTER;
    strncpy(this->name,"Fighter",256);
    addDependencyCode(TECH_FLIGHT);
    addRequiredAmount(SHIELDS, 70);
    addRequiredAmount(aluminium, 10);
    addRequiredAmount(oil, 20);
}

// Fighter requires 70 shields + 10 aluminium + 20 oil.
std::vector<int> FighterFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(aluminium);
    requiredResources.push_back(oil);
    return requiredResources;
}

std::vector<Resource*> FighterFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
