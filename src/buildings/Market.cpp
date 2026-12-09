#include "../codes.h"
#include "Market.h"

Market::Market()
{
    strcpy(name,"Market");
    strncpy(this->assetname,"assets/assets/city/market.png",256);
    perkCodes.push_back(TRADE_SURPLUS_CODE);
}

int Market::getSubType()
{
    return BUILDING_MARKET;
}

// --------------------------------------------------------
MarketFactory::MarketFactory()
{
    id = BUILDABLE_MARKET;
    strncpy(this->name,"Market",256);
    addDependencyCode(TECH_CURRENCY);
    addRequiredAmount(SHIELDS, 80);
}

Buildable* MarketFactory::create()
{
    Market* b = new Market();
    return b;
}

std::vector<int> MarketFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    return requiredResources;
}

std::vector<Resource*> MarketFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
    }
    return consumedResources;
}

