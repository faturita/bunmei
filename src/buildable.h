#ifndef BUILDABLE_H
#define BUILDABLE_H

#include <vector>
#include <unordered_map>

#include "resources.h"

enum BuildableType {
    UNIT = 0,
    BUILDING = 1
};

class Buildable {
    public:
    virtual BuildableType getType() = 0;
};

// Every buildable thing in the game, with a STABLE number. These cross boundaries -- a
// CommandOrder names what to build by id, and an id is what a savegame or a remote client
// would carry -- so the values are written out explicitly and must never be reused or
// renumbered. Add new ones at the end.
//
// The name is not an identity: it is display text that can change for presentation reasons
// (and two factories could reasonably share one). The id is the identity.
enum BuildableId {
    BUILDABLE_NONE         = 0,

    // Units
    BUILDABLE_SETTLER      = 1,
    BUILDABLE_WORKER       = 2,
    BUILDABLE_WARRIOR      = 3,
    BUILDABLE_SCOUT        = 4,
    BUILDABLE_ARCHER       = 5,
    BUILDABLE_SPEARMAN     = 6,
    BUILDABLE_SWORDMAN     = 7,
    BUILDABLE_AXEMAN       = 8,
    BUILDABLE_PRETORIAN    = 9,
    BUILDABLE_HORSEMAN     = 10,
    BUILDABLE_HORSEARCHER  = 11,
    BUILDABLE_CHARIOT      = 12,
    BUILDABLE_WARELEPHANT  = 13,
    BUILDABLE_WAGON        = 14,
    BUILDABLE_TRIREME      = 15,
    BUILDABLE_GALLEY       = 16,
    BUILDABLE_GALLEON      = 17,
    BUILDABLE_SPY          = 18,
    BUILDABLE_SLAKE        = 19,
    BUILDABLE_CAVALRY      = 20,
    BUILDABLE_PHALANX        = 21,
    BUILDABLE_HOPLITA        = 22,
    BUILDABLE_CATAPULT       = 23,
    BUILDABLE_TREBUCHET      = 24,
    BUILDABLE_MUSKETMAN      = 25,
    BUILDABLE_REDCOAT        = 26,
    BUILDABLE_GRANADIER      = 27,
    BUILDABLE_CANNON         = 28,
    BUILDABLE_DIPLOMAT       = 29,
    BUILDABLE_TROOPSHIP      = 30,
    BUILDABLE_RIFLEMAN       = 31,
    BUILDABLE_MARINE         = 32,
    BUILDABLE_ROCKETLAUNCHER = 33,
    BUILDABLE_MISSILE        = 34,
    BUILDABLE_NUCLEAR        = 35,
    BUILDABLE_DRONE          = 36,
    BUILDABLE_FIGHTER        = 37,
    BUILDABLE_BOMBER         = 38,

    // Buildings
    BUILDABLE_PALACE       = 40,
    BUILDABLE_BARRACKS     = 41,
    BUILDABLE_GRANARY      = 42,
    BUILDABLE_MARKET       = 43,
    BUILDABLE_COLLOSSEUM   = 44,
    BUILDABLE_WAREHOUSE    = 45,
    BUILDABLE_DEPOT        = 46,
    BUILDABLE_FACTORY      = 47,
    BUILDABLE_OBSERVATORY  = 48,
    BUILDABLE_ARMORY       = 49,
    BUILDABLE_FORGE        = 50,
    BUILDABLE_ROLLINGHOUSE     = 51,
    BUILDABLE_PROCESSINGPLANT  = 52,
    BUILDABLE_TEXTILEMILL      = 53,
    BUILDABLE_STEELWORKS       = 54,
    BUILDABLE_ASSEMBLYPLANT    = 55,
    BUILDABLE_OILREFINERY      = 56,
    BUILDABLE_PHARMA           = 57,
    BUILDABLE_SEMICONDUCTORFAB = 58,
    BUILDABLE_GIGAFACTORY      = 59,
    BUILDABLE_SUPERMARKET      = 60,
    BUILDABLE_HOSPITAL         = 61,

    // Units added after the buildings (ids are never renumbered)
    BUILDABLE_MACEMAN          = 62,
    BUILDABLE_CONQUISTADOR     = 63,
    BUILDABLE_IMPI             = 64,

    // Buildings added after the units above
    BUILDABLE_AQUEDUCT         = 65,
    BUILDABLE_STABLE           = 66
};

class BuildableFactory {
public:
    char name[256];
    // The BuildableId this factory produces. Set by each factory's own constructor -- a
    // factory knows what it is, rather than being told by whatever list created it, so one
    // constructed anywhere (engine.cpp's registry, savegame.cpp, a test) is still identifiable.
    virtual int getId() {
        return id;
    }
    virtual std::vector<int> getRequiredResources() = 0;
    virtual std::vector<Resource*> fullfillment(std::unordered_map<int, Resource*> availableResources) = 0;
    virtual Buildable* create() = 0;
    virtual std::vector<int> getDependencyCodes() {
        return dependencyCodes;
    }
    // City perks (codes.h, City Level) the city itself must hold, e.g. a Factory needs the
    // Forge's SHIELD_SURPLUS_CODE. Checked against cityContext(), not the faction.
    std::vector<int> getCityDependencyCodes() {
        return cityDependencyCodes;
    }
    // How much of a resource this buildable needs, 0 if none.  Every resource of an OR
    // recipe (iron OR copper) carries its own amount; fullfillment() picks among them.
    int getRequiredAmount(int resourceId) {
        auto it = requiredAmounts.find(resourceId);
        return (it == requiredAmounts.end()) ? 0 : it->second;
    }
protected:
    int id = BUILDABLE_NONE;
    std::vector<int> dependencyCodes;
    std::vector<int> cityDependencyCodes;
    std::unordered_map<int, int> requiredAmounts;
    void addDependencyCode(int codeId) {
        dependencyCodes.push_back(codeId);
    }
    void addCityDependencyCode(int codeId) {
        cityDependencyCodes.push_back(codeId);
    }
    void addRequiredAmount(int resourceId, int amount) {
        requiredAmounts[resourceId] = amount;
    }
};





#endif // BUILDABLE_H