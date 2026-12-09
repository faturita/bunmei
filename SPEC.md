# Bunmei - behaviour specified by the old testcases (001..086)

Written 2026-12-09, before testcase_001..086 (the GLUT bunmei's tests) are removed and replaced by bunmei2's
testcase_001..020 (bunmei2's tests, first numbered 201..220). Each line is one behaviour a test checked: `NNN` = the old testcase number.

Coverage by the new tests, in brackets:
- `[0xx]` the behaviour is also checked by that new testcase.
- `[0xx partial]` a new test touches the feature, but not this specific case.
- `[none]` nothing in the new 001..020 checks it: it stops being tested when the old test goes.

@NOTE: The coverage marks come from the test titles and the testcase descriptions in the archived PROJECT2.md
notes, not from reading every check() line by line. Treat `[0xx]` as "very likely", `[none]` as reliable.

## Units, combat and capture

- 002: a unit attacking an enemy unit wins and takes the tile. [018]
- 003: a defending unit successfully repels an attack. [018]
- 009: two civilizations fight over the same island; cities can be conquered. [018 partial]
- 010: a Settler cannot defend a city: the city is captured and flips to the conquering faction. [018]
- 055: a Ship (Trireme) cannot capture an enemy city (`captureCity()` bails for OCEANTYPE invaders); a land Warrior still captures the same undefended city. [none]
- 047: a one-tile step across the map's vertical wrap snaps (no full-screen slide); interior moves still animate. [none]

## Movement, path search and GoTo

- 016: movement debt: a mountain takes three turns to cross, roads cost a third of a move. [005 partial: pending move with debt]
- 017: path search weighs terrain movement costs, roads (1/3) and railroads (1/9). [017 partial: no roads/railroads]
- 013: naval GoTo: a Trireme lands troops on a coast and docks into its own city. [016 + 017 partial]
- 014: a GoTo click on a city selects it as the target without opening the city screen. [017 partial]
- 051: `findNavalUnit`/`moveOntoNavalUnit` work on a Galleon exactly as on a Trireme (through `Ship*`), and skip the non-Ship Galley. [none]

## Fog of war and map

- 018: per-faction fog of war: each faction sees only its own explored map. [003]
- 074: fog is advanced by `revealAround()` along the movement path, not by drawing (the simulator explores too). [003]
- 078: a unit spending its last moves on a step reveals around where it ends up, pending moves included. [005 partial]
- 061: the map view offset ('f'/'g') does not leak into the irrigation adjacency check or into `saveMap`; a landlocked ocean body is tagged LAKE, so its shore can be irrigated. [none]
- 066: tile production rates are not saved; `assignProductionRates()` refills them on a new world and in `loadMap()`, so an improved tile survives repeated save/load unchanged (an irrigated river tile used to go 2 -> 4 -> 8 -> 16). [none]

## Camera and zoom

- 006: the camera follows units on the enlarged map at every zoom level. [none]
- 007: each map dimension preset covers the screen at its default zoom. [none]
- 008: the game starts at the standard zoom, and zooming out N times centres the whole mapsize-N map. [none]

## Worker improvements

- 022: `BuildRoadOrder` takes several turns through `Unit::work()`. [007]
- 023: `BuildRailroadOrder` takes several turns through `Unit::work()`. [007 partial: no railroad]
- 024: clicking a working unit interrupts its improvement and resets its effort. [007]
- 027: Quarry/Camp/Derrick/Plantation require their matching special resource. [007 partial: quarry only]
- 038: irrigation is refused on HILLS/ARCTIC/MOUNTAINS and needs a RIVER/OASIS/LAKE/already-irrigated neighbour. [007]
- 039: the already-built guard covers every improvement (Road/Mine/Railroad/Quarry/Camp/Derrick/Plantation). [007 partial: road only]
- 015: road tiles draw one segment towards each neighbouring road, diagonals included. [none]

## Cities: founding, growth, headcount

- 004: picking a terrain spot to found new cities. [014 partial]
- 005: cities build Settlers and Settlers populate the continent (AI). [014]
- 011: a Settler stranded on enemy-owned land walks out on its own and founds a city. [none]
- 012: an AI Settler with no good city spot left on its landmass is disbanded. [none]
- 054: a blocked AI Settler does not freeze the game (`moveUnit()` zeroes its moves and clears its GoTo); `findCitySpot()` does not route through an enemy city's territory. [none]
- 020: faction 3 (Chinese) founds a city without crashing (`citynames[3]` populated). [002 partial]
- 052: `initNaming()` names all 18 civilizations; `pickFactionStartTiles()` returns that many DISTINCT land tiles. [002 + 003 partial]
- 076: headcount starts at and never drops below `CITY_BASE_HEADCOUNT`, follows the threshold table, climbs linearly with food; `reduceHeadCount` takes people out. [013 partial]
- 077: `JoinCityOrder` ('J'): a unit joins its own city, its headcount becomes food and pop, and it is disbanded. [013]

## Cities: production, buildables, resources

- 056: recipe interface `getRequiredResources()` + `fullfillment()`: single (Warrior), alternative (Swordman iron|copper) and conjunction (Depot shields+tools) recipes, plus the consume loop in `endOfYear()`. [013 + 015]
- 036: a city's buildable list leaves out a Building already built there, never a Unit. [012]
- 033: repeated `PopulateBuildableOrder` does not duplicate or grow the buildable list. [none]
- 028: commodities are gathered from every special resource in range, worked or not, gated by the required improvement. [015 partial]
- 045: a Factory consumes iron and produces tools every year (`operateCityBuildings`); tools appear in Resource Storage. [none]
- 053: `City::getBuildingConsumptionRate` totals building upkeep per resource, separate from population upkeep; the city UI draws the consumed/net split and per-building icons. [none]
- 075: LUXURY is a core resource: `FUNDAMENTAL_RATES` (4) and `CORE_RESOURCE_COUNT` (7) kept separate, so a rates[] loop cannot overwrite `Faction::song`; new cities stock it; TRADE converts at the 4th rate; terrain can yield it; it survives a save round trip. [none]

## City screen (UI)

- 025: clicking a city only opens its screen; stationed units are activated from the Units box. [012]
- 026: the Units box scrolls (up/down arrows) when there are more units than fit. [none]
- 029: the City Commodities / Commodities Storage boxes render; the storage list scrolls and clamps like the Units box. [none]
- 030: a near-miss click in the Change list's arrow column does not select a buildable. [none]
- 034: a buildable list shorter than the Change box stays top-justified. [none]
- 031: the Food Storage layout, sized from `getPopulationThresshold(pop)`, fits any population inside the box. [none]
- 035: the Granary reserve line is gated by `HALF_POPULATION_CODE` and stays inside the box for any population. [none]
- 057: the Change box sizes the shields grid to the queued buildable's cost and shows the recipe's ingredient icons. [012]
- 065: the City Resources box shows each city's SCIENCE and CULTURE under the gold row (`cityTradeConversionRate()`, TRADE_SURPLUS doubling included). [none]
- 085: City Resources draws nofood/nogold icons only when production does not cover consumption. [none]
- 086: Treasure box: `city->resources[COINS]` drawn as gold.png icons (nogold.png in debt), all inside the box. [none]
- 044: Resource Storage lists mfg goods after commodities (`getStockedResources`), shippable on a Wagon like commodities. [none]

## City tile work (commands)

- 032: tile work assignment goes through `AssignWorkTileOrder`/`processCommandOrders()`, not a direct change from `drawCityScreen()`. [012]
- 069: `DeAssignWorkTileOrder` frees exactly one tile per order while the city has more than pop+1, nothing once it does not; works when the whole surplus is on the centre row/column. [none]
- 070: `AssignTileOrder`/`DeAssignTileOrder` work or stop working one named tile, idempotently (already assigned, none left, centre, out of range, another city's land). [012 partial]

## Transport, commerce and market

- 042: loading/unloading commodities through the city UI (`LoadCargoOrder`/`UnloadCargoOrder`). [015]
- 046: Galleon: 6 cargo slots in the city UI (loads 6, refuses the 7th, unloads across the wider lon2 range). [none]
- 048: `engageTrade` opens the commerce screen at a foreign city at PEACE; buy/sell move resources and COINS between faction and city; buying is capped by what the faction can afford. [015]
- 050: a Transport can buy several separate 100-unit stacks of the SAME resource in its free cargo slots. [015 partial]
- 049: market screen (view 7): `getShippableStockForFaction()` sums stock over the faction's VISIBLE cities only; it draws without crashing. [015 partial]

## Information screen and dialogs

- 043: information screen (view 3): `getCitiesForFaction()` filters by faction; it draws without crashing. [020]
- 021: a dialog: clicking an option calls `selected()` with its index and closes the dialog. [010]

## Diplomacy and factions

- 019: land seizure, open borders and blocked entry follow the DefCon table. [010]
- 080: a new civilization gets the next id at the end; a lost one leaves and its land becomes free. [013 + 014]
- 081: `-faction` by name, shuffled starting civilizations, city names follow the civilization. [002]

## Culture

- 079: square-law culture heat over the unit-movement path takes and releases land like an army. [013 partial]

## Technologies and the DEE

- 058: tech graph scaffold: investing SCIENCE into Frontier techs, sigmoid(sum(science*w) - bias) fires Next techs, Frontier/Next bookkeeping, a discovery registers its code at faction scope. [011]
- 059: `initTechnologies()` (one graph per faction rooted at Language), `chooseResearch()` (AI roll, human selector), city SCIENCE pooled into `TechTree::advance()`, a discovery unlocks its gated buildable (Pottery -> Granary). [012 + 013 partial: Pottery->Granary not checked]
- 060: `/fundamental` pushes a `SetFundamentalRatesOrder` for the calling faction; with the scaled tech weights a discovery costs about 80 SCIENCE. [013 partial: cost not checked]
- 063: README.md's dependency factors are each dependency's SHARE of the technology's fan-in, summing to `TECH_DEFAULT_WEIGHT`; the bias grows by `TECH_BIAS_BASE` per hop of depth. [none]

## Commands (UI and AI only push orders)

- 071: map unit selection through `ActivateUnitOrder`: it packs up a fortified unit, wakes a sentried one, interrupts a working one, and refuses another faction's unit. [005 partial]
- 072: `SetAutoPlayerOrder`, `SetDiplomacyOrder`, `RegisterDependencyOrder`: validated on the client and again in the handler; malformed orders pushed directly are refused. [009 + 010 + 014]
- 073: Change goes through `ChangeProductionOrder` (refuses a buildable the city cannot build); the Units box pushes `ActivateUnitOrder`. [012 partial]
- 074: the GoTo click pushes `SetUnitDestinationOrder`; the research selector pushes `SetResearchTargetOrder`; both handlers re-check ownership/validity. [011 + 017]
- 083: CommandOrder serialization: id and year stamped at push, one-line round trip, malformed lines refused, every processed command in the match log. [none]
- 084: the AI acts through commands: production (only what it can build), Settler and Swordman destinations, one order per decision. [014 partial]

## Savegames

- 037: `/savemap` writes saves/<name>.map; a marked tile round-trips. [019]
- 040: `/save` writes into saves/ with a paired map that keeps improvements and per-faction visibility. [019]
- 041: a city's working tiles survive `loadCities()` (not reduced to the centre). [none]
- 062: the DEE registry (world/faction/city scope) and each faction's tech progress are saved; the graph and Frontier/Next are rebuilt on load. [019]
- 064: a city's CAPITAL flag survives `loadCities()` (every city used to come back a capital). [019]
- 067: unit status (fortified/sentried/automated with destination, the improvement being built, restarted from full effort) and ship cargo (boarded units by id, resource stacks) are saved. [019]
- 068: header BUNMEISV + payload length + MD5 + format and game version; `readSaveGame()` refuses bad magic, truncation, a flipped byte in payload or digest, an unknown version; MD5 known-answer tests (RFC 1321). [019 partial: one flipped byte only]
- 082: the faction list round-trips: ids, gaps, turn order, next id, civilizations, players, rates. [019]

## Not a behaviour

- 001: a scratch test (Boost graph experiments, coordinate `adjust` printouts) that checks nothing.
