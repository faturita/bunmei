#ifndef ENGINE_H
#define ENGINE_H

// The game rules (bunmei's engine.h).  Only the civilizations section is ported so far.
// Part of the engine (SCS): no graphics, no sound headers.

#include <vector>

#include "Faction.h"
#include "coordinate.h"
#include "mapmodel.h"

class Unit;
class City;
class BuildableFactory;
class Ship;

// Whether a unit of faction f_id may step onto cell, and whether doing so seizes it.  Free
// land and the mover's own land are always ENTER_AND_CLAIM (claiming your own land again just
// keeps the mapcell owners-stacking counter correct, see mapcell::setOwnedBy).  A foreign-owned
// cell depends on the diplomacy status between f_id and the owner (README.md DefCon table):
// landSeizure lets the mover in AND flips ownership, openBorders (without landSeizure) lets
// the mover in but leaves the tile with its original owner, and neither blocks the move.
enum class LandEntry { BLOCKED, ENTER, ENTER_AND_CLAIM };

// ---- The turn (bunmei's engine.cpp; update() itself is in each main, as bunmei) ----
// One turn of the world (bunmei's endOfYear()): units (moves, pending moves, first contact,
// salaries), cities (production, growth, building, abandonment), culture, prosperity, research.
void endOfYear();
void advanceResearch();
void adjustProsperity();
void peekResourceQueue(City *&c);
void gatherBasicResources(City *&c);
// First contact between two human factions: one of them offers peace through the selector.
// A no-op when one of them is an autoPlayer: an AI sends its own emissary in its turn.
void checkUnitMeetings(Unit* u);
// Asks the human faction `to` what it accepts of the offer `from` has made: pushes OfferTreatyOrder.
void askTreaty(int from, int to);
bool noMoreMovementsLeft(int fid);
void setUpFaction();
bool endOfTurnForAllFactions();
// Runs every queued CommandOrder (coordinator.h): every order bunmei has, each re-checking its inputs.
void processCommandOrders();
// The active unit, if it is working on a land improvement, spends its turn on it; when the
// effort is done the finalize command (BuildRoad...) is pushed for its tile.
void processWork();

// ---- Research (bunmei's engine.cpp; the graph itself is technologies.h) ----
// Ask the human faction `factionId` what to research next, with the controller.query selector.
// Does nothing for an autoPlayer: its AI chooses in its turn. By default it only asks when the
// faction needs asking (no target yet, or the one it had left the Frontier); `force` asks even
// when the current target is still valid, which is what endOfYear() does after a discovery --
// the Frontier just widened, so the choice is worth revisiting.  Also called when a faction
// founds its first city.
void chooseResearch(int factionId, bool force = false);

// ---- Land improvements (bunmei's engine.cpp) ----
// Irrigation needs a water source on one of the four orthogonal neighbours of (lat,lon): a
// RIVER tile (any variant, estuaries included), a LAKE, an OASIS resource, or a tile that is
// already irrigated (irrigation extends as a network). lat/lon are REAL map coordinates --
// the neighbours are read with map.cell(), never the screen-space map.north/south/east/west,
// which would add the viewing faction's map offset.
bool knowsImprovement(int factionid, int improvement);
bool tileHasWaterOasisOrIrrigationNearby(int lat, int lon);

// ---- Civilizations: the table factions are made from, and how they arise and are lost ----
// How many civilizations the table defines.
int numberOfFactionDefinitions();
// A new faction from table row `definition` (name, colour, rates, song). Not added to
// `factions`: factions.push_back() is what gives it its id.
Faction* createFaction(int definition);

// Registers the faction's *_CIVILIZATION perk (codes.h) in the DEE, under factionContext(f->id).
// Called once when the faction starts (game setup, /newciv); a loaded game gets it from the save.
void registerCivilization(Faction* f);
// The civilization's name in table row `definition`.
const char* factionDefinitionName(int definition);
// The table row of the civilization called `name` (case-insensitive: -faction romans works),
// -1 when there is none.
int findFactionDefinition(const char* name);
// The table rows a new game starts with, in turn order: `count` distinct civilizations, a
// random set in a random order. Row `selected` (the player's, -1 for none) is always among them.
std::vector<int> pickStartingCivilizations(int count, int selected);
// A faction's starting units (Settler, Warrior, Settler) on tile c, REAL coordinates.
void placeFactionUnits(Faction* f, coordinate c);
// The welcome message for the faction, and its song if a human plays it.
void welcomeFaction(Faction* f);
// True when faction f_id has no cities and no units left.
bool factionIsLost(int f_id);
// Pushes a RemoveFactionOrder when f_id has just lost its last city and unit. Called wherever
// a unit is deleted or a city is abandoned or changes hands.
void checkFactionLost(int f_id);

// ---- Fog of war ----
// Marks visible, for the unit's faction, every tile within its vision range. REAL coordinates.
void revealAround(Unit* unit);
// Every unit reveals its surroundings (world setup, and once per turn in bunmei's endOfYear()).
void updateFogOfWar();

// ---- Units ----
// Makes u the active unit (coordinator.a_u_id) and wakes it: unfortified, unsentried, and a
// working unit stops working.  Shared by the map-view unit click (usercontrols.cpp).
void activateUnit(Unit* u);
// The next unit of f_id that can still move this turn (round robin), CONTROLLING_NONE if none.
int nextMovableUnitId(int f_id);
// Cost in movement points of moving from a tile onto an adjacent one (real coordinates).
float travelCost(int fromlat, int fromlon, int tolat, int tolon);
LandEntry evaluateLandEntry(int f_id, mapcell &cell);
void completePendingMove(Unit* unit);
void switchUnitIfNoMovesLeft();
// Lat, lon are expressed in real map units.
void moveUnit(Unit* unit, int lat, int lon);

// ---- Combat (bunmei's engine.cpp) ----
// The unit of another faction on lat,lon that defends it (the last one found), and how many
// there are.
Unit* getDefender(int lat, int lon, int &numberofdefenders, int f_id);
// Moving onto a tile with a unit of a hostile (landSeizure) faction is an attack, whoever owns the
// tile (a guest that entered under open borders included): the higher of
// attack vs defense wins, a tie is a coin flip.  The loser is destroyed (its animation, then
// cleanUnits()); a winning attacker takes the tile, or steps back when a city or more defenders
// remain there.  Returns true when the move was a battle.  forceBreak: stop the move (a unit
// with no attack power).
bool attack(Unit* attacker, int lat, int lon, bool &forceBreak);
// A land unit moving into an undefended hostile city takes it, with every unit caught inside.
bool captureCity(Unit* invader, int lat, int lon, bool &forceBreak);
// ---- Commerce and naval moves (bunmei's engine.cpp) ----
// The city a faction's trade coins come from / go to (its capital, else its first city,
// else nullptr) -- the engine has no persistent per-faction coin pot.
City* factionTreasury(int faction_id);
// A foreign city whose faction is at PEACE or better: what a Transport can trade with.
bool canTradeWith(int faction, City* city);
// A Transport stepping onto such a city's tile opens the trade (Transport::tradecityid) instead
// of moving; a human also gets the commerce screen. Returns true when it handled it.
bool engageTrade(Unit* unit, int lat, int lon);
// The ship on lat,lon this unit could board: of its own faction and with room; nullptr if none.
Ship* findShipToBoard(Unit* passenger, int lat, int lon);
// The ship that has this unit aboard, nullptr if none.
Ship* shipCarrying(Unit* unit);
// Takes the unit off the ship that carries it (if any), onto the tile where the ship is.
void leaveShip(Unit* unit);
// A land unit boards the ship on lat,lon (sentried, moves 0), if it is Shippable and there is room.
bool moveOntoNavalUnit(Unit* passenger, Ship* navalunit, int lat, int lon);
// The ACTIVE ship moving onto free land unloads one passenger unit there (cargo stays aboard).
bool land(Unit* navalunit, int lat, int lon);
// A ship entering a city of its own faction docks there and every passenger unit gets off.
bool dockInCity(Unit* navalunit, int lat, int lon);

// Deletes the units whose destroy animation ended (Unit::isMarkedForDeletion()); a faction
// left with nothing is lost.  Every tick, from update().
void cleanUnits();
// The unit is gone at once, with no animation: disbanded, or nobody pays it. A ship at sea takes its
// passengers down with it.
void loseUnit(Unit* unit);
// The building is gone, with the perks that only it gave to the city.
void destroyBuilding(City* c, class Building* building);
bool moveForward(Unit* unit, int lat, int lon);
// One more than the highest unit id in `units` (ids are never reused while a unit lives).
int getNextUnitId();
// The id of the first unit of `faction` found in `units`, 0 when it has none.
int nextUnitId(int faction);
// The faction of the nearest unit of ANOTHER faction within radius tiles of unitId, -1 if none.
int findNearbyEnemyFactionId(int unitId, int radius);

// ---- Cities (bunmei's engine.cpp) ----
// Culture (README.md Culture section): every year each city's CULTURE heats the land around it,
// Q / (CULTURE_K * (d+1)^2) with d the unit-movement path over land, and a faction whose share
// of a tile's heat passes CULTURE_ALLEGIANCE takes the tile the way an army would. Spends every
// city's CULTURE. Called from endOfYear(). The two tuning constants are a first guess.
#define CULTURE_K           1.0f
#define CULTURE_THRESHOLD   0.25f
#define CULTURE_ALLEGIANCE  0.5f
void spreadCulture();

int getNextCityId();
City* findCityAt(int lat, int lon);
// Every unit standing on a World Model tile (passengers aboard a ship there included), in the
// order of the units table.  THE question "who is here": never compare positions by hand.
std::vector<Unit*> unitsAt(coordinate c);

// What a city gains this turn of COINS / SCIENCE / CULTURE by converting its TRADE at the
// faction's fundamental rates (0 for any other resource). Add it to getProductionRate() --
// it is the bulk of those three but not all of it -- see the note on the definition.
int cityTradeConversionRate(City* city, int r_id);

// What a city's perks add this turn to its tile production of a resource: a Forge
// (SHIELD_SURPLUS_CODE) adds 50% of its SHIELDS. 0 for anything else. Add it to getProductionRate().
int cityPerkProductionBonus(City* city, int r_id);

// What a city produces this turn of a resource, as the screens show it: its tiles, plus its
// TRADE converted at the faction's rates, plus its perk bonus, plus the LUXURY made from resources.  The city and info screens both use it.
int cityProductionRate(City* city, int r_id);

// The capital of a faction: where its cities send the city tax, and what pays its units. nullptr if
// it has none (lost); then there is no tax and nobody pays the units.
City* factionCapital(int faction_id);

// The city tax (Faction::citytax) on the coins a city gathers in a year, rounded down. 0 for the
// capital itself.
int cityTax(City* city, int gathered);

// What the city tax changes this turn in the coins of a city: minus what it pays, or for the capital
// everything the other cities send. For the city screen.
int cityTaxBalance(City* city);

// Sets City::growthfactor from the city's food perks (Granary HALF_POPULATION_CODE_1,
// Supermarket _2, Hospital _3): each one halves the food it needs to grow. Call it whenever the
// city's perks change (a building completed, a code registered, a game loaded).
void updateGrowthFactor(City* city);

// The factory for one BuildableId (buildable.h), or nullptr if no such buildable exists.
// The registry it looks in is the single list of what the game can build; a factory is
// stateless, so the pointer is shared rather than copied.
BuildableFactory* buildableFactoryById(int id);

// Every registered factory, in no particular order.
std::vector<BuildableFactory*> allBuildableFactories();

// The faction and the city have what the buildable depends on, and it is not a building the city
// already has. The resources are not checked: production waits for them.
bool canCityBuild(City* city, BuildableFactory* buildableFactory);

// The front of city->productionQueue is what the city builds now: drops the ones it cannot build
// and announces the first it can. The queue ends empty ("Nothing") if there is none.
void startNextProduction(City* city);

// Fills city->buildable with everything the city can currently build (based on the faction
// type -- this is all, for now). Does NOT clear the list first; callers that want a fresh
// list (e.g. Command::PopulateBuildableOrder) must clear() before calling.
void populateCityBuildables(City* city);

// Runs every Building in the city once for the year: a building that consumes commodities or
// mfg goods (Building::getConsumptionRate > 0 over ALL_COMMODITIES and ALL_MFG_GOODS) and produces
// mfg goods or commodities (Building::getProductionRate > 0 over the same ids) -- e.g. a Factory turning iron
// into tools, an Armory tools into guns -- deducts its inputs from city->resources and adds its outputs to city->resources,
// but only if the city stocks enough of every input (one of its either-of inputs is enough); a building short even one input
// produces and consumes nothing that year.  Called from endOfYear().
void operateCityBuildings(City* c);

// Once a year, after the buildings (endOfYear()): the city turns one of each ALL_LUXURY_RESOURCES
// it has, and may use (City::useresource), into one LUXURY.
void produceLuxury(City* c);

// Will the city have resource r_id to make LUXURY this year? Its stock, plus what it gathers and
// what its buildings make this year, minus what they take first. Ignores City::useresource.
bool luxuryResourceAvailable(City* c, int r_id);

// How much LUXURY produceLuxury() will make this year. Part of cityProductionRate().
int cityLuxuryConversionRate(City* c);

// The inputs `building` would consume this turn in city `c`: every required input plus ONE of
// its Building::getAlternativeInputs() (the first in stock). `enough` is false when any is short.
// Single source for operateCityBuildings() and the city screen's production row.
// An input the city may not use (City::useresource) stops the building: `enough` is false and
// `disabled` (if given) true. An either-of input is skipped instead, while another one is in stock.
std::vector<int> buildingInputs(City* c, class Building* building, bool& enough, bool* disabled = nullptr);

// Every turn (setUpFaction(), update()): faction pop and coins recomputed from the cities, each
// city's defended flag, its centre tile and its working-tile allowance.
void reSetCities();

// Storage of each commodity and manufactured good per city: 300, 600 with a Warehouse
// (STORAGE_EXPANSION_1), 900 with a Depot too (STORAGE_EXPANSION_2). 900 is the limit.
#define CITY_STORAGE_BASE 300
#define CITY_STORAGE_STEP 300
#define CITY_STORAGE_MAX  900
void capResources(City* c);

// /ruthless (teletype toggle): when true, any unit that takes an enemy city destroys it instead
// of conquering it, regardless of its population (captureCity()).
extern bool ruthless;

// Removes a city from the world: its worked tiles and its own tile go back to free land, and it
// is erased from `cities` and deleted. The caller messages and checks checkFactionLost().
void destroyCity(City* c);

void noFogForAll();

#endif // ENGINE_H
