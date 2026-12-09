#ifndef MAPGEN_H
#define MAPGEN_H

#include <string>
#include <unordered_map>
#include "mapmodel.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;     // code/bioma/resource -> asset file

// Generate a fresh random world of the given mapsize preset (mapmodel.h MAPDIMENSIONS).
// @NOTE: bunmei calls this body initMap(); here initMap() is gamekernel.cpp's hook (tester.cpp replaces it),
// and it calls generateMap().  Shared and GL-free, so testcases and the simulator can generate worlds too.
// The tables (tiles, rates, costs, efforts, commodities, prices) and an empty map of `mapsize`:
// the first half of bunmei's initMap(), shared by generateMap() and the map loaders.
void initMapModel(int mapsize);
void generateMap(int mapsize);
// Every tile's base yields from the productionrates tables (bunmei's engine.cpp).
void assignProductionRates(Map &mmp);

#endif // MAPGEN_H
