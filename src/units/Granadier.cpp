#include "../Faction.h"
#include "../codes.h"
#include "Granadier.h"

extern Factions factions;

Granadier::Granadier()
{
    strcpy(name,"Granadier");
    strcpy(assetname,"assets/assets/units/granadier.png");
    moves = 1;
    aw = 7;
    dw = 4;
}

int Granadier::getSubType()
{
    return UNIT_GRANADIER;
}

int Granadier::getId()
{
    return id;
}

const char* Granadier::getName()
{
    return name;
}


Granadier* GranadierFactory::create()
{
    return new Granadier();
}

GranadierFactory::GranadierFactory()
{
    id = BUILDABLE_GRANADIER;
    strncpy(this->name,"Granadier",256);
    addDependencyCode(TECH_CHEMISTRY);
    addRequiredAmount(SHIELDS, 60);
    addRequiredAmount(guns, 30);
    addRequiredAmount(gunpowder, 10);
}

// Granadier requires 60 shields + 30 guns + 10 gunpowder.
std::vector<int> GranadierFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(guns);
    requiredResources.push_back(gunpowder);
    return requiredResources;
}

std::vector<Resource*> GranadierFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[guns] && availableResources[guns]->amount >= getRequiredAmount(guns) &&
        availableResources[gunpowder] && availableResources[gunpowder]->amount >= getRequiredAmount(gunpowder))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{guns, getRequiredAmount(guns)});
        fulfilledResources.push_back(new Resource{gunpowder, getRequiredAmount(gunpowder)});
    }
    return fulfilledResources;
}
