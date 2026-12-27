#ifndef MACEMAN_H
#define MACEMAN_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Maceman : public Unit, public Shippable
{
    public:
    Maceman();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class MacemanFactory : public BuildableFactory
{
    public:
    MacemanFactory();
    Maceman* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // MACEMAN_H