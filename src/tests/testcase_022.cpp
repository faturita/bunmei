//  testcase_022.cpp
//  bunmei
//
//  Governments (government.h), as README.md's "Government and Society" table.
//    A: every faction starts under Despotism with its perk; each government has its own perk and is
//       allowed by its own technology.
//    B: 'V' with only Language known offers Despotism alone; an AI faction gets no dialog.
//    C: with Ceremonial Burial and Monarchy, 'V' offers three; a click on "Monarchy" only pushes the
//       order, and the next update() changes gvt and swaps the perk.  The Romans do not change.
//    D: picking the current government changes nothing.
//    E: orders without the technology, with a bad type or for an unknown faction change nothing.
//    F: the order survives serialize()/deserialize().

#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "testcase_022.h"
#include "../glheaders.h"
#include "../mapmodel.h"
#include "../tiles.h"
#include "../engine.h"
#include "../Faction.h"
#include "../government.h"
#include "../dee.h"
#include "../technologies.h"
#include "../diplomacy.h"
#include "../coordinator.h"
#include "../usercontrols.h"
#include "../messages.h"
#include "../font/DrawFonts.h"
#include "../units/Unit.h"
#include "../units/Warrior.h"

extern Map map;
extern std::unordered_map<int, std::string> tiles;
extern Factions factions;
extern DiplomacyTable diplomacy;
extern Coordinator coordinator;
extern Controller controller;
extern std::unordered_map<int, Unit*> units;
extern std::vector<Message> messages;
extern DependencyEvaluationEngine dee;
extern TechTree techtree;

static int vikings = -1, romans = -1;
static size_t messageCount = 0;

// README.md's table, written out again so a wrong row in government.cpp is caught.
struct ReadmeRow { int type; const char *name; int tech; int perk; };
static const ReadmeRow README_GOVERNMENTS[] = {
    { GOVERNMENT_DESPOTISM,       "Despotism",       TECH_LANGUAGE,           GOVT_DESPOTISM       },
    { GOVERNMENT_TRIBALISM,       "Tribalism",       TECH_CEREMONIAL_BURIAL,  GOVT_TRIBALISM       },
    { GOVERNMENT_MONARCHY,        "Monarchy",        TECH_MONARCHY,           GOVT_MONARCHY        },
    { GOVERNMENT_REPUBLIC,        "Republic",        TECH_REPUBLIC,           GOVT_REPUBLIC        },
    { GOVERNMENT_DEMOCRACY,       "Democracy",       TECH_CODE_OF_LAWS,       GOVT_DEMOCRACY       },
    { GOVERNMENT_THEOCRACY,       "Theocracy",       TECH_THEOLOGY,           GOVT_THEOCRACY       },
    { GOVERNMENT_COMMUNISM,       "Communism",       TECH_COMMUNISM,          GOVT_COMMUNISM       },
    { GOVERNMENT_LIBERAL,         "Liberal",         TECH_EDUCATION,          GOVT_LIBERAL         },
    { GOVERNMENT_FASCISM,         "Fascism",         TECH_FASCISM,            GOVT_FASCISM         },
    { GOVERNMENT_RENMINISM,       "Renminism",       TECH_ELECTRONICS,        GOVT_RENMINISM       },
    { GOVERNMENT_TECHNOFEUDALISM, "Technofeudalism", TECH_COMPUTERS,          GOVT_TECHNOFEUDALISM },
};

TestCase_022::TestCase_022()
{

}

TestCase_022::~TestCase_022()
{

}

int TestCase_022::number()
{
    return 22;
}

std::string TestCase_022::title()
{
    return std::string("Governments: the 'V' dialog, SetGovernmentOrder and one GOVT_* perk per faction");
}

static void placeWarrior(int faction, int lat, int lon)
{
    Warrior *u = new Warrior();
    u->latitude = lat;
    u->longitude = lon;
    u->id = getNextUnitId();
    u->faction = faction;
    u->availablemoves = u->getUnitMoves();
    units[u->id] = u;
}

void TestCase_022::init()
{
    MapDimension dimension = getMapDimension(1);
    map.init(dimension.halfheight, dimension.halfwidth);
    initTiles(tiles);
    initMovementCosts(movementcosts);

    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            map.cell(lat,lon) = mapcell(LAND);
            map.cell(lat,lon).setVisible(0);
        }

    factions.push_back(createFaction(findFactionDefinition("Vikings")));
    factions.push_back(createFaction(findFactionDefinition("Romans")));
    vikings = factions.first();
    for (auto& f : factions)
    {
        if (f->id != vikings) romans = f->id;
        f->autoPlayer = false;
        f->song = nullptr;
    }
    initDiplomacy(diplomacy, factions.size());
    initTechnologies(techtree, factions.size(), dee);
    for (auto& f : factions)
        setGovernment(f, GOVERNMENT_DESPOTISM, dee);

    placeWarrior(vikings, 0, 0);
    placeWarrior(romans, 10, 20);

    coordinator.a_f_id = vikings;
    coordinator.v_f_id = vikings;
    coordinator.a_u_id = nextUnitId(vikings);
}

// Records the first failure and stops the testcase.
#define REQUIRE(cond, msg) if (!(cond)) { message = msg; isdone = true; return 0; }

// A left click on option `index` of the open dialog, through processMouse() (see testcase_007).
static void clickOption(int index)
{
    float rawHeight = 2*16 + 25*(1 + controller.query.options.size());
    float boxHeight = ceil(rawHeight / 16) * 16;
    float y = (800 - boxHeight) / 2 + 16 + 25 + 25*index + 12;

    int ww, wh;
    glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
    processMouse(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0, (int)(ww/2), (int)(y/800*wh));
}

static CommandOrder governmentOrder(int faction, int type)
{
    CommandOrder co;
    co.command = Command::SetGovernmentOrder;
    co.parameters.factionid = faction;
    co.parameters.governmentid = type;
    return co;
}

// The faction is ruled by `type`, and its perk is the only GOVT_* one active.
static bool ruledBy(int faction, int type)
{
    if (factions[faction]->gvt != type) return false;
    for (const ReadmeRow& r : README_GOVERNMENTS)
        if (dee.verifyDep(factionContext(faction), r.perk) != (r.type == type)) return false;
    return true;
}

int TestCase_022::check(int tick)
{
    if (tick == 50)
    {
        // ---- A ----
        for (const ReadmeRow& r : README_GOVERNMENTS)
        {
            const Government *g = getGovernment(r.type);
            REQUIRE(g && std::string(g->name) == r.name && g->techCode == r.tech && g->perkCode == r.perk, std::string("government.cpp must agree with README.md: ") + r.name);
        }
        REQUIRE(ruledBy(vikings, GOVERNMENT_DESPOTISM) && ruledBy(romans, GOVERNMENT_DESPOTISM), "every faction starts under Despotism, with that perk only");
        REQUIRE(governmentTitle(factions[vikings]) == "Despotic Realm of the Vikings", "the title goes before the faction's name");

        // ---- B ----
        factions[vikings]->autoPlayer = true;
        handleKeypress('V', 0, 0);
        REQUIRE(!controller.query.active, "'V' must not open a dialog for an AI faction");
        factions[vikings]->autoPlayer = false;

        handleKeypress('V', 0, 0);
        REQUIRE(controller.query.active && controller.query.options.size() == 1 && controller.query.options[0] == "Despotism (current)", "with Language alone, 'V' offers only Despotism");
        clickOption(0);
        REQUIRE(!controller.query.active, "a click on the option closes the dialog");
    }
    if (tick == 60)
    {
        // ---- C ----
        dee.regDep(factionContext(vikings), TECH_CEREMONIAL_BURIAL);
        dee.regDep(factionContext(vikings), TECH_MONARCHY);
        handleKeypress('V', 0, 0);
        std::vector<std::string> expected = {"Despotism (current)", "Tribalism", "Monarchy"};
        REQUIRE(controller.query.active && controller.query.options == expected, "'V' must offer what the faction's technologies allow");
        clickOption(2);
        REQUIRE(ruledBy(vikings, GOVERNMENT_DESPOTISM), "the answer is a CommandOrder: nothing changes before update()");
    }
    if (tick == 70)
    {
        REQUIRE(ruledBy(vikings, GOVERNMENT_MONARCHY), "the Vikings must be a Monarchy, with that perk only");
        REQUIRE(ruledBy(romans, GOVERNMENT_DESPOTISM), "the Romans must not change");
        REQUIRE(messages.size() > 0 && messages[0].msg == "Long live the Kingdom of the Vikings!", "the new government is announced");
        messageCount = messages.size();

        // ---- D, E ----
        coordinator.push(governmentOrder(vikings, GOVERNMENT_MONARCHY));
        coordinator.push(governmentOrder(vikings, GOVERNMENT_REPUBLIC));
        coordinator.push(governmentOrder(vikings, GOVERNMENT_NONE));
        coordinator.push(governmentOrder(vikings, 99));
        coordinator.push(governmentOrder(17, GOVERNMENT_DESPOTISM));
    }
    if (tick == 80)
    {
        REQUIRE(ruledBy(vikings, GOVERNMENT_MONARCHY) && ruledBy(romans, GOVERNMENT_DESPOTISM), "refused orders must change nothing");
        REQUIRE(messages.size() == messageCount, "nor announce anything");

        // ---- F ----
        CommandOrder back;
        REQUIRE(CommandOrder::deserialize(governmentOrder(romans, GOVERNMENT_FASCISM).serialize(), back), "the order must deserialize");
        REQUIRE(back.command == Command::SetGovernmentOrder && back.parameters.factionid == romans && back.parameters.governmentid == GOVERNMENT_FASCISM, "with its faction and government");

        printf("TC022: start, 'V' + click, perk swap, refused orders, serialization.\n");
        haspassed = true;
        isdone = true;
        return 1;
    }
    return 0;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_022();
}
