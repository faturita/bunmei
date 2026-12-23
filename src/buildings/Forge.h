#ifndef FORGE_H
#define FORGE_H

#include "Building.h"

class Forge : public Building
{
    public:
    Forge();
    int getSubType() override;
};

class ForgeFactory : public BuildableFactory
{
    public:
    ForgeFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //FORGE_H