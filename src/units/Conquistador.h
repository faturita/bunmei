#ifndef CONQUISTADOR_H
#define CONQUISTADOR_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Conquistador : public Unit, public Shippable
{
    public:
    Conquistador();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class ConquistadorFactory : public BuildableFactory
{
    public:
    ConquistadorFactory();
    Conquistador* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // CONQUISTADOR_H