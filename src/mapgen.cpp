/* mapgen.cpp -- world generation, ported from bunmei's gamekernel.cpp:initMap().
 *
 * @NOTE: The generation body is copied unchanged from bunmei (landmasses, fill, biomas,
 *   rivers, resources, neighbour bioma variants, estuaries, lakes). Left out on purpose:
 *   the loadgame/preloadmap branches (no mapio yet), the per-resource printf, and the
 *   determineLandMass() log loop (it lives in bunmei's automation.cpp).
 */
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <set>
#include <queue>
#include <array>
#include <vector>
#include <unordered_map>

#include "mapgen.h"
#include "tiles.h"

// @NOTE: map and tiles are defined in the main module's SHARED GLOBALS block (bunmei2.cpp / simulate.cpp).
std::unordered_map<int, std::vector<int>> resourcesxbioma;
extern ImprovementEffort improvementeffort;                       // tiles.cpp
extern ImprovementResources improvementresources;
extern ImprovementBiomaRestrictions improvementbiomarestrictions;
extern std::unordered_map<int, int> commodityxresource;
extern std::unordered_map<int, int> prices;

// Same BFS as bunmei: every connected body of `code` cells (LAND or OCEAN), 4-neighbour.
static std::vector<std::vector<coordinate>> findBodies(int code) {
    std::set<std::pair<int, int>> visited;
    std::vector<std::vector<coordinate>> bodies;

    Map &m = map;

    for (int lat = m.minlat; lat < m.maxlat; ++lat) {
        for (int lon = m.minlon; lon < m.maxlon; ++lon) {
            if (m.cell(lat, lon).code == code && visited.count({lat, lon}) == 0) {
                std::vector<coordinate> body;
                std::queue<coordinate> q;
                q.push(coordinate(lat, lon));
                visited.insert({lat, lon});

                while (!q.empty()) {
                    coordinate c = q.front(); q.pop();
                    body.push_back(c);

                    int dlat[] = {-1, 1, 0, 0};
                    int dlon[] = {0, 0, 1, -1};
                    for (int d = 0; d < 4; ++d)
                    {
                        coordinate co = m.worldStep(c.lat,c.lon,dlat[d],dlon[d]);
                        int nlat = co.lat;
                        int nlon = co.lon;
                        // worldStep() keeps it in the world: a body continues across the seam and the poles.
                        if (m.cell(nlat, nlon).code == code &&
                            visited.count({nlat, nlon}) == 0) {
                            q.push(coordinate(nlat, nlon));
                            visited.insert({nlat, nlon});
                        }
                    }
                }
                bodies.push_back(body);
            }
        }
    }
    return bodies;
}

// A connected ocean body at or under this many tiles counts as "landlocked" (a lake).
#define LANDLOCKED_OCEAN_MAX_SIZE 30

// Copied from bunmei's engine.cpp: tag a landlocked ocean body with the LAKE bioma.
int tagLakeCells(const std::vector<coordinate>& body)
{
    int tagged = 0;
    for (const coordinate& c : body)
    {
        int bioma = map.cell(c.lat,c.lon).bioma;
        if (bioma == 0 || bioma == OCEANBIOMA)
        {
            map.cell(c.lat,c.lon).bioma = LAKE;
            tagged++;
        }
    }
    return tagged;
}

int blendedBioma(Map &mmp, int lat, int lon)
{
    int biom = mmp.cell(lat,lon).bioma & 0xf0;

    int b1 = (mmp.cell(mmp.worldStep(lat,lon,0,-1)).bioma & 0xf0 ^ biom)>0;b1=b1?0:1;
    int b2 = (mmp.cell(mmp.worldStep(lat,lon,1,0)).bioma & 0xf0 ^ biom)>0;b2=b2?0:1;
    int b3 = (mmp.cell(mmp.worldStep(lat,lon,0,1)).bioma & 0xf0 ^ biom)>0;b3=b3?0:1;
    int b4 = (mmp.cell(mmp.worldStep(lat,lon,-1,0)).bioma & 0xf0 ^ biom)>0;b4=b4?0:1;

    return biom + (b4<<3 | b3<<2 | b2<<1 | b1);
}

void cleanTile(Map &mmp, int lat, int lon)
{
    mapcell &cell = mmp.cell(lat,lon);
    int target = cleanedBioma(cell.bioma);
    assert(cell.code == LAND && target != 0);

    cell.bioma = target;
    cell.bioma = blendedBioma(mmp, lat, lon);

    // The neighbours' blend bits pointed at (or away from) the old bioma.
    for (int dir=0;dir<4;dir++)
    {
        coordinate n = mmp.worldStep(lat,lon, dir==0 ? -1 : dir==1 ? 1 : 0, dir==2 ? 1 : dir==3 ? -1 : 0);
        mapcell &ncell = mmp.cell(n.lat,n.lon);
        if (ncell.code==LAND && ncell.bioma>5)
            ncell.bioma = blendedBioma(mmp, n.lat, n.lon);
    }

    std::array<int,CORE_RESOURCE_COUNT> rates = tileBaseProductionRates(productionrates, cell.code, cell.bioma, cell.resource);
    for (size_t i = 0; i < rates.size(); i++)
        cell.setResourceProductionRate((int)i, rates[i]);

    mapcell::revision++;
    mapcell::terrainrevision++;
}

// Copied from bunmei's engine.cpp: fill every tile's own base production rates.
void assignProductionRates(Map &mmp)
{
    for(int lat=mmp.minlat;lat<mmp.maxlat;lat++)
        for (int lon=mmp.minlon;lon<mmp.maxlon;lon++)
        {
            mapcell &cell = mmp.cell(lat,lon);

            std::array<int,CORE_RESOURCE_COUNT> rates = tileBaseProductionRates(productionrates, cell.code, cell.bioma, cell.resource);

            while (cell.getResourceProductionRateSize() < (int)rates.size())
                cell.addResourceProductionRate(0);

            for (size_t i = 0; i < rates.size(); i++)
                cell.setResourceProductionRate((int)i, rates[i]);
        }
}

void initMapModel(int mapsize)
{
    initTiles(tiles);

    initProductionRates(productionrates);

    initResources(resourcesxbioma);

    initMovementCosts(movementcosts);

    initImprovementEffort(improvementeffort);

    initImprovementResources(improvementresources);

    initImprovementBiomaRestrictions(improvementbiomarestrictions);

    initCommodities(commodityxresource);

    initPrices(prices);

    MapDimension dimension = getMapDimension(mapsize);
    map.init(dimension.halfheight,dimension.halfwidth);

    printf("Map size %d: %dx%d, covers the screen at mapzoom %f\n",mapsize,dimension.halfwidth*2,dimension.halfheight*2,dimension.defaultzoom);
}

void generateMap(int mapsize)
{
    initMapModel(mapsize);

    {
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                map.cell(lat,lon) = mapcell(OCEAN);
            }

        // for(int lat=-3;lat<=3;lat++)
        //     for (int lon=-3;lon<=3;lon++)
        //     {
        //         map.cell(lat,lon) = mapcell(1);
        //     }

        // map.cell(0,-4).bioma = 0xa0;
        // map.cell(0,-3).bioma = 0xa0;
        // map.cell(0,-2).bioma = 0xa0;
        // map.cell(0,-1).bioma = 0xa0;

        // map.cell(0,4).bioma = 0xa0;
        // map.cell(0,3).bioma = 0xa0;
        // map.cell(0,2).bioma = 0xa0;
        // map.cell(0,1).bioma = 0xa0;

        // map.cell(-4,0).bioma = 0xa0;
        // map.cell(-3,0).bioma = 0xa0;
        // map.cell(-2,0).bioma = 0xa0;
        // map.cell(-1,0).bioma = 0xa0;


        // map.cell(4,0).bioma = 0xa0;
        // map.cell(3,0).bioma = 0xa0;
        // map.cell(2,0).bioma = 0xa0;
        // map.cell(1,0).bioma = 0xa0;

        // map.cell(0,0).bioma = 0xa0;


        // The world generation constants below (landmass seeds, fill repetitions, biomas,
        // rivers, resources) were tuned for the size-1 map (72x48).  Scale them with the
        // map area so every mapsize generates a world with the same land density and the
        // same look as size 1 (size 2 has 4 times the area, so it gets 4 times of everything).
        int areascale = ((map.maxlat-map.minlat)*(map.maxlon-map.minlon)) /
                        ((MAPDIMENSIONS[0].halfheight*2)*(MAPDIMENSIONS[0].halfwidth*2));
        if (areascale<1) areascale = 1;

        // Pick a random number and use it to seed the land masses.
        // The NUMBER of landmasses does not scale with the map: a bigger map gets the same
        // 2..15 continents, but each seed walks areascale times longer so the continents
        // grow with the map area (a random walk of 4x the steps spans 2x the diameter,
        // exactly the linear scale of the size-2 map).
        int r=getRandomInteger(2,15);

        for(int i=0;i<r;i++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            for(int stretch=0;stretch<areascale;stretch++)
            while (getRandomInteger(0,100)>2)
            {
                map.cell(lat,lon) = mapcell(LAND);
                int dir=getRandomInteger(0,3);
                // One step north/south/east/west on the spheroid (dir 0..3).
                coordinate step = map.worldStep(lat,lon, dir==0 ? -1 : dir==1 ? 1 : 0, dir==2 ? 1 : dir==3 ? -1 : 0);
                lat = step.lat; lon = step.lon;
            }
            //landmassseeds.push_back(coordinate(lat,lon));
        }

        // Fill in randomly the land masses with land.
        // The fill only succeeds next to existing land, and a continent 4 times bigger has
        // only 2 times the coastline, so the attempts must scale with areascale^1.5 (not
        // just the area) to grow the continents proportionally.
        int fillreps = (int)(5000.0*areascale*sqrt((double)areascale));
        int energy = 100000*areascale;
        for(int rep=0;rep<fillreps;rep++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            int north,south,east,west;
            north = map.cell(map.worldStep(lat,lon,-1,0)).code;
            south = map.cell(map.worldStep(lat,lon,1,0)).code;
            east  = map.cell(map.worldStep(lat,lon,0,1)).code;
            west  = map.cell(map.worldStep(lat,lon,0,-1)).code;

            if (energy>0) if ((south+north+east+west)>=1)
            {
                map.cell(lat,lon) = mapcell(LAND);
                energy--;
            }
        }

        // Now go through all the spots and fill in with more land to fill the gaps.
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                int north,south,east,west;
                north = map.cell(map.worldStep(lat,lon,-1,0)).code;
                south = map.cell(map.worldStep(lat,lon,1,0)).code;
                east  = map.cell(map.worldStep(lat,lon,0,1)).code;
                west  = map.cell(map.worldStep(lat,lon,0,-1)).code;

                if (energy>0) if ((south+north+east+west)>=3)
                {
                    map.cell(lat,lon) = mapcell(LAND);
                }
            }

        // Pick the land biomas.
        for(int i=0;i<1000*areascale;i++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            // @FIXME: Pick this dynamically from the BIOMAS enum or something better
            int biomalist[] = {ARCTIC,DESERT,FOREST,GRASSLAND,HILLS,JUNGLE,MOUNTAINS,PLAINS,SWAMP,TUNDRA};

            int bioma = biomalist[getRandomInteger(0,9)];

            while (getRandomInteger(0,100)>2)
            {
                if (map.cell(lat,lon).code==LAND)
                {
                    map.cell(lat,lon).bioma = bioma;
                    int dir=getRandomInteger(0,3);
                    // One step north/south/east/west on the spheroid (dir 0..3).
                    coordinate step = map.worldStep(lat,lon, dir==0 ? -1 : dir==1 ? 1 : 0, dir==2 ? 1 : dir==3 ? -1 : 0);
                    lat = step.lat; lon = step.lon;
                }

            }
        }

        // Set the single water bioma.
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                if (map.cell(lat,lon).code==OCEAN)
                {
                    map.cell(lat,lon).bioma = OCEANBIOMA;
                }
            }

        // Pick the river sources.
        std::vector<coordinate> riversources;

        for(int i=0;i<100*areascale;i++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            if (map.cell(lat,lon).code==LAND)
            {
                riversources.push_back(coordinate(lat,lon));
            }
        }


        // Rivers flow DOWNHILL to the sea.  The height of a land tile is its distance (in
        // 4-neighbour steps) to the nearest water, measured once with a BFS from every ocean
        // cell.  @NOTE: A plain random walk to the ocean never found the coast on the big
        // continents of mapsize 2+ and filled them with a maze of river tiles (a grid).
        int mapwidth = map.maxlon-map.minlon;
        auto cellindex = [&](int lat, int lon) { return (lat-map.minlat)*mapwidth + (lon-map.minlon); };
        std::vector<int> seadistance((map.maxlat-map.minlat)*mapwidth, -1);
        std::queue<coordinate> frontier;
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
                if (map.cell(lat,lon).code==OCEAN)
                {
                    seadistance[cellindex(lat,lon)] = 0;
                    frontier.push(coordinate(lat,lon));
                }
        while (!frontier.empty())
        {
            coordinate c = frontier.front(); frontier.pop();
            for(int dir=0;dir<4;dir++)
            {
                // One step north/south/east/west on the spheroid (dir 0..3).
                coordinate n = map.worldStep(c.lat,c.lon, dir==0 ? -1 : dir==1 ? 1 : 0, dir==2 ? 1 : dir==3 ? -1 : 0);
                if (seadistance[cellindex(n.lat,n.lon)]<0)
                {
                    seadistance[cellindex(n.lat,n.lon)] = seadistance[cellindex(c.lat,c.lon)]+1;
                    frontier.push(n);
                }
            }
        }

        // Follow the sources and paint the rivers until they reach the ocean.
        for(auto &river:riversources)
        {
            int lat = river.lat;
            int lon = river.lon;

            // Every step goes to a random neighbour strictly closer to the sea, so a river
            // ends in at most seadistance steps.  Joining another river ends it too (a tributary).
            while (map.cell(lat,lon).code==LAND)
            {
                if (map.cell(lat,lon).bioma==RIVER) break;
                map.cell(lat,lon).bioma = RIVER;

                int here = seadistance[cellindex(lat,lon)];
                std::vector<coordinate> downhill;
                for(int dir=0;dir<4;dir++)
                {
                    coordinate n = map.worldStep(lat,lon, dir==0 ? -1 : dir==1 ? 1 : 0, dir==2 ? 1 : dir==3 ? -1 : 0);
                    int there = seadistance[cellindex(n.lat,n.lon)];
                    // A river next to us, not upstream, takes this one in: no twin rivers side by side.
                    // @NOTE: our own path is strictly downhill, so our previous tile is the only one with there>here.
                    if (there>0 && there<=here && map.cell(n.lat,n.lon).bioma==RIVER) { downhill.assign(1,n); break; }
                    if (there<here) downhill.push_back(n);
                }
                // A land cell has a land BFS parent or an ocean neighbour: there is always a way down.
                assert(downhill.size()>0);
                coordinate step = downhill[getRandomInteger(0,downhill.size()-1)];
                lat = step.lat; lon = step.lon;

                if (map.cell(lat,lon).code==OCEAN)
                {
                    map.cell(lat,lon).bioma = RIVER;
                }
            }
        }

        // For all the land, set the default bioma to LANDBIOMA (0x01) which is the green base land.
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                if (map.cell(lat,lon).code==LAND && map.cell(lat,lon).bioma==0)       // Skip all the first biomas which are river mouths
                {
                    map.cell(lat,lon).bioma = LANDBIOMA;
                }
            }
            
        // @NOTE: ---- At this point all the BIOMAS from all the cells have been decided. @FIXME add asserts to check this.

        // Now, pick several places where to put special resources.
        std::vector<coordinate> resourcelocations;

        for(int i=0;i<300*areascale;i++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            if (map.cell(lat,lon).code==LAND)
            {
                resourcelocations.push_back(coordinate(lat,lon));
                
            }
        }

        // Pick water spots where to put some resources.
        for(int i=0;i<50*areascale;i++)
        {
            int lat = getRandomInteger(map.minlat,map.maxlat-1);
            int lon = getRandomInteger(map.minlon,map.maxlon-1);

            if (map.cell(lat,lon).code==OCEAN)
            {
                resourcelocations.push_back(coordinate(lat,lon));
                
            }
        }

        // Now go through all the resource locations and pick a resource for each one.
        for(auto &resource:resourcelocations)
            {
                int lat = resource.lat;
                int lon = resource.lon;

                std::vector<int> available_resources = resourcesxbioma[map.cell(lat,lon).bioma];

                if (available_resources.size()>0)
                {
                    int res = available_resources[getRandomInteger(0,available_resources.size()-1)];

                    map.cell(lat,lon).resource = res;
                }
            }


        //map.cell(-8,-4).code = 0;
        //map.cell(-8,-4).bioma = 0xa0;

        //map.cell(4,4).resource = 0x106;



        // Takes all the biomas and calculate the bioma values according to their neighbours.
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                if (map.cell(lat,lon).code==LAND && map.cell(lat,lon).bioma>5)       // Skip all the first biomas which are river mouths
                {
                    map.cell(lat,lon).bioma = blendedBioma(map, lat, lon);
                }
            }


        // Adjust the estuaries (oceans with rivers that flow into them)
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
            {
                if (map.cell(lat,lon).code==OCEAN && map.cell(lat,lon).bioma==RIVER)
                {
                    int biom = 0xa0;  // 0xa0 is RIVER
                    int b1 = (map.cell(map.worldStep(lat,lon,0,-1)).bioma & 0xf0 ^ biom)>0;b1=b1?0:1;
                    int b2 = (map.cell(map.worldStep(lat,lon,1,0)).bioma & 0xf0 ^ biom)>0;b2=b2?0:1;
                    int b3 = (map.cell(map.worldStep(lat,lon,0,1)).bioma & 0xf0 ^ biom)>0;b3=b3?0:1;
                    int b4 = (map.cell(map.worldStep(lat,lon,-1,0)).bioma & 0xf0 ^ biom)>0;b4=b4?0:1;

                    //printf(" %x %x %x %x: %x\n",b4,b3,b2,b1, b4<<3 | b3<<2 | b2<<1 | b1);

                    int val = (b4<<3 | b3<<2 | b2<<1 | b1);

                    if (b1) map.cell(lat,lon).bioma = RIVER_MOUTH_W;
                    if (b2) map.cell(lat,lon).bioma = RIVER_MOUTH_S;
                    if (b3) map.cell(lat,lon).bioma = RIVER_MOUTH_E;
                    if (b4) map.cell(lat,lon).bioma = RIVER_MOUTH_N;

                }
            }
    }


    // Summary of the world: how much of it is land.
    {
        int landcount = 0;
        for(int lat=map.minlat;lat<map.maxlat;lat++)
            for (int lon=map.minlon;lon<map.maxlon;lon++)
                if (map.cell(lat,lon).code==LAND) landcount++;
        int totalcells = (map.maxlat-map.minlat)*(map.maxlon-map.minlon);
        printf("Generated world: %d land cells of %d (%d%%)\n",landcount,totalcells,landcount*100/totalcells);
    }

    printf("Detected %d landmasses\n",(int)findBodies(LAND).size());

    // Landlocked oceans become the LAKE bioma (same rule as bunmei).
    std::vector<std::vector<coordinate>> oceanbodies = findBodies(OCEAN);
    int lakecount = 0;
    int lakecells = 0;
    for (auto &body : oceanbodies)
    {
        if ((int)body.size() <= LANDLOCKED_OCEAN_MAX_SIZE)
        {
            lakecells += tagLakeCells(body);
            lakecount++;
        }
    }
    printf("Detected %d lake(s) from landlocked oceans (%d tiles tagged)\n", lakecount, lakecells);

    assignProductionRates(map);
    fflush(stdout);
}
