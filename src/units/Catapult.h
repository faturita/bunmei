#ifndef CATAPULT_H
#define CATAPULT_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Catapult : public Unit, public Shippable
{
    public:
    Catapult();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class CatapultFactory : public BuildableFactory
{
    public:
    CatapultFactory();
    Catapult* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // CATAPULT_H
