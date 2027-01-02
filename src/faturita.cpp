#include <iostream>

#include "mapmodel.h"
#include "units/Unit.h"
#include "City.h"
#include "Faction.h"
#include "resources.h"
#include "mapmodel.h"
#include "units/Settler.h"
#include "engine.h"
#include "tiles.h"
#include "diplomacy.h"
#include "dee.h"
#include "buildable.h"
#include "coordinator.h"
#include "technologies.h"


#include "Faction.h"
#include "usercontrols.h"
#include "coordinator.h"
#include "units/Warrior.h"
#include "units/Settler.h"
#include "units/Horseman.h"
#include "units/Archer.h"
#include "units/Swordman.h"
#include "units/Transport.h"

#include "automation.h"


extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern Coordinator coordinator;
extern TechTree techtree;

extern Map map;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Factions factions;

void faturitaPlayerCities()
{
    // Control city production.
    for(auto& [k,c]:cities)
    {
        if (c->faction == coordinator.a_f_id)
        {
            if (c->productionQueue.size()==0)
            {
                if (c->getCityPop()>1)
                {
                    // Populate the world first: as long as there is room for a new city
                    // on this city's landmass, keep building settlers.
                    // Only what this faction can build: the same DEE rule populateCityBuildables()
                    // applies, which is what ChangeProductionOrder checks against.
                    auto canBuild = [&](int id)
                    {
                        BuildableFactory* bf = buildableFactoryById(id);
                        return bf != nullptr && dee.verifyDepAll(factionContext(c->faction), bf->getDependencyCodes());
                    };

                    bool found = false;
                    findCitySpot(c->getCoordinate(), c->faction, found);

                    int choice = BUILDABLE_NONE;
                    if (found && getNumberOfCities(c->faction)<50 && canBuild(BUILDABLE_SETTLER))
                    {
                        choice = BUILDABLE_SETTLER;
                    }
                    else
                    {
                        std::vector<int> military;
                        for (int id : { BUILDABLE_WARRIOR, BUILDABLE_HORSEMAN, BUILDABLE_SWORDMAN, BUILDABLE_ARCHER })
                            if (canBuild(id))
                                military.push_back(id);
                        if (!military.empty())
                            choice = military[getRandomInteger(0, (int)military.size() - 1)];
                    }

                    if (choice != BUILDABLE_NONE)
                    {
                        // Through the command queue: the city's buildable list is filled first,
                        // then the choice is checked against it (both handled in order, later
                        // this frame).
                        CommandOrder populate;
                        populate.command = Command::PopulateBuildableOrder;
                        populate.parameters.cityid = c->id;
                        coordinator.push(populate);

                        CommandOrder change;
                        change.command = Command::ChangeProductionOrder;
                        change.parameters.cityid = c->id;
                        change.parameters.selectedbuildableid = choice;
                        coordinator.push(change);
                    }
                }
            }
        }
    }    
}

// Answers the offers of the other factions: any agreement up to peace, never less than what
// they already have.
// @TODO: Decide according to the general plan, and make offers.
void faturitaPlayerDiplomacy()
{
    int me = coordinator.a_f_id;
    for (auto& f : factions)
    {
        if (f->id == me || !diplomacy[me][f->id].hasOfferFrom(f->id, year))
            continue;

        CommandOrder co;
        co.command = Command::OfferTreatyOrder;
        co.parameters.factionid       = me;
        co.parameters.targetfactionid = f->id;
        co.parameters.status          = std::max((int)PEACE, diplomacy[me][f->id].status);
        coordinator.push(co);
    }
}

// Any of the technologies it can research, when the one it had leads nowhere new.
void faturitaPlayerResearch()
{
    int me = coordinator.a_f_id;
    if (!techtree.needsResearchTarget(me))
        return;

    std::vector<int> choices = techtree.graph(me).getFrontierOrdered();

    CommandOrder co;
    co.command = Command::SetResearchTargetOrder;
    co.parameters.factionid = me;
    co.parameters.techid    = choices[getRandomInteger(0, (int)choices.size() - 1)];
    coordinator.push(co);
}

void faturitaPlayerTurn()
{
    faturitaPlayerDiplomacy();

    faturitaPlayerResearch();

    faturitaPlayerCities();
}

void faturitaPlayerMoveUnits()
{
    if (units.find(coordinator.a_u_id)!=units.end())
    {
        Unit *unit = units[coordinator.a_u_id];

        // Active again with nothing changed since its last order: it was refused, so it rests until
        // next turn instead of trying the same on every tick.
        struct LastOrder { int year, lat, lon; float moves; };
        static std::unordered_map<int, LastOrder> last;
        if (!unit->isAuto())
        {
            LastOrder now = { year, unit->latitude, unit->longitude, (float)unit->availablemoves };
            auto it = last.find(unit->id);
            bool refused = it != last.end() && it->second.year == now.year && it->second.lat == now.lat &&
                           it->second.lon == now.lon && it->second.moves == now.moves;
            last[unit->id] = now;
            if (refused)
            {
                CommandOrder co;
                co.command = Command::SkipUnitOrder;
                co.parameters.spawnid = unit->id;
                co.parameters.factionid = unit->faction;
                coordinator.push(co);
                return;
            }
        }

        if(Settler* s = dynamic_cast<Settler*>(units[coordinator.a_u_id]))
        {
            if (!s->isAuto())
            {
                // If the settler is standing on a good spot, build the city here.
                // Otherwise walk to the closest good spot on this landmass.
                if (isGoodCitySpot(s->latitude, s->longitude) && s->canBuildCity())
                {
                    CommandOrder co;
                    co.command = Command::BuildCityOrder;
                    co.parameters.spawnid = s->id;
                    co.parameters.factionid = s->faction;
                    coordinator.push(co);
                }
                else
                {
                    bool found = false;
                    coordinate spot = findCitySpot(s->getCoordinate(), s->faction, found);

                    if (found)
                    {
                        CommandOrder co;
                        co.command = Command::SetUnitDestinationOrder;
                        co.parameters.spawnid = s->id;
                        co.parameters.factionid = s->faction;
                        co.parameters.latitude = spot.lat;
                        co.parameters.longitude = spot.lon;
                        coordinator.push(co);
                    }
                    else
                    {
                        // No place left to settle on this landmass: disband the settler.
                        // The DisbandUnitOrder handler also advances coordinator.a_u_id to the
                        // next movable unit; without it the AI kept re-processing this settler
                        // every tick (blinking) until the user pressed a movement key.
                        s->availablemoves = 0;
                        printf("Settler %d (faction %d) disbanded: no good city spot left on this landmass.\n", s->id, s->faction);

                        CommandOrder co;
                        co.command = Command::DisbandUnitOrder;
                        co.parameters.spawnid = s->id;
                        co.parameters.factionid = s->faction;
                        coordinator.push(co);
                    }
                }
            }

        }
        else
        {
            // If the unit is already in a city, fortify it.
            City* nc = nullptr;
            if (Warrior* w = dynamic_cast<Warrior*>(units[coordinator.a_u_id]))
            for(auto& [cid,c]:cities)
            {
                if (c->faction == unit->faction && c->getCoordinate()==unit->getCoordinate())
                {
                    nc = c;
                    CommandOrder co;
                    co.command = Command::FortifyUnitOrder;
                    co.parameters.spawnid = unit->id;
                    co.parameters.factionid = unit->faction;
                    coordinator.push(co);
                }
            }

            if (Archer* w = dynamic_cast<Archer*>(units[coordinator.a_u_id]))
            for(auto& [cid,c]:cities)
            {
                if (c->faction == unit->faction && c->getCoordinate()==unit->getCoordinate())
                {
                    nc = c;
                    CommandOrder co;
                    co.command = Command::FortifyUnitOrder;
                    co.parameters.spawnid = unit->id;
                    co.parameters.factionid = unit->faction;
                    coordinator.push(co);
                }
            }

            // Pick a target only when the unit does not have one already (isAuto),
            // and pick the CLOSEST reachable enemy with a single search:
            // one search per enemy unit on every tick froze the game (sub-1 FPS) as
            // soon as a military unit was active with many units alive.
            // goToNearest() only QUEUES the destination (isAuto() stays false until the queue
            // is processed), so this remembers that one was already given this call.
            bool targeted = false;

            if (Swordman* w = dynamic_cast<Swordman*>(units[coordinator.a_u_id]))
            if (!unit->isAuto())
            {
                // Attack the closest enemy unit (not the dying ones: corpses stay
                // in the units map until their death animation completes).
                std::vector<coordinate> enemies;
                for(auto& [uid,u]:units)
                    if (u->faction != unit->faction && !u->isDying())
                        enemies.push_back(u->getCoordinate());

                targeted = goToNearest(unit, enemies);
            }

            if (Horseman* w = dynamic_cast<Horseman*>(units[coordinator.a_u_id]))
            if (!unit->isAuto())
            {
                // Attack the closest enemy unit (not the dying ones: corpses stay
                // in the units map until their death animation completes).
                std::vector<coordinate> enemies;
                for(auto& [uid,u]:units)
                    if (u->faction != unit->faction && !u->isDying())
                        enemies.push_back(u->getCoordinate());

                targeted = goToNearest(unit, enemies);
            }

            if (nc == nullptr && !unit->isAuto() && !targeted)
            {
                // If there is a defenseless enemy city, capture the closest one (single Dijkstra).
                std::vector<coordinate> opencities;
                for(auto& [cid,c]:cities)
                {
                    if (c->faction != unit->faction && !c->isDefendedCity() && diplomacy[unit->faction][c->faction].landSeizure)
                        opencities.push_back(c->getCoordinate());
                }

                if (!goToNearest(unit, opencities))
                {
                    int direction = getRandomInteger(0,8);

                    int dlat = 0;
                    int dlon = 0;

                    switch(direction)
                    {
                        case 0: dlat = -1; dlon = -1; break;
                        case 1: dlat = -1; dlon =  0; break;
                        case 2: dlat = -1; dlon =  1; break;
                        case 3: dlat =  0; dlon = -1; break;
                        case 4: dlat =  0; dlon =  0; break; // no move
                        case 5: dlat =  0; dlon =  1; break;
                        case 6: dlat =  1; dlon = -1; break;
                        case 7: dlat =  1; dlon =  0; break;
                        case 8: dlat =  1; dlon =  1; break;
                    }

                    if (dlat == 0 && dlon == 0)
                    {
                        unit->availablemoves = 0;
                    }
                    else
                    {
                        coordinate c = map.worldStep(unit->latitude, unit->longitude, dlat, dlon);

                        CommandOrder co;
                        co.command = Command::MoveUnitTo;
                        co.parameters.spawnid = unit->id;
                        co.parameters.factionid = unit->faction;
                        co.parameters.latitude = c.lat;
                        co.parameters.longitude = c.lon;
                        coordinator.push(co);
                    }
                }
            }
        }

    }    
}