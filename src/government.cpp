/* government.cpp -- the government types of README.md ("Government and Society").
 *
 * @NOTE: A government acts on the year through its GovernmentRules (governmentrules.h). Small
 *   modifiers anywhere else use its GOVT_* perk: dee.verifyDep(factionContext(id), GOVT_MONARCHY).
 * @TODO: The effects of each government without its own rules (the ones with commonRules).
 * @TODO: Anarchy, as a transition between two governments.
 */
#include <assert.h>

#include "government.h"
#include "governmentrules.h"
#include "codes.h"
#include "dee.h"
#include "Faction.h"

static const Government GOVERNMENTS[] = {
    { GOVERNMENT_DESPOTISM,       "Despotism",       "Despotic Realm of the",           TECH_LANGUAGE,           GOVT_DESPOTISM,       &despotismRules },
    { GOVERNMENT_TRIBALISM,       "Tribalism",       "Tribal Confederation of the",     TECH_CEREMONIAL_BURIAL,  GOVT_TRIBALISM,       &tribalismRules },
    { GOVERNMENT_MONARCHY,        "Monarchy",        "Kingdom of the",                  TECH_MONARCHY,           GOVT_MONARCHY,        &monarchyRules  },
    { GOVERNMENT_REPUBLIC,        "Republic",        "Republic of the",                 TECH_REPUBLIC,           GOVT_REPUBLIC,        &commonRules    },
    { GOVERNMENT_DEMOCRACY,       "Democracy",       "Democratic Commonwealth of the",  TECH_CODE_OF_LAWS,       GOVT_DEMOCRACY,       &commonRules    },
    { GOVERNMENT_THEOCRACY,       "Theocracy",       "Holy Dominion of the",            TECH_THEOLOGY,           GOVT_THEOCRACY,       &commonRules    },
    { GOVERNMENT_COMMUNISM,       "Communism",       "Union of Soviets of the",         TECH_COMMUNISM,          GOVT_COMMUNISM,       &commonRules    },
    { GOVERNMENT_LIBERAL,         "Liberal",         "Free States of the",              TECH_EDUCATION,          GOVT_LIBERAL,         &commonRules    },
    { GOVERNMENT_FASCISM,         "Fascism",         "Iron State of the",               TECH_FASCISM,            GOVT_FASCISM,         &commonRules    },
    { GOVERNMENT_RENMINISM,       "Renminism",       "People's Republic of the",        TECH_ELECTRONICS,        GOVT_RENMINISM,       &commonRules    },
    { GOVERNMENT_TECHNOFEUDALISM, "Technofeudalism", "Cloud Fiefdom of the",            TECH_COMPUTERS,          GOVT_TECHNOFEUDALISM, &commonRules    },
};

const Government* getGovernment(int type)
{
    for (const Government& g : GOVERNMENTS)
        if (g.type == type)
            return &g;
    return nullptr;
}

std::string governmentTitle(const Faction* f)
{
    const Government* g = getGovernment(f->gvt);
    assert(g != nullptr);
    return std::string(g->title) + " " + f->name;
}

bool canAdoptGovernment(int factionId, int type, DependencyEvaluationEngine& dee)
{
    const Government* g = getGovernment(type);
    return g != nullptr && dee.verifyDep(factionContext(factionId), g->techCode);
}

std::vector<int> availableGovernments(int factionId, DependencyEvaluationEngine& dee)
{
    std::vector<int> available;
    for (const Government& g : GOVERNMENTS)
        if (canAdoptGovernment(factionId, g.type, dee))
            available.push_back(g.type);
    return available;
}

void setGovernment(Faction* f, int type, DependencyEvaluationEngine& dee)
{
    const Government* chosen = getGovernment(type);
    assert(chosen != nullptr);

    for (const Government& g : GOVERNMENTS)
        dee.unregDep(factionContext(f->id), g.perkCode);

    dee.regDep(factionContext(f->id), chosen->perkCode);
    f->gvt = chosen->type;
}

void restoreGovernment(Faction* f, DependencyEvaluationEngine& dee)
{
    int type = GOVERNMENT_DESPOTISM;
    for (const Government& g : GOVERNMENTS)
        if (dee.verifyDep(factionContext(f->id), g.perkCode))
            type = g.type;
    setGovernment(f, type, dee);
}
