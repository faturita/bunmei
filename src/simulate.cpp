/* simulate.cpp -- the headless main (bunmei's simulate.cpp): the same engine, no window, no sound.
 *
 * @NOTE: Links the shared engine (SCS in the Makefile) plus gamekernel.cpp, so it runs exactly the
 *   same world generation and the same turn as the game.  It must never link OpenGL, GLFW or STK.
 *
 * Usage: ./simulate [-seed S] [-mapsize N] [-civs N] [-stats] [-versus]
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <queue>
#include <string>
#include <unordered_map>

#include "gamekernel.h"
#include "mapgen.h"
#include "engine.h"
#include "automation.h"
//#include "ai.h"
#include "opus5_5.h"
#include "faturita.h"
#include "savegame.h"
#include <sys/stat.h>
#include <iostream>
#include "Faction.h"
#include "coordinator.h"
#include "units/Unit.h"
#include "messages.h"
#include "diplomacy.h"
#include "dee.h"
#include "codes.h"
#include <algorithm>
#include "City.h"
#include "technologies.h"
#include "usercontrols.h"
#include "commandline.h"
#include "math/yamathutil.h"

// =====================================================================================
// SHARED GLOBALS.  The same block as bunmei2.cpp: this is the other main.
// =====================================================================================

// ---- The model: the state of the world --------------------------------------------
Map map;
std::unordered_map<int, std::string> tiles;
Factions factions;
Coordinator coordinator;
std::unordered_map<int,std::queue<std::string>> citynames;
std::unordered_map<int, City*> cities;
std::unordered_map<int, Unit*> units;
std::vector<Message> messages;
DiplomacyTable diplomacy;
DependencyEvaluationEngine dee;
TechTree techtree;
int year;

// ---- Options ------------------------------------------------------------------------
int mapsize;                // -mapsize N
int numCivs;                // -civs N, -1 = all
int selectedFaction = -1;   // Nobody is at a keyboard: every faction is an autoPlayer (see main).
bool mute = false;
bool loadgame = false;      // -loadgame <file>: restore a savegame (gamekernel.cpp:loadWorldModelling()).
char filegame[256] = "";    // Its file name.
bool preloadmap = false;    // -loadmap [file]: start on a saved map (gamekernel.cpp:initMap()).
char mapfile[256] = "saved_map.dat";    // Which map (bunmei: always saved_map.dat).
bool record = false;        // -record: every processed CommandOrder goes to the match log (engine.cpp).
char matchlog[256] = "saves/match.log"; // The match log.
bool autoEndOfTurn = true;
bool switchVisibleFaction = false;
bool deferWelcome = false;
Controller controller;       // engine.cpp:checkUnitMeetings() raises its dialog (controller.query), as in bunmei; nobody answers it here.

// ---------------------------------------------------------------------------------------
// The graphics/sound boundary, as in bunmei: symbols the engine references but only a screen
// or speakers can implement are defined here as empty LINK-TIME stubs (no virtual interface,
// so neither build pays for them).
// ---------------------------------------------------------------------------------------

// -- sounds.cpp: one anthem per faction (FactionDefinition::song) --------------------------
void vikings() {}   void romans() {}      void greeks() {}     void chinese() {}
void egyptians() {} void babylonians() {} void english() {}    void mongols() {}
void russians() {}  void zulus() {}       void germans() {}    void french() {}
void aztec() {}     void americans() {}   void indians() {}    void incan() {}
void japanese() {}  void spanish() {}
// -- One song per religion (religion.cpp) --------------------------------------------------
void dingir() {}    void hinduism() {}    void buddhism() {}   void judaism() {}
void christianity() {}  void islam() {}   void confucianism() {}
void win() {}  void lose() {}  void sink() {}  void march() {}   // The combat sounds (engine.cpp:attack/captureCity).
void built() {}     // The "city has built something" sound (engine.cpp:endOfYear).
void discovery() {} // The "new technology" sound (engine.cpp:endOfYear).
void blocked() {}   // The "cannot move there" sound (engine.cpp:moveForward/moveUnit).
void peace() {}     void war() {}         // The diplomacy sounds (engine.cpp: first contact, SetDiplomacyOrder).

// -stats: one line per faction every 100 years (and at the end), to compare AIs.
// @NOTE: Off by default, so the plain output (and its md5 references) does not change.
bool printStats = false;
void statsLine()
{
    for (Faction* f : factions)
    {
        int ncities = 0, npop = 0, nunits = 0, ntechs = 0;
        int nhc = 0, nfood = 0, nreserve = 0, perk[3] = {0,0,0};    // headcount, food, food in reserves, cities per food perk
        for (auto& [cid, c] : cities)
            if (c->faction == f->id)
            {
                ncities++; npop += c->getCityPop();
                nhc += c->getHeadCount();
                nfood += c->resources[FOOD];
                nreserve += std::min(std::max(c->resources[FOOD], 0), c->getFoodReserve());
                int k = 0;
                for (int code : { HALF_POPULATION_CODE_1, HALF_POPULATION_CODE_2, HALF_POPULATION_CODE_3 })
                    perk[k++] += dee.verifyDep(cityContext(c->id), code) ? 1 : 0;
            }
        for (auto& [uid, u] : units)
            if (u->faction == f->id) nunits++;
        for (int t : techtree.graph(f->id).getTechIds())
            if (techtree.graph(f->id).isDiscovered(t)) ntechs++;
        // @NOTE: New columns go at the END: tools/aistats.sh reads the first ones by position.
        printf("STATS year %d faction %d %s cities %d pop %d units %d techs %d hc %d food %d reserve %d granary %d supermarket %d hospital %d\n",
               year, f->id, f->name, ncities, npop, nunits, ntechs, nhc, nfood, nreserve, perk[0], perk[1], perk[2]);
    }
}


// -versus: the factions with an odd id keep the old AI (ai.cpp), to play both in the same world.
bool versus = false;
static bool oldAI(int f) { return versus && f % 2 == 1; }
static void playerTurn() { if (oldAI(coordinator.a_f_id)) faturitaPlayerTurn(); else miraPlayerTurn(); }

// The turn.  Same place as bunmei's simulate.cpp:update(), without drawing.
void update(int value)
{
    // @NOTE: bunmei2 only.  Nothing draws here, and Unit::animate() is called by the renderer: a
    //   unit killed in battle never ended its death animation, was never deleted and kept its
    //   faction's turn open forever (the AI stalled at -3998).  One animation step per tick.
    for (auto& [k,u] : units)
        u->animate();

    cleanUnits();

    reSetCities();

    processGoTo();

    processWork();

    // Autoplayer
    if (factions[coordinator.a_f_id]->autoPlayer)
    {
        printf("Autoplayer for faction %d - %s\n", coordinator.a_f_id, factions[coordinator.a_f_id]->name);
        if (oldAI(coordinator.a_f_id)) faturitaPlayerMoveUnits(); else miraPlayerMoveUnits();
    }

    int playing = coordinator.a_f_id;
    processCommandOrders();

    // The faction that was playing is lost and removed: the turn is of another one now.
    if (coordinator.a_f_id != playing && factions[coordinator.a_f_id]->autoPlayer)
    {
        playerTurn();
        processCommandOrders();
    }

    // @NOTE: Remove me if you want to wait until the user press the space bar to move ahead the end of turn.
    if (autoEndOfTurn && noMoreMovementsLeft(coordinator.a_f_id))
    {
        printf ("End of turn for faction %d - %s\n", coordinator.a_f_id, factions[coordinator.a_f_id]->name);
        coordinator.endofturn = true;
    }

    if (coordinator.endofturn)
    {
        coordinator.endofturn=false;
        factions[coordinator.a_f_id]->done();

        printf("Faction %d - %s has finished its turn.\n", coordinator.a_f_id, factions[coordinator.a_f_id]->name);

        if (factions.next(coordinator.a_f_id) != -1)
        {
            coordinator.a_f_id = factions.next(coordinator.a_f_id);

            if (switchVisibleFaction)
                coordinator.v_f_id = coordinator.a_f_id;

            setUpFaction();  
            
            // Autoplayer
            if (factions[coordinator.a_f_id]->autoPlayer)
            {
                playerTurn();
            }
        }

    }    

    if (endOfTurnForAllFactions())
    {
        printf ("All factions have finished their turn, end of year %d.\n", year);
        // Everybody played their turn, end of year, and start it over.....
        endOfYear();
        coordinator.a_f_id = factions.first();     // Restart the turn from the first faction.
        setUpFaction();

        // Autoplayer
        if (factions[coordinator.a_f_id]->autoPlayer)
        {
            playerTurn();
        }
    }
}

int main(int argc, char *argv[])
{
    if (isPresentCommandLineParameter(argc, argv, "-seed"))
    {
        int seed = getDefaultedIntCommandLineParameter(argc, argv, "-seed", 0);
        srand(seed);
        srand48(seed);
        setRandomSeed(seed);        // getRandomInteger uses its own <random> generator.
    }
    else
    {
        srand(time(NULL));
        srand48(time(NULL));
    }

    mapsize = getDefaultedIntCommandLineParameter(argc, argv, "-mapsize", DEFAULT_MAPSIZE);

    // @NOTE: bunmei's simulator hardcodes numCivs = 0 (clamped to 2); here -civs works as in the game.
    numCivs = getDefaultedIntCommandLineParameter(argc, argv, "-civs", -1);

    // -loadmap [file]: start on a saved map (bunmei: always saved_map.dat).  -loadgame <file>:
    // restore a savegame and its paired <file>.map.  -record: log every CommandOrder to saves/match.log.
    preloadmap = false;
    if (isPresentCommandLineParameter(argc,argv,"-loadmap"))
    {
        preloadmap = true;
        // @NOTE: bunmei2 only: an optional file after -loadmap (what /savemap writes, saves/<name>.map).
        char *m = getCommandLineParameter(argc,argv,"-loadmap");
        if (m != NULL && m[0] != '-' && m[0] != '\0')
            snprintf(mapfile, sizeof(mapfile), "%s", m);
    }

    loadgame = false;
    if (isPresentCommandLineParameter(argc,argv,"-loadgame"))
    {
        loadgame = true;
        char *g = getCommandLineParameter(argc,argv,"-loadgame");
        snprintf(filegame, sizeof(filegame), "%s", g ? g : "");
        struct stat buffer;
        if (stat(filegame, &buffer) != 0) {
            std::cerr << "Error: The file " << filegame << " does not exist." << std::endl;
            exit(1);
        }
    }

    record = isPresentCommandLineParameter(argc, argv, "-record");

    printStats = isPresentCommandLineParameter(argc, argv, "-stats");
    versus = isPresentCommandLineParameter(argc, argv, "-versus");

    // @FIXME: move to a better approach.  The idea is to assign the functions to particular implementations.
    //autoPlayerMoveUnits = faturitaPlayerMoveUnits;
    //autoPlayerCities = faturitaPlayerCities;
    //autoPlayerDiplomacy = faturitaPlayerDiplomacy;
    //autoPlayerTurn = faturitaPlayerTurn;

    initMap();

    printf("Map minlat %d maxlat %d minlon %d maxlon %d\n", map.minlat, map.maxlat, map.minlon, map.maxlon);

    if (loadgame)
        loadWorldModelling();
    else
        initWorldModelling();

    // Whatever the starting units can see (bunmei's simulate.cpp: after initUnits()).
    updateFogOfWar();

    // As bunmei: the simulator makes every faction an autoPlayer.
    for (Faction* faction : factions)
    {
        printf("Faction name %s Autoplayer %s\n", faction->name, faction->autoPlayer ? "true" : "false");
        if (faction)
            faction->autoPlayer = true;
    }

    // @NOTE: The world as this run starts it, before any command: saves/initmatch.sav plus the
    // commands in saves/match.log (also started over every run) replay the whole match.
    savegame("initmatch.sav");

    // At this point everything is set up.  Run years until 2000 AD, as bunmei does.
    bool wincondition = false;
    int ticks = 0;
    int lastYear = year - 1;

    // Safety valve from bunmei: only endOfYear() advances the year, and until factions end their
    // turns it never runs, so without this the loop would spin forever.
    // @NOTE: bunmei2: ticks WITHOUT A NEW YEAR, as the message says (bunmei counted every tick of
    //   the run).  With the AI playing a year takes ~80 ticks or more, and 200000 in total ran
    //   out around year -1500 on some seeds, which looked like a stall.
    const int MAX_TICKS = 200000;
    int stalled = 0;
    while (!wincondition)
    {
        ++ticks;
        if (year != lastYear) stalled = 0;
        if (++stalled > MAX_TICKS)
        {
            printf("Safety stop: %d ticks elapsed with year stuck at %d -- the game loop is not progressing (no units/cities to end a turn).\n", MAX_TICKS, year);
            break;
        }

        // @NOTE: bunmei prints the year on every tick; with no turn yet that would be 200000
        //   identical lines, so here it is printed only when it changes.
        if (year != lastYear)
        {
            printf("Year %d\n", year);
            lastYear = year;
            if (printStats && year % 100 == 0)
                statsLine();
        }

        update(ticks);

        if (year == 2000)
            break;
    }

    return 0;
}
