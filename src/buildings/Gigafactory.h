#ifndef GIGAFACTORY_H
#define GIGAFACTORY_H

#include "Building.h"

class Gigafactory : public Building
{
    public:
    Gigafactory();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class GigafactoryFactory : public BuildableFactory
{
    public:
    GigafactoryFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //GIGAFACTORY_H
