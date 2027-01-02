#ifndef GOVERNMENTRULES_H
#define GOVERNMENTRULES_H

#include <vector>

class City;
class Faction;

// What a government decides in the year: who pays what, and what makes its people happy or not.
// endOfYear() is the same for everybody and calls these rules at fixed points.
// This base class has the rules of every government without its own ones yet: the capital pays all
// the units, and debts are allowed.
// A new government: derive from it, change what is different, and put it in the table of government.cpp.
class GovernmentRules
{
    public:
        virtual ~GovernmentRules() {}

        // The share (0 to 1) of the coins a city gathers in the year that goes to the capital.
        virtual float cityTaxRate(const Faction* f);

        // What a worked tile really gives the city, out of what the land and its improvements produce.
        virtual int tileYield(int r_id, int produced);

        // True: the capital pays the buildings of every city, and not each city its own.
        virtual bool capitalPaysBuildings();

        // False: no city ends the year under 0 coins, and the debts from before are forgotten.
        virtual bool allowsDebt();

        // After the cities gathered, sent their tax and ran their buildings (already charged, so a
        // city can be under 0 here).
        virtual void payExpenses(int factionId);

        // How much each LUXURY point lowers City::st and City::at.
        virtual float luxuryFactor();

        // Changes City::st and City::at, once a year. adjustProsperity() applies luxury and the limits.
        virtual void adjustProsperity(City* c);
};

// SPEC.md "Breakdown of government types vs game actions".
class DespotismRules : public GovernmentRules
{
    public:
        float cityTaxRate(const Faction* f) override;
        int tileYield(int r_id, int produced) override;
        bool capitalPaysBuildings() override;
        bool allowsDebt() override;
        void payExpenses(int factionId) override;
        void adjustProsperity(City* c) override;
};

class TribalismRules : public GovernmentRules
{
    public:
        float cityTaxRate(const Faction* f) override;
        bool allowsDebt() override;
        void payExpenses(int factionId) override;
        void adjustProsperity(City* c) override;
};

class MonarchyRules : public GovernmentRules
{
    public:
        bool allowsDebt() override;
        void payExpenses(int factionId) override;
        void adjustProsperity(City* c) override;
};

// The rules have no state: one object of each is shared by every faction.
extern GovernmentRules commonRules;
extern DespotismRules despotismRules;
extern TribalismRules tribalismRules;
extern MonarchyRules monarchyRules;

// The rules of the government that rules the faction now.
GovernmentRules& rulesOf(int factionId);

#endif // GOVERNMENTRULES_H
