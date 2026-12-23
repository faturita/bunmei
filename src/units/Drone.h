#ifndef DRONE_H
#define DRONE_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class Drone : public Unit, public Shippable
{
    public:
    Drone();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class DroneFactory : public BuildableFactory
{
    public:
    DroneFactory();
    Drone* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // DRONE_H
