#ifndef TEXTILEMILL_H
#define TEXTILEMILL_H

#include "Building.h"

class TextileMill : public Building
{
    public:
    TextileMill();
    int getSubType() override;
    virtual int getProductionRate(int r_id);
    virtual int getConsumptionRate(int r_id);
    virtual std::vector<int> getAlternativeInputs();
};

class TextileMillFactory : public BuildableFactory
{
    public:
    TextileMillFactory();
    virtual Buildable* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};


#endif   //TEXTILEMILL_H
