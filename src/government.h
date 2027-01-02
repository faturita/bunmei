#ifndef GOVERNMENT_H
#define GOVERNMENT_H

#include <string>
#include <vector>

class Faction;
class DependencyEvaluationEngine;
class GovernmentRules;

// The government types of README.md's "Government and Society". The numbers travel in
// CommandOrders (SetGovernmentOrder): never renumber them. 0 is "none", so an order that
// carries no government is refused.
enum GovernmentType
{
    GOVERNMENT_NONE            = 0,
    GOVERNMENT_DESPOTISM       = 1,
    GOVERNMENT_TRIBALISM       = 2,
    GOVERNMENT_MONARCHY        = 3,
    GOVERNMENT_REPUBLIC        = 4,
    GOVERNMENT_DEMOCRACY       = 5,
    GOVERNMENT_THEOCRACY       = 6,
    GOVERNMENT_COMMUNISM       = 7,
    GOVERNMENT_LIBERAL         = 8,
    GOVERNMENT_FASCISM         = 9,
    GOVERNMENT_RENMINISM       = 10,
    GOVERNMENT_TECHNOFEUDALISM = 11
};

struct Government
{
    GovernmentType type;
    const char* name;       // "Monarchy"
    const char* title;      // What goes before the faction's name: "Kingdom of the"
    int techCode;           // The TECH_* the faction must know (codes.h)
    int perkCode;           // The GOVT_* active on the faction while it rules (codes.h)
    GovernmentRules* rules; // What it changes in the year (governmentrules.h)
};

// nullptr when type is not a government.
const Government* getGovernment(int type);

// "Kingdom of the Vikings".
std::string governmentTitle(const Faction* f);

// True when the faction knows the technology this government needs.
bool canAdoptGovernment(int factionId, int type, DependencyEvaluationEngine& dee);

// Every government the faction can adopt now, the current one included, in README.md's order.
std::vector<int> availableGovernments(int factionId, DependencyEvaluationEngine& dee);

// Sets Faction::gvt and swaps the GOVT_* perk: exactly one is active per faction.
// @NOTE: No checks here. Game actions go through Command::SetGovernmentOrder.
void setGovernment(Faction* f, int type, DependencyEvaluationEngine& dee);

// After loading a savegame: Faction::gvt from the faction's saved GOVT_* perk. A savegame with
// no perk (older than the governments) gets the starting one, Despotism.
void restoreGovernment(Faction* f, DependencyEvaluationEngine& dee);

#endif // GOVERNMENT_H
