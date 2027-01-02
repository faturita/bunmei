/* hud.cpp -- the HUD over the map (bunmei's hud.cpp): faction, year, population, research,
 * coins, the active unit and the message board.
 *
 * @NOTE: Same strings, positions, sizes and colours as bunmei; drawn through font/DrawFonts
 *   (bunmei's bitmap font instead of GLUT's stroke font, see DrawFonts.h).
 */
#include <stdio.h>
#include <iostream>
#include <unordered_map>
#include <vector>
#include "glheaders.h"
#include "openglutils.h"
#include "font/DrawFonts.h"
#include "usercontrols.h"
#include "coordinator.h"
#include "math/yamathutil.h"
#include "units/Unit.h"
#include "Faction.h"
#include "gamekernel.h"
#include "messages.h"
#include "maprenderer.h"
#include "hud.h"
#include "technologies.h"


extern int year;

extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern Factions factions;

extern std::vector<Message> messages;
extern TechTree techtree;


// bunmei's placeMark4(): a PNG as it is, size x size, centred at x,y (HUD coordinates).
void placeMark4(float x, float y, int size, const char* modelName)
{
    placeScreenMark(x, y, size, modelName);
}


void drawHUD()
{
    // @NOTE: A testcase may run with no factions (bunmei always had the viewed one).
    if (!factions.has(coordinator.v_f_id)) return;

    float fps = getFPS();

    char str[256];

    snprintf (str, sizeof(str), "Bunmei (FPS: %.2f) - %s  ", fps, governmentTitle(factions[coordinator.v_f_id]).c_str());
    // width, height, 0 0 upper left
    drawString(0,-30,1,str,0.2f);

    char msg[256];
    if (year<0)
        sprintf (msg, "Year: %4d BC",-year);
    else
        sprintf (msg, "Year: %4d AD",year);

    sprintf (str,"%s",msg);
    drawString(0,-60,1,str,0.2f);


    sprintf (str, "Population:%d",factions[coordinator.v_f_id]->pop);
    drawString(0,-90,1,str,0.2f);

    // What the viewed faction is currently researching (technologies.h: the Frontier node its
    // SCIENCE is being poured into every endOfYear), instead of the old hardcoded "Alphabet".
    // @FIXME the science icon is still the generic one -- a per-technology icon comes later.
    {
        const char* researching = "-";
        int target = techtree.getResearchTarget(coordinator.v_f_id);
        // A target that leads nowhere new is not being researched: with the whole tree known there is none.
        if (target != 0 && coordinator.v_f_id < techtree.factionCount() && techtree.graph(coordinator.v_f_id).getFrontier().count(target) > 0)
        {
            const Tech* t = techtree.graph(coordinator.v_f_id).getTech(target);
            if (t != nullptr)
                researching = t->name.c_str();
        }
        sprintf (str, "%s", researching);
    }
    placeMark4(10,-110,7*3,"assets/assets/status/science_25.png");
    drawString(30,-120,1,str,0.2f);

    sprintf (str, "%d",factions[coordinator.v_f_id]->coins);
    placeMark4(10,-140,7*3,"assets/assets/city/gold.png");
    drawString(30,-150,1,str,0.2f);


    if (coordinator.a_u_id != CONTROLLING_NONE && units.find(coordinator.a_u_id) != units.end())
    {
        sprintf (str, "(%s)",units[coordinator.a_u_id]->name);
        drawString(0,-180,1,str,0.2f);

        sprintf (str, "(%d, %d)",units[coordinator.a_u_id]->latitude,units[coordinator.a_u_id]->longitude);
        drawString(0,-210,1,str,0.2f);
    }

    if (controller.query.active)
        drawDialog(controller.query);

    if (controller.isTeletype())
    {
        sprintf (str, ">>>%s",controller.str.c_str());
        drawString(0,-650,1,str,0.1f,0.0f,1.0f,0.0f);
    }


    // @NOTE: bunmei counts 1000 DRAWN frames before trimming the board (~17 s at 60 fps);
    //   bunmei2 draws thousands of fps, so it counts bunmei frames (BUNMEI_FPS) in time instead.
    static double mbrefresher = 1000;
    static double last = -1;
    double now = glfwGetTime();
    if (last < 0) last = now;
    double elapsed = (now-last)*BUNMEI_FPS;
    last = now;

    // Message board
    if (messages.size()>0)
    {
        int msgonboard=0;
        for(size_t i=0;i<messages.size();i++)
        {
            if (messages[i].faction == coordinator.v_f_id || messages[i].faction == -1)
            {
                std::string line = messages[i].msg;
                if (msgonboard==0)
                    drawString(0,-700-msgonboard*25,1,(char*)line.c_str(),0.1f,1.0f,1.0f,0.0f);
                else
                    drawString(0,-700-msgonboard*25,1,(char*)line.c_str(),0.1f);
                msgonboard++;
            }
        }

        mbrefresher -= elapsed;
        if (mbrefresher<=0)
        {
            while (messages.size()>5)
            {
                Message ms = messages.back();
                if (ms.year==0)
                {
                    ms.year = year;
                }
                //msgboardfile << ms.faction <<  "|" << ms.timer << ":" << ms.msg <<  std::endl ;
                //msgboardfile.flush();

                messages.pop_back();
                mbrefresher = 1000;
            }
        }

    }

    flushScreenSprites();
}
