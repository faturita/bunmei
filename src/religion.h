#ifndef RELIGION_H
#define RELIGION_H

#include <vector>

class City;
class DependencyEvaluationEngine;

// The religions of SPEC.md's "Religion", and the indexes of City::religion. They are saved in
// the savegames: never renumber them. 0 is the share of the people with no religion.
enum ReligionType
{
    RELIGION_NONE         = 0,
    RELIGION_DINGIR       = 1,
    RELIGION_HINDUISM     = 2,
    RELIGION_BUDDHISM     = 3,
    RELIGION_JUDAISM      = 4,
    RELIGION_CHRISTIANITY = 5,
    RELIGION_ISLAM        = 6,
    RELIGION_CONFUCIANISM = 7,
    RELIGION_COUNT        = 8
};

struct Religion
{
    ReligionType type;
    const char* name;       // "Buddhism"
    int techCode;           // The first civilization to know this TECH_* founds it (codes.h)
    int perkCode;           // The FIRST_* registered for the world once it is founded (codes.h)
    const char* assetname;  // The icon on the city screen
    void (*song)();         // Played when it is founded, or picked as a state religion (sounds.cpp)
};

// nullptr when type is not a religion.
const Religion* getReligion(int type);

// Every religion whose technology a faction knows, and that nobody founded yet, is founded in one
// random city of that faction: the source it will spread from (City::sourceof). A city that is
// already a source is picked, and its religion replaced, only when the faction has no other. The
// turn order decides when several could found it. Call it after the discoveries of the year.
void foundReligions(DependencyEvaluationEngine& dee);

// All the people of the city become followers of the religion, whatever they were before.
void convertCity(City* c, int type);

// The state religions a faction can pick: RELIGION_NONE, and every religion already founded in
// the world, by anyone.
// @TODO: It will also depend on the government type.
bool canAdoptReligion(int type, DependencyEvaluationEngine& dee);
std::vector<int> availableReligions(DependencyEvaluationEngine& dee);

#endif // RELIGION_H
