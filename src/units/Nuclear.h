#ifndef NUCLEAR_H
#define NUCLEAR_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Nuclear : public Unit, public Shippable
{
    public:
    Nuclear();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class NuclearFactory : public BuildableFactory
{
    public:
    NuclearFactory();
    Nuclear* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // NUCLEAR_H
