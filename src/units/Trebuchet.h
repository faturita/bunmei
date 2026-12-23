#ifndef TREBUCHET_H
#define TREBUCHET_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Trebuchet : public Unit, public Shippable
{
    public:
    Trebuchet();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class TrebuchetFactory : public BuildableFactory
{
    public:
    TrebuchetFactory();
    Trebuchet* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // TREBUCHET_H
