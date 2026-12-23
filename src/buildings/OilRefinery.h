#ifndef OILREFINERY_H
#define OILREFINERY_H

#include "Building.h"

class OilRefinery : public Building
{
    public:
    OilRefinery();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class OilRefineryFactory : public BuildableFactory
{
    public:
    OilRefineryFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //OILREFINERY_H
