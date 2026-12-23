#ifndef SEMICONDUCTORFAB_H
#define SEMICONDUCTORFAB_H

#include "Building.h"

class SemiconductorFab : public Building
{
    public:
    SemiconductorFab();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
    virtual std::vector<int> getAlternativeInputs();
};

class SemiconductorFabFactory : public BuildableFactory
{
    public:
    SemiconductorFabFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //SEMICONDUCTORFAB_H
