#ifndef MARINE_H
#define MARINE_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Marine : public Unit, public Shippable
{
    public:
    Marine();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class MarineFactory : public BuildableFactory
{
    public:
    MarineFactory();
    Marine* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // MARINE_H
