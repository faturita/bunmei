#ifndef AUTOMATION_H
#define AUTOMATION_H

// The automatic player and the path search (automation.cpp).  Engine (SCS).

#include <vector>

#include "units/Unit.h"

// The cheapest path from the unit to the target through tiles it can enter (terrain, borders,
// enemies), in REVERSE order: the next step is at the back.  Empty when there is no way.
std::vector<coordinate> findPath(Unit* unit, int targetlat, int targetlon);
coordinate reachableHorizon(Unit* unit, int jumpingdistance, int f_id, bool &ok);
int determineLandMass(coordinate c);
bool isGoodCitySpot(int lat, int lon);
coordinate findCitySpot(coordinate from, int faction, bool &found);

// `count` distinct random LAND tiles for faction start positions (no two the same).
// Fewer than `count` only if the map has fewer land tiles than that.
std::vector<coordinate> pickFactionStartTiles(int count);

int getNumberOfCities(int f_id);
bool goToNearest(Unit* unit, const std::vector<coordinate> &candidates);


void processGoTo();

#endif // AUTOMATION_H