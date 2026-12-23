#ifndef BOMBER_H
#define BOMBER_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Bomber : public Unit, public Shippable
{
    public:
    Bomber();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class BomberFactory : public BuildableFactory
{
    public:
    BomberFactory();
    Bomber* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // BOMBER_H
