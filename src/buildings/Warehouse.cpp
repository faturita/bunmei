#include "../codes.h"
#include "Warehouse.h"

Warehouse::Warehouse()
{
    strcpy(name,"Warehouse");
    strncpy(this->assetname,"assets/assets/city/warehouse.png",256);
    perkCodes.push_back(STORAGE_EXPANSION_1);
}

int Warehouse::getSubType()
{
    return BUILDING_WAREHOUSE;
}

// --------------------------------------------------------
WarehouseFactory::WarehouseFactory()
{
    id = BUILDABLE_WAREHOUSE;
    strncpy(this->name,"Warehouse",256);
    addDependencyCode(TECH_POTTERY);
    addRequiredAmount(SHIELDS, 100);
}

Buildable* WarehouseFactory::create()
{
    Warehouse* b = new Warehouse();
    return b;
}

std::vector<int> WarehouseFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> WarehouseFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

