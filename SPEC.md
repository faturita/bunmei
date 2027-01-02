# Bunmei

Bunmei is a remake of an old amazing game, and also a very good game series.  

## Design Rules

* Every aspect of the game can be automated
* The game can be fully simulated (without graphics).
* The game mechanics are mediated through an intermediate language (command model)

## Map
The standard map size is 72x48. 

| Map Size | Effective Size | Default Zoom Level |
|---|---|---|
| 1 | 72x48 | 1.0 |
| 2 | 144x96 | 0.5 |
| 3 | 288x192 | 0.25 |
| 4 | 576x384 | 0.125 |
| 5 | 1152x768 | 0.0625 |

Latitud determines the relation to the equator, increasing towards south. Longitud are the meridians, increasing towards east.  (Zero, Zero) is the center of the scren.  But, the map can be shifted sideways on the screen, moving the zero,zero position. The northern and sourthern part of the map work like in a Oblate Spheroid, so going north from longitud L at the top, means coming from the north at longitud -L, symmetric in relation to the zero meridian.  Of course as long as is possible to make the movement according to the unit.  This can change sea warfare.  The map generation system depends on the size map and currently the generation procedure is very rough.

### Coordinate Models

There are three coordinate models.  Each one has its own arithmetic and they are never mixed.

**World Model** (lat,lon).  This is the world as the player sees it on the top left minimap: (0,0) is
the centre of the world.  Latitude grows towards the south and longitude towards the east.  For the
standard 72x48 map, lat goes from -24 to 23 and lon from -36 to 35.  Every (lat,lon) of the game
engine is in the World Model, and a coordinate outside these bounds has no meaning: the engine
refuses or stops on it, it never fixes it silently.

The arithmetic of the World Model is spheroidal:
- Moving east from the last meridian comes back on the first one: (0,35) -> (0,-36).
- Moving past a pole stays on the last row and mirrors the longitude around the zero meridian:
  longitude L becomes -L-1.  Moving south from (23,-23) arrives at (23,22).

All arithmetic on World Model coordinates (a neighbour tile, a step, a path) goes through this rule
and nothing else.

**Map Screen Model**.  How the map is laid out to be drawn: the World Model shifted by the view
offset, so that map (0,0) is where the map is centred on the screen.  The player can shift the map
sideways (meridians) and the zero meridian moves with it.  Converting from World to Map Screen and
back is the only way to go from one model to the other.

**Screen Model**.  Pixels and zoom level.  It is handled by the renderer (GLSL), outside the game
engine.

Rules:
- Units, cities, orders (CommandOrders), savegames and AIs only use World Model coordinates.  An order
  that brings a coordinate outside the World Model is refused.
- What stands on a tile (units, a city) is asked to the engine by its World Model coordinate, never
  by comparing coordinates by hand.
- Only drawing and the mouse use the Map Screen Model.

## Map Naming

First discoverers can name geographical features and that goes into the map for all the factions.  For instance a lonely mountain in the middle of a plain, must have a name.  Civilizations are connected to their land, and naming is a way to establish that connection. @TODO

## Civilizations and Factions

There are several factions in the game.  Citynames are hardcoded as well as faction names.  They are setup when the game starts.  New civilizations can appear out of nowhere, and also as a split or schism from an existing civilization.

When a faction lost all their cities AND their units, that faction is lost (and its AI/user looses).

| # | Faction | Color (R, G, B) |
|---|---|---|
| 1 | Vikings | 255, 0, 0 |
| 2 | Romans | 255, 255, 255 |
| 3 | Greeks | 0, 0, 255 |
| 4 | Chinese | 0, 255, 255 |
| 5 | Egyptians | 255, 255, 0 |
| 6 | Babylonians | 0, 255, 0 |
| 7 | English | 100, 33, 100 |
| 8 | Mongols | 128, 128, 128 |
| 9 | Russians | 160, 20, 40 |
| 10 | Zulus | 20, 130, 40 |
| 11 | Germans | 40, 70, 130 |
| 12 | French | 90, 140, 230 |
| 13 | Aztec | 235, 175, 30 |
| 14 | Americans | 40, 170, 160 |
| 15 | Indians | 190, 190, 190 |
| 16 | Incan | 200, 130, 20 |
| 17 | Japanese | 245, 225, 230 |
| 18 | Spanish | 200, 90, 40 |

## Land Ownership

Land tiles belong to a faction and/or to a city.  When a unit moves into a tile, it owns the tile until it moves away from it.  However, units execute this land seizure when they are at war with other civilizations (it depends on the diplomacy between them).  Culture from cities generate ownership of tiles around them.  Culture spread ownership. And of course, armies can change that.  At the same time, armies need Line of Sight from their cities to keep fighting.  And this is determined by tile ownership rules.  Land ownership allows to access resources on the map, and it is also required in combat.

## Diplomacy and Wars

Civs have a relation between each other which goes from 1 to 8 (check table).  Indeed, it is a transition graph, a finite state machine.  Each state has a property which identifies the seizure or not of land: this means, what happen when a unit moves into a tile which belongs to the other, if it flips or not the ownership.  So all the factions are in a star configuration against all the other and their relations with each one of them is governed by a transition graph.


| DefCon ID | Relation Status | Land Seizure | Open Borders |
|---|---|---|---|
| 0 | No contact | Yes | Yes |
| 1 | Foe | Yes | Yes |
| 2 | Ceasefire | No | No |
| 3 | Armistice | No | No |
| 4 | Peace | No | No |
| 5 | Non Agression Agreement | No | No |
| 6 | Trade Agreement | No | Yes |
| 7 | Coalition | No | Yes |
| 8 | Vassalage | No | Yes |

War (Foe) can be declared by any faction on its own.  Every other relation has to be agreed by both sides with a handshake, similar to how SSL agrees on a ciphersuite:

- A faction offers the highest relation it would accept.  For instance, 8 (Vassalage).
- The other one answers with the highest relation it would accept.  For instance, 7 (Coalition).
- They agree on the lower of the two: 7 (Coalition).

An offer can be refused, and then nothing changes, except when there was no contact before: refusing the first emissary makes them foes.  An offer that is not answered by the end of the next year expires.

So, 
- **Open Borders**: this flag determines if the movement can be executed or not, i.e. if the unit invading a foreign land tile (owned by a another faction) if that can be done or not.  If the flag is false it is a place where the unit cannot move and should be excluded from the tree traversal algorithms.
- **Land Seizure**: this flag determines what happen when an enemy unit moves into an enemy tile.  If this flag is true, it means that the invading unit captures the tile and change the ownership.  So a city will loose access to this working tile and should assign by the default assignment algorithm a different one.

@TODO: What to do when the diplomacy status change but the units are around for instance across enemy lines !

## Science

Instead of selecting what scientific advance do you seek, you can invest research points into things that you already know.  The science tree connects all the different discoveries with a sigmoid weighted linear activation.  For instance, investing in Alphabet and Mathematics may lead to the discovery of Astronomy.  But it doesn't really make sense to invest in what you already do not know (like other games like this do).  So the idea is have like a multilayered neural network where the each node correspond to a concrete scientific discovery and the sigmoid function depends on weights that are increased as long as they are invested.  This will produce the triggering of each one of the discoveries, which now will look more random and it will depend on what do you invest.  

Discoveries are winner-takes-all.  When a technology is discovered it siphons all the science accumulated in its dependencies, which go back to zero.  If several technologies could be discovered at the same time, the one with the strongest activation goes first and the others are evaluated again with the science that is left.  This avoids having a lot of discoveries at the same time.

The discovery of a technology or other achievements enable unit productions or resource production.  Everything is mediated through the commands.

| Tech | Technology Code | Dependencies |
|---|---:|---|
| Language | `0x01` | - |
| Hunting | `0x02` | Language (1.0) |
| Agriculture | `0x03` | Hunting (1.0) |
| Fishing | `0x04` | Hunting (1.0) |
| Mining | `0x05` | Language (0.9), Hunting (0.8) |
| Masonry | `0x06` | Mining (1.0)|
| The Wheel | `0x07` | Agriculture (1.0) |
| Archery | `0x08` | Fishing (0.8), Hunting (0.7) |
| Warrior Code | `0x09` | Archery (0.8), Hunting (0.9) |
| Bronze Working | `0x0A` | Mining (0.8), Hunting (0.8) |
| Animal Husbandry | `0x0B` | Agriculture (0.8), Hunting (0.9) |
| Pottery | `0x0C` | Masonry (1.0), Agriculture (1.0) |
| Alphabet | `0x0D` | Language (1.0) |
| Ceremonial Burial | `0x0E` | Warrior Code (1.0) |
| Writing | `0x0F` | Alphabet (1.0) |
| Mathematics | `0x10` | Masonry (0.7), Alphabet (0.9) |
| Iron Working | `0x11` | Mining (0.3), Bronze Working (1.0) |
| Horseback Riding | `0x12` | Warrior Code (1.0), Animal Husbandry (1.0)*, Archery (0.9) |
| Construction | `0x13` | Masonry (1.0)*, Iron Working (0.9), Mathematics (0.8), The Wheel (0.9) |
| Currency | `0x14` | Iron Working (1.0), Mathematics (1.0) |
| Mysticism | `0x15` | Ceremonial Burial (1.0) |
| Map Making | `0x16` | Fishing (1.0), Alphabet (1.0), Pottery (1.0) |
| Polytheism | `0x17` | Warrior Code (0.9), Mysticism (1.0) |
| Literature | `0x18` | Writing (1.0)*, Alphabet (0.8) |
| Code of Laws | `0x19` | Writing (1.0), Warrior Code (1.0)|
| Philosophy | `0x1A` | Mathematics (0.9), Writing (1.0) |
| Metal Casting | `0x1B` | Iron Working (0.9), Construction (0.8) |
| Monotheism | `0x1C` | Mysticism (0.9), Polytheism (1.0)|
| Republic | `0x1D` | Code of Laws (1.0), Philosophy (1.0) |
| Monarchy | `0x1E` | Polytheism (0.9), Monotheism (1.0)|
| Feudalism | `0x1F` | Archery (0.7), Monarchy (1.0), Currency (0.9) |
| Ship Building | `0x20` | Construction (1.0), Map Making (1.0), Metal Casting (1.0), Feudalism (1.0) |
| Theology | `0x21` | Monotheism (1.0), Philosophy (1.0) |
| Education | `0x22` | Alphabet (0.7), Literature (0.9), Republic (1.0), Theology (1.0) |
| Astronomy | `0x23` | Alphabet (0.7), Mathematics (0.8), Map Making (0.8), Ceremonial Burial (0.8), Ship Building (1.0), Education (1.0) |
| Banking | `0x24` | Currency (0.9)*, Code of Laws (0.9), Education (1.0) |
| Chivalry | `0x25` | Monotheism (0.9), Feudalism (1.0), Monarchy (1.0), Theology (0.9) |
| Physics | `0x26` | Alphabet (0.7), Mathematics (0.7), Iron Working (0.8), Astronomy (1.0)|
| Gunpowder | `0x27` | Pottery (0.6), Ceremonial Burial (0.5), Feudalism (1.0) |
| Magnetism | `0x28` | Map Making (0.6), Iron Working (0.6), Ship Building (0.9), Astronomy (1.0) |
| Chemistry | `0x29` | Ceremonial Burial (0.4), Pottery (0.4), Gunpowder (0.9), Physics (1.0) |
| Metallurgy | `0x2A` | Iron Working (0.5), Bronze Working (0.5), Metal Casting (0.8), Chemistry (1.0) |
| Charters | `0x2B` | Currency (0.5), Banking (0.7), Writing (0.4), Code of Laws (0.4), Philosophy (1.0) |
| Music | `0x2C` | Ceremonial Burial (0.4), Mathematics (0.2), Literature (0.3), Mysticism (0.5), Education (1.0) |
| Steam Power  | `0x2D` | Education (0.1), Chemistry (0.2), Physics (0.4), Metal Casting (0.3) | 
| Railroad     | `0x2E` | Steam Power (0.6)*, Metallurgy (0.4) |
| Industrialization | `0x2F` | Steam Power (0.9), Charters (1.0), Magnetism (0.9), Code of Laws (0.8), Currency (0.5), Metallurgy (0.7) |
| Medicine          | `0x30` | Chemistry (0.2), Education (0.2), Philosophy (0.1), Physics (0.1) |
| Scientific Method | `0x31` | Medicine (0.3), Physics (0.3), Magnetism (0.2) |
| Military Tradition | `0x32` | Warrior Code (0.3), Horseback Riding (0.3), Literature (0.5), Chivalry (0.6), Education (0.7), Gunpowder (0.8), Chemistry (0.9) |
| Capitalism | `0x33` |  Industrialization (0.2), Charters (0.5), Ship Building (0.2) |
| Communism  | `0x34` | Industrialization (0.4), Charters (0.2), Philosophy (0.3) |
| Fascism    | `0x35` | Communism (0.4), Capitalism (0.4), Industrialization (0.1) |
| Steel      | `0x36` | Industrialization (0.2), Metallurgy (0.4)*, Chemistry (0.2) |
| Combustion | `0x37` | Chemistry (0.5), Capitalism (0.4), Physics (0.3) |
| Electricity| `0x38` | Steam Power (0.2), Combustion (0.2), Magnetism (0.2), Physics (0.2) |
| Plastics   | `0x39` | Scientific Method (0.2), Chemistry (0.3), Combustion (0.4), Capitalism (0.1) |
| Automobiles | `0x3A` | Steel (0.3), Combustion (0.6)*, Industrialization (0.3) |
| Flight     | `0x3B` | Combustion (0.2), Steel (0.2), Astronomy (0.2) |
| Atomic Theory | `0x3C` | Scientific Method (0.2), Physics (0.5), Magnetism (0.5), Electricity (0.2), Education (0.2) |
| Sanitation | `0x3D` | Scientific Method (0.2), Medicine (0.9), Capitalism (0.2) |
| Refrigeration | `0x3E` | Medicine (0.3), Chemistry (0.2), Electricity (0.4) |
| Luftwaffe  | `0x3F` | Flight (0.7)*, Military Tradition (0.2), Fascism (0.2)  |
| Nuclear Energy | `0x40` | Atomic Theory (0.6)*, Magnetism (0.7), Education (0.2) |
| Electronics | `0x41` | Atomic Theory (0.3), Magnetism (0.3), Electricity (0.4)* |
| Rocketry   | `0x42` | Flight (0.8), Astronomy (0.3), Electronics (0.2) |
| Computers | `0x43` | Electronics (0.8), Education (0.2), Mathematics (0.2)* |
| Robotics | `0x44` | Electronics (0.3), Computers (0.7), Industrialization (0.2) |
| Artificial Intelligence | `0x45` | Electronics (0.6), Computers (0.7)*, Mathematics (0.3) |
| Fusion  | `0x46` | Computers (0.4), Nuclear Energy (0.9)*, Atomic Theory (0.3) |

## Units

| Unit | MOVEMENT_TYPE | Dep Tech  | (aw,dw,moves) | Commodity  | Required Perk |
|---|---|---|---|---|---|
| Settler         | L | -                     | (0,0,1) | 40 + 25 Food | - |
| Worker          | L | -                     | (0,0,2) | 40 |  |
| Wagon           | L | The Wheel             | (0,0,2) | 40 | - |
| Warrior         | L | -                     | (1,1,2) | 40 | - |
| Impi            | L | -                     | (3,3,2) | 40 | ZULU_CIVILIZATION |
| Scout           | L | Animal Husbandry      | (0,0,3) | 40 | - |
| Archer          | L | Archery               | (1,2,1) | 40 | - |
| Slake           | L | -                     | (0,0,1) | Capturing Workers and Settlers and from disbanding cities | - |
| Phalanx         | L | Bronze Working        | (3,2,1) | 40 | - |
| Hoplita         | L | Bronze Working        | (5,4,1) | 40 + 100 Iron/Copper | GREEK_CIVILIZATION |
| Spearman        | L | Warrior Code          | (1,3,1) | 40 | - |
| Swordman        | L | Iron Working          | (4,1,1) | 40 + 25 Iron/Copper | - |
| Pretorian       | L | Iron Working          | (5,1,1) | 60 + 25 Iron/Copper | - |
| Axeman          | L | Iron Working          | (3,1,1) | 40 + 25 Iron/Copper | - |
| Horseman        | L | Horseback Riding      | (2,1,4) | 40 + 25 Horses | - |
| Chariot         | L | The Wheel             | (3,1,4) | 50 + 25 Horses | - |
| War Elephant    | L | Animal Husbandry      | (4,1,4) | 200 + 25 Elephants | - |
| Catapult        | L | Construction          | (6,1,1) | 60 | - |
| Trebuchet       | L | Metal Casting         | (7,1,1) | 80 + 10 Iron/Copper | - |
| Trireme         | O | Map Making            | (2,1,4) (2) | 40 | - |
| Galley          | O | Map Making + Horseback Riding  | (1,1,4) | 40 | - |
| Horse Archer    | L | Animal Husbandry + Horseback Riding | (2,1,4) | 200 + 25 Horses | - |
| Merchantman     | O | Metallurgy            | (4,1,5) (4) | 100 + 50 Copper | - |
| Galleon         | O | Ship Building         | (4,1,4) (6) | 200 + 100 Iron | - |
| Maceman         | L | Feudalism             | (5,5,1) | 60 + 30 Iron/Copper | - |
| Conquistador    | L | Feudalism             | (6,5,1) | 40 + 20 Iron/Copper | SPANISH_CIVILIZATION |
| Musketman       | L | Gunpowder             | (6,6,1) | 50  + 20 Guns | - |
| Redcoat         | L | Gunpowder             | (7,6,1) | 50  + 30 Guns | ENGLISH_CIVILIZATION |
| Man-Of-War      | O | Charters              | (7,5,5) (2) | 200 + 100 Guns | - |
| Granadier       | L | Chemistry             | (7,4,1) | 60  + 30 Guns + 10 Gunpowder | - |
| Cavalry         | L | Military Tradition    | (6,3,3) | 60 + 50 Horses + 50 Guns | - |
| Cannon          | L | Metallurgy            | (8,2,1) | 20  + 100 Iron | - |
| Diplomat        | L | Philosophy            | (1,1,3) | 40  | - |
| Troopship       | O | Combustion            | (3,6,6) (6) | 100 + 20 Oil | - |
| Rifleman        | L | Electricity           | (7,10,1)| 50 + 20 Gun | - | 
| Marine          | L | Electricity           | (9,10,1)| 50 + 20 Gun | AMERICAN_CIVILIZATION |
| Spy             | L | Fascism               | (1,1,3) | 80  | - |
| Tank            | L | Combustion            | (12, 10, 3) | 100 + 20 Steel + 20 Oil| - |
| Cruiser         | O | Steel                 | (10,8,7) (0) | 300 + 20 Steel + 20 Oil|-|
| Mech Infrantry  | L | Combustion + Electronics| (10,12,3) | 100 + 20 Steel + 20 Electronics | - |
| Rocket Launcher | L | Electronics           | (13,5,2) | 300  + 50 Aluminium + 50 Oil | - |
| Humvee          | L | Computers             | (10,10,4) | 50 + 20 Oil | - |
| Gunship         | A | Luftwaffe + Computers | (14,8,8)  | 100 + 50 Aluminium + 50 Oil | - |
| Missile         | A | Rocketry + Electronics| (20,1,10) | 500  + 50 Aluminium | - |
| Nuclear         | A | Rocketry + Nuclear Energy | (100,1,40) | 1000  + 20 Uranium | WONDER_MANHATTAN_PROJECT |
| Drone           | A | Artificial Intelligence   | (10,2,10) | 40  + 20 Robots | - |
| Fighter         | A | Flight                    | (13,2,10) | 70  + 10 Aluminium + 20 Oil | - |
| Bomber          | A | Luftwaffe                 | (20,1,20) | 100  + 20 Aluminium + 20 Oil | - |

Movement types are L:LANDTYPE, A:AIRTYPE, O:OCEANTYPE.

Units should strip population from their city, and they could rejoin the city back.  Fortify them help them to recover their headcounts (soldiers) from a nearby city with LoS.  So all the units have a headcount field which determines the amount of soldiers or the amount of population that the unit has. So every unit can join back a city and increase city population according to the growth rate rule of population.

## Cities

| Building          | Dep Tech          | Build Requirements | City-Perk Required         | City-Perk Produced         | Manufacture          |
|-------------------|-------------------|--------------------|----------------------------|----------------------------|----------------------|
| Palace            | -                 | 1000              | -                          | 0x01                       |                      |
| Barracks          | Warrior Code      | 50                 |                            | VETERAN_CODE               |                      |
| Granary           | Pottery           | 50                 |                            | HALF_POPULATION_CODE_1     | -                    |
| Market            | Currency          | 80                 | -                          | TRADE_SURPLUS_CODE         | -                    |
| Collosseum        | Writing           | 50                 | -                          | 0x05                       | -                    |
| Temple            | Ceremonial Burial |                    | -                          | 0x06                       | -                    |
| University        | Education         |                    | -                          | 0x07                       | -                    |
| Theatre           | Music             |                    | -                          | 0x08                       | -                    |
| Stable            | Horseback Riding  | 60                 | -                          | VETERAN_RIDER              | horses→2 horses      |
| Warehouse         | Pottery           | 100                | -                          | STORAGE_EXPANSION_1        | -                    |
| Observatory       | Astronomy         | 200                | -                          | SAILING_EFFICIENCY         |                      |
| Monument          | Mysticism         |                    | -                          |                            |                      |
| Lighthouse        | Map Making        |                    | -                          |                            |                      |
| Library           | Writing           |                    | -                          | SCIENCE_SURPLUS_CODE       |                      |
| Harbor            | Map Making        |                    | -                          |                            |                      |
| Grocer            | Charters          |                    | TRADE_SURPLUS_CODE         | GOLD_SURPLUS_CODE          |                      |
| Forge             | Feudalism         | 100                | -                          | SHIELD_SURPLUS_CODE_1      |                      |
| Factory           | Ship Building     | 200                | SHIELD_SURPLUS_CODE        |                            | iron/copper→tools    |
| Depot             |                   | 100, 100 Tools     | STORAGE_EXPANSION_1        | STORAGE_EXPANSION_2        |                      |
| CourtHouse        |                   | 80                 | -                          | PROSPERITY_FACTOR_ADD      |                      |
| Cathedral         |                   | 300, 200 Tools     | -                          |                            |                      |
| Castle            |                   |                    | -                          | BOOST_CITY_DEFENSE_1         |                      |
| Fort              |                   |                    | -                          | SLOWDOWN_SHIPS, BOOST_CITY_DEFENSE_2 |                      |
| Fortress          |                   |                    | -                          | Allow firing and stopping enemy units that come around the sea city |                      |
| Bank              |                   |                    | -                          | Duplicates trade output in the city |                      |
| Aqueduct          | Construction      | 200                | -                          | CITY_TILE_IRRIGATION       |                      |
| Supermarket       | Refrigeration     | 100, 20 Oil        | -                          | HALF_POPULATION_CODE_2         |                      |
| Hospital          | Sanitation        | 200, 20 Pharmaceuticals | -                     | HALF_POPULATION_CODE_3         |                      |
| Power Plant       | Electricity       | 200, 100 Coal      | SHIELD_SURPLUS_CODE_1      | SHIELD_SURPLUS_CODE_2      |                      |
| Nuclear Plant     | Nuclear Energy    | 300, 200 Uranium   | SHIELD_SURPLUS_CODE_1      | SHIELD_SURPLUS_CODE_2      |                      |
| Power Dam         | Electronics       | 300, 100 Tools     | CITY_ON_A_RIVER,SHIELD_SURPLUS_CODE_1 | SHIELD_SURPLUS_CODE_2 |                |
| Fusion Reactor   | Fusion           | 1000, 300 Uranium  | SHIELD_SURPLUS_CODE_2      | SHIELD_SURPLUS_CODE_3      |                      |
| Rolling House     | Charters          | 100                | -                          |                            | tobacco→cigars       |
| Processing Plant  | Ship Building     | 100                | -                          |                            | sugar→rum            |
| Armory            | Gunpowder         | 100,50 Tools       | -                          |                            | tools+gunpowder→guns           |
| Textile Mill      | Steam Power       | 100                | -                          |                            | cotton/furs→textiles |
| Steelworks        | Steel             | 100,100 Tools      | -                          |                            | tools→steel          |
| Assembly Plant    | Automobiles       | 100,100 Tools       | -                          |                            | steel+oil→automobiles |
| Oil Refinery      | Plastics          | 100,100 Tools       | -                          |                            | oil→plastics         |
| Pharma            | Medicine          | 100,100 Tools       | -                          |                            | spices/furs/sugar→pharmaceuticals |
| Semiconductor Fab | Electronics       | 100,100 Tools       | -                          |                            | aluminium/litium/silver→electronics |
| Gigafactory       | Robotics          | 100,100 Tools       | -                          |                            | electronics+steel→robots |

* City perks for the dependency tree

| Perk |  Code |  Description |
|---|---|---|
| VETERAN_CODE                  | 0x02         |  Units created in the city have attack and defense increased by 100%.|
| HALF_POPULATION_CODE          | 0x03         |  The amount of food required for population growth is reduced by half.|
| TRADE_SURPLUS_CODE            | 0x04         |  Trade output in the city increases by 100%.|
| GOLD_SURPLUS_CODE.            | 0x05         |  Gold production per turn increase 20%.|
| VETERAN_RIDER                 | 0x09         |  Horseman, Horsemanarcher, Cavalry = RIDERS set, have attack increased by 50%. |
| STORAGE_EXPANSION_1           | 0x0a         |  Storage of each resource in the city increases from 300 to 600.|
| STORAGE_EXPANSION_2           | 0x0b         |  Storage of each resource in the city increases a further 300, from 600 to 900 (the limit).|
| SCIENCE_SURPLUS_CODE          | 0x0c         |  Duplicates science output in the city.|
| SHIELD_SURPLUS_CODE           | 0x13         |  Shield production in the city increases by 50%.  Produced by the Forge.  Required to build a Factory.|
| PROSPERITY_FACTOR_ADD.        | 0x0d         |  Increase the FACTOR that affects how luxury decrease subsistance and affluency.|
| SAILING_EFFICIENCY.           | 0x0e.        |  Ships produced in this city get a +1 movement increase. |
| BOOST_CITY_DEFENSE_1          | 0x0f         |  Units stationed in the city get a 2x boost in their city param while defending. |
| BOOST_CITY_DEFENSE_2.         | 0x10         |  Units stationed in the city get a 3x boost in their city param while defending. |
| SLOWDOWN_SHIPS.               | 0x11         |  Enemy ships movements are reduced by 2 |
| FIRE_NEARBY_SHIPS.            | 0x12         |  City can fire their cannons to nearby ships |
| CITY_TILE_IRRIGATION          | 0x14         |  Allow irrigation on the city tile without nearby water and from there allows to irrigate neighbouring tiles |
| HALF_POPULATION_CODE_2        | 0x15         |  The amount of food required for population growth is reduced by half.| 
| HALF_POPULATION_CODE_3        | 0x16         |  The amount of food required for population growth is reduced by half.|

* Wonders

| Wonder | Required tech | Resources  |  Produced Perk |
|---|---|---|
| Manhattan Project | Nuclear Energy | 1000, 500 Uranium | WONDER_MANHATTAN_PROJECT |


## Resources

There are six basic core resources: food, shields, trade, coins, science, and culture.  

| Resource | 
|---|
| Food      | 
| Shields    | 
| Trade      | 
| Coins      | 
| Science    | 
| Culture    | 
| Luxury     |

Food allows population survive and growth.  Shields power production.  Trade represent commercial activities and it can be converted into Coins, Science, Culture and Luxury by the fundamental tax rate.  Coins are accumulated by the government on each city, Science goes for research funding and Culture promotes borders and landownership.  Luxury empowers population wealth and is a measure of how much power you can grab from your population to do stuff.

Special resources can appear on the map.  They can change tile production but at the same time they allow the production of commodities which can be accumulated in the city.  Cities can access special resources inside city tiles, without having to work on them.  @TODO Factions can access other nearby special resources as long as the LoS is established and the faction owns the special resource tile.

The resources and their commodities are:

| Resource | Scientific Advancement  | Improvement on tile  |  Commodity |
|---|---|---|---|
| Gold      | -                 | Mine | - |
| Copper    | Bronze Working    | Mine | Copper |
| Iron      | Iron Working      | Mine | Iron |
| Silver    | Mining            | Mine | Silver |
| Marble    | Masonry           | Quarry | Marble |
| Fish      | -                 | -    | - |
| Doe       | Hunting           | Camp   | Furs |
| Game      | Hunting           | Camp | Furs |
| Seal      | Hunting.          | Camp | Furs |
| Whales    | -                 | -    | Traan |
| Oasis     | -                 | -    | - |
| Geoshield | -                 | -    | - |
| Gems      | Iron Working      | Mine | Gems |
| Horse     | Horseback Riding  | -    | Horses |
| Cattle    | Animal Husbrandry | -    | Meat |
| Elephants | Hunting           | -    | Elephants |
| Silk      | -                 | -    | Silk |
| Grapes    | Feudalism.        | Plantation | Wine |
| Spices    | -                 | -    | Spices |
| Gunpowder | Gunpowder         | -    | Gunpowder |
| Sugar     | -                 | Plantation | Sugar |
| Tobacco   | -                 | Plantation | Tobacco |
| Cotton    | -                 | Plantation | Cotton |
| Carbon    | Industrialization | Mine | Carbon |
| Uranium   | Nuclear Theory    | Mine | Uranium |
| Oil       | Combustion        | Derrick | Oil |
| Litium    | Electronics       | Mine | Litium |
| Aluminium | Electronics       | Mine | Aluminium |
| Helium-3  | Fusion           | Mine | Hellium-3 |

(some special resources do not produce any commodity)

Commodities are gathered in the cities without working their respective tiles.  So, the city will gather each turn the commodity produced by all the tiles around with some special resources as long as the tiles are free, belong to the city or to the faction.

Tiles with special resources owned by a faction by the presence of military forces are available to neaby cities by LoS.

### Improvements 

Improvements are built by a Worker on the tile it stands on. The Worker works off the effort with its moves, 2 points per turn.  An improvement already on the tile cannot be built again.

| Improvement | Key | Effort (turns) | Where it can be built | Tech Requirement | Effect |
|---|---|---|---|---|
| Road       | r | 9 (5)  | Any land tile | The Wheel | Moving along a road costs 1/3.  Shields +1, Trade +1, Coins +1, Science x2, Culture x2 |
| Railroad   | R | 9 (5)  | Any land tile (a road is not required).  | Railroad | Moving along a railroad costs 1/9.  Shields +1, Trade x2 +1, Coins x2 +1, Science x3 +1, Culture x3 +1 |
| Irrigation | I | 9 (5)  | Not on Hills, Arctic, Mountains, Swamp or Forest.  A river, river mouth, lake, oasis or irrigated tile must be next to it (N, S, E or W). Or a city with Aqueduct |  Agriculture | Food x2 |
| Mine       | M | 9 (5)  | Any land tile.  | Mining  | Shields x2.  Gold, Copper, Iron, Silver, Gems, Carbon, Uranium, Litium, Aluminium and Helium-3 give their commodity only with a mine |
| Quarry     | U | 9 (5)  | Only on Marble | Masonry | Marble gives its commodity |
| Camp       | A | 6 (3)  | Only on Doe, Game or Seal | Animal Husbandry | They give Furs |
| Derrick    | E | 12 (6) | Only on Oil | Industrialization | Oil gives its commodity |
| Plantation | P | 6 (3)  | Only on Grapes, Sugar, Tobacco or Cotton | Agriculture | They give Wine, Sugar, Tobacco or Cotton |
| Clean      | L | 12 (6) | Only on Swamp, Jungle or Forest | Steel | The tile changes its terrain: Swamp and Jungle become Grassland, Forest becomes Plains, with the yields of the new terrain.  The special resource and the improvements on the tile stay |

The yield effects apply to the tile's base rate: multiplied first, then added (e.g. a road on a 2-trade tile gives 3).  Several improvements on one tile combine.  Quarry, Camp, Derrick and Plantation do not change the tile yields; they only open the commodity.  The other special resources (Horse, Cattle, Elephants, Silk, Spices, Gunpowder, Whales) give their commodity with no improvement.



### Manufactured goods

Some buildings take commodities and convert them into manufactured goods.  These are sold at much higher price and allow the increase in city building capacities (i.e. industrialization).  The list of manufactured goods are:

| Mfg Good (output) | Scientific Advancement | Building | Input materials |
|---|---|---|---|
| Horses     | Horseback Riding  | Stable | Horses |
| Cigars     | Charters          | Rolling House | Tobacco |
| Rum        | Ship Building     | Processing Plant | Sugar |
| Textiles   | Steam Power       | Textile Mill | Cotton / Furs |
| Tools      | Ship Building     | Factory | Iron/Copper |
| Guns       | Gunpowder         | Armory  | Tools + Gunpowder |
| Steel      | Steel             | Steelworks   | Tools |
| Automobiles| Automobiles       | Assembly Plant | Steel + Oil |
| Plastics   | Plastics          | Oil Refinery | Oil           |
| Pharmaceuticals | Medicine     | Pharma       | Spices / Furs / Sugar |
| Electronics | Electronics      | Semiconductor Fab | Aluminium / Litium / Silver|
| Robots |  Robotics           | Gigafactory  | Electronics + Steel |

- Cigars: Tabacco is used to make Cigars.  Cigars can be converted in a city into 'Luxury'.
- Rum: Sugar is used to make Rum.  Rum can be converted in a city into 'Luxury'.
- Textiles: Cotton and Furs are used to make Textiles.  Textiles can be converted into a 'Luxury'.
- Tools: Tools are a key mfg good.  They can be produced from either Iron or Copper.  Tools are required for buildings and some units.  They can also be converted into Guns
- Guns: Allow to produce gunpowder units.  Tools and Gunpowder, produces Guns.  Fired-arm units require Guns.
- Steel: Allow to produce armored units and advanced ships.  Produced from Tools.
- Automobiles: Modern trade element.  @TODO After 'Automobiles' Tech, required on every city for the faction.
- Plastics: Modern trade element.  @TODO After 'Plastics' Tech, required on every city for the faction.
- Pharmaceuticals: Produced from either spices,  furs, sugars.  @TODO Required to increase population one population element, starting from 20 (20 per one population element)
- Electronics: Used to build advanced military units.
- Robots: Used to build advanced military units.

So the idea is that those who succeed are able to create the complex supply chains that in the end allow to create better armies.

This will probably lead to the next level which is services.

### Luxury

Silver, Gems, Silk, Species, Wine, Textiles, Rum, Cigars:  all of them can be converted in a city into Luxury.

## Trade

All the commodities and manufactured goods can be directly traded, by loading them into boats or wagons and shipping them to foreign cities in exchange for money or other commodities.  'Wagons' appear early in the game (with Trading and Wheel) and allow to trade resources between land cities.  Selling or Buying stuff produces extra trade flow in the city. 

Some buildings and unit require special resources to be produced.

Resources are accumulated in each city, including coins.  Coins are used to maintain buildings and units.  Coins from the government are accumulated in the capital city and then resources are shared across all the cities.


## Population

Population represents humans, so they are handled like human population.  Every city has two numbers: **city->hc**, the headcount (the real number of people), and **city->pop**, a discretization of it.  city->pop drives everything it did before: the population icons, how many tiles are worked, what the city consumes.  city->hc is shown just after the city name on the city screen (Pop: 39432), and it is the pool of people that Settlers, Workers and armies of any kind are made of.

* A city is founded with 500 people (CITY_BASE_HEADCOUNT), the "backbone" of the city: the 500 that came with the Settler.
* Each population point p is worth thresshold(p) = 100 x p people, and also takes thresshold(p) food to reach.  So city->hc = 500 + the thresshold of every point below the current pop + the people stored in the food box (below).

### Food box: reserve and growth part

The Food Storage box of a city at pop p holds thresshold(p) food.  Granary (HALF_POPULATION_CODE_1), Supermarket (HALF_POPULATION_CODE_2) and Hospital (HALF_POPULATION_CODE_3) each halve the food required to grow: the city's growthfactor is 1, 1/2, 1/4 or 1/8 with 0, 1, 2 or 3 of these perks.  The box is split by the blue line:

| Food perks | Reserve (below the blue line) | Growth part (above it) | People per food in the growth part |
|---|---|---|---|
| 0 | none | the whole box | 1 |
| 1 | 1/2 of the box | 1/2 | 2 |
| 2 | 3/4 of the box | 1/4 | 4 |
| 3 | 7/8 of the box | 1/8 | 8 |

* Food fills the **reserve** first.  The reserve is stored food, not people: while it fills, city->hc does not change.  It is there for when the city is attacked or its food production changes.
* Above the blue line, the **growth part** is people: each food there stands for 2^n people, so a full growth part is the whole thresshold(p) of people, and city->hc climbs all the way from the blue line to the next population point.
* When the box is full the city grows one pop: only the growth part is used, food goes back to the reserve, and the bigger box of the new pop needs its reserve topped up before city->hc climbs again.
* A shortage eats the growth part first (people die: city->hc goes down), then the reserve.  The reserve protects city->pop.
* **Starvation** in endOfYear(): when the food goes below zero the city loses one pop and the food is set to zero.  A pop 1 city is abandoned.  

### Units and headcount

* Every unit has a size (the people it takes) and a headcount (the people in it).  Units are 100 people; Settlers are 500.
* When a unit is built in a city, its size is taken from the growth part of the food.  If that is not enough the city loses a pop: the people of that point come back into the smaller box's growth part, and the reserve is capped to the smaller box's reserve.
* A pop 1 city can build any unit, but it never goes under its 500 people: whatever is missing is simply not taken.  @FIXME: a pop 1 city can build a Settler for free this way and join it back for 500 more people.
* Any unit can join a city of its own, and brings its headcount back.  Its people first fill whatever the reserve is missing (they become stored food, not people), and only the rest go into the growth part.  For now food and people are tied 1:1 in the reserve; this may become a less direct scheme where food and population are related, but not this simply.
* @TODO Workers will work faster according to their size, and Slakes will join a city and work without consuming food.

@TODO Eventually, the desired spec for the future (not current spec):

So population will grow eventually with a logistic equation

```
(d(hc)/dt = r (hc) (1 - (hc)/K)):
```

## Government and Society

| Government | Historical archetype |
|---|---|
| **Despotism** | Ancient autocracies and absolute personal rule |
| **Tribalism** | Kinship societies, clans, and tribal confederations |
| **Monarchy** | Hereditary kingdoms and dynastic states |
| **Republic** | Citizen or aristocratic republics, such as Rome and Venice |
| **Democracy** | Popular government and broad civic participation |
| **Theocracy** | Political authority legitimized and controlled by religion |
| **Communism** | Soviet-style one-party state and centrally planned economy |
| **Liberal** | Modern Western liberal democracies and capitalist market economies |
| **Fascism** | Nationalist, authoritarian, militarized state |
| **Renminism** | Chinese-style one-party state combined with a market economy and strong state direction |
| **Technofeudalism** | Future society dominated by technology platforms, AI, and concentrated economic power |

So these government type affect economy, society, production and so on.

| Government | Required Tech | Per faction Perk |
|---|---|---|
| **Despotism** |  Language | GOVT_DESPOTISM |
| **Tribalism** | Ceremonial Burial | GOVT_TRIBALISM  |
| **Monarchy** | Monarchy | GOVT_MONARCHY |
| **Republic** | Republic | GOVT_REPUBLIC |
| **Democracy** | Code of Laws  |  GOVT_DEMOCRACY |
| **Theocracy** | Theology | GOVT_THEOCRACY |
| **Communism** | Communism | GOVT_COMMUNISM | 
| **Liberal** | Education | GOVT_LIBERAL |
| **Fascism** |  Fascism | GOVT_FASCISM | 
| **Renminism** | Electronics | GOVT_RENMINISM |
| **Technofeudalism** | Computers | GOVT_TECHNOFEUDALISM |

When there is a government change the perk for the old government type is removed and the one for the new one is added.

### Capital City

The capital city is the city where the Palace has been built.  The first city that is constructed receives the first Palace and serves as the capital city.  Building a Palace in another city, moves the capital.

A faction without a city with a Palace has NO capital, and it needs to build one.

What happens today while a faction has no capital:
- Salaries: nobody pays them. Your rule was to share them equally between all the cities.
- Trade: the first city found pays and receives the money. Your rule was that money from sales is lost.
- City tax: none is collected, which already fits your idea.
- AIs: they never build a Palace, so an AI that loses its capital stays without one for the rest of the game.


### Slaves

There is a unit called 'Sklave' (in german) which represents slaves captured from capturing enemy units.  They can be added into a city and put to work on tiles without consuming food (free labor).

Regardless of the unit headcount, when a Sklave population join a city, it adds cit->pop (so the population increases accordingly to that) and a new type of population is added to the city pop, a Sklave citizen which works a tile without consuming food.

### Religion

Religion is an amazing aspect of society.

| Religion | Origin / Tradition | Tech | Global PERK | 
|---|---|---|---|
| **Dingir** | Ancient Mesopotamian polytheism | Ceremonial Burial | FIRST_DINGIR |
| **Hinduism** | Ancient India | Polytheism | FIRST_HINDUISM |
| **Buddhism** | Ancient India | Mysticism | FIRST_BUDDHISM |
| **Judaism** | Ancient Levant | Monotheism | FIRST_JUDAISM |
| **Christianity** | Roman/Levantine world | Theology | FIRST_CHRISTIANITY |
| **Islam** | Arabia | Monarchy | FIRST_ISLAM |
| **Confucianism** | Ancient China | Code of Laws | FIRST_CONFUCIANISM |


- A faction can pick its state religion using letter `W` (Worship): none, or any religion already founded in the world, even if none of its cities follows it.  @TODO: This will also depend on the government type.
- Each city has city->religion which is a vector indexed by the religions.
- Religions appear on a random city that were not selected before, from the civilization that is the first to discover a certain technology (check if the FIRST_... exist).
- @TODO: Religion spread between nearby cities.
- Religion monuments increase 'Luxury' production.
- @TODO: Diplomacy is affected by religion.

### Culture

Culture is generated in each city and spreads over the land like the light of a lamp: strong near the
city, weaker the farther away, and the terrain between them matters.  Every year each city's CULTURE
becomes the strength of its source, and every land tile feels the sum of all the cities of each
faction, falling with the square of the distance.  The distance is the one units use to move, so
mountains, forests and lakes slow culture down, and roads and railroads carry it further: building
infrastructure spreads soft power.

**Constants**
* CULTURE_K: how strongly culture weakens with distance.  > 0.
* CULTURE_THRESHOLD: least temperature a faction needs on a tile before culture considers the tile.  > 0.
* CULTURE_ALLEGIANCE: 0.5.  A faction must have allegiance strictly above it to own a tile by culture.

**Variables**
* Qc = city->resources[CULTURE]: the CULTURE city c produced this year.  CULTURE is no longer a stockpile:
  it is spent every year on spreading culture and reset to 0.
* d(c,t): the cheapest path from city c to tile t, with the same step costs units pay (travelCost():
  terrain, roads, railroads), over the 8 neighbours, on LAND tiles only.  Only the land counts: foreign
  ownership, closed borders (diplomacy) and units, of any faction, do not block or lengthen the path.
* tile.temperature[f]: float >= 0, per LAND tile and per faction.  Recalculated every year, never stored.
* tile.allegiance[f]: float in [0,1], per LAND tile and per faction.  Recalculated every year, never stored.
* tile.f_id_owner, tile.c_id_owner, tile.owners: the EXISTING land ownership.  Unchanged in structure and rules.

**Each year, in endOfYear(), after every city has converted TRADE into CULTURE**

1. Temperature.  Start every LAND tile at temperature[f] = 0 for every faction.  For each city c of faction f with Qc > 0:
   * Reach: Rc = sqrt(Qc / (CULTURE_K * CULTURE_THRESHOLD)) - 1.  Past Rc the city can no longer lift a tile over
     the threshold by itself, so the path search stops there.
   * For every LAND tile t with d(c,t) <= Rc:
       temperature[t][f] += Qc / (CULTURE_K * (d(c,t) + 1)^2)
     (+1 so the city's own tile is Qc / CULTURE_K instead of infinite.)
   * Then city->resources[CULTURE] = 0.
   Tiles reached by several cities of the same faction feel all of them (the contributions add up).
   The order in which cities are processed does not matter.
2. Allegiance, per LAND tile:
   * if temperature[t][f] <= CULTURE_THRESHOLD for every faction f: allegiance[t][f] = 0 for all f (free land).
   * else: allegiance[t][f] = temperature[t][f] / SUM over g of temperature[t][g].
   At most one faction can have allegiance above 0.5.
3. Culture moves, per LAND tile, like an army.  Skip the tile if a city stands on it or any unit is on it.
   * Culture moves in: if a faction f has allegiance[t][f] > CULTURE_ALLEGIANCE and f_id_owner != f,
     do exactly what an army moving into the tile does: setOwnedBy(f).
   * Culture moves out: if no faction has allegiance > CULTURE_ALLEGIANCE, the tile is not worked by a city
     (c_id_owner == UNASSIGNED_LAND) and f_id_owner != FREE_LAND, do exactly what an army leaving the tile
     does: releaseOwner().

**Consequences worth knowing**
* The area a city covers grows in proportion to its CULTURE (reach grows with its square root).
* Borders between factions sit where d_B / d_A = sqrt(Q_B / Q_A): a weaker neighbour keeps its home ground.
* Lakes, seas and mountains shelter land from foreign culture; a railroad carries culture far along it.
* Culture spreads into foreign land and past armies: only the terrain decides how far it reaches.
* A city gathers commodities from its own faction's land that no city claims (culture land, or a tile one of its own units stands on), not only from free land and the tiles it works.
* There is no creeping wave: culture reacts in the same year.  A new city's area appears in full the year
  after it is founded, and a city that gains or loses CULTURE changes its area at once.

**Everything else stays as it is**
* Land ownership, movement (evaluateLandEntry()), diplomacy, cities working tiles and the 'l' view keep their
  current code and rules.  Culture only touches ownership through setOwnedBy()/releaseOwner() in step 3.
* A unit leaving a tile releases it as today.  If culture still has allegiance there, culture moves back in
  at the next yearly step.
* Savegames store nothing new: temperature and allegiance are recalculated from the cities, and land
  ownership is already saved in the map file.
* City tiles never change hands through culture.  A city flips only when allegiance[city tile][f] > 0.5 AND
  city->Indigent > 0.5, which is inactive until Prosperity exists.


**Outcomes**
```
If a city tile's->allegiance[faction] > 0.5 and city->Indigent > 0.5 the city flips to the faction.

```

### Prosperity

Three type of population on each city:

 Indigent → Content → Wealthy

Luxury points 'heat' the city 'prosperity' bar which has two values, the 'Subsistant' and 'Affluence'.  Subsistant is always lower than affluence.   These thresholds determine how many pop elements belong to each class.

Subsistant: city->st Subsistant threshold determines the limit between Indigent and Content
Affluence: city->at Affluence threshold determines the limit between Content and Wealthy.

```
at -= (city->coreresources[LUXURY] * FACTOR);
st -= (city->coreresources[LUXURY] * FACTOR);

deficit = | min(city->coreresources[COINS],0) |

st += (deficit * FACTOR);
at += (city->pop * FACTOR);
```

If Indigent is higher, cities can revolt (create a new faction) or they can flip to a different faction.
```
If a city->Indigent > 0.3 -> Deplete storages randomly
    city->Indigent > 0.5 -> Buildings destroyed randomly
    city->Indigent > 0.8 in 3 cities within a radius of 10 -> create a new faction.
    city->Indigent > 0.9 -> City stops production.
```

### Economy

The economy structure depends on the government type and religion (@TODO) but the basic structure is:

- The government coins are the ones from the capital city, the city with the palace.
- The Fundamental Tax Rate rules how each city converts trade into Coins, Science, Culture, Luxury.
- Each city must pay for their buildings according to their costs.
- Each unit cost one coin, and the money is payed from the Capital Treasure Chest.
- The 'City Tax' Rate, '/citytax <value>' is a tax which determines how much of the money from the whole amount of coins gathered by each city (harvested coins + converted from trade) moves to the capital city each year.  A value of '1.0' means ALL the coins from the city are moved to the Capital Treasure Chest and the city will need to enter in deficit to cover their basic expenses.  Getting into deficit increases Subsistant and Affluence, leading to unrest.

### Breakdown of government types vs game actions

**Tribalism**
* @TODO Slavery: allowed
* Diplomacy: all allowed
* Economic: Cities are more independent in terms of their own money
* Treasury from the capital city only (this is what is being displayed on the HUD, the treasure from the capital, the one accumulated)
* Cities pay for their buildings.
* Cities pay for the salaries of the STATIONED UNITS fortified in the city.  
* Negative Treasure on cities is not allowed.  Uncovered expenses for buildings triggering building destruction.
* Negative Treasure on the capital is not allowed. Unpaid units are lost.
* '/citytax' is meaningless.
* Prosperity: cities are more independent
* c->st and c->at increase when buildings are destroyed (get a boost increase).
* Poor worryness: c->st increase when the city treasure is less than 10. FACTOR=0.02
* Population worryness: c->at increase with c->getCityPop(). FACTOR=0.03
* Religion: all allowed

**Monarchy**
* @TODO Slavery: allowed
* Diplomacy: all allowed
* Economic: treasure is collected at the capital city.
* Treasury from the capital city only (this is what is being displayed on the HUD, the treasure from the capital, the one accumulated)
* Capital collect coins from other cities using the '/citytax'.
* Cities pay for their buildings (net after city tax).
* The national treasure (from the capital) is used to pay for ALL the units.
* Negative Treasure on cities is not allowed.  Uncovered expenses for buildings triggering building destruction.
* Negative Treasure on the capital is not allowed. Unpaid units are lost.
* Prosperity: cities belong to a kingdom.
* c->st and c->at increase when buildings are destroyed (get a boost increase).
* Poor worryness: c->st increase when the city treasure is less than 10. FACTOR=0.01
* Population worryness: c->at increase with c->getCityPop(). FACTOR=0.01
* Protection tranquility: c->st reduces depending on how many units defend the city. FACTOR=0.02.


**Despotism**
* @TODO Slavery: allowed
* Diplomacy: all allowed
* Economic: ALL the coins of the cities go to the capital. '/citytax' is meaningless.
* The capital pays first the units, then ALL the buildings.
* Each city supports UNITS_FOR_FREE_FOR_THE_RULER units = its population plus one for free (added up for the whole faction).
* Negative Treasure is not allowed. Unpaid buildings are destroyed, unpaid units are lost.
* Waste: a worked tile that produces 3 or more of a resource produces one less.
* Prosperity: people live in fear.
* c->st and c->at increase when buildings are destroyed (get a boost increase).
* Population worryness: c->at increase with c->getCityPop(). FACTOR=0.02
* Fear: c->st reduces depending on how many units defend the city. FACTOR=0.03.


@TODO
**Republic**
* Slavery: allowed
* Diplomacy: Congress decides.
* Economic: cities handle their own money

**Democracy**
* Slavery: not allowed
* Diplomacy: Congress decides.
* Economic: cities handle their own money
* Social: cities revolt easily.

**Theocracy**
* Slavery: allowed for other religion.  If a city has 100% the state religion, slaves are converted.
* Diplomacy: Congress decides.
* Economic: cities handle their own money
* Social: cities with the same religion cannot revolt.  Content is higher.

**Communism**
* Slavery: not allowed.
* Diplomacy: 
* Economic: treasure is centralized in the capital city.  The rest of the cities share what they have.
* Social: cities do not revolt at all.

**Liberal** 
* Slavery: not allowed.  All slaves are converted into citizens.
* Diplomacy: depends on city prosperity.
* Economic: cities handle their own money
* Social: cities can revolt super easily.  Luxuries are super important.

**Fascism**
* Slavery: allowed.  
* Diplomacy: no restriction
* Economic: treasure is centrlaized in the capital city.  No money on cities.
* Social: cities can revolt super easily.  Luxuries are super important.

**Renminism**
* Slavery: not allowed.  
* Diplomacy: no restriction
* Economic: treasure is centrlaized in the capital city.  No money on cities.
* Social: cities super hard to revolt. 人民民主专政

**Technofeudalism** 
* Slavery: not allowed.  
* Diplomacy: no restriction
* Economic: treasure is centrlaized in the capital city.  No money on cities.
* Social: no wealthy people on cities, only on capital.  Tiles work depend on the amount of money, not on the population.


So, each government type cleans all the perks that established in terms of global, faction, city and set their new perks.  So the perks in the end force running paths in the code that alter the behaviour of the game.  By doing this I can have a lot of flexibility in terms of what is happening with each government type.


## Combat

Experience is important ;).  Units can get experience by combat.  Terrain plays a very important role.  Units have attack,defense, terrain, city and fortification weights.  

Terrain and city have additional weights that depend on the terrain itself and on the city (buildings).  Each unit have headcounts or soldiers that determine their size.  Each battle, soldiers inevitable die according to the stochastic power balance (on the winning side). Loosers die. So the unit is weakened in discrete steps.  A Roman Legion had 6k soldiers. Other units have also a number that represent how many soldiers the unit have. The unit needs to gather population from somewhere to increase their numbers back.   So units have a hc number (and this make sense with workers, settlers and sklaves).

- Similar to Dupuy's QJM (product of multipliers) and Sub-linear Lanchester/Helmbold (not power law, not linear on number of soldiers).
- There should be some very small stochasticity in the outcome.
- Winner wins and live and execute whatever it needs to execute (capture a city, moving into a tile, etc[).  Looser dies.
- After a battle the 'hc' of the winner is reduced some amount (outcome of the model).
- After a battle, the 'xp' of the winner increases.
- If the win was tight like 6.4 vs 6.2 then the amount of 'xp' increases more.
- Terrain affects the outcome. For instance, defending from high ground (mountains, hills) gives a boots to the defender.
- e.g., a 'Horseman' should receive a bonus while attacking on plains.
- e.g. a 'Horseman' should be penalized when defending a city (not attacking).
- It should be impossible for a 'Phalanx' beat a 'Tank'.  There should be a way to map that in the numbers without having to force it.  Only by using tuned constant numbers.
- A 'Legion' has legion.hc = 6000, a 'Marine' regiment, marine.hc = 10000.
- A unit will recover their original headcount (will try to) by 'Fortify'.  It will need LoS access to a city with available population (or to be inside the city itself where the recovery should be faster, depending on the distance to the city).
- A defending unit can be fortified on the defending tile.  This gives a boost in defense and also helps the unit recover hc.
- A city can have structures like a 'Walls' and 'Fortress' that increase their defense values.

So, the model looks like this:

**Unit Variables**
- Headcount (hc \in [100,10000]) clamped at 100.
- Experience (xp \in [0,100]) 
- Morale (m \in [0,1])
- Fortification level ff \in [0,1]

Headcount is determined from the amount of soldiers that the unit has.  It goes up on Fortification, goes down on battles.
Experience comes from fighting.  It always goes up.  Help to create good units. Units created in cities with barracks get an initial boost.
Morale will be determined from the faction culture-temperature on each tile.
Fortifiation comes from a unit Fortifying.  Defensive units have a bigger weighting factor and some units has zero.

**Unit Weights (Fixed per Unit type)**
- (aw, dw): attack weight and defense weight.  Positive integers, NOT capped: 'Warrior' 1,
  'Phalanx' 2, 'Chariot' 4, 'Legion' 5, 'Musketeer' 10, ... mechanized infantry 100 or whatever the
  era needs.  The ladder keeps climbing, roughly doubling per era, and that is what makes a
  Phalanx unlikely to beat a Tank: no special case, just the constants.
- tw[role][bioma]: (-1,1] terrain penalization/reward
- cw[role]: (-1,1]  city weight for the unit
- fw (-1,1] fortification weight for the unit.  Horseman for instance is zero.

**City variables**
- InCity: inCity ∈ {0,1} : the defense is on a city. 1 if defending from a city, 0 otherwise.
- (cf): city factor: calculated from the presence of defensive buildings. Between [0,1] depending on city buildings (For instance 'Fortress' has a value of 0.90)


**Terrain variables**
- terrain: calculated from (bioma & 0xf0) from the defending unit's tile.

**Stochastic variables**
- Ra = random between [0.97;1.03]
- Rb = random between [0.97;1.03]


**Combat outcome calculation**
So when a combat arises, each unit calculates:

```
Sa = (hc)^(0.65) (1 + 0.01 xp) (0.5 + m) aw (1 + tw[ATTACK][terrain]) (1 + cw[ATTACK] inCity) Ra
Sd = (hc)^(0.65) (1 + 0.01 xp) (0.5 + m) dw (1 + tw[DEFEND][terrain]) (1 + cw[DEFEND] inCity) (1 + inCity cf) (1+ fw ff) Rb
```

with each unit using its own hc, xp, m, ff and its own weights.

And,

```
win = arg max (Sa, Sd)
D = | Sa - Sd| / (Sa + Sd + e)
e = 0.0001
```

On an exact tile, defender holds.  So, a tie victory pushes D close to zero, and a crushing victory moves it towards 1.

>> Looser dies and is deleted.
>> Winner: winning unit

Finally, winner variables are updated:

```
winner.hc -= winner.hc * (0.03 + 0.2 * (1 - D))
winner.xp += 40 * (0.03 + 0.2 * (1 - D)).  (force xp ∈ [0,100])
```

# AI 

The AI needs:
- Control each unit in the game (autoPlayerMoveUnits) (including strategic ones like Settlers, Workers)
- Control commerce: being able to load/unload resources into a Transport.
- Activate the commerce screen and being able to select what to sell and what to buy.
- Control what to do with each city (autoPlayerCities)
- Decide government type according to the general plan and its reality
- Decide state religion if necessary.
- Decide diplomacy according to the general plan.
- Change general Tax balance according to the general plan.

# Multiplayer

- The server game works with the '-server' keyword.  A user can play on the server as it is right now.
- Peers connect using SSL with client certificate (with selfsigned certificates now). (linking with OpenSSL).
- The game state is the same as the savegame serialization.
- The serialization is transmitted each turn to all the connected civilizations.  This happens each time a civ completes its turn and activeFaction moves to the next.
- Each command issued from the remote civilization is transmitted to the server
- On the client side, a remote player can play the game remotely using '-client'.
- By using the remote client approach, 


# Game Engine Mechanics

- When a city is built it assigns the tiles to maximize food production.
- A city can be built anywhere.
- When a civilization discovers 'Artificial Intelligence' it connects to an orchestator and can delegate their control directly to a LLM model through the ochestator.


# Map Editor

- The map editor is used to create customs maps.


# Remaining Open Questions without resolution (will be resolved in the future)

* How to avoid settling a lot of cities, penalizing a high number of cities >> I can use culture to merge two cities into one.
* How to handle population growth, happiness, culture, population education >> Luxuries will represent pop economic development
* How to handle Religion and slaves >> Slaves are free labor that can join cities without consuming food.
* How to handle poverty, wealth and government style >> Indigent - Content - Wealthy
* This will allow to make sense to buy luxury products (I have defined many) >> Luxury products on tiles will now produce luxury resources (and/or culture).
* Culture spread alliance on the city which depends on the land owenership of the tile where the city is located.   So cities can revolt very easily.  
* The system also applies to city ownership of the tiles.  If a city is a cultural powerhouse  it can put all the tiles on its side and eventually it will absorb the neighboring city when the tile where the city is located flips. 


# Desired Feature List

* Iterate on improving the AI: focus more on production on cities and build defensive units.
* Units can be stacked together and named.
* Allow ships to be shown last:  perhaps it is better to add a number, like a Z-value that will help to determine what is shown first and what is shown last.
* Add a world edit testcase to create customized maps.
* Market: duplicates the amount of TRADE
* Spheroid: Arriving to the south and north pole (0,-24) (0,23).
* Allow to circumvent the world using the spheroid and the relative position of the center.
* Ability to name landmarks, rivers, mountains and continents.
* Buy and sell resources from ports (like in Colonization). 
* Allow to form alliances with other factions and independence to arise from colonies.
* Deal with the problem of founding cities everywhere on the map: when cities are very close to each other, the one that produces more culture absorbs the other city, and one of them is destroyed, or refounded in the middle.
* Increase traderoutes: cities that create wagons or ships if they end up selling or buying something from other cities, automatically trade routes are established, that gives to the building (or supporting city) more trade resources.  This eliminates caravans.
* Population now represent head count, humans, people.  
* Each city has an exponential growth model that allows the **population** to increase based on current population and the availability of food.  * The **pop** value on each city is that value quantified.  Food existence allows population to growth. 
* Units also have **soldiers**.  
* Settlers are moving population, and the city that is built starts with the number of citizens.  
* Same for workers, their strength is derived from the size of the group.
* **Units**: members determine a stepped factor for the fighting equation.  The shape of this function depends on the unit.
* **Units**: the **personnel** factor is stepped.
* Hence, in battles, people die.  The stochastic factor determines how many casualties the winning unit lost.
* Units require access to population to recover from battles.
* Units also require **Line Of Sight** to the capital city, by having a continuos line of access (or free land in the middle).  
* Roads keep ownership.  This allows to increase the line of sight regardless of culture.
* Food can be shipped.  This allows to cities without any harvesting to increase if they manage to import food.
* Cities can upgrade city walls to Forts and Fortress.  These can open fire on naval units in nearby tiles.
* Air units can move freely but within their airrange.  They need airfields to refuel.  They can hope in the same turn from city to city.
* There are also airfields which are isolated fort upgrades.
* Bombers can attack cities and enemy units.
* Carrier can transport air units.
* EVALUATE asynchronous movement.

