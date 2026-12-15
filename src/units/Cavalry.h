#ifndef CAVALRY_H
#define CAVALRY_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Cavalry : public Unit, public Shippable
{
    public:
    Cavalry();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class CavalryFactory : public BuildableFactory
{
    public:
    CavalryFactory();
    Cavalry* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // CAVALRY_H