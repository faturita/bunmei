#include "../Faction.h"
#include "../codes.h"
#include "Musketman.h"

extern Factions factions;

Musketman::Musketman()
{
    strcpy(name,"Musketman");
    strcpy(assetname,"assets/assets/units/musketman.png");
    moves = 1;
    aw = 6;
    dw = 6;
}

int Musketman::getSubType()
{
    return UNIT_MUSKETMAN;
}

int Musketman::getId()
{
    return id;
}

const char* Musketman::getName()
{
    return name;
}


Musketman* MusketmanFactory::create()
{
    return new Musketman();
}

MusketmanFactory::MusketmanFactory()
{
    id = BUILDABLE_MUSKETMAN;
    strncpy(this->name,"Musketman",256);
    addDependencyCode(TECH_GUNPOWDER);
    addRequiredAmount(SHIELDS, 50);
    addRequiredAmount(guns, 20);
}

// Musketman requires 50 shields + 20 guns.
std::vector<int> MusketmanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(guns);
    return requiredResources;
}

std::vector<Resource*> MusketmanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[guns] && availableResources[guns]->amount >= getRequiredAmount(guns))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{guns, getRequiredAmount(guns)});
    }
    return fulfilledResources;
}
