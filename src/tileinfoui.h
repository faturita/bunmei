#ifndef TILEINFOUI_H
#define TILEINFOUI_H

#include <unordered_map>     // coordinate.h specializes std::hash
#include "coordinate.h"

// Pop up the tile info box (Ctrl+click on the map): terrain, bioma, resources, improvements,
// ownership and culture share per faction of the REAL tile c.  A debugging aid.
void openTileInfo(coordinate c);

#endif // TILEINFOUI_H
