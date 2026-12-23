#include "../codes.h"
#include "../resources.h"
#include "TextileMill.h"

TextileMill::TextileMill()
{
    strcpy(name,"Textile Mill");
    strncpy(this->assetname,"assets/assets/city/textilemill.png",256);
}

int TextileMill::getSubType()
{
    return BUILDING_TEXTILEMILL;
}

int TextileMill::getProductionRate(int r_id)
{
    if (r_id == textiles)
    {
        return 1;
    }
    return 0; // Default production rate for other resources
}

int TextileMill::getConsumptionRate(int r_id)
{
    switch (r_id)
    {
        case COINS:
            return 1;
        case cotton:
            return 1;
        case furs:
            return 1;
        default:
            return 0; // Default consumption rate for other resources
    }
}

// Textiles are woven from cotton OR furs (README Manufactured goods), in this order of preference.
std::vector<int> TextileMill::getAlternativeInputs()
{
    return {cotton, furs};
}

// --------------------------------------------------------
TextileMillFactory::TextileMillFactory()
{
    id = BUILDABLE_TEXTILEMILL;
    strncpy(this->name,"Textile Mill",256);
    addDependencyCode(TECH_STEAM_POWER);
    addRequiredAmount(SHIELDS, 100);
}

Buildable* TextileMillFactory::create()
{
    TextileMill* b = new TextileMill();
    return b;
}

std::vector<int> TextileMillFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> TextileMillFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}
