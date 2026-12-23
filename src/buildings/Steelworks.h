#ifndef STEELWORKS_H
#define STEELWORKS_H

#include "Building.h"

class Steelworks : public Building
{
    public:
    Steelworks();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class SteelworksFactory : public BuildableFactory
{
    public:
    SteelworksFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //STEELWORKS_H
