#ifndef MISSILE_H
#define MISSILE_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Missile : public Unit, public Shippable
{
    public:
    Missile();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class MissileFactory : public BuildableFactory
{
    public:
    MissileFactory();
    Missile* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // MISSILE_H
