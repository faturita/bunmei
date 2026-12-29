#ifndef STABLE_H
#define STABLE_H

#include "Building.h"

class Stable : public Building
{
    public:
    Stable();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class StableFactory : public BuildableFactory
{
    public:
    StableFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //STABLE_H
