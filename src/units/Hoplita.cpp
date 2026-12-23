#include "../Faction.h"
#include "../codes.h"
#include "Hoplita.h"

extern Factions factions;

Hoplita::Hoplita()
{
    strcpy(name,"Hoplita");
    strcpy(assetname,"assets/assets/units/hoplita.png");
    moves = 1;
    aw = 5;
    dw = 4;
}

int Hoplita::getSubType()
{
    return UNIT_HOPLITA;
}

int Hoplita::getId()
{
    return id;
}

const char* Hoplita::getName()
{
    return name;
}


Hoplita* HoplitaFactory::create()
{
    return new Hoplita();
}

HoplitaFactory::HoplitaFactory()
{
    id = BUILDABLE_HOPLITA;
    strncpy(this->name,"Hoplita",256);
    addDependencyCode(TECH_BRONZE_WORKING);
    addDependencyCode(GREEK_CIVILIZATION);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(iron, 100);
    addRequiredAmount(copper, 100);
}

// Hoplita requires 40 shields + 100 iron OR 100 copper.
std::vector<int> HoplitaFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);
    return requiredResources;
}

std::vector<Resource*> HoplitaFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
