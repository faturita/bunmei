#ifndef IMPI_H
#define IMPI_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Impi : public Unit, public Shippable
{
    public:
    Impi();
    int getSubType();

    int getId() override;
    const char* getName() override;
};

class ImpiFactory : public BuildableFactory
{
    public:
    ImpiFactory();
    Impi* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // IMPI_H