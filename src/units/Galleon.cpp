#include "../Faction.h"
#include "../codes.h"
#include "Galleon.h"

extern Factions factions;

Galleon::Galleon()
{
    strcpy(name,"Galleon");
    strcpy(assetname,"assets/assets/units/galleon.png");
    moves = 4;
    aw = 4;
}


MOVEMENT_TYPE Galleon::getMovementType()
{
    return OCEANTYPE;
}

bool Galleon::board(Shippable* passenger)
{
    if ((int)passengers.size() < cargo)
    {
        passengers.push_back(passenger);
        return true;
    }
    else
    {
        return false;
    }
}

Shippable* Galleon::unboard()
{
    if (passengers.size()>0)
    {
        Shippable* passenger = passengers.front();
        passengers.erase(passengers.begin());
        return passenger;
    }
    else
    {
        return nullptr;
    }
}

int Galleon::manifest()
{
    return passengers.size();
}

int Galleon::capacity()
{
    return cargo;
}

Shippable* Galleon::findCargo(int id)
{
    for (Shippable* passenger : passengers)
        if (passenger->getId() == id)
            return passenger;
    return nullptr;
}

std::vector<Shippable*> Galleon::getCargo()
{
    return passengers;
}

Unit* Galleon::unboardUnit()
{
    for (auto it = passengers.begin(); it != passengers.end(); it++)
    {
        if (Unit* u = dynamic_cast<Unit*>(*it))
        {
            passengers.erase(it);
            return u;
        }
    }
    return nullptr;
}

bool Galleon::removeCargo(int id)
{
    for (auto it = passengers.begin(); it != passengers.end(); it++)
    {
        if ((*it)->getId() == id)
        {
            passengers.erase(it);
            return true;
        }
    }
    return false;
}

void Galleon::update(int newlat, int newlon)
{
    oldlatitude = latitude;
    oldlongitude = longitude;

    latitude = newlat;
    longitude = newlon;

    completion = 0;
    fortified = false;

    for (Shippable* passenger : passengers)
    {
        printf("Moving what I am transporting %s\n",passenger->getName());

        if (Unit* u = dynamic_cast<Unit*>(passenger))
        {
            u->update(newlat,newlon);
        }

    }

}

// ----------------------------

Galleon* GalleonFactory::create()
{
    return new Galleon();
}

int Galleon::getSubType()
{
    return UNIT_GALLEON;
}

GalleonFactory::GalleonFactory()
{
    id = BUILDABLE_GALLEON;
    strncpy(this->name,"Galleon",256);
    addDependencyCode(TECH_SHIP_BUILDING);
    addRequiredAmount(SHIELDS, 200);
    addRequiredAmount(iron, 100);
}

std::vector<int> GalleonFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(iron);
    return requiredResources;
}

std::vector<Resource*> GalleonFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[iron] && availableResources[iron]->amount >= getRequiredAmount(iron))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{iron, getRequiredAmount(iron)});
    }
    return consumedResources;
}



