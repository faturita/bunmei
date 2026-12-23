#include "../Faction.h"
#include "../codes.h"
#include "RocketLauncher.h"

extern Factions factions;

RocketLauncher::RocketLauncher()
{
    strcpy(name,"Rocket Launcher");
    strcpy(assetname,"assets/assets/units/rocketlauncher.png");
    moves = 2;
    aw = 12;
    dw = 5;
}

int RocketLauncher::getSubType()
{
    return UNIT_ROCKETLAUNCHER;
}

int RocketLauncher::getId()
{
    return id;
}

const char* RocketLauncher::getName()
{
    return name;
}


RocketLauncher* RocketLauncherFactory::create()
{
    return new RocketLauncher();
}

RocketLauncherFactory::RocketLauncherFactory()
{
    id = BUILDABLE_ROCKETLAUNCHER;
    strncpy(this->name,"Rocket Launcher",256);
    addDependencyCode(TECH_ELECTRONICS);
    addRequiredAmount(SHIELDS, 300);
    addRequiredAmount(aluminium, 50);
    addRequiredAmount(oil, 50);
}

// Rocket Launcher requires 300 shields + 50 aluminium + 50 oil.
std::vector<int> RocketLauncherFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(aluminium);
    requiredResources.push_back(oil);
    return requiredResources;
}

std::vector<Resource*> RocketLauncherFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[aluminium] && availableResources[aluminium]->amount >= getRequiredAmount(aluminium) &&
        availableResources[oil] && availableResources[oil]->amount >= getRequiredAmount(oil))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{aluminium, getRequiredAmount(aluminium)});
        fulfilledResources.push_back(new Resource{oil, getRequiredAmount(oil)});
    }
    return fulfilledResources;
}
