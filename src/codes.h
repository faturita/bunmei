#ifndef CODES_H
#define CODES_H

// Dependency codes (codeId) for the Dependency Evaluation Engine (dee.h). Registered against
// a context -- see dee.h's worldContext()/factionContext()/cityContext() -- via
// DependencyEvaluationEngine::regDep(contextId, codeId).

// Tech dependency codes (Faction level).
//
// These ARE the technology codes of README.md's "Science" table -- one code per node of the
// tech graph, so a Tech's graph id and the dependency code it registers on discovery are the
// same number (technologies.h). Adding a technology means adding a row here AND a row in the
// graph the game builds; a code with no buildable gated behind it yet is fine.
//
// Codes are only unique WITHIN a context type: a faction-scoped TECH_* may share a number
// with a city-scoped code below, which is exactly what dee.h's context tagging is for.
#define TECH_LANGUAGE                0x01
#define TECH_HUNTING                 0x02
#define TECH_AGRICULTURE             0x03
#define TECH_FISHING                 0x04
#define TECH_MINING                  0x05
#define TECH_MASONRY                 0x06
#define TECH_THE_WHEEL               0x07
#define TECH_ARCHERY                 0x08
#define TECH_WARRIOR_CODE            0x09
#define TECH_BRONZE_WORKING          0x0a
#define TECH_ANIMAL_HUSBANDRY        0x0b
#define TECH_POTTERY                 0x0c
#define TECH_ALPHABET                0x0d
#define TECH_CEREMONIAL_BURIAL       0x0e
#define TECH_WRITING                 0x0f
#define TECH_MATHEMATICS             0x10
#define TECH_IRON_WORKING            0x11
#define TECH_HORSEBACK_RIDING        0x12
#define TECH_CONSTRUCTION            0x13
#define TECH_CURRENCY                0x14
#define TECH_MYSTICISM               0x15
#define TECH_MAP_MAKING              0x16
#define TECH_POLYTHEISM              0x17
#define TECH_LITERATURE              0x18
#define TECH_CODE_OF_LAWS            0x19
#define TECH_PHILOSOPHY              0x1a
#define TECH_METAL_CASTING           0x1b
#define TECH_MONOTHEISM              0x1c
#define TECH_REPUBLIC                0x1d
#define TECH_MONARCHY                0x1e
#define TECH_FEUDALISM               0x1f
#define TECH_SHIP_BUILDING           0x20
#define TECH_THEOLOGY                0x21
#define TECH_EDUCATION               0x22
#define TECH_ASTRONOMY               0x23
#define TECH_BANKING                 0x24
#define TECH_CHIVALRY                0x25
#define TECH_PHYSICS                 0x26
#define TECH_GUNPOWDER               0x27
#define TECH_MAGNETISM               0x28
#define TECH_CHEMISTRY               0x29
#define TECH_METALLURGY              0x2a
#define TECH_CHARTERS                0x2b
#define TECH_MUSIC                   0x2c
#define TECH_STEAM_POWER             0x2d
#define TECH_RAILROAD                0x2e
#define TECH_INDUSTRIALIZATION       0x2f
#define TECH_MEDICINE                0x30
#define TECH_SCIENTIFIC_METHOD       0x31
#define TECH_MILITARY_TRADITION      0x32
#define TECH_CAPITALISM              0x33
#define TECH_COMMUNISM               0x34
#define TECH_FASCISM                 0x35
#define TECH_STEEL                   0x36
#define TECH_COMBUSTION              0x37
#define TECH_ELECTRICITY             0x38
#define TECH_PLASTICS                0x39
#define TECH_AUTOMOBILES             0x3a
#define TECH_FLIGHT                  0x3b
#define TECH_ATOMIC_THEORY           0x3c
#define TECH_SANITATION              0x3d
#define TECH_REFRIGERATION           0x3e
#define TECH_LUFTWAFFE               0x3f
#define TECH_NUCLEAR_ENERGY          0x40
#define TECH_ELECTRONICS             0x41
#define TECH_ROCKETRY                0x42
#define TECH_COMPUTERS               0x43
#define TECH_ROBOTICS                0x44
#define TECH_ARTIFICIAL_INTELLIGENCE 0x45
#define TECH_FUSION                  0x46

// Lowest and highest technology code, so a range check does not have to hardcode the ends.
#define TECH_FIRST              TECH_LANGUAGE
#define TECH_LAST               TECH_FUSION
#define TECH_COUNT              (TECH_LAST - TECH_FIRST + 1)

// The root every faction starts knowing (README.md: "Language" has no dependencies).
#define TECH_ROOT               TECH_LANGUAGE

// Government perks (Faction level): the one of the current government is active, see government.h.
// @NOTE: They share the faction context with the TECH_* codes, so they start well past them.
#define GOVT_DESPOTISM          0x101
#define GOVT_TRIBALISM          0x102
#define GOVT_MONARCHY           0x103
#define GOVT_REPUBLIC           0x104
#define GOVT_DEMOCRACY          0x105
#define GOVT_THEOCRACY          0x106
#define GOVT_COMMUNISM          0x107
#define GOVT_LIBERAL            0x108
#define GOVT_FASCISM            0x109
#define GOVT_RENMINISM          0x10a
#define GOVT_TECHNOFEUDALISM    0x10b

// Factions codes (enable units or functionalities specifically for each faction)
#define GREEK_CIVILIZATION      0x200
#define ROMAN_CIVILIZATION      0x201
#define VIKING_CIVILIZATION     0x202
#define CHINESE_CIVILIZATION    0x203
#define EGYPTIAN_CIVILIZATION   0x204
#define BABYLONIAN_CIVILIZATION 0x205
#define ENGLISH_CIVILIZATION    0x206
#define MONGOL_CIVILIZATION     0x207
#define RUSSIAN_CIVILIZATION    0x208
#define ZULU_CIVILIZATION       0x209
#define GERMAN_CIVILIZATION     0x20a
#define FRENCH_CIVILIZATION     0x20b
#define AZTEC_CIVILIZATION      0x20c
#define AMERICAN_CIVILIZATION   0x20d
#define INDIAN_CIVILIZATION     0x20e
#define INCAN_CIVILIZATION      0x20f
#define JAPANESE_CIVILIZATION   0x210
#define SPANISH_CIVILIZATION    0x211

// Religion perks (World level): active once a civilization, the first one to know its technology,
// founded the religion, see religion.h.
#define FIRST_DINGIR            0x301
#define FIRST_HINDUISM          0x302
#define FIRST_BUDDHISM          0x303
#define FIRST_JUDAISM           0x304
#define FIRST_CHRISTIANITY      0x305
#define FIRST_ISLAM             0x306
#define FIRST_CONFUCIANISM      0x307


// Dependency Trees (City Level): SPEC.md's "City perks for the dependency tree" table.
// @TODO: GOLD_SURPLUS_CODE, PROSPERITY_FACTOR_ADD, SAILING_EFFICIENCY, BOOST_CITY_DEFENSE_1/2,
//   SLOWDOWN_SHIPS and FIRE_NEARBY_SHIPS have no effect yet.
#define VETERAN_CODE            0x02    // Units created in the city: attack and defense +100%
#define HALF_POPULATION_CODE_1  0x03    // Food required to grow halved (Granary)
#define TRADE_SURPLUS_CODE      0x04    // Trade output +100%
#define GOLD_SURPLUS_CODE       0x05    // Gold production per turn +20%
#define VETERAN_RIDER           0x09    // Riders (RIDERS, Unit.h) created in the city: attack +50% (Stable)
#define STORAGE_EXPANSION_1     0x0a    // Storage of each resource 300 -> 600
#define STORAGE_EXPANSION_2     0x0b    // Storage of each resource 600 -> 900 (the limit)
#define SCIENCE_SURPLUS_CODE    0x0c    // Science output x2
#define PROSPERITY_FACTOR_ADD   0x0d    // Raises the FACTOR luxury lowers subsistence and affluence with
#define SAILING_EFFICIENCY      0x0e    // Ships produced in the city: +1 move
#define BOOST_CITY_DEFENSE_1    0x0f    // Units stationed in the city defend x2
#define BOOST_CITY_DEFENSE_2    0x10    // Units stationed in the city defend x3
#define SLOWDOWN_SHIPS          0x11    // Enemy ships' moves -2
#define FIRE_NEARBY_SHIPS       0x12    // The city fires its cannons at nearby ships
#define SHIELD_SURPLUS_CODE     0x13    // Shields +50% (Forge), required by the Factory
#define CITY_TILE_IRRIGATION    0x14    // The city is a water source: its tile and the 4 around it can be irrigated
#define HALF_POPULATION_CODE_2  0x15    // Food required to grow halved again (Supermarket)
#define HALF_POPULATION_CODE_3  0x16    // Food required to grow halved again (Hospital)

#endif // CODES_H
