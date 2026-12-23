#include "../codes.h"
#include "../resources.h"
#include "Pharma.h"

Pharma::Pharma()
{
    strcpy(name,"Pharma");
    strncpy(this->assetname,"assets/assets/city/pharma.png",256);
}

int Pharma::getSubType()
{
    return BUILDING_PHARMA;
}

int Pharma::getProductionRate(int r_id)
{
    if (r_id == pharmaceuticals)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int Pharma::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case spices:
            return 1;
        case furs:
            return 1;
        case sugar:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// Pharmaceuticals are made from spices OR furs OR sugar (README Manufactured goods), in this order of preference.
std::vector<int> Pharma::getAlternativeInputs()
{
    return {spices, furs, sugar};
}

// --------------------------------------------------------
PharmaFactory::PharmaFactory()
{
    id = BUILDABLE_PHARMA;
    strncpy(this->name,"Pharma",256);
    addDependencyCode(TECH_MEDICINE);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(tools, 100);
}

Buildable* PharmaFactory::create()
{
    Pharma* b = new Pharma();
    return b;
}

std::vector<int> PharmaFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(tools);
    return requiredResources;
}

std::vector<Resource*> PharmaFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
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
