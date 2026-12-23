#include "../Faction.h"
#include "../codes.h"
#include "Nuclear.h"

extern Factions factions;

Nuclear::Nuclear()
{
    // @TODO: Air unit (AIRTYPE), the nuclear blast and the WONDER_MANHATTAN_PROJECT requirement are not implemented: a land unit for now.
    strcpy(name,"Nuclear");
    strcpy(assetname,"assets/assets/units/nuclear.png");
    moves = 40;
    aw = 100;
}

int Nuclear::getSubType()
{
    return UNIT_NUCLEAR;
}

int Nuclear::getId()
{
    return id;
}

const char* Nuclear::getName()
{
    return name;
}


Nuclear* NuclearFactory::create()
{
    return new Nuclear();
}

NuclearFactory::NuclearFactory()
{
    id = BUILDABLE_NUCLEAR;
    strncpy(this->name,"Nuclear",256);
    addDependencyCode(TECH_ROCKETRY);
    addDependencyCode(TECH_NUCLEAR_ENERGY);
    addRequiredAmount(SHIELDS, 1000);
    addRequiredAmount(uranium, 20);
}

// Nuclear requires 1000 shields + 20 uranium.
std::vector<int> NuclearFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(uranium);
    return requiredResources;
}

std::vector<Resource*> NuclearFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[uranium] && availableResources[uranium]->amount >= getRequiredAmount(uranium))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{uranium, getRequiredAmount(uranium)});
    }
    return fulfilledResources;
}
