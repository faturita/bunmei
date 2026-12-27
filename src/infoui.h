#ifndef INFOUI_H
#define INFOUI_H

#include <vector>

class City;

void drawInfoScreen();

// Cities belonging to the given faction, in cities' own iteration order. Shared by
// drawInfoScreen (to list them) and its testcase (to verify the filtering independently of
// rendering).
std::vector<City*> getCitiesForFaction(int faction_id);

// The numbers of a city's row on the screen: its population (headcount) first, then what it
// produces this turn of each core resource (cityProductionRate()).
std::vector<int> getInfoScreenRow(City* city);

#endif   // INFOUI_H
