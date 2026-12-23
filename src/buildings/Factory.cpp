#include "../codes.h"
#include "../resources.h"
#include "Factory.h"

Factory::Factory()
{
    strcpy(name,"Factory");
    strncpy(this->assetname,"assets/assets/city/factory.png",256);
}

int Factory::getSubType()
{
    return BUILDING_FACTORY;
}

int Factory::getProductionRate(int r_id)
{
    if (r_id == tools)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int Factory::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case iron:
            return 1;
        case copper:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// Tools are made from iron OR copper (README Manufactured goods), iron first.
std::vector<int> Factory::getAlternativeInputs()
{
    return {iron, copper};
}

// --------------------------------------------------------
FactoryFactory::FactoryFactory()
{
    id = BUILDABLE_FACTORY;
    strncpy(this->name,"Factory",256);
    addDependencyCode(TECH_SHIP_BUILDING);
    addCityDependencyCode(SHIELD_SURPLUS_CODE);   // Needs a Forge in the city
    addRequiredAmount(SHIELDS, 200);
}

Buildable* FactoryFactory::create()
{
    Factory* b = new Factory();
    return b;
}

std::vector<int> FactoryFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> FactoryFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

