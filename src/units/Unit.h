#ifndef UNIT_H
#define UNIT_H

#include <iostream>
#include <set>
#include <string.h>
#include <unordered_map>
#include <vector>
#include "../buildable.h"
#include "../coordinate.h"

enum MOVEMENT_TYPE
{
    LANDTYPE,
    OCEANTYPE,
    AIRTYPE
};


enum UNIT_SUBTYPE
{
    UNIT_ARCHER = 0,
    UNIT_WARRIOR = 1,
    UNIT_SPEARMAN = 2,
    UNIT_SWORDMAN = 3,
    UNIT_AXEMAN = 4,
    UNIT_HORSEMAN = 5,
    UNIT_HORSEARCHER = 6,
    UNIT_SETTLER = 7,
    UNIT_WORKER = 8,
    UNIT_TRIREME = 9,
    UNIT_GALLEY = 10,
    UNIT_CHARIOT = 11,
    UNIT_SCOUT = 12,
    UNIT_WARELEPHANT = 13,
    UNIT_PRETORIAN = 14,
    UNIT_SPY = 15,
    UNIT_WAGON = 16,
    UNIT_GALLEON = 17,
    UNIT_CAVALRY = 18,
    UNIT_PHALANX = 19,
    UNIT_HOPLITA = 20,
    UNIT_CATAPULT = 21,
    UNIT_TREBUCHET = 22,
    UNIT_MUSKETMAN = 23,
    UNIT_REDCOAT = 24,
    UNIT_GRANADIER = 25,
    UNIT_CANNON = 26,
    UNIT_DIPLOMAT = 27,
    UNIT_TROOPSHIP = 28,
    UNIT_RIFLEMAN = 29,
    UNIT_MARINE = 30,
    UNIT_ROCKETLAUNCHER = 31,
    UNIT_MISSILE = 32,
    UNIT_NUCLEAR = 33,
    UNIT_DRONE = 34,
    UNIT_FIGHTER = 35,
    UNIT_BOMBER = 36,
    UNIT_MACEMAN = 37,
    UNIT_CONQUISTADOR = 38,
    UNIT_IMPI = 39
};

// What the perks add, as a share of the unit's own attack/defense (SPEC.md city perks). They add up.
#define VETERAN_BONUS       1.0f
#define VETERAN_RIDER_BONUS 0.5f

// The units that ride: the Stable's VETERAN_RIDER makes them attack better. Add new riders here.
const std::set<int> RIDERS = { UNIT_HORSEMAN, UNIT_HORSEARCHER, UNIT_CAVALRY };

class Unit : public Buildable
{
    protected:
        int moves;
        int size;           // Unit nominal headcount. Legion 6k, Marine 10k, Workers 200k.
        int hc;             // Variable Headcount, number of individuals in the unit. Always hc <= size.

        int visionRange;

        bool autoMode = false;

        float e[5] = {1.0,1.0,1.0,1.0,1.0};    // @FIXME: Currently not used.
        float aw = 1.0;
        float dw = 1.0;
        float utw = 1.0;

        // Perks of the city that built it, applied by getAttack()/getDefense(). Saved with the unit.
        bool bVeteran = false;
        bool bVeteranRider = false;

        int oldlatitude;
        int oldlongitude;

        float completion=1;

        char assetname[256];

        bool fortified = false;
        bool sentried = false;

        bool bRoading = false;
        bool bMining = false;
        bool bIrrigating = false;
        bool bRailroading = false;
        bool bQuarrying = false;
        bool bCamping = false;
        bool bDerricking = false;
        bool bPlanting = false;
        bool bCleaning = false;

        int reqEffort;

        bool markedForDeletion = false;

        bool bDestroy = false;
        bool goBack = false;

        // A move onto a tile that costs more than the available movement is left pending:
        // the unit stays, availablemoves goes negative (movement debt) and the move completes
        // at the turn refresh (endOfYear) when availablemoves recovers to >= 0.
        bool haspendingmove = false;
        coordinate pendingmove = coordinate(0,0);

    public:
    Unit();

    coordinate target = coordinate(0,0);
    std::vector<coordinate> path;   // Steps left to the target, the next one at the back (processGoTo()).
    int longitude; // from the prime meridian, east is positive, west is negative.  The prime meridian can be moved.
    int latitude; // from the equator, north is positive, south is negative.
    int id;
    int faction;
    float availablemoves;       // Can go NEGATIVE: movement debt for expensive tiles.
    char name[256];

    int getUnitMoves();
    int getVisionRange();
    const char* getAssetName();
    // Overlay asset paths for the unit's current status (fortified/sentried/roading/...),
    // in the same order Unit::draw() paints them on the map.  Single source of truth so
    // any other view (e.g. the city screen's stationed-units box) shows the exact same
    // overlays without duplicating the fortified/sentried/isWorking flag checks; add new
    // statuses here and everywhere that calls this picks them up automatically.
    std::vector<const char*> getOverlayAssets();

    // @NOTE: bunmei's Unit::draw() both painted the unit (GLUT) and advanced its animation.
    //   The engine has no graphics here, so the painting moved to maprenderer.cpp:drawUnits(),
    //   which reads these getters, and the state part is animate(), called once per draw as before.
    void animate();
    float getDrawLatitude();    // Position between the old and the new tile, as completion grows.
    float getDrawLongitude();
    float getCompletion();
    bool isDestroying();        // The combat (explosion) frames are painted over the unit.
    bool virtual canBuildCity();
    int virtual cost(int r_id);
    BuildableType getType();
    int virtual getSubType();
    MOVEMENT_TYPE virtual getMovementType();

    void goTo(int lat, int lon);
    void resetGoTo();
    bool isAuto();
    bool arrived();

    void setPendingMove(coordinate c);
    bool hasPendingMove();
    coordinate getPendingMove();
    void clearPendingMove();

    void virtual update(int newlat, int newlon);

    coordinate getCoordinate();

    float getAttack();
    float getDefense();
    void veteran();             // VETERAN_CODE (Barracks): attack and defense +VETERAN_BONUS
    bool isVeteran();
    void veteranRider();        // VETERAN_RIDER (Stable): attack +VETERAN_RIDER_BONUS
    bool isVeteranRider();

    bool movementCompleted();

    void fortify();
    bool isFortified();
    void packUp();

    void sentry();
    bool isSentry();
    void wakeUp();

    void roading(int effort=1);
    bool isRoading();
    void mining(int effort=1);
    bool isMining();
    void irrigating(int effort=1);
    bool isIrrigating();
    void railroading(int effort=1);
    bool isRailroading();
    void quarrying(int effort=1);
    bool isQuarrying();
    void camping(int effort=1);
    bool isCamping();
    void derricking(int effort=1);
    bool isDerricking();
    void planting(int effort=1);
    bool isPlanting();
    void cleaning(int effort=1);
    bool isCleaning();
    bool isWorking();
    void completed();
    void work();
    bool workCompleted();

    bool isMarkedForDeletion();
    bool isDying();
    void markForDeletion();
    void destroy();
    void goBackOnCompletion();
    virtual int getConsumptionRate(int r_id);

    int getId();
    const char* getName();

    int getSize();
    int getHeadCount();

};

#endif