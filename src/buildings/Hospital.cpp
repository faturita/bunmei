#include "../codes.h"
#include "../resources.h"
#include "Hospital.h"

Hospital::Hospital()
{
    strcpy(name,"Hospital");
    strncpy(this->assetname,"assets/assets/city/hospital.png",256);
    perkCodes.push_back(HALF_POPULATION_CODE_3);
}

int Hospital::getSubType()
{
    return BUILDING_HOSPITAL;
}

// --------------------------------------------------------
HospitalFactory::HospitalFactory()
{
    id = BUILDABLE_HOSPITAL;
    strncpy(this->name,"Hospital",256);
    addDependencyCode(TECH_SANITATION);
    addRequiredAmount(SHIELDS, 200);
    addRequiredAmount(pharmaceuticals, 20);
}

Buildable* HospitalFactory::create()
{
    Hospital* b = new Hospital();
    return b;
}

std::vector<int> HospitalFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(pharmaceuticals);
    return requiredResources;
}

std::vector<Resource*> HospitalFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[pharmaceuticals] && availableResources[pharmaceuticals]->amount >= getRequiredAmount(pharmaceuticals))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{pharmaceuticals, getRequiredAmount(pharmaceuticals)});
    }
    return consumedResources;
}
