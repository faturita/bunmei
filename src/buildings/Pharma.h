#ifndef PHARMA_H
#define PHARMA_H

#include "Building.h"

class Pharma : public Building
{
    public:
    Pharma();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
    virtual std::vector<int> getAlternativeInputs();
};

class PharmaFactory : public BuildableFactory
{
    public:
    PharmaFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //PHARMA_H
