#include "../Faction.h"
#include "../City.h"
#include "Settler.h"


extern Factions factions;

Settler::Settler()
{
    strcpy(name,"Settler");
    strcpy(assetname,"assets/assets/units/settlers.png");
    moves = 1;
    dw = 0;
    aw = 0;
    size = CITY_BASE_HEADCOUNT;
    hc = size;
}

int Settler::getSubType()
{
    return UNIT_SETTLER;
}

int Settler::getId()
{
    return id;
}

const char* Settler::getName()
{
    return name;
}
bool Settler::canBuildCity()
{
    return true;
}

int Settler::getConsumptionRate(int r_id)
{
    if (r_id == COINS)
        return 0;
    return 0; // Settlers are people fleeing so we do not need to pay them salaries.
}

Settler* SettlerFactory::create()
{
    return new Settler();
}

SettlerFactory::SettlerFactory()
{
    id = BUILDABLE_SETTLER;
    strncpy(this->name,"Settler",256);  
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(FOOD, 25);
}

std::vector<int> SettlerFactory::getRequiredResources()
{
    std::vector<int> requiredResources;

    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(FOOD);

    return requiredResources;
}

std::vector<Resource*> SettlerFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        if (availableResources[FOOD] && availableResources[FOOD]->amount >= getRequiredAmount(FOOD))
        {
            fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
            fulfilledResources.push_back(new Resource{FOOD, getRequiredAmount(FOOD)});
        }
    }

    return fulfilledResources;
}

