#include "../Faction.h"
#include "../codes.h"
#include "Troopship.h"

extern Factions factions;

Troopship::Troopship()
{
    strcpy(name,"Troopship");
    strcpy(assetname,"assets/assets/units/troopship.png");
    moves = 5;
    aw = 3;
    dw = 6;
}


MOVEMENT_TYPE Troopship::getMovementType()
{
    return OCEANTYPE;
}

bool Troopship::board(Shippable* passenger)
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

Shippable* Troopship::unboard()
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

int Troopship::manifest()
{
    return passengers.size();
}

int Troopship::capacity()
{
    return cargo;
}

Shippable* Troopship::findCargo(int id)
{
    for (Shippable* passenger : passengers)
        if (passenger->getId() == id)
            return passenger;
    return nullptr;
}

std::vector<Shippable*> Troopship::getCargo()
{
    return passengers;
}

Unit* Troopship::unboardUnit()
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

bool Troopship::removeCargo(int id)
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

void Troopship::update(int newlat, int newlon)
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

Troopship* TroopshipFactory::create()
{
    return new Troopship();
}

int Troopship::getSubType()
{
    return UNIT_TROOPSHIP;
}

TroopshipFactory::TroopshipFactory()
{
    id = BUILDABLE_TROOPSHIP;
    strncpy(this->name,"Troopship",256);
    addDependencyCode(TECH_COMBUSTION);
    addRequiredAmount(SHIELDS, 100);
    addRequiredAmount(oil, 20);
}

std::vector<int> TroopshipFactory::getRequiredResources()
{
    std::vector<int> requiredResources;
    requiredResources.push_back(SHIELDS);
    requiredResources.push_back(oil);
    return requiredResources;
}

std::vector<Resource*> TroopshipFactory::fullfillment(std::unordered_map<int, Resource*> availableResources)
{
    std::vector<Resource*> consumedResources;
    if (availableResources[SHIELDS] && availableResources[SHIELDS]->amount >= getRequiredAmount(SHIELDS) &&
        availableResources[oil] && availableResources[oil]->amount >= getRequiredAmount(oil))
    {
        consumedResources.push_back(new Resource{SHIELDS, getRequiredAmount(SHIELDS)});
        consumedResources.push_back(new Resource{oil, getRequiredAmount(oil)});
    }
    return consumedResources;
}



