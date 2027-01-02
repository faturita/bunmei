/* governmentrules.cpp -- what each government changes in the year (SPEC.md "Breakdown of
 * government types vs game actions").
 *
 * @NOTE: Part of the engine (SCS), no graphics or sound here.
 */
#include <assert.h>
#include <algorithm>
#include <unordered_map>

#include "governmentrules.h"
#include "government.h"
#include "engine.h"
#include "Faction.h"
#include "City.h"
#include "buildings/Building.h"
#include "units/Unit.h"
#include "resources.h"
#include "messages.h"

extern Factions factions;
extern std::unordered_map<int, Unit*> units;
extern std::unordered_map<int, City*> cities;
extern int year;

static const int   POOR_CITY_COINS = 10;            // A city with less is worried about its money.
static const float DESTROYED_BUILDING_BOOST = 0.1f; // What st and at go up with each building lost.

GovernmentRules commonRules;
DespotismRules despotismRules;
TribalismRules tribalismRules;
MonarchyRules monarchyRules;

GovernmentRules& rulesOf(int factionId)
{
    const Government* g = getGovernment(factions[factionId]->gvt);
    assert(g != nullptr);
    return *g->rules;
}

// ---- Shared by the governments without debts ---------------------------------------------------

// The city is short of coins for its buildings: the newest ones are destroyed until the rest is paid.
static void destroyUnpaidBuildings(City* c)
{
    for (int i = (int)c->buildings.size() - 1; i >= 0 && c->resources[COINS] < 0; i--)
    {
        Building* building = c->buildings[i];
        int cost = building->getConsumptionRate(COINS);
        if (building->getSubType() == BUILDING_PALACE || cost <= 0)
            continue;

        message(year, c->faction, "%s cannot pay its %s: it has been destroyed.", c->name, building->name);
        destroyBuilding(c, building);
        c->resources[COINS] += cost;
        c->st += DESTROYED_BUILDING_BOOST;
        c->at += DESTROYED_BUILDING_BOOST;
    }

    // Only the Palace, which is never destroyed, can still be unpaid.
    c->resources[COINS] = std::max(0, c->resources[COINS]);
}

// The city pays the units, the oldest first. The ones it cannot pay are lost. The first
// `freeunits` that have a salary cost nothing.
static void payUnits(City* payer, std::vector<int> unitIds, int freeunits = 0)
{
    std::sort(unitIds.begin(), unitIds.end());      // The newest unit has the highest id.
    for (int id : unitIds)
    {
        // It sank already, with its ship.
        if (units.find(id) == units.end())
            continue;

        int salary = units[id]->getConsumptionRate(COINS);
        if (salary > 0 && freeunits > 0)
        {
            freeunits--;
            continue;
        }
        if (salary <= payer->resources[COINS])
        {
            payer->resources[COINS] -= salary;
            continue;
        }
        message(year, payer->faction, "%s cannot pay the %s: it has left us.", payer->name, units[id]->name);
        loseUnit(units[id]);
    }
}

static std::vector<City*> citiesOf(int factionId)
{
    std::vector<City*> own;
    for (auto& [k, c] : cities)
        if (c->faction == factionId)
            own.push_back(c);
    return own;
}

// The units of the faction that draw a salary this year.
static std::vector<int> unitIdsOf(int factionId)
{
    std::vector<int> own;
    for (auto& [id, u] : units)
        if (u->faction == factionId && !u->isDying())
            own.push_back(id);
    return own;
}

// How many units of its own faction defend the city.
static int defendersOf(City* c)
{
    int defenders = 0;
    for (Unit* u : unitsAt(c->getCoordinate()))
        if (u->faction == c->faction && u->getDefense() > 0 && !u->isDying())
            defenders++;
    return defenders;
}

// The city that pays the unit in Tribalism: the one where it is fortified. nullptr for any other unit.
static City* stationedAt(Unit* u)
{
    City* c = u->isFortified() ? findCityAt(u->latitude, u->longitude) : nullptr;
    return (c != nullptr && c->faction == u->faction) ? c : nullptr;
}

// ---- Every government without its own rules ----------------------------------------------------

float GovernmentRules::cityTaxRate(const Faction* f)
{
    return f->citytax;
}

int GovernmentRules::tileYield(int r_id, int produced)
{
    return produced;
}

bool GovernmentRules::capitalPaysBuildings()
{
    return false;
}

bool GovernmentRules::allowsDebt()
{
    return true;
}

void GovernmentRules::payExpenses(int factionId)
{
    // The capital pays every unit, into deficit if needed. Without a capital nobody pays them.
    City* capital = factionCapital(factionId);
    if (capital == nullptr)
        return;

    for (auto& [k, u] : units)
        if (u->faction == factionId)
            capital->resources[COINS] -= u->getConsumptionRate(COINS);
}

float GovernmentRules::luxuryFactor()
{
    return 0.01f;
}

void GovernmentRules::adjustProsperity(City* c)
{
    const float FACTOR = 0.01f;
    int deficit = std::max(0, -c->resources[COINS]);
    c->st += deficit * FACTOR;
    c->at += c->getCityPop() * FACTOR;
}

// ---- Despotism ---------------------------------------------------------------------------------

// UNITS_FOR_FREE_FOR_THE_RULER in SPEC.md: one for each population point, and one more, so a new city
// keeps its soldier and a Worker.
static int unitsForFreeForTheRuler(City* c)
{
    return c->getCityPop() + 1;
}

float DespotismRules::cityTaxRate(const Faction* f)
{
    return 1.0f;        // The ruler takes everything: /citytax means nothing here.
}

int DespotismRules::tileYield(int r_id, int produced)
{
    // Waste: the better the land, the more it loses.
    bool wasted = r_id == FOOD || r_id == SHIELDS || r_id == TRADE;
    return (wasted && produced >= 3) ? produced - 1 : produced;
}

bool DespotismRules::capitalPaysBuildings()
{
    return true;
}

bool DespotismRules::allowsDebt()
{
    return false;
}

void DespotismRules::payExpenses(int factionId)
{
    std::vector<City*> own = citiesOf(factionId);
    City* capital = factionCapital(factionId);
    if (capital == nullptr)
    {
        // Nobody collects and nobody pays the units: each city is left with its coins and its buildings.
        for (City* c : own)
            destroyUnpaidBuildings(c);
        return;
    }

    // One purse: every coin of every city, savings included. The buildings were charged to their
    // cities already, and that money comes back because the units are paid first.
    int purse = 0, freeunits = 0;
    for (City* c : own)
    {
        purse += c->resources[COINS] + c->getBuildingConsumptionRate(COINS);
        c->resources[COINS] = 0;
        freeunits += unitsForFreeForTheRuler(c);
    }
    capital->resources[COINS] = purse;
    payUnits(capital, unitIdsOf(factionId), freeunits);

    // Then the buildings: the capital first, and the other cities from the oldest to the newest.
    std::sort(own.begin(), own.end(), [capital](City* a, City* b)
    {
        return (a == capital) != (b == capital) ? a == capital : a->id < b->id;
    });
    for (City* c : own)
    {
        int paid = std::min(capital->resources[COINS], c->getBuildingConsumptionRate(COINS));
        capital->resources[COINS] -= paid;
        int missing = c->getBuildingConsumptionRate(COINS) - paid;

        // The capital can have coins left only when nothing is missing.
        if (missing > 0)
        {
            c->resources[COINS] = -missing;
            destroyUnpaidBuildings(c);
        }
    }
}

void DespotismRules::adjustProsperity(City* c)
{
    c->at += c->getCityPop() * 0.02f;
    c->st -= defendersOf(c) * 0.03f;        // Fear.
}

// ---- Tribalism ---------------------------------------------------------------------------------

float TribalismRules::cityTaxRate(const Faction* f)
{
    return 0.0f;        // Each city keeps its own coins: /citytax means nothing here.
}

bool TribalismRules::allowsDebt()
{
    return false;
}

void TribalismRules::payExpenses(int factionId)
{
    // Who pays each unit is decided before any of them is lost.
    std::unordered_map<int, std::vector<int>> stationed;    // By city id.
    std::vector<int> others;
    for (auto& [id, u] : units)
    {
        if (u->faction != factionId || u->isDying())
            continue;
        if (City* c = stationedAt(u))
            stationed[c->id].push_back(id);
        else
            others.push_back(id);
    }

    // A city that cannot pay the units fortified in it loses them: the capital does not help.
    for (City* c : citiesOf(factionId))
    {
        destroyUnpaidBuildings(c);
        payUnits(c, stationed[c->id]);
    }

    if (City* capital = factionCapital(factionId))
        payUnits(capital, others);
}

void TribalismRules::adjustProsperity(City* c)
{
    if (c->resources[COINS] < POOR_CITY_COINS)
        c->st += 0.02f;
    c->at += c->getCityPop() * 0.03f;
}

// ---- Monarchy ----------------------------------------------------------------------------------

bool MonarchyRules::allowsDebt()
{
    return false;
}

void MonarchyRules::payExpenses(int factionId)
{
    for (City* c : citiesOf(factionId))
        destroyUnpaidBuildings(c);

    City* capital = factionCapital(factionId);
    if (capital == nullptr)
        return;

    payUnits(capital, unitIdsOf(factionId));
}

void MonarchyRules::adjustProsperity(City* c)
{
    if (c->resources[COINS] < POOR_CITY_COINS)
        c->st += 0.01f;
    c->at += c->getCityPop() * 0.01f;

    // The people feel safe with units that can defend them.
    c->st -= defendersOf(c) * 0.02f;
}
