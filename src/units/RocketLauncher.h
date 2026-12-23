#ifndef ROCKETLAUNCHER_H
#define ROCKETLAUNCHER_H

#include <iostream>
#include "../shippable.h"
#include "Unit.h"


class RocketLauncher : public Unit, public Shippable
{
    public:
    RocketLauncher();
    int getSubType();
    int getId() override;
    const char* getName() override;
};

class RocketLauncherFactory : public BuildableFactory
{
    public:
    RocketLauncherFactory();
    RocketLauncher* create();
    virtual std::vector<int> getRequiredResources();
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources);
};

#endif   // ROCKETLAUNCHER_H
