#ifndef PROCESSINGPLANT_H
#define PROCESSINGPLANT_H

#include "Building.h"

class ProcessingPlant : public Building
{
    public:
    ProcessingPlant();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class ProcessingPlantFactory : public BuildableFactory
{
    public:
    ProcessingPlantFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //PROCESSINGPLANT_H
