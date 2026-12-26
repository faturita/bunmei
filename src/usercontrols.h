#ifndef USERCONTROLS_H
#define USERCONTROLS_H
#include <assert.h>
#include <string>
#include <iostream>

#include "commandorder.h"
#include "dialog.h"

// bunmei's usercontrols.h.  @NOTE: No graphics in this header: the engine (engine.cpp) includes
//   it for CONTROLLING_NONE.  dialog.h is plain data too (the dialog's state; dialog.cpp draws it).

#define CONTROLLING_NONE (size_t)0

class Controller
{
public:

    int cityid = -1;

    // The Transport whose faction opened the current commerce screen (view == 4), set by
    // engine.cpp:engageTrade(). Buy/sell act on this unit, not coordinator.a_u_id (which
    // moves on once the transport has spent its move opening the market).
    int tradeunitid = -1;

    // The shippable resource whose holders the market's resource screen (view == 8) lists,
    // set by a click on its row in the market screen (view == 7).
    int marketresource = 0;

    // Index to Observable interfaces.
    int camera;

    // Which view mode is currently active.
    int view=1;

    struct controlregister registers;

    // Custom parameters that can be entered from controller.
    float param[10];

    bool pause=false;

    bool pp;

    bool finish=false;

    bool teletype=false;

    bool showLandOwnership = false;
    bool bcenterinmap = false;

    querydialog query;

    std::string str;

    float targetX, targetY, targetZ;

    int slider=0;

    void reset()
    {
        registers.roll=registers.pitch=registers.precesion=registers.bank=0;registers.yaw=0;
        registers.thrust=0;
    };

    void stabilize()
    {
        registers.roll=registers.pitch=registers.precesion=registers.bank=registers.yaw=0;
    }

    void interrupt()
    {
        finish=true;
    }

    bool isInterrupted()
    {
        return finish;
    };

    bool isTeletype()
    {
        return teletype;
    };

};


// bunmei's GLUT callbacks, fed by the GLFW callbacks in bunmei2.cpp.
// key: ASCII, as GLUT gave it (27 ESC, 9 Tab, 13 Enter, 127 Backspace).  x,y: window pixels.
void handleKeypress(unsigned char key, int x, int y);

// button/state/mods are GLFW's (GLFW_MOUSE_BUTTON_*, GLFW_PRESS/RELEASE, GLFW_MOD_SHIFT).
void processMouse(int button, int state, int mods, int x, int y);

#endif // USERCONTROLS_H
