#ifndef MAPRENDERER_H
#define MAPRENDERER_H

#include <glm/glm.hpp>
#include "glheaders.h"

// World space: one tile is TILE_SIZE pixels, tile (lat,lon) is centred at (lon*16, lat*16),
// y grows to the south.  Same layout as bunmei's placeTile().
#define TILE_SIZE 16

// The frame rate bunmei's per-frame counters (blinking, the message board) were tuned for:
// GLUT, about 60 fps with vsync (assumed, not measured).  bunmei2 counts them in time instead.
#define BUNMEI_FPS 60.0

void initMapRenderer();

// Turn the whole map into a static instance buffer (one draw call). Call again whenever
// the map changes.
void buildMapMesh();

// Draw the map with the given view-projection; viewMinX/viewMaxX is the visible world x
// range, used to pick which wrapped copies of the map are on screen.  fog=false shows every
// tile (the intro's globe); otherwise only what coordinator.v_f_id has explored.
void drawMap(const glm::mat4 &vp, float viewMinX, float viewMaxX, bool fog = true);

// Copy the model's fog of war (for coordinator.v_f_id) and land ownership into the renderer.
// Call after anything that may change them (every engine tick) and when 'l' toggles ownership.
void refreshMapOverlays(bool showLandOwnership);

// Draw every unit and city over the map (bunmei's drawUnitsAndCities()).  Same arguments as
// drawMap().  Rebuilt every frame: units move, the map does not.
void drawUnits(const glm::mat4 &vp, float viewMinX, float viewMaxX);

// ---- Sprites in map space for the city screen (bunmei draws it with the map's place()) ----
// x,y: centre in world pixels, REAL coordinates (tile (lat,lon) centred at (lon*16, lat*16)).
// Queued until drawMapScreen(), which draws them over the units, on every visible map copy.
void placeOnMap(float x, float y, int sizex, int sizey, const char *file);
// Same, with the key green repainted in red,green,blue (bunmei's tinted placeTile()).
void placeOnMap(float x, float y, int sizex, int sizey, const char *file, int red, int green, int blue);
// A solid box (bunmei's placeColorBar()), colour 0..1.
void placeColorBarOnMap(float x, float y, int sizex, int sizey, float r, float g, float b);
// bunmei's placeWord(): 8x16 bitmap letters drawn sizex x sizey, from tile column x, row y.
void placeWordOnMap(float x, float y, int sizex, int sizey, const char *word, int yoffset = 0);
void drawMapScreen(const glm::mat4 &vp, float viewMinX, float viewMaxX);

#endif // MAPRENDERER_H
