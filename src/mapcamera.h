#ifndef MAPCAMERA_H
#define MAPCAMERA_H

// The map camera: bunmei's map.cpp camera functions.  Defined in bunmei2.cpp, next to the
// camera state (cx, cy, mapzoom), and used by usercontrols.cpp.  Graphics side only.

#include <unordered_map>     // coordinate.h specializes std::hash
#include "coordinate.h"

void zoommapin();
void zoommapout();
void resetzoom();                           // mapzoom 2, the standard zoom (bunmei).
void centermap(int x, int y);               // Centre on the window pixel x,y (a mouse click).
void centermapinmap(int lat, int lon);      // Centre on SCREEN tile lat,lon.
void ensureActiveUnitInView();              // Centre on active unit if outside current zooming view.
coordinate getCurrentCenter();              // REAL lat,lon of the tile at the centre of the screen.
coordinate getTileAt(int x, int y);         // REAL lat,lon of the tile under the window pixel x,y; the camera stays.
// World pixels from the centre of REAL tile lat,lon to the window pixel x,y (a click), the
// east-west wrap folded in.  bunmei2 only: the city screen's clicks (bunmei's convertToMap()).
void offsetFromTile(int x, int y, int lat, int lon, float &dx, float &dy);

#endif // MAPCAMERA_H
