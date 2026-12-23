#ifndef REDCOAT_H
#define REDCOAT_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Redcoat : public Unit, public Shippable
{
    public:
    Redcoat();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class RedcoatFactory : public BuildableFactory
{
    public:
    RedcoatFactory();
    Redcoat* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // REDCOAT_H
