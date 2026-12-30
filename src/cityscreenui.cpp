/* cityscreenui.cpp -- the city screen (bunmei's cityscreenui.cpp).
 *
 * @NOTE: Same layout, same rules, same clicks as bunmei.  What changed is only how it is drawn:
 *   bunmei's place()/placeTile()/placeWord()/placeColorBar() (immediate GL quads in the map's
 *   coordinates) are the static helpers below, which queue the same sprites in map space for
 *   maprenderer.cpp (drawMapScreen()).  The screen is laid around the city's REAL lat,lon
 *   (bunmei used its screen lat,lon; the renderer applies the map offset to every sprite).
 */
#include <math.h>
#include <string>
#include <unordered_map>
#include <vector>

#include "math/yamathutil.h"
#include "maprenderer.h"
#include "mapmodel.h"
#include "resources.h"
#include "buildable.h"
#include "City.h"
#include "Faction.h"
#include "units/Unit.h"
#include "units/Transport.h"
#include "engine.h"
#include "usercontrols.h"
#include "tiles.h"
#include "coordinator.h"
#include "cityscreenui.h"
#include "dee.h"

extern Map map;
extern Tiles tiles;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern Factions factions;
extern Controller controller;
extern Coordinator coordinator;
extern DependencyEvaluationEngine dee;

// bunmei's map.cpp/FontsBitmap.cpp drawing calls, in map space (maprenderer.h).
static void place(int x, int y, int sizex, int sizey, const char* modelName)
{
    placeOnMap(x, y, sizex, sizey, modelName);
}

static void placeTile(int x, int y, const char* modelName)
{
    place(x*16, y*16, 16, 16, modelName);
}

static void placeTile(int x, int y, int size, const char* modelName)
{
    place(x*16, y*16, size, size, modelName);
}

// Tinted to the faction colour (bunmei: preloadUnitTexture()).  Note the (lat, lon) order.
static void placeTile(int lat, int lon, int size, const char* modelName, int red, int green, int blue)
{
    placeOnMap(lon*16, lat*16, size, size, modelName, red, green, blue);
}

static void placeWord(float x, float y, int sizex, int sizey, const char* word, int yoffset = 0)
{
    placeWordOnMap(x, y, sizex, sizey, word, yoffset);
}

static void placeColorBar(int x, int y, int sizex, int sizey, float r, float g, float b)
{
    placeColorBarOnMap(x, y, sizex, sizey, r, g, b);
}

std::unordered_map<int, std::string> coreresources;

void initCoreResources()
{
    coreresources[FOOD] = "assets/assets/city/food.png";
    coreresources[SHIELDS] = "assets/assets/city/production.png";
    coreresources[TRADE] = "assets/assets/city/trade.png";
    coreresources[COINS] = "assets/assets/city/gold.png";
    coreresources[SCIENCE] = "assets/assets/city/bulb.png";
    coreresources[CULTURE] = "assets/assets/city/culture.png";
    coreresources[LUXURY] = "assets/assets/city/luxury.png";
}


// Units currently standing on city's tile, in a stable order shared by drawCityScreen (to
// list them) and clickOnCityScreen (to map a clicked row back to the same unit).
std::vector<Unit*> getUnitsAtCity(City* city)
{
    std::vector<Unit*> stationed;
    for (auto& [k,u] : units)
    {
        if (u->latitude == city->latitude && u->longitude == city->longitude)
            stationed.push_back(u);
    }
    return stationed;
}

// Same reasoning as getUnitsAtCity above: shared by drawCityScreen (to list the
// "Resource Storage" box) and clickOnCityScreen (to map a clicked row's "load" arrow back
// to the same resource id), so both always agree on row-to-resource order. Stocked
// commodities come first, then stocked mfg goods -- the fixed ALL_COMMODITIES_AND_MFGGOODS
// order.
std::vector<int> getStockedResources(City* city)
{
    std::vector<int> stocked;
    for (int id : ALL_COMMODITIES_AND_MFGGOODS)
        if (city->resources[id] > 0)
            stocked.push_back(id);
    return stocked;
}

// How many units of a stocked resource id the city holds.
static int stockedResourceAmount(City* city, int id)
{
    return city->resources[id];
}

void drawBoundingBox(int clo,int cla, int startleft, int starttop, int endright, int endbottom)
{

    place((clo + (startleft))*16,(cla + (starttop))*16,16,16,"assets/assets/general/topleft.png");
    for(int i=startleft+1;i<endright;i++)
    {
        place((clo + (i))*16,(cla + (starttop))*16,16,16,"assets/assets/general/top.png");
        place((clo + (i))*16,(cla + (endbottom))*16,16,16,"assets/assets/general/bottom.png");
    }
    place((clo + (endright))*16 ,(cla + (starttop))*16,16,16,"assets/assets/general/topright.png");
    place((clo + (startleft))*16 ,(cla + (endbottom))*16,16,16,"assets/assets/general/bottomleft.png");
    for(int i=starttop+1;i<endbottom;i++)
    {
        place((clo + (startleft))*16 ,(cla + (i))*16,16,16,"assets/assets/general/left.png");
        place((clo + (endright))*16 ,(cla + (i))*16,16,16,"assets/assets/general/right.png");
    }
    place((clo + (endright))*16 ,(cla + (endbottom))*16,16,16,"assets/assets/general/bottomright.png");

}

// @FIXME: This is super ugly, but it works for now.
// @FIXME: Improve this please.....
bool changeIsActive = false;
bool changeAppends = false;     // The list was opened with CTRL: the pick goes to the end of the queue.
int selectionOffset = 0;

// Scroll offset for the "Units" box, same mechanism as selectionOffset above (0 = top of
// the list, decreasing reveals later units) -- see drawCityScreen/clickOnCityScreen.
int unitsOffset = 0;
const int UNITS_BOX_ROWS = 5;

// Scroll offset for the "Resource Storage" box, same mechanism as unitsOffset above.
int commoditiesStorageOffset = 0;
const int COMMODITIES_STORAGE_ROWS = 5;

coordinate clickedTile(0,0);
bool tileWorkingIsActive = false;

void enterCityScreen()
{
    changeIsActive = false;
    selectionOffset = 0;
}

// "City Production" box, pixels from the centre of the city's tile: rows start a half-tile
// inside the box's left border, one every 7 px.
#define PRODUCTION_ROW_LEFT ((-3)*16 + 8)
#define PRODUCTION_ROW_TOP  ((-7)*16 - 4)
// The luxury rows: three icons, right part of the box.
#define LUXURY_ROW_LEFT     (3*16 - 25)

std::vector<ManufactureRow> getManufactureRows(City* city)
{
    std::vector<ManufactureRow> rows;

    // The gathered commodities come first, one row each.
    int i = 0;
    for (int commodity_id : ALL_COMMODITIES)
        if (city->getCommodityProductionRate(commodity_id) > 0) i++;

    for (Building* b : city->buildings)
        for (int mfg_id : ALL_COMMODITIES_AND_MFGGOODS)     // a Stable makes a commodity, horses
        {
            if (b->getProductionRate(mfg_id) <= 0) continue;

            ManufactureRow row;
            row.building = b;
            row.mfg_id = mfg_id;
            row.inputs = buildingInputs(city, b, row.enough, &row.disabled);
            row.y = PRODUCTION_ROW_TOP + 7*i;
            row.arrowx = PRODUCTION_ROW_LEFT;
            for (int r_id : row.inputs)
                row.arrowx += 7*b->getConsumptionRate(r_id);
            rows.push_back(row);
            i++;
        }
    return rows;
}

std::vector<LuxuryRow> getLuxuryRows(City* city)
{
    std::vector<LuxuryRow> rows;
    int i = 0;
    for (int r_id : ALL_LUXURY_RESOURCES)
    {
        // Only what the city has in its storage, or gets this year (a mine, a building).
        bool enough = luxuryResourceAvailable(city, r_id);
        if (city->resources[r_id] <= 0 && !enough) continue;
        rows.push_back({r_id, enough, !city->useresource[r_id],
                        PRODUCTION_ROW_TOP + 7*(i++), LUXURY_ROW_LEFT + 7});
    }
    return rows;
}

static void placeArrow(int x, int y, bool enough, bool disabled)
{
    const char* asset =
           disabled ? "assets/assets/city/slashdisabled.png"
         : enough   ? "assets/assets/city/slashok.png"
                    : "assets/assets/city/slashnook.png";
    // @NOTE: slashok.png's green is the key green that sprites swap for a colour: swap it for itself.
    placeOnMap(x, y, 7, 7, asset, 96, 224, 100);
}

// The arrows are 7x7 icons.
static bool onArrow(int arrowx, int arrowy, float dx, float dy)
{
    return fabsf(dx - arrowx) <= 3.5f && fabsf(dy - arrowy) <= 3.5f;
}

static void pushResourceUsage(City* city, int r_id, bool enabled)
{
    CommandOrder co;
    co.command = Command::SetResourceUsageOrder;
    co.parameters.cityid = city->id;
    co.parameters.factionid = city->faction;
    co.parameters.resourceid = r_id;
    co.parameters.enabled = enabled;
    coordinator.push(co);
}

bool clickOnProductionArrow(City* city, float dx, float dy)
{
    for (const LuxuryRow& row : getLuxuryRows(city))
        if (onArrow(row.arrowx, row.y, dx, dy))
        {
            pushResourceUsage(city, row.r_id, row.disabled);
            return true;
        }

    for (const ManufactureRow& row : getManufactureRows(city))
    {
        if (!onArrow(row.arrowx, row.y, dx, dy)) continue;

        // Grey: allow every input of the building again. Otherwise: stop using the ones shown.
        std::vector<int> changed = row.inputs;
        if (row.disabled)
        {
            changed.clear();
            for (int r_id : ALL_COMMODITIES_AND_MFGGOODS)
                if (row.building->getConsumptionRate(r_id) > 0) changed.push_back(r_id);
        }

        for (int r_id : changed)
            pushResourceUsage(city, r_id, row.disabled);
        return true;
    }
    return false;
}

void clickOnCityScreen(int lat, int lon, int lat2, int lon2, bool ctrl)
{
    printf("Click on City Screen %d,%d - %d, %d\n",lat,lon, lat2, lon2);
    if ((lat==4 && lon==5) || (lat==4 && lon==4))
    {
        printf("Change\n"); // Row, Column
        if (!changeIsActive)
        {
            // Opening the Change list: (re)populate city->buildable, which otherwise stays
            // empty from when the city was founded (BuildCityOrder).
            CommandOrder co;
            co.command = Command::PopulateBuildableOrder;
            co.parameters.cityid = controller.cityid;
            coordinator.push(co);

            // From the top: a list scrolled before would put an item under this very click.
            selectionOffset = 0;
        }
        changeIsActive = true;
        changeAppends = ctrl;

        // @NOTE: This click only opens the list. Going on, its row was read as a row of the list.
        return;
    }

    if (changeIsActive)
    {
        if (lat2==10 && lon2==18)
        {
            // Move up
            selectionOffset++;
        } else
        if (lat2==18 && lon2==18)
        {
            // Move down
            selectionOffset--;
        } else if (lon2!=18)
        {
            // lon2==18 is the up/down arrows' own column (they sit on the SAME row as the
            // list's first/last item, lat2==10/18 respectively -- see the comment above).  A
            // click that misses the exact arrow row by a pixel (very plausible: the arrow
            // icon is only ~8px tall) but still lands in that column must NOT fall through to
            // selecting whatever item happens to share that row, or the production queue gets
            // silently changed instead of the list just scrolling.
            //
            // The row is resolved to a buildable HERE and pushed as a command. It used to set
            // a `selection` index that drawCityScreen() then acted on -- so the production
            // queue was changed from inside a RENDER pass, and only if the screen happened to
            // be drawn. The scroll offset is view state and lives on this side; what the
            // command carries is the resulting BuildableId, the one thing that means the same
            // to the city screen, an AI and a remote player alike.
            int idx = (lat2 - 10) - selectionOffset;
            printf("Selection %d\n", idx);

            auto changeCityIt = cities.find(controller.cityid);
            if (changeCityIt != cities.end() &&
                idx >= 0 && idx < (int)changeCityIt->second->buildable.size())
            {
                CommandOrder co;
                co.command = changeAppends ? Command::AddProductionOrder : Command::ChangeProductionOrder;
                co.parameters.cityid = controller.cityid;
                co.parameters.selectedbuildableid = changeCityIt->second->buildable[idx]->getId();
                coordinator.push(co);

                changeIsActive = false;
            }
        }
    }

    if ((lat>-3 || lat<3) && (lon>-3 || lon<3))
    {
        printf("Tile Working....\n");
        tileWorkingIsActive = true;
        clickedTile = coordinate(lat,lon);
    }

    // "Units" box, directly below the map (drawCityScreen): one stationed unit per row,
    // rows 5..9 (row 4 is the box's own label).  Same up/down arrow mechanism as the
    // Change (buildable) list above -- same look and feel, but at the Units box's own
    // column (endright=3, vs the Change box's endright=9): the row values are identical
    // between the two boxes (both start at row 5), which is why lat2 stays 10/18 here too;
    // only lon2 differs, since lon2/lat2 come from the SAME formula each Change arrow
    // proved out (drawCityScreen: (box_coordinate)*16 in pixels -> lat2/lon2 = pixels/8, so
    // column 3 -> 3*16/8 = 6, matching the Change arrows' column 9 -> 9*16/8 = 18).
    if (lat2==10 && lon2==6)
    {
        // Move up
        unitsOffset++;
    } else
    if (lat2==18 && lon2==6)
    {
        // Move down
        unitsOffset--;
    }

    // "Resource Storage" box, bottom-left (drawCityScreen): same up/down arrow mechanism
    // as the Units box above, at that box's own column (endright=-4, on the LEFT of the map
    // this time) -- same formula, lon2 = endright*16/8 = -4*16/8 = -8 (negative since the
    // box sits left of center).
    if (lat2==10 && lon2==-8)
    {
        // Move up
        commoditiesStorageOffset++;
    } else
    if (lat2==18 && lon2==-8)
    {
        // Move down
        commoditiesStorageOffset--;
    }

    // A city only opens its screen for its owner (usercontrols.cpp), so activating a unit
    // found here is always the player's.
    // cities.find (not cities[...]): operator[] on a missing key would INSERT A NULL entry.
    auto cityIt = cities.find(controller.cityid);
    if (cityIt != cities.end() && lat>=5 && lat<=9 && lon>=-3 && lon<=3)
    {
        std::vector<Unit*> stationed = getUnitsAtCity(cityIt->second);
        int loc = lat - 5;
        int idx = loc - unitsOffset;
        if (idx >= 0 && idx < (int)stationed.size())
        {
            // Same Command::ActivateUnitOrder the map click uses (usercontrols.cpp): a city
            // screen opens only for its owner, so this unit is always the player's, but the
            // handler re-checks that anyway.
            CommandOrder aco;
            aco.command = Command::ActivateUnitOrder;
            aco.parameters.spawnid   = stationed[idx]->id;
            aco.parameters.factionid = stationed[idx]->faction;
            coordinator.push(aco);

            // Cargo slot icons (drawCityScreen's own comment on this box has the lon2
            // derivation): slot s sits at lon2 == s-4, one per capacity() slot -- slot 0 at
            // lon2==-4 up to slot 5 at lon2==1 for a Galleon. Clicking a loaded slot unloads
            // that resource back into this city; an empty slot is a no-op (the command
            // handler finds nothing at that resource id and does nothing).
            if (Transport* transport = dynamic_cast<Transport*>(stationed[idx]))
            {
                int slot = lon2 + 4;
                if (slot >= 0 && slot < transport->capacity())
                {
                    std::vector<Shippable*> cargo = transport->getCargo();
                    if (slot < (int)cargo.size())
                    {
                        CommandOrder co;
                        co.command = Command::UnloadCargoOrder;
                        co.parameters.spawnid = stationed[idx]->id;
                        co.parameters.factionid = stationed[idx]->faction;
                        co.parameters.cityid = controller.cityid;
                        co.parameters.resourceid = cargo[slot]->getId();
                        coordinator.push(co);
                    }
                }
            }
        }
    }

    // "Resource Storage" box's per-row "load" arrow (cursor/right.png, column -5,
    // drawCityScreen): loads up to 100 units of that row's resource (commodity or mfg good)
    // onto whichever unit is currently active/selected (coordinator.a_u_id) -- click a
    // Transport in the Units box above first, same as any other unit-targeted action in this
    // UI. No fine resolution needed here (unlike the cargo slots above): the arrow is the
    // only thing at this column, so a plain coarse lon check is enough, same as the Units
    // box row check above.
    if (cityIt != cities.end() && lat>=5 && lat<=9 && lon==-5)
    {
        std::vector<int> stocked = getStockedResources(cityIt->second);
        int loc = lat - 5;
        int idx = loc - commoditiesStorageOffset;
        if (idx >= 0 && idx < (int)stocked.size())
        {
            auto unitIt = units.find(coordinator.a_u_id);
            if (unitIt != units.end() && dynamic_cast<Transport*>(unitIt->second) != nullptr)
            {
                CommandOrder co;
                co.command = Command::LoadCargoOrder;
                co.parameters.spawnid = unitIt->second->id;
                co.parameters.factionid = unitIt->second->faction;
                co.parameters.cityid = controller.cityid;
                co.parameters.resourceid = stocked[idx];
                coordinator.push(co);
            }
        }
    }
}

// Storage icons (food, shields) go one after the other, STORAGE_ICON_PITCH apart (a 7 px icon
// plus a 1 px gap, like the original Civ), filling each row before starting the next. Only
// when `count` icons do not fit in `rows` rows at that pitch are the rows squeezed (more per
// row, colsepar < pitch) so that the whole count still fits the box.
static void packStorageLayout(int count, int width, int rows, int &itemsPerRow, float &colsepar)
{
    const int naturalPerRow = (width-7)/STORAGE_ICON_PITCH + 1;

    itemsPerRow = (int)ceil((float)count/(float)rows);
    if (itemsPerRow < naturalPerRow) itemsPerRow = naturalPerRow;

    colsepar = (itemsPerRow<=1) ? (float)STORAGE_ICON_PITCH : (float)(width-7)/(float)(itemsPerRow-1);
    if (colsepar > STORAGE_ICON_PITCH) colsepar = (float)STORAGE_ICON_PITCH;
}

FoodStorageLayout getFoodStorageLayout(int pop, int reserve)
{
    // Food Storage box: cols -10..-4 (96 px), icon rows from -2 down to the bottom border.
    const int foodStorageRows  = ((3)-(-3))*16/7;
    const int foodStorageWidth = ((-4)-(-10))*16;
    int thresshold = getPopulationThresshold(pop);

    FoodStorageLayout L;
    packStorageLayout(thresshold, foodStorageWidth, foodStorageRows, L.itemsPerRow, L.colsepar);
    L.splitAt = thresshold;
    L.splitRow = 0;
    if (reserve <= 0 || reserve >= thresshold)
        return L;

    // The reserve and the growth part each start on their own row: one more icon per row until
    // both fit.
    int head = reserve, tail = thresshold - reserve;
    auto rowsNeeded = [&](int perRow) { return (head+perRow-1)/perRow + (tail+perRow-1)/perRow; };
    int perRow = L.itemsPerRow;
    while (rowsNeeded(perRow) > foodStorageRows)
        perRow++;
    if (perRow != L.itemsPerRow)
    {
        L.itemsPerRow = perRow;
        L.colsepar = (float)(foodStorageWidth-7)/(float)(L.itemsPerRow-1);
        if (L.colsepar > STORAGE_ICON_PITCH) L.colsepar = (float)STORAGE_ICON_PITCH;
    }
    L.splitAt = reserve;
    L.splitRow = (head+L.itemsPerRow-1)/L.itemsPerRow;
    return L;
}

FoodStorageLayout getCityFoodStorageLayout(City *city)
{
    return getFoodStorageLayout(city->getCityPop(), city->getFoodReserve());
}

void getFoodIconSlot(int i, const FoodStorageLayout &L, int &col, int &row)
{
    int from = (i >= L.splitAt) ? L.splitAt : 0;
    int startRow = (i >= L.splitAt) ? L.splitRow : 0;
    col = (i-from)%L.itemsPerRow;
    row = startRow + (i-from)/L.itemsPerRow;
}

int factoryRequirement(BuildableFactory* bf, int resourceId)
{
    return bf->getRequiredAmount(resourceId);
}

void getProductionStorageLayout(int required, int sections, int &rows, int &itemsPerRow, float &colsepar)
{
    // The grid lives in the bottom-right "Change" box (cols 4..9). Rows run from the one below
    // the "Change"/buildable-name row down to the bottom border -- plus 7 px of slack above that
    // first row this box has spare. With several sections the rows are shared out evenly, with
    // PRODUCTION_SECTION_GAP px between sections. Packed like the food (packStorageLayout).
    const int prodStorageWidth  = ((9)-(4))*16;             // 80 px
    const int prodStorageHeight = ((9)-(5))*16 + 7;         // rows 5..9, plus the 7 px of slack

    assert(sections >= 1);
    rows = ((prodStorageHeight - PRODUCTION_SECTION_GAP*(sections-1))/7)/sections;
    if (required < 1) required = 1;

    packStorageLayout(required, prodStorageWidth, rows, itemsPerRow, colsepar);
}

void getTreasureLayout(int coins, int &shown, int &itemsPerRow, float &colsepar)
{
    // The Treasure box: cols 4..9, the label on row 0 and the icons on rows 1..3.
    const int treasureWidth = ((9)-(4))*16;             // 80 px
    const int treasureRows  = ((3)-(0))*16/7;           // 6 rows of 7 px icons
    const int naturalPerRow = (treasureWidth-7)/7 + 1;  // 11 icons at 7 px
    const int maxPerRow     = (treasureWidth-7)/1 + 1;  // 74 icons at 1 px

    shown = std::abs(coins);
    if (shown > maxPerRow*treasureRows) shown = maxPerRow*treasureRows;

    // Natural spacing while everything fits; otherwise the tightest fit that uses every row.
    itemsPerRow = (int)ceil((float)shown/(float)treasureRows);
    if (itemsPerRow < naturalPerRow) itemsPerRow = naturalPerRow;

    colsepar = (float)(treasureWidth-7)/(float)(itemsPerRow-1);
    if (colsepar > 7.0f) colsepar = 7.0f;
}

// One "Units" box row: faction-tinted unit icon, status overlays, name, and (for a
// Transport) one box.png cargo slot per capacity() slot. Row `loc` -> lat cla+(5+loc).
// Factored out of drawCityScreen's Units box so the commerce screen's "port" box can draw
// the trading Transport identically.
void drawUnitsBoxRow(int cla, int clo, Unit* u, int loc)
{
    Faction* f = factions[u->faction];
    Transport* transport = dynamic_cast<Transport*>(u);

    // placeTile (not place): units are tinted to their faction's color, same as
    // placeThisUnit does on the map (Unit::draw()) -- plain place() draws the raw asset
    // untinted, which is what looked wrong here.
    placeTile(cla + (5+loc), clo + (-3), 16, u->getAssetName(), f->red, f->green, f->blue);

    // Same status overlays as the map (Unit::draw()), through the same getOverlayAssets()
    // so any status added there shows up here too.
    for (const char* overlay : u->getOverlayAssets())
        placeTile(cla + (5+loc), clo + (-3), 16, overlay, f->red, f->green, f->blue);

    // A big Transport (Galleon, capacity 6) needs more room for its cargo slots than the
    // 2-slot Trireme/Wagon, so its name is pushed one column right (past the last slot)
    // instead of sitting at column -1.
    bool wideCargo = transport != nullptr && transport->capacity() > 2;
    placeWord(clo + (wideCargo ? 1 : -1), cla + (5+loc), 4, 8, u->name);

    // Cargo slots: one small box.png per cargo slot the Transport HOLDS IN TOTAL
    // (capacity(), not how many are free), starting at raw pixel -32 (just right of the
    // unit icon at column -3). A loaded slot draws the resource's own icon first, then
    // box.png on top of it (box.png's border is opaque, its middle transparent, so it reads
    // as a little frame around the resource icon). Slot x sits at HALF-column offsets
    // (x = slot*8 - 32), so each slot lands on its own value of the fine click grid
    // (lon2 = column*2) -- slot 0 -> lon2=-4 ... slot 5 -> lon2=1 -- letting the click
    // handler tell all 6 apart via lon2 alone.
    if (transport != nullptr)
    {
        std::vector<Shippable*> cargo = transport->getCargo();
        int y = (cla + (5+loc))*16;
        for (int slot=0; slot<transport->capacity(); slot++)
        {
            int x = clo*16 + slot*8-32;
            if (slot < (int)cargo.size())
            {
                // A passenger unit has its own icon: its id is not a resource's.
                Unit* passenger = dynamic_cast<Unit*>(cargo[slot]);
                place(x,y,7,7,passenger ? passenger->getAssetName() : tiles[cargo[slot]->getId()].c_str());
            }
            place(x,y,7,7,"assets/assets/city/box.png");
        }
    }
}

// The bottom-left "Resource Storage" box: one scrollable row per stocked resource, an icon
// strip of 1 icon / 10 units (floored, capped at 30 for the 300-per-city ceiling; the 30
// slots span the box width up to a 16px gap for the count digits), the exact count, then
// `arrowAsset` pinned at column -5, plus up/down scroll arrows once the list overflows.
// `scrollOffset` is the caller's own offset (clamped here). Factored out of drawCityScreen
// so the commerce screen's "for sale" box renders identically (with a "buy" arrow).
void drawResourceStorageBox(int cla, int clo, City* city, int& scrollOffset,
                            const char* label, const char* arrowAsset, bool showNames)
{
    placeWord(clo + (-10), cla + (4), 4, 8, label);
    // With names the last row needs room under its strip: the bottom border goes one row lower.
    drawBoundingBox(clo, cla, -10, 4, -4, showNames ? 10 : 9);

    std::vector<int> stocked = getStockedResources(city);

    const int   RESOURCE_STRIP_SLOTS = 30;
    const int   stripLeftPx  = (clo + (-10))*16;
    const int   stripRightPx = (clo + (-5))*16 - 16;
    const float resourceStripStep = (float)(stripRightPx - stripLeftPx - 7) / (float)(RESOURCE_STRIP_SLOTS - 1);

    int i=0;
    for(auto it=stocked.begin();it!=stocked.end();it++)
    {
        int loc = i+scrollOffset;
        if (loc<0) {i++;continue;}

        int resource_id = *it;
        int amount = stockedResourceAmount(city, resource_id);
        int rowY = (cla + (5+loc))*16;

        int icons = amount/10;
        if (icons > RESOURCE_STRIP_SLOTS) icons = RESOURCE_STRIP_SLOTS;
        for (int j=0;j<icons;j++)
            place(stripLeftPx + (int)round(resourceStripStep*j)  ,rowY  ,7,7,tiles[resource_id].c_str());

        // Count digits immediately after the last drawn icon (or at the left edge when the
        // amount is below one full icon). placeWord multiplies its x by 16, so a fractional
        // column places it at an exact pixel.
        int countPx = stripLeftPx + (icons>0 ? (int)round(resourceStripStep*(icons-1)) + 7 + 2 : 0);
        char countstr[16];
        sprintf(countstr,"%d",amount);
        placeWord(countPx/16.0f,cla + (5+loc),4,8,countstr);

        // The name goes in the lower half of the row, under the icons (yoffset 8 px).
        if (showNames)
            placeWord(clo + (-10),cla + (5+loc),4,8,resourceName(resource_id),8);

        placeTile(clo + (-5), cla + (5+loc), 7, arrowAsset);

        i++;
        if (loc==COMMODITIES_STORAGE_ROWS-1) break;
    }

    if ((int)stocked.size()>COMMODITIES_STORAGE_ROWS)
    {
        place((clo+(-4))*16,(cla+(5))*16 ,7,7,"assets/assets/cursor/up.png");
        place((clo+(-4))*16,(cla+(9))*16 ,7,7,"assets/assets/cursor/down.png");

        if (scrollOffset>0) scrollOffset=0;
        int max = ((int)stocked.size())-COMMODITIES_STORAGE_ROWS;
        if (scrollOffset<-max)
            scrollOffset=(stocked.size()-COMMODITIES_STORAGE_ROWS)*(-1);
    }
    else
    {
        scrollOffset = 0;
    }
}

void drawCityScreen(int cla, int clo, City *city)
{
    for(int lats=-10;lats<10;lats++)
        for (int lons=-10;lons<10;lons++)
        {
            if ( (lats<-3 || lats>3) || (lons<-3 || lons>3) )
            {
                int la= cla + lats;
                int lo = clo + lons;


                placeTile(lo,la,"assets/assets/general/citytexture.png");

            }
        }


    drawBoundingBox(clo,cla,-10,-10,9,9);
    drawBoundingBox(clo,cla,-3,-3,3,3);

    // Units stationed on the city's tile, just below the map box: clicking a city no
    // longer activates them directly (usercontrols.cpp), this box is how the player picks
    // one instead (clickOnCityScreen maps a clicked row back to the same list below).
    {
        placeWord(clo + (-3),cla + (4),4,8,"Units");
        drawBoundingBox(clo,cla,-3,4,3,9);

        std::vector<Unit*> stationed = getUnitsAtCity(city);

        // Same scrolling mechanism as the Change (buildable) list below: loc is the
        // on-screen row, i is the absolute index into stationed; items scrolled above
        // the box (loc<0) are skipped, drawing stops once the last visible row is filled.
        int i=0;
        for(auto it=stationed.begin();it!=stationed.end();it++)
        {
            int loc = i+unitsOffset;
            if (loc<0) {i++;continue;}

            drawUnitsBoxRow(cla, clo, *it, loc);

            i++;
            if (loc==UNITS_BOX_ROWS-1) break;
        }

        // Up/down arrows, same asset/position style as the Change list's (endright=3
        // here vs endright=9 there): only shown, and only meaningful to click, once there
        // are more units than fit.
        if ((int)stationed.size()>UNITS_BOX_ROWS)
        {
            place((clo+(3))*16,(cla+(5))*16 ,7,7,"assets/assets/cursor/up.png");
            place((clo+(3))*16,(cla+(9))*16 ,7,7,"assets/assets/cursor/down.png");

            if (unitsOffset>0) unitsOffset=0;
            int max = ((int)stationed.size())-UNITS_BOX_ROWS;
            if (unitsOffset<-max)
                unitsOffset=(stationed.size()-UNITS_BOX_ROWS)*(-1);
        }
        else
        {
            // Nothing to scroll: keep the offset reset so a later overflow starts fresh.
            unitsOffset = 0;
        }
    }

    char citytitle[300];
    snprintf(citytitle, sizeof(citytitle), "%s(Pop: %d)", city->name, city->getHeadCount());
    placeWord(clo + (-10),cla + (-10),4,8,citytitle);

    // @NOTE Eventually I can play with the icons here following the religious composition of the city.
    // Place the population icons for the city following the prosperity rule (gender is always alternating)
    for(int i=0;i<city->getCityPop();i++)
    {
        std::string prosperity = "content";

        if (i < city->getCityPop() * city->st)
            prosperity = "indigent";
        else if (i > city->getCityPop() * city->at)
            prosperity = "wealthy";

        std::string gender = (i%2==0) ? "m" : "f";

        std::string asset = "assets/assets/city/people_"+prosperity+"_" + gender + ".png";
        
        place((clo + (-10))*16+4*i,(cla + (-9))*16,8,16,(asset).c_str());
    }

    // Show Subsistant (st) and Affluence (at) at the right of the top population panel.
    char subsistant[32], affluence[32];
    snprintf(subsistant, sizeof(subsistant), "Subsistant: %.2f", city->st);
    snprintf(affluence,  sizeof(affluence),  "Affluence:  %.2f", city->at);
    placeWord(clo - 0.5f, cla + (-9), 4, 8, subsistant, -4);
    placeWord(clo - 0.5f, cla + (-9), 4, 8, affluence,   4);

    // On top of them, every religion that has followers in the city.
    int religionx = clo*16 - 7;
    for (int type = 0; type < RELIGION_COUNT; type++)
    {
        const Religion* r = getReligion(type);
        if (r == nullptr || city->religion[type] <= 0.0f) continue;
        place(religionx  ,(cla + (-10))*16  ,7,7,r->assetname);
        religionx += 8;
    }
    
    
    {
        // Per-turn balance of every core resource, one row per resource: the icons that are
        // CONSUMED this turn (city pop/tile upkeep + everything the built Buildings consume,
        // e.g. 1 coin per generic building via Building::getConsumptionRate(COINS)) packed
        // from the left, then a one-slot gap, then the NET that is actually added this turn
        // (tile production minus that total consumption). Same "consumed / gap / remainder"
        // layout the Food Storage box uses.
        placeWord(clo + (-10),cla + (-8),4,8,"City Resources");
        drawBoundingBox(clo,cla,-10,-8,-4,-4);

        for (int i=0;i<sizeof(ALL_CORE_RESOURCES)/sizeof(int);i++)
        {
            int r = ALL_CORE_RESOURCES[i];
            int consumptionrate = city->getConsumptionRate(r) + city->getBuildingConsumptionRate(r);
            // Most of a city's COINS, SCIENCE and CULTURE is its TRADE converted at the
            // faction's rates rather than anything a tile yields, so getProductionRate()
            // alone reported 0 and the SCIENCE/CULTURE rows drew empty. Added, not
            // substituted: a GOLD or GEMS tile does yield COINS/CULTURE directly.
            // cityProductionRate() (engine.cpp) sums the three.
            int production      = cityProductionRate(city, r);
            if (r == COINS) production += cityTaxBalance(city);     // The city tax, sent or received.
            int netproduction   = production - consumptionrate;
            if (netproduction < 0) netproduction = 0;   // a shortfall shows no "added" icons

            // A shortage of food or coins: the consumed units this turn's production does not
            // cover are drawn with nofood/nogold instead of the regular icon.
            const char* shortageicon = nullptr;
            if (r == FOOD)  shortageicon = "assets/assets/city/nofood.png";
            if (r == COINS) shortageicon = "assets/assets/city/nogold.png";

            // @TODO: Allow clicking on the resources to see the number of resources (when there are a lot is going to be hard to count)
            int total = consumptionrate + netproduction;
            if (total < 1) total = 1;
            int colsepar = clipInt( floor(7*(16.0/total)),1,7);
            int j;

            for(j=0;j<consumptionrate;j++)
            {
                const char* icon = (shortageicon != nullptr && j >= production) ? shortageicon : coreresources[r].c_str();
                place((clo + (-10))*16-4+colsepar*j  ,(cla + (-7))*16-4+7*(i)  ,7,7,icon);
            }

            for(;j<consumptionrate+netproduction;j++)
            {
                place((clo + (-10))*16-4+colsepar*(j+1)  ,(cla + (-7))*16-4+7*(i)  ,7,7,coreresources[r].c_str());
            }

        }

    }

    {
        // Per-turn production (task #13, extended for mfg goods), directly above the map box
        // (columns -3..3). Two groups, "pack together" row style like City Resources above,
        // one row each -- rows -10..-9 stay clear across the WHOLE top of the screen for the
        // population icons (row -9, growing right from column -10), so this box starts at -8:
        //   1. commodities the city GATHERS this turn from special resources in range
        //      (getCommodityProductionRate > 0).
        //   2. mfg goods MANUFACTURED this turn by the city's buildings: drawn as
        //      "<consumed commodity icons> <slash icon> <produced mfg good icons>", where the
        //      slash icon (an arrow) is slashok.png when the city stocks every input this turn,
        //      slashnook.png when it is short one and slashdisabled.png when the player stopped
        //      it by clicking on the arrow (the same buildingInputs() test engine.cpp
        //      operateCityBuildings() gates production on). See getManufactureRows().
        // On the right part of the box, the resources converted into LUXURY, with the same
        // arrows. See getLuxuryRows().
        placeWord(clo + (-3),cla + (-8),4,8,"City Production");
        drawBoundingBox(clo,cla,-3,-8,3,-4);

        const int rowLeftPx = clo*16 + PRODUCTION_ROW_LEFT;

        int i=0;
        for (int commodity_id : ALL_COMMODITIES)
        {
            int rate = city->getCommodityProductionRate(commodity_id);
            if (rate<=0) continue;

            int colsepar = clipInt( floor(7*(8.0/rate)),1,7);     // the left part of the box
            for(int j=0;j<rate;j++)
            {
                place(rowLeftPx+colsepar*j  ,cla*16 + PRODUCTION_ROW_TOP+7*(i)  ,7,7,tiles[commodity_id].c_str());
            }
            i++;
        }

        for (const ManufactureRow& row : getManufactureRows(city))
        {
            int rowY = cla*16 + row.y;
            int x = rowLeftPx;

            // Consumed commodities, one icon per unit of consumption rate.
            for (int cmd_id : row.inputs)
                for (int j=0;j<row.building->getConsumptionRate(cmd_id);j++, x+=7)
                    place(x  ,rowY  ,7,7,tiles[cmd_id].c_str());

            placeArrow(clo*16 + row.arrowx  ,rowY  ,row.enough, row.disabled);
            x += 7;

            for (int j=0;j<row.building->getProductionRate(row.mfg_id);j++, x+=7)
                place(x  ,rowY  ,7,7,tiles[row.mfg_id].c_str());
        }

        for (const LuxuryRow& row : getLuxuryRows(city))
        {
            place(clo*16 + LUXURY_ROW_LEFT  ,cla*16 + row.y  ,7,7,tiles[row.r_id].c_str());
            placeArrow(clo*16 + row.arrowx  ,cla*16 + row.y  ,row.enough, row.disabled);
            place(clo*16 + row.arrowx + 7   ,cla*16 + row.y  ,7,7,coreresources[LUXURY].c_str());
        }
    }

    placeWord(clo + (-10),cla + (-3),4,8,"Food Storage");
    drawBoundingBox(clo,cla,-10,-3,-4,3);

    FoodStorageLayout foodLayout = getCityFoodStorageLayout(city);

    for(int i=0;i<city->resources[FOOD];i++)
    {
        int col, row;
        getFoodIconSlot(i, foodLayout, col, row);
        place((clo+(-10))*16-4+(int)round(foodLayout.colsepar*col)  ,(cla+(-2))*16-4+7*row  ,7,7,"assets/assets/city/food.png");
    }

    // The blue line: the end of the reserve (City::getFoodReserve()); the food above it is people.
    if (foodLayout.splitRow > 0)
    {
        // x is measured the same way place() measures icon x: the CENTER of the shape. The
        // line spans a full row of icons, from icon 0's center to the last icon's center
        // (lineSpan), plus half an icon width on each side.
        int lineSpan = (int)round(foodLayout.colsepar*(foodLayout.itemsPerRow-1));
        int lineWidth = lineSpan+7;
        placeColorBar((clo+(-10))*16-4+lineSpan/2  ,(cla+(-2))*16-4+7*foodLayout.splitRow-4  ,lineWidth,2,0.0f,0.0f,1.0f);
    }

    // Resource stockpile (task #13, extended for mfg goods): the bottom-left box, one
    // scrollable row per stocked commodity/mfg good, an icon strip of 1 icon / 10 units, the
    // count, and a per-row cursor/right.png arrow that loads that resource onto the active
    // Transport (clickOnCityScreen -> Command::LoadCargoOrder). Shared with the commerce
    // screen (see drawResourceStorageBox above).
    drawResourceStorageBox(cla, clo, city, commoditiesStorageOffset,
                           "Resource Storage", "assets/assets/cursor/right.png");


    for(int i=0;i<city->buildings.size();i++)
    {
        Building* b = city->buildings[i];
        int rowY = (cla + (-10))*16 + 8*i;

        placeWord(clo + (4),cla + (-10),4,8,b->name, i*8);
        place((clo + (7))*16  ,rowY  ,24,8,b->assetname);

        // Right of the building icon (clear of the 24px thumbnail): one small icon per
        // resource this building consumes every turn -- core resources (coins etc., via
        // coreresources[]) then commodities then mfg goods (both via tiles[]).
        // Building::getConsumptionRate is the single source, same as operateCityBuildings()
        // / the "City Resources" box use.
        int iconX = (clo + (7))*16 + 23;
        for (int r : ALL_CORE_RESOURCES)
            if (b->getConsumptionRate(r) > 0) { place(iconX,rowY,6,6,coreresources[r].c_str()); iconX += 6; }
        for (int r : ALL_COMMODITIES)
            if (b->getConsumptionRate(r) > 0) { place(iconX,rowY,6,6,tiles[r].c_str());         iconX += 6; }
        for (int r : ALL_MFG_GOODS)
            if (b->getConsumptionRate(r) > 0) { place(iconX,rowY,6,6,tiles[r].c_str());         iconX += 6; }
    }
    drawBoundingBox(clo,cla,4,-10,9,-1);

    // Treasure: the coins stored in THIS city (city->resources[COINS]), one icon per coin;
    // a debt (negative coins) is drawn with nogold.png. The number is shown next to the label.
    {
        int coins = city->resources[COINS];
        char treasure[32];
        snprintf(treasure, sizeof(treasure), "%d", coins);
        placeWord(clo + (4),cla + (0),4,8,"Treasure");
        placeWord(clo + (7),cla + (0),4,8,treasure);

        int shown, itemsPerRow; float colsepar;
        getTreasureLayout(coins, shown, itemsPerRow, colsepar);
        const char* icon = (coins < 0) ? "assets/assets/city/nogold.png" : coreresources[COINS].c_str();
        for (int i=0;i<shown;i++)
            place((clo+(4))*16+(int)round(colsepar*(i%itemsPerRow))  ,(cla+(1))*16-4+7*(i/itemsPerRow)  ,7,7,icon);
    }
    drawBoundingBox(clo,cla,4,0,9,3);

    placeWord(clo + (4),cla + (4),4,8,"Change");  // Row, Column
    if (city->productionQueue.size()>0)
    {
        BuildableFactory *bf = city->productionQueue.front();
        placeWord(clo + (7),cla + (4),4,8,bf->name);

        // Right of the "Change" label / left of the queued buildable's name: one small icon
        // per resource its recipe needs (BuildableFactory::getRequiredResources() -- e.g. a
        // Swordman shows shields + iron + copper). Right-aligned so it butts up against the
        // name; core-resource ids (< 0x100) use coreresources[], the rest tiles[].
        std::vector<int> req = bf->getRequiredResources();
        int rx = (clo + (7))*16 - 2;
        for (int k=(int)req.size()-1; k>=0; k--)
        {
            rx -= 7;
            int id = req[k];
            if (id < 0x100) place(rx,(cla + (4))*16 + 1,6,6,coreresources[id].c_str());
            else            place(rx,(cla + (4))*16 + 1,6,6,tiles[id].c_str());
        }
    }
    else
    {
        placeWord(clo + (7),cla + (4),4,8,"Nothing");
    }
    drawBoundingBox(clo,cla,4,4,9,9);

    if (changeIsActive)
    {
        int i=0;
        int slots = 9;
        for(auto it=city->buildable.begin();it!=city->buildable.end();it++)
        {
            int loc = i+selectionOffset;
            if (loc<0) {i++;continue;}
            //printf("First element: %d offset %d\n", i, selectionOffset);
            BuildableFactory *bf = *it;
            placeWord(clo + (4),cla + (5),4,8,bf->name, (loc)*8);
            // Draws the list and nothing else: picking an item is clickOnCityScreen's job,
            // and it pushes a Command::ChangeProductionOrder rather than touching the queue.
            i++;
            if (loc==slots-1) break;
        }
        if (city->buildable.size()>slots)
        {
            place((clo+(9))*16,(cla+(5))*16 ,7,7,"assets/assets/cursor/up.png");
            place((clo+(9))*16,(cla+(9))*16 ,7,7,"assets/assets/cursor/down.png");
        }

        if (selectionOffset>0) selectionOffset=0;
        // When the list is SHORTER than the box (size<slots), size-slots is negative -- floor
        // it at 0 so the clamp below can't flip sign and push a short list toward the bottom
        // of the box instead of leaving it top-justified (issue2.png: a short list -- Palace/
        // Scout/Settler/Worker/Warrior -- appeared shifted down with a blank gap above it).
        int max = ((int)city->buildable.size())-slots;
        if (max<0) max=0;
        if (selectionOffset<-max)
            selectionOffset=-max;

    }
    else
    {
        // Accumulated resources, laid out like the Food Storage box: one band per resource the
        // QUEUED buildable needs (shields alone fill the whole box), each band's grid sized to
        // that resource's requirement so a full band == that resource is ready.  Bands are
        // stacked top to bottom with a thin line between them.
        std::vector<int> req;
        if (city->productionQueue.size()>0)
            req = city->productionQueue.front()->getRequiredResources();
        if (req.empty())
            req.push_back(SHIELDS);

        int sections = (int)req.size();
        int y0 = (cla+(5))*16 - 7;          // 7 px above the old fixed y (spare room in this box)
        for (int k=0; k<sections; k++)
        {
            int id = req[k];
            int required = (city->productionQueue.size()>0) ? factoryRequirement(city->productionQueue.front(), id) : 0;

            int rows, prodItemsPerRow; float prodColsepar;
            getProductionStorageLayout(required, sections, rows, prodItemsPerRow, prodColsepar);

            int top = y0 + k*(rows*7 + PRODUCTION_SECTION_GAP);
            if (k>0)
            {
                // Sprites are centred on (x,y): the line goes mid-box, in the gap above this band.
                const int w = ((9)-(4))*16 + 7;
                placeColorBar((clo+(4))*16 - 4 + w/2, top - 4 - PRODUCTION_SECTION_GAP/2, w, 1, 0.4, 0.4, 0.4);
            }

            // What the city has stocked, capped at the requirement so a band never spills
            // (with nothing queued the shields are shown as they are, as before).
            int have = city->resources[id];
            if (city->productionQueue.size()>0 && have > required) have = required;

            const char* icon = (id < 0x100) ? coreresources[id].c_str() : tiles[id].c_str();
            for(int i=0;i<have;i++)
            {
                place((clo+(4))*16 + (int)round(prodColsepar*(i%prodItemsPerRow))  ,
                      top + 7*(i/prodItemsPerRow)  ,
                      7,7,icon);
            }
        }
    }



    if (tileWorkingIsActive)
    {
        // Command pattern: the actual assign/deassign toggle happens in
        // engine.cpp:processCommandOrders() (Command::AssignWorkTileOrder), not here.
        CommandOrder co;
        co.command = Command::AssignWorkTileOrder;
        co.parameters.cityid = city->id;
        co.parameters.latitude = clickedTile.lat;
        co.parameters.longitude = clickedTile.lon;
        coordinator.push(co);

        tileWorkingIsActive = false;
    }


    for(int lats=-3;lats<=3;lats++)
        for(int lons=-3;lons<=3;lons++)
        {
            int la= cla + lats;
            int lo = clo + lons;

            if (city->occupied(lats,lons))
            {
                placeTile(lo,la,"assets/assets/general/occupied.png");
            }

            if (city->workingOn(lats,lons))
            {
                // @FIXME: Layout of resources per tile Needs to be better implemented


                // @NOTE: The algorithm seems to be like this.  Pick all the resources
                //   in this order:  Food, Production, Trade, Gold, Science, and whatever is left
                //   Then accumulate all the resources, divide them in two rows, and place them
                //   based on the allowed distance.  The maximimun is then 16 times 2, which is 32.
                std::vector<int> resourcesToDisplay;

                for(int i=0;i<sizeof(ALL_CORE_RESOURCES)/sizeof(int);i++)
                {
                    float resourceProductionRate = map.cell(la,lo).getResourceProductionRate(i);   // REAL coordinates here.

                    std::vector<int> resourceProductionRateVector;

                    // FOOD, PRODUCTION, TRADE, GOLD, SCIENCE, CULTURE
                    //resourceProductionRateVector.push_back();



                    for(int j=0;j<resourceProductionRate;j++)
                    {
                        resourcesToDisplay.push_back(i);
                    }
                }

                //printf("Resources to display per tile: %d\n",resourcesToDisplay.size());
                int resperrow = ceil((float)resourcesToDisplay.size()/2.0);
                int colsepar = clipInt(16/resperrow,1,7);//3

                //printf("Resperrow and colsepar %d %d\n",resperrow,colsepar);

                for(int i=0;i<resourcesToDisplay.size();i++)
                {
                    //printf("Resource %d %s\n",i,resourcesToDisplay[i]->name);
                    place((lo)*16-4+colsepar*(i%resperrow)  ,(la)*16-4+7*(i/resperrow)  ,7,7,coreresources[resourcesToDisplay[i]].c_str());
                }


                //for(int i=0;i<map(la,lo).resource_production_rate[0];i++)
                //    place((lo)*16-4+7*i  ,(la)*16-4  ,7,7,resources[0]->assetname);

                //int i=0;
                //for(i=0;i<map(la,lo).resource_production_rate[1];i++)
                //    place((lo)*16-4+7*i  ,(la)*16-4+7  ,7,7,resources[1]->assetname);

                //for(int j=i;j<map(la,lo).resource_production_rate[2]+i;j++)
                //    place((lo)*16-4+7*j  ,(la)*16-4+7  ,7,7,resources[2]->assetname);

                //place((lo)*16-4  ,(la)*16-4  ,7,7,"assets/assets/city/food.png");
                //place((lo)*16-4+7,(la)*16-4  ,7,7,"assets/assets/city/food.png");
                //place((lo)*16-4  ,(la)*16-4+7,7,7,"assets/assets/city/production.png");
                //place((lo)*16-4+7,(la)*16-4+7,7,7,"assets/assets/city/trade.png");
            }
        }

}