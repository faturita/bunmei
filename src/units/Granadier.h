#ifndef GRANADIER_H
#define GRANADIER_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Granadier : public Unit, public Shippable
{
    public:
    Granadier();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class GranadierFactory : public BuildableFactory
{
    public:
    GranadierFactory();
    Granadier* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // GRANADIER_H
