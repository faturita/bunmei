/* bunmei2.cpp -- the game's main (bunmei's bunmei.cpp): window, input, drawing, and update().
 *
 * @NOTE: Same split as bunmei.  The engine (gamekernel.cpp, mapgen.cpp, ...) has no graphics;
 *   this file owns the window and calls the engine through setupWorldModelling() and a 20 ms
 *   worldStep() timer.  The testcase build links this same file with tests/tester.cpp in
 *   place of gamekernel.cpp; simulate.cpp is the headless main.
 *
 * Usage: ./bunmei2 [-d] [-nointro] [-test] [-mute] [-nofog] [-civs N] [-faction Name] [-mapsize N] [-seed S] [-zoom Z] [-mapoffset L] [-shot file.ppm]
 *                  [-loadgame saves/file.sav] [-loadmap [file.map]] [-record]
 *   -d opens a 1200x800 window; without it the game starts full screen (same as bunmei).
 *   Mouse and keys are bunmei's (usercontrols.cpp): left click centres there and selects your
 *   unit on that tile, shift+left click zooms in, right click zooms out, ctrl+left click shows the
 *   tile info box (tileinfoui.cpp, debugging).  Keys: a/d/w/s and
 *   q/e/z/c move the active unit, Tab next unit, F fortify, S sentry, B board a ship in port, space ends your turn,
 *   p auto end of turn on/off, C centre on the active unit, f/g shift the map sideways, l land
 *   ownership, ! map view, Q quits.  bunmei2 only: +/- zoom, arrows pan.
 *   -mute turns the sound off (as bunmei).
 *   -civs N loads N civilizations (2..18, all by default); -faction Name is the one the human plays.
 *   The game opens on the intro (view 5); '!' goes to the map (view 1), -nointro (or -test) skips it.
 *   -nofog: every faction has the whole map explored from the start (as bunmei).
 *   -mapoffset starts with the watching faction's map already shifted L longitudes (as pressing 'f' L times).
 *   -shot renders one frame, saves it as a PPM and exits (for automated checks).
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>
#include <math.h>
#include <vector>
#include <queue>
#include <string>
#include <unordered_map>

#include "glheaders.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "commandline.h"
#include "openglutils.h"
#include "math/yamathutil.h"
#include "mapgen.h"
#include "gamekernel.h"
#include "engine.h"
#include "automation.h"
#include "ai.h"
#include "opus5_5.h"
#include "Faction.h"
#include "coordinator.h"
#include "units/Unit.h"
#include "messages.h"
#include "maprenderer.h"
#include "mapcamera.h"
#include "usercontrols.h"
#include "hud.h"
#include "intro.h"
#include "diplomacy.h"
#include "dee.h"
#include "City.h"
#include "cityscreenui.h"
#include "commerceui.h"
#include "marketui.h"
#include "infoui.h"
#include "savegame.h"
#include <sys/stat.h>
#include "technologies.h"
#include "sounds/sounds.h"

// Logical screen, same as bunmei: at mapzoom 1 one tile is 16 of these units.
#define SCREEN_WIDTH 1200
#define SCREEN_HEIGHT 800

// =====================================================================================
// SHARED GLOBALS.  The only global variables other modules reach with `extern`.
// @NOTE: simulate.cpp defines the same block (it is the other main); the testcase build links
//   this file, so it uses these.  Anything shared that is not in this block is a mistake.
// =====================================================================================

// ---- The model: the state of the world --------------------------------------------
Map map;                                                    // The world (mapgen.cpp, renderer, testcases).
std::unordered_map<int, std::string> tiles;                 // code/bioma/resource -> sprite file (mapgen.cpp, renderer).
Factions factions;                                          // The live civilizations, in turn order (gamekernel.cpp).
Coordinator coordinator;                                    // Who plays (a_f_id) and who watches (v_f_id) (gamekernel.cpp).
std::unordered_map<int,std::queue<std::string>> citynames;  // City names per civilization, from initNaming() (gamekernel.cpp).
std::unordered_map<int, City*> cities;                      // Every city, by id (City.h, engine.cpp).
std::unordered_map<int, Unit*> units;                       // Every unit of every faction, by unit id (engine.cpp, renderer).
std::vector<Message> messages;               // The message board, newest first (messages.cpp, hud.cpp).
DiplomacyTable diplomacy;                                   // The relation of every pair of factions (diplomacy.h, engine.cpp).
DependencyEvaluationEngine dee;                             // Dependency codes per world/faction/city (dee.h).
TechTree techtree;                                          // One tech graph per faction (technologies.h).
int year;                                                   // Current year, -4000 at the start (gamekernel.cpp, tester.cpp).

// ---- Options: set once from the command line in main() ----------------------------
int mapsize;                // -mapsize N: MAPDIMENSIONS preset (gamekernel.cpp).
int numCivs;                // -civs N: civilizations to load, -1 = all (gamekernel.cpp).
int selectedFaction;        // -faction Name: table row the human plays, -1 = none (gamekernel.cpp).
bool mute;                  // -mute: no sound (sounds.cpp).
bool loadgame = false;      // -loadgame <file>: restore a savegame (gamekernel.cpp:loadWorldModelling()).
char filegame[256] = "";    // Its file name.
bool preloadmap = false;    // -loadmap [file]: start on a saved map (gamekernel.cpp:initMap()).
char mapfile[256] = "saved_map.dat";    // Which map (bunmei: always saved_map.dat).
bool record = false;        // -record: every processed CommandOrder goes to the match log (engine.cpp).
char matchlog[256] = "saves/match.log"; // The match log.
bool autoEndOfTurn = true;          // 'p': end a faction's turn by itself when its units have no moves left (update()).
bool switchVisibleFaction = false;  // The screen follows the faction whose turn it is (update()).
bool deferWelcome = false;          // The intro is on: welcome messages and song wait for '!' (usercontrols.cpp).
Controller controller;              // Keys/mouse registers, the active view, 'l' (usercontrols.cpp, update()).

// @NOTE: Shared, but defined in their own modules (tables, not state): productionrates and movementcosts (tiles.cpp),
//   resourcesxbioma (mapgen.cpp, used only there), dout (profiling.cpp).

// =====================================================================================
// Local state of this file only (static): the screen, the camera and the view.
// =====================================================================================
static float width = SCREEN_WIDTH;
static float height = SCREEN_HEIGHT;
static float mapzoom = 1;
static float cx = 0, cy = 0;            // Camera centre, world pixels (0,0 = map centre).
static GLFWwindow *window = NULL;       // For the mouse: window pixels -> world pixels.

// @NOTE: The active screen is controller.view, bunmei's numbers: 1 = map, 2 = city screen, 3 = information,
//   4 = commerce, 5 = intro, 7 = market.

// -nofog: every faction sees the whole map from the start (bunmei's nofog).
static bool nofog = false;

// As bunmei's drawUnitsAndCities(): the screen offset is the WATCHING faction's
// (Faction::mapoffset, shifted with 'f'/'g'), put into the model every frame.
static void setMapCenter()
{
    // @NOTE: A testcase may run with no factions: then there is no offset.
    if (!factions.has(coordinator.v_f_id)) { map.setCenter(0, 0); return; }

    // @NOTE: bunmei's vertical offset ('y'/'h', Faction::vmapoffset) is not ported: the renderer
    //   cannot draw a latitude offset (pole flip), so it must stay 0.
    assert(factions[coordinator.v_f_id]->vmapoffset == 0);
    map.setCenter(factions[coordinator.v_f_id]->vmapoffset,factions[coordinator.v_f_id]->mapoffset);
}

static bool mapFitsScreen()
{
    return width/mapzoom >= (map.maxlon-map.minlon)*TILE_SIZE && height/mapzoom >= (map.maxlat-map.minlat)*TILE_SIZE;
}

// ---- The camera: bunmei's map.cpp functions (mapcamera.h), used by usercontrols.cpp ----

// Same limits as bunmei's zoommapin()/zoommapout().
void zoommapin()
{
    if (mapzoom < 11)
        mapzoom=mapzoom*2;
}

void zoommapout()
{
    // Do not zoom out beyond the level where the whole map already covers the screen.
    if (mapFitsScreen())
        return;

    mapzoom=mapzoom/2;
}

void resetzoom()
{
    mapzoom = 2;
}

// Window pixel x,y (a click) becomes the camera centre, in world pixels.
void centermap(int x, int y)
{
    int ww, wh;
    glfwGetWindowSize(window, &ww, &wh);
    cx = cx + (float)(x/(double)ww - 0.5)*width/mapzoom;
    cy = cy + (float)(y/(double)wh - 0.5)*height/mapzoom;
}

// SCREEN tile lat,lon at the centre (tile (lat,lon) is centred at (lon*16, lat*16)).
void centermapinmap(int lat, int lon)
{
    cx = lon*TILE_SIZE;
    cy = lat*TILE_SIZE;
}

// Centre the map on the active unit when a directly controlled faction activates a unit
// outside the current zooming view, keeping the current mapzoom.
void ensureActiveUnitInView()
{
    if (controller.view != 1) return;
    if (!factions.has(coordinator.a_f_id) || factions[coordinator.a_f_id]->autoPlayer) return;
    auto it = units.find(coordinator.a_u_id);
    if (it == units.end()) return;
    if (mapFitsScreen()) return;

    setMapCenter();
    MapScreenCoordinate c = map.worldToMap(coordinate(it->second->latitude, it->second->longitude));

    float mapWidth = (map.maxlon - map.minlon) * TILE_SIZE;
    float dx = fmodf(c.lon * TILE_SIZE - cx + mapWidth * 1.5f, mapWidth) - mapWidth / 2;
    float dy = c.lat * TILE_SIZE - cy;

    float halfW = (width / mapzoom) / 2.0f - TILE_SIZE / 2.0f;
    float halfH = (height / mapzoom) / 2.0f - TILE_SIZE / 2.0f;

    if (fabsf(dx) > halfW || fabsf(dy) > halfH)
        centermapinmap(c.lat, c.lon);
}

// Returns the World Model Lat,Lon of the current center of the screen (this can be compared to the locations of units and cities)
coordinate getCurrentCenter()
{
    int lon = (int)floorf((cx + TILE_SIZE/2)/TILE_SIZE);
    int lat = (int)floorf((cy + TILE_SIZE/2)/TILE_SIZE);
    return map.mapToWorld(MapScreenCoordinate(lat,lon));
}

// REAL lat,lon of the tile under the window pixel x,y, without moving the camera (centermap()
// + getCurrentCenter() without touching cx,cy).
coordinate getTileAt(int x, int y)
{
    int ww, wh;
    glfwGetWindowSize(window, &ww, &wh);
    float wx = cx + (float)(x/(double)ww - 0.5)*width/mapzoom;
    float wy = cy + (float)(y/(double)wh - 0.5)*height/mapzoom;
    int lon = (int)floorf((wx + TILE_SIZE/2)/TILE_SIZE);
    int lat = (int)floorf((wy + TILE_SIZE/2)/TILE_SIZE);
    return map.mapToWorld(MapScreenCoordinate(lat,lon));
}

void offsetFromTile(int x, int y, int lat, int lon, float &dx, float &dy)
{
    int ww, wh;
    glfwGetWindowSize(window, &ww, &wh);
    float wx = cx + (float)(x/(double)ww - 0.5)*width/mapzoom;
    float wy = cy + (float)(y/(double)wh - 0.5)*height/mapzoom;

    MapScreenCoordinate s = map.worldToMap(coordinate(lat,lon));
    float mapWidth = (map.maxlon-map.minlon)*TILE_SIZE;
    dx = fmodf(wx - s.lon*TILE_SIZE + mapWidth*1.5f, mapWidth) - mapWidth/2;
    dy = wy - s.lat*TILE_SIZE;
}

// ---- GLFW callbacks: bunmei's GLUT ones are in usercontrols.cpp ----

static void mouseButtonCallback(GLFWwindow *window, int button, int action, int mods)
{
    double mx, my;
    glfwGetCursorPos(window, &mx, &my);
    processMouse(button, action, mods, (int)mx, (int)my);
}

// GLFW gives the non-printable keys here: the ones bunmei's handleKeypress() knows by their
// ASCII code are passed on, and the arrows and +/- are bunmei2's own camera keys.
static void keyCallback(GLFWwindow *window, int key, int, int action, int)
{
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;

    // GLUT delivered Enter as 13 and Backspace as 127 to the keyboard function (the teletype reads them).
    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) { handleKeypress(13, 0, 0); return; }
    if (key == GLFW_KEY_BACKSPACE) { handleKeypress(127, 0, 0); return; }

    float step = 4*TILE_SIZE/mapzoom;
    switch (key)
    {
        case GLFW_KEY_ESCAPE: handleKeypress(27, 0, 0); break;
        case GLFW_KEY_TAB: handleKeypress(9, 0, 0); break;
    }

    // @NOTE: The zoom and pan keys are bunmei2's (bunmei zooms with the mouse): while typing in the
    //   teletype '-' and '=' are text, not zoom.
    if (controller.isTeletype()) return;

    switch (key)
    {
        case GLFW_KEY_EQUAL:
        case GLFW_KEY_KP_ADD: zoommapin(); break;
        case GLFW_KEY_MINUS:
        case GLFW_KEY_KP_SUBTRACT: zoommapout(); break;
        case GLFW_KEY_LEFT:  cx -= step; break;
        case GLFW_KEY_RIGHT: cx += step; break;
        case GLFW_KEY_UP:    cy -= step; break;
        case GLFW_KEY_DOWN:  cy += step; break;
    }
}

// Printable keys (case sensitive, as GLUT's keyboard callback): bunmei's handleKeypress().
static void charCallback(GLFWwindow *, unsigned int codepoint)
{
    if (codepoint < 128)
        handleKeypress((unsigned char)codepoint, 0, 0);
}

// Dump the current framebuffer as a binary PPM (top row first).
static void saveScreenshot(const char *filename, int fbw, int fbh)
{
    std::vector<unsigned char> pixels(fbw*fbh*3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, fbw, fbh, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    FILE *f = fopen(filename, "wb");
    if (!f) { printf("Cannot write %s\n", filename); return; }
    fprintf(f, "P6\n%d %d\n255\n", fbw, fbh);
    for (int y = fbh-1; y >= 0; y--)
        fwrite(&pixels[y*fbw*3], 1, fbw*3, f);
    fclose(f);
    printf("Screenshot saved to %s\n", filename);
}

// Same as bunmei.cpp: build the world, then fill it (new game) or restore it (saved game).
void setupWorldModelling()
{
    initMap();

    if (loadgame)
        loadWorldModelling();
    else
        initWorldModelling();

    updateFogOfWar();

    if (nofog)
        noFogForAll();

    // @NOTE: The world as this run starts it, before any command: saves/initmatch.sav plus the
    // commands in saves/match.log (also started over every run) replay the whole match.
    savegame("initmatch.sav");
}

// Convert user movements into unit movement attempts (bunmei.cpp's adjustMovements()).
void adjustMovements()
{
    if ( (coordinator.a_u_id != CONTROLLING_NONE) && units.find(coordinator.a_u_id) != units.end() && (controller.registers.pitch!=0 || controller.registers.roll !=0) )
    {
        // Receives World Model latitude and longitude (contained in the unit)
        int lon = units[coordinator.a_u_id]->longitude;
        int lat = units[coordinator.a_u_id]->latitude;

        // Affect the coordinates according to the desired movement (spheroid step: the pole and the seam).
        coordinate s = map.worldStep(lat,lon,controller.registers.pitch,controller.registers.roll);
        lat = s.lat;
        lon = s.lon;

        CommandOrder co;
        co.command = Command::MoveUnitTo;
        co.parameters.spawnid = units[coordinator.a_u_id]->id;
        co.parameters.factionid = units[coordinator.a_u_id]->faction;
        co.parameters.latitude = lat;
        co.parameters.longitude = lon;
        coordinator.push(co);

        // Reset the controller registers to avoid moving again in the same direction.
        controller.registers.pitch= controller.registers.roll = 0;    
        
    }  

    if ( (controller.registers.yaw !=0) )
    {
        factions[coordinator.a_f_id]->mapoffset += controller.registers.yaw;
        controller.registers.yaw = 0;
    }   
    
    // @TODO: registers.precesion -> Faction::vmapoffset ('y'/'h', not ported: setMapCenter() asserts it is 0).
}

// The next faction's turn starts (bunmei.cpp's switchFaction()).
void switchFaction()
{
    controller.reset();
    setUpFaction();  

    // Autoplayer
    if (factions[coordinator.a_f_id]->autoPlayer)
    {
        miraPlayerTurn();
    }

    // @NOTE: Forcing the map centering only for the user player, not for the AI players.
    if (!(factions[coordinator.a_f_id]->autoPlayer))
        if (units.find(coordinator.a_u_id)!=units.end())
        {
            map.setCenter(factions[coordinator.a_f_id]->vmapoffset,factions[coordinator.a_f_id]->mapoffset);
            MapScreenCoordinate c = map.worldToMap(coordinate(units[coordinator.a_u_id]->latitude,units[coordinator.a_u_id]->longitude));
            centermapinmap(c.lat, c.lon);
            resetzoom();
        }  
       
}

// Update GAME Model.  Called by worldStep() every 20 ms (bunmei's glutTimerFunc).
void update(int value)
{
    // Derive the control to the correct object
    if (controller.isInterrupted())
    {
        exit(0);
    }

    int prevActiveUnit = coordinator.a_u_id;

    cleanUnits();

    reSetCities();

    processGoTo();

    processWork();

    // Autoplayer
    if (factions[coordinator.a_f_id]->autoPlayer)
    {
        miraPlayerMoveUnits();
    }

    adjustMovements();

    int playing = coordinator.a_f_id;
    processCommandOrders();

    // The faction that was playing is lost and removed: the turn is of another one now.
    if (coordinator.a_f_id != playing && factions[coordinator.a_f_id]->autoPlayer)
    {
        miraPlayerTurn();
        processCommandOrders();
    }

    if (coordinator.a_u_id != prevActiveUnit)
        ensureActiveUnitInView();

    if (autoEndOfTurn && noMoreMovementsLeft(coordinator.a_f_id))
    {
        coordinator.endofturn = true;
    }

    if (coordinator.endofturn)
    {
        coordinator.endofturn=false;
        factions[coordinator.a_f_id]->done();

        if (factions.next(coordinator.a_f_id) != -1)
        {
            coordinator.a_f_id = factions.next(coordinator.a_f_id);

            if (switchVisibleFaction)
                coordinator.v_f_id = coordinator.a_f_id;

            switchFaction();

        }

    }

    if (endOfTurnForAllFactions())
    {
        // Everybody played their turn, end of year, and start it over.....
        endOfYear();
        coordinator.a_f_id = factions.first();     // Restart the turn from the first faction.
        
        switchFaction();
    }
}

int main(int argc, char *argv[])
{
    // Same seeding as bunmei: -seed makes the run repeatable, otherwise the clock.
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

    // -faction <name>: the civilization the human plays (the name in engine.cpp's table).
    selectedFaction = -1;
    if (isPresentCommandLineParameter(argc,argv,"-faction"))
    {
        selectedFaction = findFactionDefinition(getCommandLineParameter(argc,argv,"-faction"));
        if (selectedFaction < 0)
        {
            printf("Unknown -faction. Choose one of:");
            for (int d = 0; d < numberOfFactionDefinitions(); d++)
                printf(" %s", factionDefinitionName(d));
            printf("\n");
            exit(1);
        }
    }

    numCivs = getDefaultedIntCommandLineParameter(argc,argv,"-civs",-1);
    char *shotfile = getCommandLineParameter(argc, argv, "-shot");
    mute = isPresentCommandLineParameter(argc, argv, "-mute");
    nofog = isPresentCommandLineParameter(argc,argv,"-nofog");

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

    if( !glfwInit() )
    {
        fprintf( stderr, "Failed to initialize GLFW\n" );
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); // We want OpenGL 3.3
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // To make MacOS happy
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // We don't want the old OpenGL

    // Same as bunmei: -d opens a 1200x800 window, otherwise full screen on the primary monitor.
    // @NOTE: The 1200x800 logical screen is stretched to whatever size the window has (as bunmei).
    if (isPresentCommandLineParameter(argc, argv, "-d"))
        window = glfwCreateWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bunmei", NULL, NULL);
    else
    {
        GLFWmonitor *primary = glfwGetPrimaryMonitor();
        const GLFWvidmode *mode = glfwGetVideoMode(primary);
        printf("Screen size: %dx%d\n", mode->width, mode->height);
        window = glfwCreateWindow(mode->width, mode->height, "Bunmei", primary, NULL);
    }
    if( window == NULL ){
        fprintf( stderr, "Failed to open GLFW window.\n" );
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);    // No vsync: let the FPS counter show what the renderer can do.
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetCharCallback(window, charCallback);

    printf("OpenGL %s, GLSL %s, %s\n", glGetString(GL_VERSION), glGetString(GL_SHADING_LANGUAGE_VERSION), glGetString(GL_RENDERER));

    deferWelcome = !isPresentCommandLineParameter(argc, argv, "-nointro") && !isPresentCommandLineParameter(argc, argv, "-test");
    setupWorldModelling();
    initMapRenderer();
    buildMapMesh();

    // -mapoffset L: the watching faction starts with its map already shifted (bunmei2 only, for -shot).
    if (factions.has(coordinator.v_f_id) && isPresentCommandLineParameter(argc, argv, "-mapoffset"))
        factions[coordinator.v_f_id]->mapoffset = getDefaultedIntCommandLineParameter(argc, argv, "-mapoffset", 0);

    // Start with the whole map on screen (mapsize N covers the screen at its defaultzoom).
    mapzoom = getMapDimension(mapsize).defaultzoom;

    // As bunmei's initWorldModelling(): a new game opens at mapzoom 2 (mapzoom = 1, then
    // zoommapin()), centred on the active unit (centermapinmap).  Without units, the whole map.
    if (units.find(coordinator.a_u_id) != units.end())
    {
        setMapCenter();
        MapScreenCoordinate c = map.worldToMap(coordinate(units[coordinator.a_u_id]->latitude, units[coordinator.a_u_id]->longitude));
        cx = c.lon*TILE_SIZE;
        cy = c.lat*TILE_SIZE;
        mapzoom = 1;
        zoommapin();
    }
    if (isPresentCommandLineParameter(argc, argv, "-zoom"))
        mapzoom = atof(getCommandLineParameter(argc, argv, "-zoom"));

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);

    initSound();

    // As bunmei: open on the intro, with its song, unless -nointro or -test.
    if (!isPresentCommandLineParameter(argc, argv, "-nointro") && !isPresentCommandLineParameter(argc, argv, "-test"))
    {
        initIntro();
        intro();
        controller.view = 5;
    }
    double introStart = glfwGetTime();

    float fps = 0;
    unsigned long frames = 0;
    float mapWidth = (map.maxlon-map.minlon)*TILE_SIZE;

    // bunmei: glutTimerFunc(25, worldStep) first, then update() re-arms it every 20 ms.
    double nextStep = glfwGetTime() + 0.025;

    do {
        if (glfwGetTime() >= nextStep)
        {
            worldStep(0);
            nextStep = glfwGetTime() + 0.020;
        }

        // Fog and ownership as the renderer shows them: a no-op unless the model, the watching
        // faction or 'l' changed (mapcell::revision).
        refreshMapOverlays(controller.showLandOwnership);

        // @NOTE: As bunmei's drawUnitsAndCities(), the offset goes into the model every frame.
        setMapCenter();

        // Lock the camera to the map centre when the whole map fits in the viewport (bunmei).
        if (mapFitsScreen()) { cx = 0; cy = 0; }

        // The map wraps east-west: keep the camera within one map width of the centre.
        cx = fmodf(cx + mapWidth*1.5f, mapWidth) - mapWidth/2;

        int fbw, fbh;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        glViewport(0, 0, fbw, fbh);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        switch (controller.view)
        {
            case 1:
            {
                // Ortho camera with y growing downwards (south), same as bunmei's glOrtho.
                float xsize = width/mapzoom;
                float ysize = height/mapzoom;
                glm::mat4 vp = glm::ortho(cx-xsize/2, cx+xsize/2, cy+ysize/2, cy-ysize/2, -1.0f, 1.0f);

                drawMap(vp, cx-xsize/2, cx+xsize/2);
                drawUnits(vp, cx-xsize/2, cx+xsize/2);
                drawHUD();          // As bunmei's drawScene(): the HUD over the map views.
                break;
            }
            case 2:
            {
                // The city screen: the map and its units, then the screen over them in map space,
                // around the city (bunmei's drawMap() -> openCityScreen()), then the HUD.
                float xsize = width/mapzoom;
                float ysize = height/mapzoom;
                glm::mat4 vp = glm::ortho(cx-xsize/2, cx+xsize/2, cy+ysize/2, cy-ysize/2, -1.0f, 1.0f);

                drawMap(vp, cx-xsize/2, cx+xsize/2);
                drawUnits(vp, cx-xsize/2, cx+xsize/2);
                auto cityIt = cities.find(controller.cityid);
                if (cityIt != cities.end())
                {
                    drawCityScreen(cityIt->second->latitude, cityIt->second->longitude, cityIt->second);
                    drawMapScreen(vp, cx-xsize/2, cx+xsize/2);
                }
                else
                    controller.view = 1;        // The city is gone (abandoned).
                drawHUD();
                break;
            }
            case 4:
            {
                // The commerce screen: as the city screen (bunmei's drawMap() -> openCommerceScreen(),
                // which also centres the camera on the traded city).
                openCommerceScreen();
                float xsize = width/mapzoom;
                float ysize = height/mapzoom;
                glm::mat4 vp = glm::ortho(cx-xsize/2, cx+xsize/2, cy+ysize/2, cy-ysize/2, -1.0f, 1.0f);

                drawMap(vp, cx-xsize/2, cx+xsize/2);
                drawUnits(vp, cx-xsize/2, cx+xsize/2);
                drawMapScreen(vp, cx-xsize/2, cx+xsize/2);
                drawHUD();
                break;
            }
            case 3:
                drawInfoScreen();           // bunmei: the information screen alone, no map.
                break;
            case 7:
                drawMarketScreen();         // bunmei: the market alone, no map.
                break;
            case 8:
                drawMarketResourceScreen(); // the cities holding the resource clicked in the market.
                break;
            case 5:
                // @NOTE: -shot freezes the intro at 8 s, when everything is already on screen.
                drawIntro(shotfile ? 8.0f : (float)(glfwGetTime()-introStart), fbw, fbh);
                break;
        }

        if (shotfile)
        {
            saveScreenshot(shotfile, fbw, fbh);
            break;
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        fps = getTimedFPS(fps, ++frames);
        if (frames % 60 == 0)
        {
            char title[128];
            snprintf(title, sizeof(title), "Bunmei - %.0f fps - mapzoom %g", fps, mapzoom);
            glfwSetWindowTitle(window, title);
        }
        //if (frames % 1000 == 0) { printf("%.0f fps\n", fps); fflush(stdout); }

    } while (glfwWindowShouldClose(window) == 0);

    glfwTerminate();
    return 0;
}
