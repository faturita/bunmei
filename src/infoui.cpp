/* infoui.cpp -- the information screen (bunmei's infoui.cpp), view 3, '#'.
 *
 * @NOTE: Same table, positions and colours as bunmei, in its HUD coordinates (1200x800, y
 *   negative).  The GL matrix setup is gone: placeMark()/drawBox() are DrawFonts'
 *   placeScreenMark()/placeScreenBox(), batched and flushed at the end, as marketui.cpp.
 */
#include <unordered_map>
#include <string>
#include <vector>
#include <cstdio>

#include "font/DrawFonts.h"
#include "City.h"
#include "resources.h"
#include "coordinator.h"
#include "engine.h"
#include "infoui.h"

extern std::unordered_map<int, City*> cities;
extern Coordinator coordinator;

// Icon paths for the core resources, populated once by initCoreResources() (cityscreenui.cpp).
extern std::unordered_map<int, std::string> coreresources;

// Tiles the info screen's border with the info{top,bottom,left,right,topleft,topright,
// bottomleft,bottomright}.png set, following the same corner/edge layout as
// cityscreenui.cpp's drawBoundingBox -- here in HUD screen space (placeMark, centered,
// 20px tiles) instead of map space (place, 16px tiles).
static void drawInfoBorder(int startcol, int startrow, int endcol, int endrow)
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

std::vector<City*> getCitiesForFaction(int faction_id)
{
    std::vector<City*> result;
    for(auto& [id, city] : cities)
        if (city->faction == faction_id)
            result.push_back(city);
    return result;
}

std::vector<int> getInfoScreenRow(City* city)
{
    std::vector<int> row = { city->getHeadCount() };
    for(int r : ALL_CORE_RESOURCES)
        row.push_back(cityProductionRate(city, r));
    return row;
}

void drawInfoScreen()
{
    const int startcol = 1, endcol = 59, startrow = 1, endrow = 39;

    placeScreenBox((startcol+endcol)*10.0f, -(startrow+endrow)*10.0f, (endcol-startcol)*20, (endrow-startrow)*20, 0.93f,0.93f,0.88f);

    drawInfoBorder(startcol, startrow, endcol, endrow);

    char str[256];
    sprintf(str, "Information");
    drawString(60,-70,1,str,0.3f,0.1f,0.1f,0.1f);

    int col_name = 60;
    // One column per core resource, sized from the list rather than written out -- LUXURY's
    // arrival otherwise leaves the last resource with no column and the loop below reading
    // one resource short. 120px apart, the last at 1100 of SCREEN_WIDTH 1200.
    int col_res[CORE_RESOURCE_COUNT] = {380, 500, 620, 740, 860, 980, 1100};

    int col_pop = 260;

    int y = -160;
    drawString(col_pop-10, y-5, 1, (char*)"Pop", 0.15f,0.1f,0.1f,0.1f);
    for(int i=0;i<CORE_RESOURCE_COUNT;i++)
        placeScreenMark(col_res[i], y, 20, coreresources[ALL_CORE_RESOURCES[i]].c_str());

    y -= 40;

    for(City* city : getCitiesForFaction(coordinator.v_f_id))
    {
        drawString(col_name, y, 1, city->name, 0.15f,0.1f,0.1f,0.1f);

        // Population first, then this turn's production of each resource, trade conversion included.
        std::vector<int> row = getInfoScreenRow(city);
        sprintf(str, "%d", row[0]);
        drawString(col_pop-10, y, 1, str, 0.15f,0.1f,0.1f,0.1f);
        for(int i=0;i<CORE_RESOURCE_COUNT;i++)
        {
            sprintf(str, "%d", row[i+1]);
            drawString(col_res[i]-10, y, 1, str, 0.15f,0.1f,0.1f,0.1f);
        }

        y -= 30;
    }

    flushScreenSprites();
}
