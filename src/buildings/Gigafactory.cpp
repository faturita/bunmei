#include "../codes.h"
#include "../resources.h"
#include "Gigafactory.h"

Gigafactory::Gigafactory()
{
    strcpy(name,"Gigafactory");
    strncpy(this->assetname,"assets/assets/city/gigafactory.png",256);
}

int Gigafactory::getSubType()
{
    return BUILDING_GIGAFACTORY;
}

int Gigafactory::getProductionRate(int r_id)
{
    if (r_id == robotics)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int Gigafactory::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case electronics:
            return 1;
        case steel:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
GigafactoryFactory::GigafactoryFactory()
{
    id = BUILDABLE_GIGAFACTORY;
    strncpy(this->name,"Gigafactory",256);
    addDependencyCode(TECH_ROBOTICS);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* GigafactoryFactory::create()
{
    Gigafactory* b = new Gigafactory();
    return b;
}

std::vector<int> GigafactoryFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> GigafactoryFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[tools]   && availableResources[tools]->amount   >= getRequiredAmount(tools))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{tools, getRequiredAmount(tools)});
    }
    return consumedResources;
}
