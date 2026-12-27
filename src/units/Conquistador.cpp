#include "../Faction.h"
#include "../codes.h"
#include "Conquistador.h"

extern Factions factions;

Conquistador::Conquistador()
{
    strcpy(name,"Conquistador");
    strcpy(assetname,"assets/assets/units/conquistador.png");
    moves = 1;
    aw = 6;
    dw = 5;
}

int Conquistador::getSubType()
{
    return UNIT_CONQUISTADOR;
}

int Conquistador::getId()
{
    return id;
}

const char* Conquistador::getName()
{
    return name;
}


Conquistador* ConquistadorFactory::create()
{
    return new Conquistador();
}

ConquistadorFactory::ConquistadorFactory()
{
    id = BUILDABLE_CONQUISTADOR;
    strncpy(this->name,"Conquistador",256);
    addDependencyCode(TECH_FEUDALISM);
    addDependencyCode(SPANISH_CIVILIZATION);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(iron, 20);
    addRequiredAmount(copper, 20);
}

// Conquistador requires 40 shields, plus 20 iron OR 20 copper.
std::vector<int> ConquistadorFactory::getRequiredResources()
{
    std::vector<int> requiredResources;

    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    requiredResources.push_back(copper);

    return requiredResources;
}

std::vector<Resource*> ConquistadorFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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

