/* religion.cpp -- the religions of SPEC.md ("Religion").
 *
 * @NOTE: A founded religion is known by its FIRST_* perk, registered in the DEE at world scope:
 *   dee.verifyDep(worldContext(), FIRST_BUDDHISM). Each city holds its own shares, City::religion.
 * @NOTE: Faction::religion is the state religion. It has no effect on the game yet.
 * @TODO: Religion spread between nearby cities, hopping from the city where it was founded.
 * @TODO: Religion monuments increase 'Luxury' production (which buildings, and how much?).
 * @TODO: Diplomacy is affected by religion.
 */
#include <assert.h>
#include <unordered_map>
#include <vector>

#include "religion.h"
#include "codes.h"
#include "dee.h"
#include "City.h"
#include "Faction.h"
#include "messages.h"
#include "math/yamathutil.h"

extern std::unordered_map<int, City*> cities;
extern Factions factions;
extern int year;

// The songs (sounds.cpp), declared here because the engine does not include sounds.h.
void dingir();       void hinduism();  void buddhism();  void judaism();
void christianity(); void islam();     void confucianism();

static const Religion RELIGIONS[] = {
    { RELIGION_DINGIR,       "Dingir",       TECH_CEREMONIAL_BURIAL, FIRST_DINGIR,       "assets/assets/city/dingir.png",       dingir       },
    { RELIGION_HINDUISM,     "Hinduism",     TECH_POLYTHEISM,        FIRST_HINDUISM,     "assets/assets/city/hinduism.png",     hinduism     },
    { RELIGION_BUDDHISM,     "Buddhism",     TECH_MYSTICISM,         FIRST_BUDDHISM,     "assets/assets/city/buddhism.png",     buddhism     },
    { RELIGION_JUDAISM,      "Judaism",      TECH_MONOTHEISM,        FIRST_JUDAISM,      "assets/assets/city/judaims.png",      judaism      },
    { RELIGION_CHRISTIANITY, "Christianity", TECH_THEOLOGY,          FIRST_CHRISTIANITY, "assets/assets/city/christianity.png", christianity },
    { RELIGION_ISLAM,        "Islam",        TECH_MONARCHY,          FIRST_ISLAM,        "assets/assets/city/islam.png",        islam        },
    { RELIGION_CONFUCIANISM, "Confucianism", TECH_CODE_OF_LAWS,      FIRST_CONFUCIANISM, "assets/assets/city/confucianism.png", confucianism },
};

const Religion* getReligion(int type)
{
    for (const Religion& r : RELIGIONS)
        if (r.type == type)
            return &r;
    return nullptr;
}

void foundReligions(DependencyEvaluationEngine& dee)
{
    for (auto& f : factions)
        for (const Religion& r : RELIGIONS)
        {
            if (dee.verifyDep(worldContext(), r.perkCode) || !dee.verifyDep(factionContext(f->id), r.techCode))
                continue;

            std::vector<City*> own, pool;
            for (auto& [id, c] : cities)
                if (c->faction == f->id)
                {
                    own.push_back(c);
                    if (c->sourceof == RELIGION_NONE) pool.push_back(c);
                }
            if (pool.empty())
                pool = own;             // Every city is a source: one of them is replaced.
            if (pool.empty())
                continue;               // Nowhere to appear: it is still to be founded.

            dee.regDep(worldContext(), r.perkCode);
            City* source = pool[getRandomInteger(0, (int)pool.size() - 1)];
            convertCity(source, r.type);
            source->sourceof = r.type;
            message(year, -1, "%s has been founded in %s.", r.name, source->name);
            r.song();                   // Everybody gets the message (-1), so everybody hears it.
        }
}

void convertCity(City* c, int type)
{
    assert(getReligion(type) != nullptr);

    c->religion.assign(RELIGION_COUNT, 0.0f);
    c->religion[type] = 1.0f;
}

bool canAdoptReligion(int type, DependencyEvaluationEngine& dee)
{
    if (type == RELIGION_NONE)
        return true;
    const Religion* r = getReligion(type);
    return r != nullptr && dee.verifyDep(worldContext(), r->perkCode);
}

std::vector<int> availableReligions(DependencyEvaluationEngine& dee)
{
    std::vector<int> available;
    for (int type = RELIGION_NONE; type < RELIGION_COUNT; type++)
        if (canAdoptReligion(type, dee))
            available.push_back(type);
    return available;
}
