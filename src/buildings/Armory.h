#ifndef ARMORY_H
#define ARMORY_H

#include "Building.h"

class Armory : public Building
{
    public:
    Armory();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class ArmoryFactory : public BuildableFactory
{
    public:
    ArmoryFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //ARMORY_H