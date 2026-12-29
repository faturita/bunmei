#include <algorithm>
#include "../mapmodel.h"
#include "../Faction.h"
#include "Unit.h"

extern Map map;
extern Factions factions;

Unit::Unit()
{
    strcpy(name,"Unit");
    moves = 1;
    visionRange = 1;      // one tile around itself, which is what every unit saw before
    target = coordinate(0,0);
    size = 100;   // Basic size of a Warrior unit.
    hc = size;
}

// The painting half of bunmei's Unit::draw() is maprenderer.cpp:drawUnits(); it paints at
// these coordinates: the unit asset, combat_<completion*10>.png while destroying, then the overlays.
float Unit::getDrawLatitude()
{
    return oldlatitude*(1-completion)+latitude*(completion);
}

float Unit::getDrawLongitude()
{
    return oldlongitude*(1-completion) + longitude*(completion);
}

float Unit::getCompletion()
{
    return completion;
}

bool Unit::isDestroying()
{
    return bDestroy;
}

// The state half of bunmei's Unit::draw(), unchanged: one animation step per drawn frame.
void Unit::animate()
{
    // @NOTE: Capped at 1: ten float steps of 0.1 add to just under 1, so bunmei ends at ~1.1 and
    //   the sprite rests 0.1 tile past its tile.  The (0.9,1) window below is still crossed.
    if (completion < 1)
        completion = std::min(1.0, completion + 0.1);

    if (movementCompleted() && goBack)
    {
        latitude = oldlatitude;
        longitude = oldlongitude;
        goBack = false;
    }

    if (markedForDeletion && !goBack && completion <1 && completion >0.9)
    {
        completion = 0;
        latitude = oldlatitude;
        longitude = oldlongitude;
        goBack = true;
        bDestroy = true;
    }



}

int Unit::getUnitMoves()
{
    return moves;
}

int Unit::getVisionRange()
{
    return visionRange;
}

const char* Unit::getAssetName()
{
    return assetname;
}

std::vector<const char*> Unit::getOverlayAssets()
{
    std::vector<const char*> overlays;

    if (fortified)    overlays.push_back("assets/assets/map/fortify.png");
    if (sentried)     overlays.push_back("assets/assets/map/sentry.png");
    if (bRoading)     overlays.push_back("assets/assets/map/roading.png");
    if (bRailroading) overlays.push_back("assets/assets/map/railroading.png");
    if (bMining)      overlays.push_back("assets/assets/map/mining.png");
    if (bIrrigating)  overlays.push_back("assets/assets/map/irrigating.png");
    if (bQuarrying)   overlays.push_back("assets/assets/map/quarrying.png");
    if (bCamping)     overlays.push_back("assets/assets/map/camping.png");
    if (bDerricking)  overlays.push_back("assets/assets/map/derricking.png");
    if (bPlanting)    overlays.push_back("assets/assets/map/planting.png");
    if (bCleaning)    overlays.push_back("assets/assets/map/cleaning.png");

    return overlays;
}

bool Unit::canBuildCity()
{
    return false;
}

int Unit::cost(int r_id)
{
    return 100;
}

BuildableType Unit::getType()
{
    return BuildableType::UNIT;
}

MOVEMENT_TYPE Unit::getMovementType()
{
    return LANDTYPE;
}

void Unit::goTo(int lat, int lon)
{
    // The target is a World Model tile (processCommandOrders() refuses anything else), so
    // pathfinding lookups and arrived() compare against the same values.
    assert(map.inWorld(lat,lon) || !"Unit::goTo(): the target is not a World Model coordinate");
    coordinate c(lat,lon);
    printf("GoTo: Target (Lat,Lon)=(%d, %d)\n",c.lat,c.lon);
    autoMode = true;
    target = c;
    path.clear();
}

void Unit::resetGoTo()
{
    autoMode = false;
    target = coordinate(latitude,longitude);
    path.clear();
}

bool Unit::isAuto()
{
    return autoMode;
}

void Unit::setPendingMove(coordinate c)
{
    haspendingmove = true;
    pendingmove = c;
}

bool Unit::hasPendingMove()
{
    return haspendingmove;
}

coordinate Unit::getPendingMove()
{
    return pendingmove;
}

void Unit::clearPendingMove()
{
    haspendingmove = false;
}

bool Unit::arrived()
{
    if (latitude == target.lat && longitude == target.lon)
    {
        autoMode = false;
        return true;
    }

    return false;
}

coordinate Unit::getCoordinate()
{
    return coordinate(latitude,longitude);
}

float Unit::getAttack()
{
    return aw * (1.0f + (bVeteran ? VETERAN_BONUS : 0.0f) + (bVeteranRider ? VETERAN_RIDER_BONUS : 0.0f));
}

float Unit::getDefense()
{
    return dw * (1.0f + (bVeteran ? VETERAN_BONUS : 0.0f));
}

void Unit::update(int newlat, int newlon)
{
    assert(map.inWorld(newlat,newlon) || !"Unit::update(): not a World Model coordinate");

    oldlatitude = latitude;
    oldlongitude = longitude;

    latitude = newlat;
    longitude = newlon;

    completion = 0;
    fortified = false;

    // A one-tile step across the map's vertical (longitude) edge lands with the new column
    // on the far side of the map from the old one (the column index wraps 0 <-> width-1).
    // Unit::draw() lerps oldlongitude -> longitude linearly with no wrap, so animating that
    // hop would slide the sprite the "long way round", right across the whole screen. Snap
    // straight to the destination for that hop instead -- only the start and end tiles show.
    int mapwidth = map.maxlon - map.minlon;
    int lonstep  = longitude - oldlongitude;
    if (lonstep > mapwidth / 2 || lonstep < -mapwidth / 2)
        completion = 1;
}

bool Unit::movementCompleted()
{
    return completion >= 1;
}

void Unit::fortify()
{
    fortified = true;
}

bool Unit::isFortified()
{
    return fortified;
}

void Unit::packUp()
{
    fortified = false;
}

void Unit::sentry()
{
    sentried = true;
}

bool Unit::isSentry()
{
    return sentried;
}

void Unit::wakeUp()
{
    sentried = false;
}

void Unit::roading(int effort)
{
    bRoading = true;
    reqEffort = effort;
}

bool Unit::isRoading()
{
    return bRoading;
}

void Unit::mining(int effort)
{
    bMining = true;
    reqEffort = effort;
}

bool Unit::isMining()
{
    return bMining;
}

void Unit::irrigating(int effort)
{
    bIrrigating = true;
    reqEffort = effort;
}

bool Unit::isIrrigating()
{
    return bIrrigating;
}

void Unit::railroading(int effort)
{
    bRailroading = true;
    reqEffort = effort;
}

bool Unit::isRailroading()
{
    return bRailroading;
}

void Unit::quarrying(int effort)
{
    bQuarrying = true;
    reqEffort = effort;
}

bool Unit::isQuarrying()
{
    return bQuarrying;
}

void Unit::camping(int effort)
{
    bCamping = true;
    reqEffort = effort;
}

bool Unit::isCamping()
{
    return bCamping;
}

void Unit::derricking(int effort)
{
    bDerricking = true;
    reqEffort = effort;
}

bool Unit::isDerricking()
{
    return bDerricking;
}

void Unit::planting(int effort)
{
    bPlanting = true;
    reqEffort = effort;
}

bool Unit::isPlanting()
{
    return bPlanting;
}

void Unit::cleaning(int effort)
{
    bCleaning = true;
    reqEffort = effort;
}

bool Unit::isCleaning()
{
    return bCleaning;
}

bool Unit::isWorking()
{
    return bRoading || bMining || bIrrigating || bRailroading || bQuarrying || bCamping || bDerricking || bPlanting || bCleaning;
}

void Unit::completed()
{
    bRoading = false;
    bMining = false;
    bIrrigating = false;
    bRailroading = false;
    bQuarrying = false;
    bCamping = false;
    bDerricking = false;
    bPlanting = false;
    bCleaning = false;
}

void Unit::work()
{
    if (isWorking())
    {
        reqEffort -= (availablemoves);
        if (reqEffort <= 0)
        {
            completed();
        }
    }
}

bool Unit::workCompleted()
{
    return reqEffort <= 0;
}

// Dying units (killed in battle) stay in the units map until their animation completes:
// they must not be selectable as the active unit.
bool Unit::isDying()
{
    return markedForDeletion;
}

bool Unit::isMarkedForDeletion()
{
    return (markedForDeletion && movementCompleted());
}

void Unit::markForDeletion()
{
    markedForDeletion = true;
}

void Unit::destroy()
{
    markedForDeletion = true;
    bDestroy = true;
    completion = 0;

    oldlatitude = latitude;
    oldlongitude = longitude;
}

void Unit::goBackOnCompletion()
{
    goBack = true;
}

int Unit::getSubType()
{
    return -1;
}

void Unit::veteran()
{
    e[0] += 0.1;
    e[1] += 0.1;
    e[2] += 0.1;
    e[3] += 0.1;
    e[4] += 0.1;

    utw += 1.0;

    bVeteran = true;
}

bool Unit::isVeteran()
{
    return bVeteran;
}

void Unit::veteranRider()
{
    bVeteranRider = true;
}

bool Unit::isVeteranRider()
{
    return bVeteranRider;
}

int Unit::getId()
{
    return id;
}

const char* Unit::getName()
{
    return name;
}

int Unit::getConsumptionRate(int r_id)
{
    if (r_id == COINS)
        return 1;
    return 0; // Base Unit has no consumption rate for other resources
}

int Unit::getSize()
{
    return size;
}

int Unit::getHeadCount()
{
    return hc;
}

