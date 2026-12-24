/* maprenderer.cpp -- draws bunmei's map with OpenGL 3.3 core.
 *
 * @NOTE: bunmei's drawMap() submitted one glBegin/glEnd quad per sprite per frame. Here the
 *   very same sprites (base terrain, bioma, coasts, resources, in that order) are packed ONCE
 *   into an instance buffer, and every terrain PNG is a layer of one texture array, so the
 *   whole map is one glDrawArraysInstanced call. Zoom and pan only change the VP uniform.
 *   Instances are drawn in buffer order, so the layering of bunmei's passes is kept.
 *   Units and cities are a second, small instance buffer refilled every frame (drawUnits()),
 *   with their own texture array and a shader that paints the faction colour.  The city screen
 *   is a third one, in map space too (drawMapScreen()).
 *   Land improvements (irrigation, mine, quarry, camp, derrick, plantation, roads, railroads)
 *   change during the game: they are a third, small instance buffer drawn right after the map,
 *   rebuilt only when the model changes (refreshMapOverlays()).
 */
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "maprenderer.h"
#include "shaderutils.h"
#include "openglutils.h"
#include "mapgen.h"
#include "tiles.h"
#include "Faction.h"
#include "coordinator.h"
#include "improvements.h"
#include "units/Unit.h"
#include "City.h"
#include "cityscreenui.h"

extern Factions factions;
extern Coordinator coordinator;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;

// The improvement sprites, as bunmei's map.cpp (filled by initImprovements() in initMapRenderer()).
std::unordered_map<int, Improvement*> improvements;

// vlat,vlon: the REAL tile whose fog of war shows or hides this sprite (bunmei's isVisible()
// check of each pass; for a coast fringe that is the land tile, not the ocean it is drawn on).
// su,sv: the part of the layer that is the sprite (its PNG size / 16, loadTextureArray()).
struct TileInstance
{
    float x, y, size, layer;
    float vlat, vlon;
    float su, sv;
};

static GLuint program = 0;
static GLuint vao = 0;
static GLuint instanceVBO = 0;
static GLuint textureArray = 0;
static GLint vpID, shiftID, samplerID, visID, fogID, mapMinID;
static GLuint visibilityTexture = 0;    // One byte per tile: explored by coordinator.v_f_id or not.

static std::unordered_map<std::string, int> layers;     // asset file -> texture array layer
static std::vector<std::string> layerFiles;
static std::vector<TileInstance> instances;

// Land improvements: same layout and texture array as the map (refreshMapOverlays()).
static GLuint improvementVAO = 0;
static GLuint improvementVBO = 0;
static std::vector<TileInstance> improvementInstances;
static std::vector<float> tileUScale, tileVScale;         // Per map layer (loadTextureArray()).

// Units, cities, overlays and the city screen: a sprite in world pixels with its own width and
// height, a colour and how the colour applies (mode, unit_fragment.glsl).
struct UnitInstance
{
    float x, y, w, h;
    float red, green, blue, mode;
    float su, sv, layer;
};

#define MODE_UNIT  0    // Key green -> colour (preloadUnitTexture()); plain sprites too.
#define MODE_CITY  1    // Not fully opaque -> colour (preloadCityTexture()).
#define MODE_BOX   2    // A solid box of the colour (drawBox()).
#define MODE_GLYPH 3    // An 8x16 bitmap letter (preloadFontTexture()).

// One instanced batch of UnitInstances with its own texture array (layers added as sprites
// first show up; the array is then reloaded).
struct SpriteBatch
{
    int layerSize = TILE_SIZE;
    GLuint vao = 0, vbo = 0, textureArray = 0;
    std::unordered_map<std::string, int> layers;
    std::vector<std::string> layerFiles;
    int layersLoaded = 0;
    std::vector<float> uscale, vscale;
};

static GLuint unitProgram = 0;
static GLint unitVpID, unitShiftID, unitSamplerID;
static SpriteBatch unitBatch;                             // Units, cities and the map overlays.
static SpriteBatch screenBatch;                           // The city screen (32 px layers: buildings are 24x8).
static std::vector<UnitInstance> unitInstances;
static std::vector<UnitInstance> overlayInstances;        // Fog edges and land ownership (refreshMapOverlays()).
static std::vector<UnitInstance> screenInstances;         // The city screen, refilled every frame it is open.

static int layerOf(const std::string &file)
{
    auto it = layers.find(file);
    if (it != layers.end()) return it->second;
    layers[file] = (int)layerFiles.size();
    layerFiles.push_back(file);
    return (int)layerFiles.size()-1;
}

// Same arguments as bunmei's place(): centre x,y in world pixels and the sprite size, plus the
// tile (vlat,vlon) whose visibility gates it.
static void place(int vlat, int vlon, float x, float y, float size, const char *file)
{
    instances.push_back({x, y, size, (float)layerOf(file), (float)vlat, (float)vlon, 1.0f, 1.0f});
}

// Same as bunmei's placeTile(): a sprite on tile (lat,lon) looked up in the tiles table.
static void placeTile(int lon, int lat, float size, int key)
{
    auto it = tiles.find(key);
    if (it == tiles.end()) return;
    place(lat, lon, lon*TILE_SIZE, lat*TILE_SIZE, size, it->second.c_str());
}

void initMapRenderer()
{
    program = LoadShaders("shaders/tile_vertex.glsl", "shaders/tile_fragment.glsl");
    vpID = glGetUniformLocation(program, "VP");
    shiftID = glGetUniformLocation(program, "u_shift");
    samplerID = glGetUniformLocation(program, "tileSampler");
    visID = glGetUniformLocation(program, "visibility");
    fogID = glGetUniformLocation(program, "u_fog");
    mapMinID = glGetUniformLocation(program, "u_mapMin");

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &instanceVBO);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)0);
    glVertexAttribDivisor(0, 1);    // One TileInstance per quad, not per vertex.
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)(4*sizeof(float)));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)(6*sizeof(float)));
    glVertexAttribDivisor(2, 1);

    initImprovements(improvements);

    glGenVertexArrays(1, &improvementVAO);
    glGenBuffers(1, &improvementVBO);

    glBindVertexArray(improvementVAO);
    glBindBuffer(GL_ARRAY_BUFFER, improvementVBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)0);
    glVertexAttribDivisor(0, 1);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)(4*sizeof(float)));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(TileInstance), (void*)(6*sizeof(float)));
    glVertexAttribDivisor(2, 1);

    unitProgram = LoadShaders("shaders/unit_vertex.glsl", "shaders/unit_fragment.glsl");
    unitVpID = glGetUniformLocation(unitProgram, "VP");
    unitShiftID = glGetUniformLocation(unitProgram, "u_shift");
    unitSamplerID = glGetUniformLocation(unitProgram, "unitSampler");

    screenBatch.layerSize = 32;
    for (SpriteBatch *b : {&unitBatch, &screenBatch})
    {
        glGenVertexArrays(1, &b->vao);
        glGenBuffers(1, &b->vbo);

        glBindVertexArray(b->vao);
        glBindBuffer(GL_ARRAY_BUFFER, b->vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(UnitInstance), (void*)0);
        glVertexAttribDivisor(0, 1);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(UnitInstance), (void*)(4*sizeof(float)));
        glVertexAttribDivisor(1, 1);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(UnitInstance), (void*)(8*sizeof(float)));
        glVertexAttribDivisor(2, 1);
    }

    initCoreResources();
}

static unsigned long meshTerrainRevision = 0;   // mapcell::terrainrevision the mesh was built from.

void buildMapMesh()
{
    instances.clear();
    meshTerrainRevision = mapcell::terrainrevision;

    // Water or Land
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
            placeTile(lon,lat,TILE_SIZE,map.cell(lat,lon).code);

    // Biomas, including biomas on ocean (like river mouths). Skip the ones that would just
    // repeat the base sprite (open ocean over ocean).
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            mapcell &cell = map.cell(lat,lon);
            if (cell.bioma == 0) continue;
            if (tiles.count(cell.bioma) && tiles.count(cell.code) && tiles[cell.bioma] == tiles[cell.code]) continue;
            placeTile(lon,lat,TILE_SIZE,cell.bioma);
        }

    // Coasts: half-size fringes drawn on the ocean neighbour, river-mouth variants where
    // the river bioma points to that side (copied from bunmei's drawMap()).
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            mapcell &cell = map.cell(lat,lon);
            if (cell.code != LAND) continue;

            if (map.cell(map.worldStep(lat, lon, 1, 0)).code == OCEAN)
            {
                int clat = lat+1, clon = lon;
                bool mouth = (cell.bioma & 0xf2) == 0xa2;
                place(lat, lon, 16*clon-4, 16*clat-8, 8, mouth ? "assets/assets/terrain/coast_sm1.png" : "assets/assets/terrain/coast_s2.png");
                place(lat, lon, 16*clon+4, 16*clat-8, 8, mouth ? "assets/assets/terrain/coast_sm2.png" : "assets/assets/terrain/coast_s2.png");
            }
            if (map.cell(map.worldStep(lat, lon, -1, 0)).code == OCEAN)
            {
                int clat = lat-1, clon = lon;
                bool mouth = (cell.bioma & 0xf8) == 0xa8;
                place(lat, lon, 16*clon-4, 16*clat+8, 8, mouth ? "assets/assets/terrain/coast_nm2.png" : "assets/assets/terrain/coast_n2.png");
                place(lat, lon, 16*clon+4, 16*clat+8, 8, mouth ? "assets/assets/terrain/coast_nm1.png" : "assets/assets/terrain/coast_n2.png");
            }
            if (map.cell(map.worldStep(lat, lon, 0, 1)).code == OCEAN)
            {
                int clat = lat, clon = lon+1;
                bool mouth = (cell.bioma & 0xf4) == 0xa4;
                place(lat, lon, 16*clon-8, 16*clat-4, 8, mouth ? "assets/assets/terrain/coast_em2.png" : "assets/assets/terrain/coast_e5.png");
                place(lat, lon, 16*clon-8, 16*clat+4, 8, mouth ? "assets/assets/terrain/coast_em1.png" : "assets/assets/terrain/coast_e5.png");
            }
            if (map.cell(map.worldStep(lat, lon, 0, -1)).code == OCEAN)
            {
                int clat = lat, clon = lon-1;
                bool mouth = (cell.bioma & 0xf1) == 0xa1;
                place(lat, lon, 16*clon+8, 16*clat-4, 8, mouth ? "assets/assets/terrain/coast_wm1.png" : "assets/assets/terrain/coast_w2.png");
                place(lat, lon, 16*clon+8, 16*clat+4, 8, mouth ? "assets/assets/terrain/coast_wm2.png" : "assets/assets/terrain/coast_w2.png");
            }
        }

    // Special resources (seals are drawn smaller, as in bunmei).
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            mapcell &cell = map.cell(lat,lon);
            if (cell.bioma == 0 || cell.resource <= 0) continue;
            placeTile(lon,lat,cell.resource == SEAL ? 7 : 15,cell.resource);
        }

    // Improvements and roads/railroads are drawn by refreshMapOverlays()'s buffer; their sprites
    //   go into this texture array now.  Fog of war is the visibility texture; fog edges and land
    //   ownership are overlays.
    for (auto& [k,imp] : improvements)
        layerOf(imp->assetname);

    if (textureArray) glDeleteTextures(1, &textureArray);
    textureArray = loadTextureArray(layerFiles, TILE_SIZE, tileUScale, tileVScale);
    for (TileInstance &t : instances)
    {
        t.su = tileUScale[(int)t.layer];
        t.sv = tileVScale[(int)t.layer];
    }

    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    glBufferData(GL_ARRAY_BUFFER, instances.size()*sizeof(TileInstance), instances.data(), GL_STATIC_DRAW);

    printf("Map mesh: %d sprites, %d texture layers\n", (int)instances.size(), (int)layerFiles.size());
}

void drawMap(const glm::mat4 &vp, float viewMinX, float viewMaxX, bool fog)
{
    // A tile changed its bioma (a Worker's Clean): the terrain is baked in the mesh.
    if (meshTerrainRevision != mapcell::terrainrevision)
        buildMapMesh();

    glUseProgram(program);
    glUniformMatrix4fv(vpID, 1, GL_FALSE, &vp[0][0]);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, textureArray);
    glUniform1i(samplerID, 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, visibilityTexture);
    glUniform1i(visID, 1);
    glUniform1i(fogID, fog && visibilityTexture ? 1 : 0);
    glUniform2i(mapMinID, map.minlon, map.minlat);
    glActiveTexture(GL_TEXTURE0);

    glBindVertexArray(vao);

    // The map wraps east-west: draw each horizontal copy that overlaps the view.
    float mapWidth = (map.maxlon-map.minlon)*TILE_SIZE;
    float mapMinX = map.minlon*TILE_SIZE - TILE_SIZE/2;
    float mapMaxX = mapMinX + mapWidth;

    // @NOTE: Screen offset (bunmei's 'f'/'g'): real lon r shows at screen lon r-offsetlon, as map.worldToMap().
    // The instances stay in REAL coordinates; the offset is folded into [0,mapWidth) so k=-2..2 still covers the view.
    float offsetX = fmodf(-map.offsetlon*TILE_SIZE, mapWidth);
    if (offsetX < 0) offsetX += mapWidth;

    for (int k = -2; k <= 2; k++)
    {
        float shift = k*mapWidth + offsetX;
        if (mapMaxX + shift < viewMinX || mapMinX + shift > viewMaxX) continue;
        glUniform1f(shiftID, shift);
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)instances.size());
        if (!improvementInstances.empty())
        {
            glBindVertexArray(improvementVAO);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)improvementInstances.size());
        }
    }
}

static int batchLayerOf(SpriteBatch &b, const char *file)
{
    std::string f(file);
    auto it = b.layers.find(f);
    if (it != b.layers.end()) return it->second;
    int layer = (int)b.layerFiles.size();
    b.layers[f] = layer;
    b.layerFiles.push_back(f);
    return layer;
}

// A sprite centred at world pixel x,y (REAL coordinates), w x h pixels.
static void placeSprite(SpriteBatch &b, std::vector<UnitInstance> &out, float x, float y, float w, float h, const char *file, int red, int green, int blue, int mode)
{
    int layer = (mode == MODE_BOX) ? 0 : batchLayerOf(b, file);
    out.push_back({x, y, w, h, (float)red, (float)green, (float)blue, (float)mode, 1.0f, 1.0f, (float)layer});
}

// Same as bunmei's placeThisUnit(): a sprite at a (fractional) tile position, faction coloured.
// @NOTE: REAL coordinates, like the map instances: the screen offset is the u_shift of every copy.
static void placeThisUnit(float flat, float flon, int size, const char *file, int red, int green, int blue, std::vector<UnitInstance> &out = unitInstances)
{
    placeSprite(unitBatch, out, flon*TILE_SIZE, flat*TILE_SIZE, (float)size, (float)size, file, red, green, blue, MODE_UNIT);
}

// Uploads a batch and draws it once per visible copy of the map (same copies and screen
// offset as drawMap()).
static void drawBatch(SpriteBatch &b, std::vector<UnitInstance> &inst, const glm::mat4 &vp, float viewMinX, float viewMaxX)
{
    // A sprite seen for the first time: reload the whole (small) texture array.
    if ((int)b.layerFiles.size() != b.layersLoaded)
    {
        if (b.textureArray) glDeleteTextures(1, &b.textureArray);
        b.textureArray = loadTextureArray(b.layerFiles, b.layerSize, b.uscale, b.vscale);
        b.layersLoaded = (int)b.layerFiles.size();
    }

    if (inst.empty()) return;

    // Every layer is loaded now: each sprite shows only its own pixels (loadTextureArray()).
    for (UnitInstance &u : inst)
        if ((int)u.layer < (int)b.uscale.size())
        {
            u.su = b.uscale[(int)u.layer];
            u.sv = b.vscale[(int)u.layer];
        }

    glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
    glBufferData(GL_ARRAY_BUFFER, inst.size()*sizeof(UnitInstance), inst.data(), GL_STREAM_DRAW);

    glUseProgram(unitProgram);
    glUniformMatrix4fv(unitVpID, 1, GL_FALSE, &vp[0][0]);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, b.textureArray);
    glUniform1i(unitSamplerID, 0);

    glBindVertexArray(b.vao);

    float mapWidth = (map.maxlon-map.minlon)*TILE_SIZE;
    float mapMinX = map.minlon*TILE_SIZE - TILE_SIZE/2;
    float mapMaxX = mapMinX + mapWidth;

    float offsetX = fmodf(-map.offsetlon*TILE_SIZE, mapWidth);
    if (offsetX < 0) offsetX += mapWidth;

    for (int k = -2; k <= 2; k++)
    {
        float shift = k*mapWidth + offsetX;
        // The city screen reaches 10 tiles past the map's edge: a copy is kept if it overlaps the view.
        if (mapMaxX + shift + 10*TILE_SIZE < viewMinX || mapMinX + shift - 10*TILE_SIZE > viewMaxX) continue;
        glUniform1f(unitShiftID, shift);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)inst.size());
    }
}

// The painting half of bunmei's City::draw() (City.cpp), REAL coordinates: the city tinted
// with its faction colour, the defended mark, the population digits and the name.
static void drawCity(City *c)
{
    int red = factions[c->faction]->red;
    int green = factions[c->faction]->green;
    int blue = factions[c->faction]->blue;

    int lon = c->longitude;
    int lat = c->latitude;

    placeSprite(unitBatch, unitInstances, 16*lon, 16*lat, 16, 16, "assets/assets/map/city_r.png", red, green, blue, MODE_CITY);

    if (c->isDefendedCity())
        placeSprite(unitBatch, unitInstances, 16*lon, 16*lat, 16, 16, "assets/assets/map/defended.png", 0, 0, 0, MODE_UNIT);

    int p = c->getCityPop() / 10;
    int r = c->getCityPop() % 10;

    std::string s;

    if (p>0)
    {
        s = "assets/assets/general/"+std::to_string(p)+".png";
        placeSprite(unitBatch, unitInstances, 16*lon-3, 16*lat-1, 8, 16, s.c_str(), 0, 0, 0, MODE_UNIT);
        s = "assets/assets/general/"+std::to_string(r)+".png";
        placeSprite(unitBatch, unitInstances, 16*lon+3, 16*lat-1, 8, 16, s.c_str(), 0, 0, 0, MODE_UNIT);
    }
    else
    {
        s = "assets/assets/general/"+std::to_string(r)+".png";
        placeSprite(unitBatch, unitInstances, 16*lon, 16*lat-1, 8, 16, s.c_str(), 0, 0, 0, MODE_UNIT);
    }

    // bunmei's placeWord((lon-1),(lat+1),4,8, name): 8x16 letters drawn 4x8.
    for (int i = 0; c->name[i]; i++)
    {
        char glyph[64];
        snprintf(glyph, sizeof(glyph), "assets/assets/general/%d.png", (unsigned char)c->name[i]);
        placeSprite(unitBatch, unitInstances, (lon-1)*16+i*4, (lat+1)*16, 4, 8, glyph, 0, 0, 0, MODE_GLYPH);
    }
}

static int animSteps = 0;   // Whole bunmei frames since the last draw (drawUnits()).
static std::unordered_map<int, bool> animatedThisFrame;     // Units drawUnit() animated this frame.

// The painting half of bunmei's Unit::draw(); the state half is Unit::animate(), called after it as before.
// @NOTE: bunmei animates once per drawn frame (0.1 per frame, a move in 10 frames ~ 0.17 s at
//   ~60 fps).  bunmei2 draws thousands of fps, so it animates once per BUNMEI frame instead.
static void drawUnit(Unit *u)
{
    int red = factions[u->faction]->red;
    int green = factions[u->faction]->green;
    int blue = factions[u->faction]->blue;

    float lat = u->getDrawLatitude();
    float lon = u->getDrawLongitude();

    placeThisUnit(lat, lon, 16, u->getAssetName(), red, green, blue);

    if (u->isDestroying())
    {
        char strcombat[256];
        snprintf(strcombat, sizeof(strcombat), "assets/assets/units/combat_%d.png", (int)(u->getCompletion()*10));
        placeThisUnit(lat, lon, 16, strcombat, red, green, blue);
    }

    for (const char* overlay : u->getOverlayAssets())
        placeThisUnit(lat, lon, 16, overlay, red, green, blue);

    for (int i = 0; i < animSteps; i++)
        u->animate();
    animatedThisFrame[u->id] = true;
}

void drawUnits(const glm::mat4 &vp, float viewMinX, float viewMaxX)
{
    // @NOTE: bunmei blinks by DRAWN FRAMES (count++ per frame, blinkingrate frames per blink,
    //   blinkingrate +1 per frame back up to 70), tuned for GLUT at about 60 fps.  bunmei2 draws
    //   ~1800 fps, so that blinked ~30x too fast.  Same numbers here, but counted in bunmei
    //   frames: elapsed seconds * BUNMEI_FPS.
    static double count = 0;        // Bunmei frames since the first draw.
    static double last = -1;
    double now = glfwGetTime();
    if (last < 0) last = now;
    int steps = (int)(count + (now-last)*BUNMEI_FPS) - (int)count;     // Whole bunmei frames this draw.
    count += (now-last)*BUNMEI_FPS;
    last = now;
    animSteps = steps;

    // bunmei's drawMap() paints the fog edges and the land ownership right before the units.
    unitInstances = overlayInstances;

    // Same order as bunmei's drawUnitsAndCities().
    for (auto& [k,u] : units)
    {
        // Foreign units are hidden on tiles the active faction has not explored yet.
        if (!map.cell(u->latitude,u->longitude).isVisible(coordinator.v_f_id))
            continue;

        // @NOTE: Show the units that are not currently being controlled, except if they are in the same lat,lon.
        if (coordinator.a_u_id != u->id && (units.find(coordinator.a_u_id)==units.end() || units[coordinator.a_u_id]->getCoordinate() != u->getCoordinate()))
            drawUnit(u);
    }

    for (auto& [k, c] : cities)
    {
        if (map.cell(c->latitude,c->longitude).isVisible(coordinator.v_f_id))
            drawCity(c);
    }

    // Draw last the unit that you want on top of the stack (selected unit)
    for (auto& [k,u] : units)
    {
        if (u->faction == coordinator.a_f_id)
        {
            if (coordinator.a_u_id== u->id && map.cell(u->latitude,u->longitude).isVisible(coordinator.v_f_id))
            {
                if (!u->movementCompleted() || u->isFortified())
                    drawUnit(u);
                else
                if ((long)count % factions[coordinator.a_f_id]->blinkingrate < (factions[coordinator.a_f_id]->blinkingrate/2))
                {
                    drawUnit(u);
                }
            }
        }
    }

    // @NOTE: bunmei2 only.  bunmei animates a unit only when it draws it, so a unit that dies
    //   where the watching faction cannot see it (fog) never ends its death animation, is never
    //   deleted by cleanUnits(), and keeps its moves: its faction's turn never ends (seen in the
    //   simulator with the AI).  Units not drawn this frame are animated here all the same.
    for (auto& [k,u] : units)
        if (!animatedThisFrame.count(k))
            for (int i = 0; i < steps; i++)
                u->animate();
    animatedThisFrame.clear();

    // @NOTE: has(): a testcase may draw with no factions at all (bunmei always had some).
    if (factions.has(coordinator.a_f_id))
        for (int i = 0; i < steps && factions[coordinator.a_f_id]->blinkingrate < 70; i++)
            factions[coordinator.a_f_id]->blinkingrate++;

    drawBatch(unitBatch, unitInstances, vp, viewMinX, viewMaxX);
}

// ---- The city screen (cityscreenui.cpp): bunmei's place()/placeColorBar()/placeWord() ----

void placeOnMap(float x, float y, int sizex, int sizey, const char *file)
{
    placeSprite(screenBatch, screenInstances, x, y, sizex, sizey, file, 0, 0, 0, MODE_UNIT);
}

void placeOnMap(float x, float y, int sizex, int sizey, const char *file, int red, int green, int blue)
{
    placeSprite(screenBatch, screenInstances, x, y, sizex, sizey, file, red, green, blue, MODE_UNIT);
}

void placeColorBarOnMap(float x, float y, int sizex, int sizey, float r, float g, float b)
{
    placeSprite(screenBatch, screenInstances, x, y, sizex, sizey, "", (int)(r*255), (int)(g*255), (int)(b*255), MODE_BOX);
}

void placeWordOnMap(float x, float y, int sizex, int sizey, const char *word, int yoffset)
{
    for (int i = 0; word[i]; i++)
    {
        char glyph[64];
        snprintf(glyph, sizeof(glyph), "assets/assets/general/%d.png", (unsigned char)word[i]);
        placeSprite(screenBatch, screenInstances, x*16+i*sizex, y*16+yoffset, sizex, sizey, glyph, 0, 0, 0, MODE_GLYPH);
    }
}

void drawMapScreen(const glm::mat4 &vp, float viewMinX, float viewMaxX)
{
    drawBatch(screenBatch, screenInstances, vp, viewMinX, viewMaxX);
    screenInstances.clear();
}

// A sprite of tile (lat,lon) into improvementInstances.  Its file must already be a layer of
// the map's texture array (buildMapMesh() adds every improvement and the resources it shows).
static void placeImprovement(int lat, int lon, float size, const char *file)
{
    int layer = layerOf(file);
    assert(layer < (int)tileUScale.size());
    improvementInstances.push_back({(float)lon*TILE_SIZE, (float)lat*TILE_SIZE, size, (float)layer, (float)lat, (float)lon, tileUScale[layer], tileVScale[layer]});
}

static void placeImprovement(int lat, int lon, int key)
{
    placeImprovement(lat, lon, TILE_SIZE, improvements[key]->assetname);
}

// bunmei's drawMap() improvement passes, into improvementInstances (REAL coordinates, gated by
// the visibility texture like the map).
// @NOTE: bunmei draws the single-icon improvements BEFORE the resources and the roads after
//   them.  The resources are in the static mesh, drawn first, so a tile's resource is placed
//   again over its improvement icons: every sprite stays on its own tile, so the picture is
//   bunmei's.  Roads use World Model steps (map.worldStep()), bunmei used Map Screen map.west() etc.
static void refreshImprovements()
{
    improvementInstances.clear();
    if (improvements.empty() || tileUScale.empty()) return;

    // Land improvements bitmap (mapmodel.h buildX methods): irrigation=0x01, mine=0x02,
    // road=0x04, railroad=0x08, quarry=0x10, camp=0x20, derrick=0x40, plantation=0x80.
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            mapcell &cell = map.cell(lat,lon);
            if ((cell.improvements & 0xf3) == 0) continue;
            if ((cell.improvements & 0x01) == 0x01) placeImprovement(lat,lon,0xe0);
            if ((cell.improvements & 0x02) == 0x02) placeImprovement(lat,lon,0xf0);
            if ((cell.improvements & 0x10) == 0x10) placeImprovement(lat,lon,0xd0);
            if ((cell.improvements & 0x20) == 0x20) placeImprovement(lat,lon,0xd1);
            if ((cell.improvements & 0x40) == 0x40) placeImprovement(lat,lon,0xd2);
            if ((cell.improvements & 0x80) == 0x80) placeImprovement(lat,lon,0xd3);

            // The resource again, on top (same rule as buildMapMesh()).
            if (cell.bioma != 0 && cell.resource > 0 && tiles.count(cell.resource))
                placeImprovement(lat, lon, cell.resource == SEAL ? 7 : 15, tiles[cell.resource].c_str());
        }

    // Roads (0x04) then railroads (0x08): one half-segment towards every neighbour that has one too.
    int bits[2] = { 0x04, 0x08 };
    int base[2] = { 0xe0, 0xf0 };
    for (int k = 0; k < 2; k++)
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for(int lon=map.minlon;lon<map.maxlon;lon++)
            {
                int bit = bits[k];
                if ((map.cell(lat,lon).improvements & bit) != bit) continue;

                if ((map.cell(map.worldStep(lat, lon, 0, -1)).improvements   & bit) == bit) placeImprovement(lat,lon,base[k]+0x1);  // W
                if ((map.cell(map.worldStep(lat, lon, 1, 0)).improvements   & bit) == bit) placeImprovement(lat,lon,base[k]+0x2);  // S
                if ((map.cell(map.worldStep(lat, lon, 0, 1)).improvements   & bit) == bit) placeImprovement(lat,lon,base[k]+0x4);  // E
                if ((map.cell(map.worldStep(lat, lon, -1, 0)).improvements   & bit) == bit) placeImprovement(lat,lon,base[k]+0x8);  // N
                if ((map.cell(map.worldStep(lat, lon, 1, -1)).improvements & bit) == bit) placeImprovement(lat,lon,base[k]+0x3);  // SW
                if ((map.cell(map.worldStep(lat, lon, 1, 1)).improvements & bit) == bit) placeImprovement(lat,lon,base[k]+0x6);  // SE
                if ((map.cell(map.worldStep(lat, lon, -1, -1)).improvements & bit) == bit) placeImprovement(lat,lon,base[k]+0x9);  // NW
                if ((map.cell(map.worldStep(lat, lon, -1, 1)).improvements & bit) == bit) placeImprovement(lat,lon,base[k]+0xc);  // NE
            }

    glBindBuffer(GL_ARRAY_BUFFER, improvementVBO);
    glBufferData(GL_ARRAY_BUFFER, improvementInstances.size()*sizeof(TileInstance), improvementInstances.data(), GL_DYNAMIC_DRAW);
}

// The model's fog of war and land ownership, as the renderer shows them.  bunmei read them
// every frame; here they are copied out only when they changed (mapcell::revision).
// @NOTE: Measured 2026-11-23, mapsize 3, whole map: a full refresh costs ~18.7 ms at -O0
//   (~6.5 ms at -O2).  Done every 20 ms tick it dropped the game from ~1700 to ~130 fps.
void refreshMapOverlays(bool showLandOwnership)
{
    // Nothing to do unless the model, the watching faction or the 'l' toggle changed since last time.
    static unsigned long lastRevision = 0;
    static int lastViewer = -2;
    static int lastShown = -1;
    if (visibilityTexture && mapcell::revision == lastRevision && coordinator.v_f_id == lastViewer && (int)showLandOwnership == lastShown)
        return;
    lastRevision = mapcell::revision;
    lastViewer = coordinator.v_f_id;
    lastShown = showLandOwnership;

    int w = map.maxlon-map.minlon, h = map.maxlat-map.minlat;
    std::vector<unsigned char> visible(w*h);
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
            visible[(lat-map.minlat)*w + (lon-map.minlon)] = map.cell(lat,lon).isVisible(coordinator.v_f_id) ? 255 : 0;

    if (!visibilityTexture)
    {
        glGenTextures(1, &visibilityTexture);
        glBindTexture(GL_TEXTURE_2D, visibilityTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, visibilityTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, visible.data());

    refreshImprovements();

    overlayInstances.clear();

    // Fog edges: a visible tile shades its side towards an unexplored neighbour (bunmei's drawMap()).
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (map.cell(lat,lon).isVisible(coordinator.v_f_id))
            {
                if (!(map.cell(map.worldStep(lat, lon, 1, 0)).isVisible(coordinator.v_f_id))) placeThisUnit(lat,lon,16,"assets/assets/map/fog_s.png",0,0,0,overlayInstances);
                if (!(map.cell(map.worldStep(lat, lon, -1, 0)).isVisible(coordinator.v_f_id))) placeThisUnit(lat,lon,16,"assets/assets/map/fog_n.png",0,0,0,overlayInstances);
                if (!(map.cell(map.worldStep(lat, lon, 0, -1)).isVisible(coordinator.v_f_id))) placeThisUnit(lat,lon,16,"assets/assets/map/fog_w.png",0,0,0,overlayInstances);
                if (!(map.cell(map.worldStep(lat, lon, 0, 1)).isVisible(coordinator.v_f_id))) placeThisUnit(lat,lon,16,"assets/assets/map/fog_e.png",0,0,0,overlayInstances);
            }
        }

    // Land ownership ('l'): owned tiles tinted with the owner's colour (owned.png's key green).
    for(int lat=map.minlat;lat<map.maxlat;lat++)
        for(int lon=map.minlon;lon<map.maxlon;lon++)
        {
            if (showLandOwnership)
            if (!map.cell(lat,lon).isFreeLand())
            {
                int faction = map.cell(lat,lon).getOwnedBy();
                // @NOTE: has(): bunmei assumes every owner is a live faction; a lost one would crash here.
                if (!factions.has(faction)) continue;
                int red = factions[faction]->red;
                int green = factions[faction]->green;
                int blue = factions[faction]->blue;

                placeThisUnit(lat,lon,16,"assets/assets/general/owned.png",red,green,blue,overlayInstances);
            }
        }
}
