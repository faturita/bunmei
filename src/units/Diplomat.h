#ifndef DIPLOMAT_H
#define DIPLOMAT_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Diplomat : public Unit, public Shippable
{
    public:
    Diplomat();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class DiplomatFactory : public BuildableFactory
{
    public:
    DiplomatFactory();
    Diplomat* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // DIPLOMAT_H
