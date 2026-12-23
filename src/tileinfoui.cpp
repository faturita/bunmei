/* tileinfoui.cpp -- the tile info box: Ctrl+click on a map tile (usercontrols.cpp).
 *
 * @NOTE: A debugging aid.  It reuses the modal question box (dialog.cpp, controller.query):
 *   one fact per line in the message and a single "Close" option, so it draws on top of the
 *   map and takes the next click like every other dialog.
 */
#include <string>
#include <unordered_map>
#include <cstdio>

#include "mapmodel.h"
#include "tiles.h"
#include "Faction.h"
#include "City.h"
#include "usercontrols.h"
#include "tileinfoui.h"

extern Map map;
extern Factions factions;
extern std::unordered_map<int, City*> cities;
extern Controller controller;

static std::string factionName(int f_id)
{
    return factions.has(f_id) ? factions[f_id]->name : "faction " + std::to_string(f_id);
}

void openTileInfo(coordinate c)
{
    if (controller.query.active) return;        // Never replace a question the game is asking.

    mapcell &cell = map.cell(c.lat, c.lon);
    std::string s;
    char line[256];

    snprintf(line, sizeof(line), "Tile %d,%d: %s\n", c.lat, c.lon, cell.code == LAND ? "LAND" : "WATER");
    s += line;

    // Land biomas carry the neighbour bits in the low nibble; ocean biomas are exact.
    int base = (cell.code == LAND && cell.bioma > 0x0f) ? (cell.bioma & 0xf0) : cell.bioma;
    snprintf(line, sizeof(line), "Bioma: %s (0x%02x)\n", biomaName(base), cell.bioma);
    s += line;

    snprintf(line, sizeof(line), "Special resource: %s\n", specialResourceName(cell.resource));
    s += line;
    snprintf(line, sizeof(line), "Yields: Food %d  Shields %d  Trade %d\n",
             cell.getResourceProductionRate(FOOD), cell.getResourceProductionRate(SHIELDS), cell.getResourceProductionRate(TRADE));
    s += line;

    std::string imps;
    if (cell.hasIrrigation()) imps += " Irrigation";
    if (cell.hasMine())       imps += " Mine";
    if (cell.hasRoad())       imps += " Road";
    if (cell.hasRailroad())   imps += " Railroad";
    if (cell.hasQuarry())     imps += " Quarry";
    if (cell.hasCamp())       imps += " Camp";
    if (cell.hasDerrick())    imps += " Derrick";
    if (cell.hasPlantation()) imps += " Plantation";
    s += "Improvements:" + (imps.empty() ? std::string(" None") : imps) + "\n";

    std::string owner = (cell.f_id_owner == FREE_LAND) ? "Free land" : factionName(cell.f_id_owner);
    if (cell.c_id_owner != UNASSIGNED_LAND)
        owner += cities.count(cell.c_id_owner) ? std::string(", worked by ") + cities[cell.c_id_owner]->name
                                               : ", city " + std::to_string(cell.c_id_owner);
    snprintf(line, sizeof(line), "Owner: %s (owners %d)\n", owner.c_str(), cell.owners);
    s += line;

    // Each faction's share of the heat the last spreadCulture() left on the tile.
    float total = 0.0f;
    for (auto& [f, heat] : cell.culture) total += heat;
    if (total <= 0.0f)
        s += "Culture: None\n";
    for (auto& [f, heat] : cell.culture)
    {
        snprintf(line, sizeof(line), "Culture %s: %.0f%% (heat %.2f)\n", factionName(f).c_str(), 100.0f*heat/total, heat);
        s += line;
    }

    controller.query.message  = s;
    controller.query.options  = {"Close"};
    controller.query.selected = nullptr;
    controller.query.active   = true;
}
