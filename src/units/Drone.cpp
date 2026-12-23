#include "../Faction.h"
#include "../codes.h"
#include "Drone.h"

extern Factions factions;

Drone::Drone()
{
    // @TODO: Air unit (AIRTYPE) not implemented: it moves as a land unit for now.
    strcpy(name,"Drone");
    strcpy(assetname,"assets/assets/units/drone.png");
    moves = 10;
    aw = 10;
    dw = 2;
}

int Drone::getSubType()
{
    return UNIT_DRONE;
}

int Drone::getId()
{
    return id;
}

const char* Drone::getName()
{
    return name;
}


Drone* DroneFactory::create()
{
    return new Drone();
}

DroneFactory::DroneFactory()
{
    id = BUILDABLE_DRONE;
    strncpy(this->name,"Drone",256);
    addDependencyCode(TECH_ARTIFICIAL_INTELLIGENCE);
    addRequiredAmount(SHIELDS, 40);
    addRequiredAmount(robotics, 20);
}

// Drone requires 40 shields + 20 robotics.
std::vector<int> DroneFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(robotics);
    return requiredResources;
}

std::vector<Resource*> DroneFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> fulfilledResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[robotics] && availableResources[robotics]->amount >= getRequiredAmount(robotics))
    {
        fulfilledResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        fulfilledResources.push_back(new Resource{robotics, getRequiredAmount(robotics)});
    }
    return fulfilledResources;
}
