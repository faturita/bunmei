#include "../codes.h"
#include "../resources.h"
#include "ProcessingPlant.h"

ProcessingPlant::ProcessingPlant()
{
    strcpy(name,"Processing Plant");
    strncpy(this->assetname,"assets/assets/city/processingplant.png",256);
}

int ProcessingPlant::getSubType()
{
    return BUILDING_PROCESSINGPLANT;
}

int ProcessingPlant::getProductionRate(int r_id)
{
    if (r_id == rum)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int ProcessingPlant::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case sugar:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// --------------------------------------------------------
ProcessingPlantFactory::ProcessingPlantFactory()
{
    id = BUILDABLE_PROCESSINGPLANT;
    strncpy(this->name,"Processing Plant",256);
    addDependencyCode(TECH_SHIP_BUILDING);
    addRequiredAmount(SHIELDS, 100);
}

Buildable* ProcessingPlantFactory::create()
{
    ProcessingPlant* b = new ProcessingPlant();
    return b;
}

std::vector<int> ProcessingPlantFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> ProcessingPlantFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}
