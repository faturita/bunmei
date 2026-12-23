#ifndef HOPLITA_H
#define HOPLITA_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Hoplita : public Unit, public Shippable
{
    public:
    Hoplita();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class HoplitaFactory : public BuildableFactory
{
    public:
    HoplitaFactory();
    Hoplita* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // HOPLITA_H
