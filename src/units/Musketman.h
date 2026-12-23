#ifndef MUSKETMAN_H
#define MUSKETMAN_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Musketman : public Unit, public Shippable
{
    public:
    Musketman();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class MusketmanFactory : public BuildableFactory
{
    public:
    MusketmanFactory();
    Musketman* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // MUSKETMAN_H
