#ifndef ROLLINGHOUSE_H
#define ROLLINGHOUSE_H

#include "Building.h"

class RollingHouse : public Building
{
    public:
    RollingHouse();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class RollingHouseFactory : public BuildableFactory
{
    public:
    RollingHouseFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //ROLLINGHOUSE_H
