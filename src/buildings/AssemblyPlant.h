#ifndef ASSEMBLYPLANT_H
#define ASSEMBLYPLANT_H

#include "Building.h"

class AssemblyPlant : public Building
{
    public:
    AssemblyPlant();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
};

class AssemblyPlantFactory : public BuildableFactory
{
    public:
    AssemblyPlantFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //ASSEMBLYPLANT_H
