#ifndef SUPERMARKET_H
#define SUPERMARKET_H

#include "Building.h"

// Like the Granary: its perk (HALF_POPULATION_CODE_2) halves again the food a city needs to grow (engine.cpp:foodKeptAfterGrowth()).
class Supermarket : public Building
{
    public:
    Supermarket();
    int getSubType() override;
};

class SupermarketFactory : public BuildableFactory
{
    public:
    SupermarketFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //SUPERMARKET_H
