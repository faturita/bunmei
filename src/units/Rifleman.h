#ifndef RIFLEMAN_H
#define RIFLEMAN_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Rifleman : public Unit, public Shippable
{
    public:
    Rifleman();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class RiflemanFactory : public BuildableFactory
{
    public:
    RiflemanFactory();
    Rifleman* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // RIFLEMAN_H
