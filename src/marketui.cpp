/* marketui.cpp -- the market screen (bunmei's marketui.cpp), view 7, '&'.
 *
 * @NOTE: Same table, positions and colours as bunmei, in its HUD coordinates (1200x800, y
 *   negative).  The GL matrix setup is gone: placeMark()/drawBox() are DrawFonts'
 *   placeScreenMark()/placeScreenBox(), batched and flushed at the end like the HUD.
 */
#include <unordered_map>
#include <string>
#include <vector>
#include <cstdio>
#include <cmath>
#include <algorithm>

#include "font/DrawFonts.h"
#include "City.h"
#include "Faction.h"
#include "resources.h"
#include "tiles.h"
#include "mapmodel.h"
#include "coordinator.h"
#include "marketui.h"
#include "usercontrols.h"

extern std::unordered_map<int, City*> cities;
extern Factions factions;
extern Coordinator coordinator;
extern Map map;
extern Tiles tiles;
extern Controller controller;

// resource id -> total price of that resource (prices[], seeded to 1 by initPrices()).
extern std::unordered_map<int, int> prices;

// Same border as the info screen (infoui.cpp): the info{...}.png tile set laid out like
// cityscreenui.cpp's drawBoundingBox, in HUD screen space (placeMark, 20px tiles).
static void drawMarketBorder(int startcol, int startrow, int endcol, int endrow)
{
    placeScreenMark(startcol*20, -startrow*20, 20, "assets/assets/general/infotopleft.png");
    for(int i=startcol+1;i<endcol;i++)
    {
        placeScreenMark(i*20, -startrow*20, 20, "assets/assets/general/infotop.png");
        placeScreenMark(i*20, -endrow*20, 20, "assets/assets/general/infobottom.png");
    }
    placeScreenMark(endcol*20, -startrow*20, 20, "assets/assets/general/infotopright.png");
    placeScreenMark(startcol*20, -endrow*20, 20, "assets/assets/general/infobottomleft.png");
    for(int i=startrow+1;i<endrow;i++)
    {
        placeScreenMark(startcol*20, -i*20, 20, "assets/assets/general/infoleft.png");
        placeScreenMark(endcol*20, -i*20, 20, "assets/assets/general/inforight.png");
    }
    placeScreenMark(endcol*20, -endrow*20, 20, "assets/assets/general/infobottomright.png");
}

std::unordered_map<int,int> getShippableStockForFaction(int faction_id)
{
    std::unordered_map<int,int> total;
    for (int id : ALL_COMMODITIES_AND_MFGGOODS) total[id] = 0;

    for (auto& [k, city] : cities)
    {
        // Same "is this city visible to the viewing faction" test drawUnits() uses (REAL coordinates).
        if (!map.cell(city->latitude, city->longitude).isVisible(faction_id))
            continue;

        for (int id : ALL_COMMODITIES_AND_MFGGOODS) total[id] += city->resources[id];
    }
    return total;
}

// The market table's layout, shared by drawMarketScreen() and marketResourceAt(). Two columns
// of rows so all ~34 fit vertically. Per column: icon, name, "Price", "Stock".
static const int ROWS_PER_COL = 17;
static const int ROW_TOP = 160, ROW_HEIGHT = 34;    // first row's baseline, below the top (HUD y = -ROW_TOP)
static const int colX[2][4] = { {70, 100, 290, 400}, {620, 650, 840, 950} };   // icon / name / price / stock
static const int ROW_WIDTH = 410;                   // from the icon's left edge past the stock figure

int marketResourceAt(float hx, float hy)
{
    std::vector<int> all(std::begin(ALL_COMMODITIES_AND_MFGGOODS), std::end(ALL_COMMODITIES_AND_MFGGOODS));

    // A row is the band half a row above and below its baseline (the icon is centred on it).
    int row = (int)floorf((hy - ROW_TOP + ROW_HEIGHT/2.0f) / ROW_HEIGHT);
    if (row < 0 || row >= ROWS_PER_COL)
        return 0;

    for (int col = 0; col < 2; col++)
    {
        float left = colX[col][0] - 10;
        if (hx < left || hx > left + ROW_WIDTH)
            continue;
        int i = col*ROWS_PER_COL + row;
        return i < (int)all.size() ? all[i] : 0;
    }
    return 0;
}

std::vector<City*> getCitiesWithResource(int faction_id, int resource_id)
{
    std::vector<City*> holders;
    for (auto& [k, city] : cities)
    {
        if (!map.cell(city->latitude, city->longitude).isVisible(faction_id))
            continue;
        if (city->resources[resource_id] > 0)
            holders.push_back(city);
    }
    // Biggest stock first; the city id keeps the order stable between frames.
    std::sort(holders.begin(), holders.end(), [resource_id](City* a, City* b) {
        if (a->resources[resource_id] != b->resources[resource_id])
            return a->resources[resource_id] > b->resources[resource_id];
        return a->id < b->id;
    });
    return holders;
}

void drawMarketResourceScreen()
{
    const int startcol = 1, endcol = 59, startrow = 1, endrow = 39;
    int id = controller.marketresource;

    placeScreenBox((startcol+endcol)*10.0f, -(startrow+endrow)*10.0f, (endcol-startcol)*20, (endrow-startrow)*20, 0.93f,0.93f,0.88f);
    drawMarketBorder(startcol, startrow, endcol, endrow);

    char str[256];
    placeScreenMark(70, -62, 30, tiles[id].c_str());
    sprintf(str, "%s", resourceName(id));
    drawString(100,-70,1,str,0.3f,0.1f,0.1f,0.1f);
    sprintf(str, "Cities holding %s seen by %s.  Price %d.  Click or ESC to go back.", resourceName(id), factions[coordinator.v_f_id]->name, prices.count(id) ? prices[id] : 0);
    drawString(60,-100,1,str,0.12f,0.1f,0.1f,0.1f);

    // Two columns of rows, as the market table: city, faction, stock.
    const int cx[2][3] = { {70, 290, 470}, {620, 840, 1020} };
    for (int c=0;c<2;c++)
    {
        drawString(cx[c][0], -130, 1, (char*)"City", 0.12f,0.1f,0.1f,0.1f);
        drawString(cx[c][1], -130, 1, (char*)"Faction", 0.12f,0.1f,0.1f,0.1f);
        drawString(cx[c][2], -130, 1, (char*)"Stock", 0.12f,0.1f,0.1f,0.1f);
    }

    std::vector<City*> holders = getCitiesWithResource(coordinator.v_f_id, id);
    if (holders.empty())
        drawString(70, -ROW_TOP, 1, (char*)"No city you can see holds any.", 0.15f,0.1f,0.1f,0.1f);

    // @TODO: more than two columns of cities do not fit; they are left out.
    for (int i=0;i<(int)holders.size() && i<2*ROWS_PER_COL;i++)
    {
        City *city = holders[i];
        int col = i / ROWS_PER_COL;
        int y = -ROW_TOP - (i % ROWS_PER_COL)*ROW_HEIGHT;

        drawString(cx[col][0], y, 1, city->name, 0.15f,0.1f,0.1f,0.1f);
        if (factions.has(city->faction))
        {
            Faction *f = factions[city->faction];
            placeScreenBox(cx[col][1]-10, y+5, 10, 10, f->red/255.0f, f->green/255.0f, f->blue/255.0f);
            drawString(cx[col][1], y, 1, f->name, 0.15f,0.1f,0.1f,0.1f);
        }
        sprintf(str, "%d", city->resources[id]);
        drawString(cx[col][2], y, 1, str, 0.15f,0.1f,0.1f,0.1f);
    }

    flushScreenSprites();
}

void drawMarketScreen()
{
    const int startcol = 1, endcol = 59, startrow = 1, endrow = 39;

    placeScreenBox((startcol+endcol)*10.0f, -(startrow+endrow)*10.0f, (endcol-startcol)*20, (endrow-startrow)*20, 0.93f,0.93f,0.88f);
    drawMarketBorder(startcol, startrow, endcol, endrow);

    char str[256];
    sprintf(str, "Market");
    drawString(60,-70,1,str,0.3f,0.1f,0.1f,0.1f);
    sprintf(str, "Market for %s", factions[coordinator.v_f_id]->name);
    drawString(60,-100,1,str,0.12f,0.1f,0.1f,0.1f);

    std::unordered_map<int,int> stock = getShippableStockForFaction(coordinator.v_f_id);

    // Build the full list: commodities first, then mfg goods (same order as everywhere else).
    std::vector<int> all(std::begin(ALL_COMMODITIES_AND_MFGGOODS), std::end(ALL_COMMODITIES_AND_MFGGOODS));

    for (int c=0;c<2;c++)
    {
        drawString(colX[c][2], -130, 1, (char*)"Price", 0.12f,0.1f,0.1f,0.1f);
        drawString(colX[c][3], -130, 1, (char*)"Stock", 0.12f,0.1f,0.1f,0.1f);
    }

    for (int i=0;i<(int)all.size();i++)
    {
        int id = all[i];
        int col = i / ROWS_PER_COL;
        int row = i % ROWS_PER_COL;
        int y = -ROW_TOP - row*ROW_HEIGHT;

        placeScreenMark(colX[col][0], y, 20, tiles[id].c_str());

        drawString(colX[col][1], y, 1, (char*)resourceName(id), 0.12f,0.1f,0.1f,0.1f);

        int price = prices.count(id) ? prices[id] : 0;
        sprintf(str, "%d", price);
        drawString(colX[col][2], y, 1, str, 0.15f,0.1f,0.1f,0.1f);

        sprintf(str, "%d", stock[id]);
        drawString(colX[col][3], y, 1, str, 0.15f,0.1f,0.1f,0.1f);
    }

    flushScreenSprites();
}
