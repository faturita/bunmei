#ifndef AQUEDUCT_H
#define AQUEDUCT_H

#include "Building.h"

class Aqueduct : public Building
{
    public:
    Aqueduct();
    int getSubType() override;
};

class AqueductFactory : public BuildableFactory
{
    public:
    AqueductFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //AQUEDUCT_H