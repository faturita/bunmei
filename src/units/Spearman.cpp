#include "../Faction.h"
#include "../codes.h"
#include "Spearman.h"

extern Factions factions;

Spearman::Spearman()
{
    strcpy(name,"Spearman");
    strcpy(assetname,"assets/assets/units/spearman.png");
    moves = 1;
    dw = 3;
}

int Spearman::getSubType()
{
    return UNIT_SPEARMAN;
}

int Spearman::getId()
{
    return id;
}

const char* Spearman::getName()
{
    return name;
}

Spearman* SpearmanFactory::create()
{
    return new Spearman();
}

SpearmanFactory::SpearmanFactory()
{
    id = BUILDABLE_SPEARMAN;
    strncpy(this->name,"Spearman",256);
    addDependencyCode(TECH_WARRIOR_CODE);
    addRequiredAmount(SHIELDS, 40);
}

std::vector<int> SpearmanFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> SpearmanFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}



