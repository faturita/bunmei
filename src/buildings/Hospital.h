#ifndef HOSPITAL_H
#define HOSPITAL_H

#include "Building.h"

// Like the Granary: its perk (HALF_POPULATION_CODE_3) halves again the food a city needs to grow (engine.cpp:foodKeptAfterGrowth()).
class Hospital : public Building
{
    public:
    Hospital();
    int getSubType() override;
};

class HospitalFactory : public BuildableFactory
{
    public:
    HospitalFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //HOSPITAL_H
