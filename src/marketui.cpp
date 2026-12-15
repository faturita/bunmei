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

#include "font/DrawFonts.h"
#include "City.h"
#include "Faction.h"
#include "resources.h"
#include "tiles.h"
#include "mapmodel.h"
#include "coordinator.h"
#include "marketui.h"

extern std::unordered_map<int, City*> cities;
extern Factions factions;
extern Coordinator coordinator;
extern Map map;
extern Tiles tiles;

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
        if (!map.peek(city->latitude, city->longitude).isVisible(faction_id))
            continue;

        for (int id : ALL_COMMODITIES_AND_MFGGOODS) total[id] += city->resources[id];
    }
    return total;
}

void drawMarketScreen()
{
    const int startcol = 1, endcol = 59, startrow = 1, endrow = 39;

    placeScreenBox((startcol+endcol)*10.0f, -(startrow+endrow)*10.0f, (endcol-startcol)*20, (endrow-startrow)*20, 0.93f,0.93f,0.88f);
    drawMarketBorder(startcol, startrow, endcol, endrow);

    char str[256];
    sprintf(str, "Market");
    drawString(60,-70,1,str,0.3f,0.1f,0.1f,0.1f);
    sprintf(str, "prices and stock across %s's visible cities", factions[coordinator.v_f_id]->name);
    drawString(60,-100,1,str,0.12f,0.1f,0.1f,0.1f);

    std::unordered_map<int,int> stock = getShippableStockForFaction(coordinator.v_f_id);

    // Build the full list: commodities first, then mfg goods (same order as everywhere else).
    std::vector<int> all(std::begin(ALL_COMMODITIES_AND_MFGGOODS), std::end(ALL_COMMODITIES_AND_MFGGOODS));

    // Two columns of rows so all ~34 fit vertically. Per column: icon, name, "Price", "Stock".
    const int ROWS_PER_COL = 17;
    const int colX[2][4] = { {70, 100, 290, 400}, {620, 650, 840, 950} };   // icon / name / price / stock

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
        int y = -160 - row*34;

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
