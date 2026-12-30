/* gamekernel.cpp -- the game's engine hooks (bunmei's gamekernel.cpp).
 *
 * @NOTE: Linked by the game and by the simulator, NOT by testcases (tests/tester.cpp provides
 *   these same functions there).  No graphics and no sound: everything must run headless.
 */
#include <stdio.h>
#include <queue>
#include <string>
#include <unordered_map>

#include "gamekernel.h"
#include "mapgen.h"
#include "tiles.h"
#include "Faction.h"
#include "coordinator.h"
#include "engine.h"
#include "City.h"
#include "automation.h"
#include "units/Unit.h"
#include "diplomacy.h"
#include "dee.h"
#include "technologies.h"
#include "savegame.h"
#include "mapio.h"
#include <sstream>

// Shared globals, defined in the main module (bunmei2.cpp or simulate.cpp).
extern int year;
extern int mapsize;
extern int numCivs;
extern int selectedFaction;
extern Factions factions;
extern Coordinator coordinator;
extern std::unordered_map<int,std::queue<std::string>> citynames;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern bool autoEndOfTurn;
extern bool switchVisibleFaction;
extern bool deferWelcome;
extern bool loadgame;
extern bool preloadmap;
extern char filegame[256];
extern char mapfile[256];
extern DiplomacyTable diplomacy;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;

void update(int value);         // The game's (bunmei2.cpp) or the simulator's (simulate.cpp).

void initMap()
{
    // As bunmei's initMap(): a saved game comes with its own map (filegame + ".map", written
    // next to it by savegame()), -loadmap reads a saved map, otherwise a new world is generated.
    if (loadgame)
    {
        initMapModel(mapsize);
        loadMap(std::string(filegame) + ".map");
    }
    else if (preloadmap)
    {
        initMapModel(mapsize);
        loadMap(mapfile);
    }
    else
        generateMap(mapsize);
}

// -civs N (numCivs): how many of the defined civilizations actually get loaded.
#define MIN_CIVS 2
#define MAX_CIVS numberOfFactionDefinitions()

void initFactions()
{
    // numCivs<0 (unset, the default) means "no cap": load every defined civilization, same
    // as before -civs existed. An explicit value is clamped into [MIN_CIVS, MAX_CIVS] --
    // MAX_CIVS tracks numberOfFactionDefinitions() so "-civs 18" and omitting -civs load the
    // same full set.
    int civsToLoad = numberOfFactionDefinitions();
    if (numCivs >= 0)
    {
        civsToLoad = numCivs;
        if (civsToLoad < MIN_CIVS)
        {
            printf("-civs %d is below the minimum of %d; using %d.\n", numCivs, MIN_CIVS, MIN_CIVS);
            civsToLoad = MIN_CIVS;
        }
        else if (civsToLoad > MAX_CIVS)
        {
            printf("-civs %d is above the maximum of %d; using %d.\n", numCivs, MAX_CIVS, MAX_CIVS);
            civsToLoad = MAX_CIVS;
        }
    }

    // A new game shuffles which civilizations play and their turn order (a loaded game does
    // not come through here: loadFactions() restores the saved list).
    // selectedFaction is a table row (-faction <name>); ids come from factions.push_back.
    for (int def : pickStartingCivilizations(civsToLoad, selectedFaction))
    {
        Faction *faction = createFaction(def);
        printf ("selected faaction: %d, def: %d, autoPlayer: %d\n", selectedFaction, def, (selectedFaction != def));
        if (selectedFaction >=0)
            faction->autoPlayer = (selectedFaction != def);

        factions.push_back(faction);
    }

    // The city names of every civilization (tiles.cpp), taken in order as cities are founded.
    initNaming(citynames);
}

void initUnits()
{
    // One distinct random LAND tile per faction -- no two civilizations start on the same
    // tile (see automation.cpp:pickFactionStartTiles).
    std::vector<coordinate> starts = pickFactionStartTiles((int)factions.size());

    int fi = 0;
    for (auto& f: factions)
    {
        coordinate c = fi < (int)starts.size() ? starts[fi] : coordinate(0,0);
        fi++;

        placeFactionUnits(f, c);
    }    
}

void initWorldModelling()
{
    year = -4000;

    initFactions();
    initDiplomacy(diplomacy, factions.size());

    // One tech graph per faction, everybody starting at the root (Language, registered in
    // the DEE too).  @NOTE: bunmei2's simulator links this function too (bunmei's calls
    // initTechnologies() itself, as it does not link gamekernel.cpp).
    initTechnologies(techtree, factions.size(), dee);

    for (auto& f : factions)
    {
        setGovernment(f, GOVERNMENT_DESPOTISM, dee);
        registerCivilization(f);
    }

    initUnits();

    // @NOTE: Turn order (a_f_id) must always start at the first faction so the round-robin
    // in update() walks through every faction each turn. Only the visible
    // faction (v_f_id, whose map/vision the human sees) should follow -faction.
    coordinator.a_f_id = factions[0]->id;

    // The player watches its own civilization (-faction), wherever it landed in the turn order.
    coordinator.v_f_id = factions[0]->id;
    for (auto& f : factions)
        if (f->definition == selectedFaction)
            coordinator.v_f_id = f->id;

    coordinator.a_u_id = nextUnitId(coordinator.a_f_id);

    // @NOTE: Allow to finish the turn automatically when all units have moved, so the player does not have to click "End Turn" every time.
    autoEndOfTurn = true;
    switchVisibleFaction = false;
    // Welcome message for all the factions.
    // @NOTE: Behind the intro screen it waits for the player to press '!' (usercontrols.cpp).
    if (!deferWelcome)
        for (auto& f: factions)
            welcomeFaction(f);

    // @NOTE: bunmei also centres the camera on the active unit and zooms in here
    //   (centermapinmap + zoommapin).  The camera is the game's (bunmei2.cpp), so it does it
    //   right after setupWorldModelling(); the simulator has no camera.
}

void loadWorldModelling()
{
    printf("Loading saved game from %s...\n", filegame);

    // Verify BEFORE anything is applied: magic, payload length, MD5, and a format version
    // this build speaks. A savegame that fails any of those is not loaded at all -- half a
    // world restored from a corrupt file is worse than refusing, and there is nothing
    // sensible to fall back to this deep into setup (the caller has already generated or
    // loaded the map for this save).
    std::string savedata;
    SaveGameInfo saveinfo;
    if (!readSaveGame(filegame, savedata, saveinfo))
    {
        printf("Refusing to load %s -- see above. Aborting rather than starting a half-restored game.\n", filegame);
        exit(1);
    }

    std::istringstream in(savedata, std::ios::binary);

    // The map itself was already restored by initMap() (setupWorldModelling calls initMap()
    // before this function; initMap() loads saved_map.dat instead of generating a fresh world
    // whenever loadgame is set, same as it does for preloadmap).

    // Load year, this is the first thing saved in the savegame file.
    in.read(reinterpret_cast<char*>(&year), sizeof(year));

    // The factions as they were saved: ids, turn order and players. -civs does not apply.
    loadFactions(in);
    if (numCivs >= 0)
        printf("-civs is ignored when loading: the savegame has %zu factions.\n", factions.size());

    // -faction on a load picks which of the SAVED civilizations the human plays.
    if (selectedFaction >= 0)
    {
        bool present = false;
        for (auto& f : factions)
            if (f->definition == selectedFaction)
                present = true;
        if (present)
            for (auto& f : factions)
                f->autoPlayer = (f->definition != selectedFaction);
        else
            printf("-faction %s is not in this savegame; keeping its players.\n", factionDefinitionName(selectedFaction));
    }

    initNaming(citynames);

    // The per-id tables cover every id ever given, lost factions included: that is how the
    // tech block was saved (one record per id).
    initDiplomacy(diplomacy, factions.nextId());
    loadDiplomacy(in);

    // One tech graph per faction, everybody starting at the root (Language, registered in
    // the DEE too).
    initTechnologies(techtree, factions.nextId(), dee);


    loadCities(in);

    loadUnits(in);

    // The DEE registry and each faction's tech progress, in the order savegame() wrote them.
    // After loadCities/loadUnits deliberately: loadDependencies() REPLACES the registry, so it
    // must run once nothing else is going to register anything.
    loadDependencies(in);
    loadTechnologies(in);
    for (auto& [k, c] : cities)
        updateGrowthFactor(c);      // City::growthfactor is not saved: it follows the city's perks.

    // Last: unit status and cargo name the units they belong to, so every unit must exist.
    loadUnitStatus(in);
    loadDisabledResources(in);
    loadVeterans(in);
    loadReligions(in);
    loadCityTaxes(in);

    //initUnits();

    coordinator.a_f_id = factions.first();

    // The player watches its own civilization: the first human one in the save.
    coordinator.v_f_id = factions.first();
    for (auto& f : factions)
        if (!f->autoPlayer)
        {
            coordinator.v_f_id = f->id;
            break;
        }

    coordinator.a_u_id = nextUnitId(coordinator.a_f_id);
    //factions[0]->autoPlayer = false;

    // @NOTE: Allow to finish the turn automatically when all units have moved, so the player
    // does not have to click "End Turn" every time -- same as initWorldModelling() (new game);
    // this was missing here, so a loaded game never auto-ended a turn once units ran out of
    // moves (autoEndOfTurn defaults to false, only initWorldModelling() ever set it to true).
    autoEndOfTurn = true;
    switchVisibleFaction = false;

    // @NOTE: bunmei also centres the camera on the active unit and zooms in here, as in
    //   initWorldModelling(): bunmei2's game does it right after setupWorldModelling().
}

void worldStep(int value)
{
    update(value);
}
