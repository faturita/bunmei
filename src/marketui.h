#ifndef MARKETUI_H
#define MARKETUI_H

#include <unordered_map>
#include <vector>

class City;

// The market screen (controller.view == 7, toggled with '&'): a drawInfoScreen-style
// full-screen table listing every shippable resource (commodities then mfg goods), its
// current unit price (prices[], tiles.cpp) and the total amount of it held across every
// city the viewing faction can currently see.
void drawMarketScreen();

// resource id -> total units of that shippable resource stocked across every city whose map
// tile isVisible() for the given faction (own or foreign -- visibility, not ownership).
// Every ALL_COMMODITIES / ALL_MFG_GOODS id is present (0 if none). Exposed so the testcase
// can check the summing independent of rendering, same as infoui.cpp:getCitiesForFaction().
std::unordered_map<int,int> getShippableStockForFaction(int faction_id);

// The resource id of the market row under the HUD point hx,hy (x right, y DOWN, both positive:
// window pixels scaled to 1200x800), or 0 if the point is not on a row.
int marketResourceAt(float hx, float hy);

// The cities that hold some of resource_id and that faction_id can see (same visibility test as
// getShippableStockForFaction()), the biggest stock first.
std::vector<City*> getCitiesWithResource(int faction_id, int resource_id);

// The market's resource screen (controller.view == 8): one row per city of
// getCitiesWithResource(viewer, controller.marketresource): city, faction, stock.
void drawMarketResourceScreen();

#endif   // MARKETUI_H
