#ifndef DIPLOMACY_H
#define DIPLOMACY_H

#include <vector>
#include <algorithm>

// The relation between two factions, from README.md "Diplomacy and Wars": a transition
// graph/finite state machine, one state per (faction,faction) pair.  Each state fixes
// whether a unit moving into land owned by the OTHER faction seizes it (landSeizure) and/or
// is even allowed to walk in without seizing it (openBorders).
enum DiplomaticStatus
{
    NO_CONTACT              = 0,
    FOE                      = 1,
    CEASEFIRE                = 2,
    ARMISTICE                = 3,
    PEACE                    = 4,
    NON_AGGRESSION_AGREEMENT = 5,
    TRADE_AGREEMENT          = 6,
    COALITION                = 7,
    VASSALAGE                = 8
};

// The DefCon table from README.md "Diplomacy and Wars": what each status implies for land
// seizure and open borders.
static void statusFlags(int status, bool &landSeizure, bool &openBorders)
{
    switch (status)
    {
        case NO_CONTACT:                landSeizure = true;  openBorders = true;  break;
        case FOE:                       landSeizure = true;  openBorders = true;  break;
        case CEASEFIRE:                 landSeizure = false; openBorders = false; break;
        case ARMISTICE:                 landSeizure = false; openBorders = false; break;
        case PEACE:                     landSeizure = false; openBorders = false; break;
        case NON_AGGRESSION_AGREEMENT:  landSeizure = false; openBorders = false; break;
        case TRADE_AGREEMENT:           landSeizure = false; openBorders = true;  break;
        case COALITION:                 landSeizure = false; openBorders = true;  break;
        case VASSALAGE:                 landSeizure = false; openBorders = true;  break;
        default:                        landSeizure = false; openBorders = false; break;
    }
}

// "Trade Agreement", as in README.md's table.
const char* statusName(int status);

struct Diplomacy
{
    int status;
    bool landSeizure;
    bool openBorders;

    // The offer waiting for an answer (Command::OfferTreatyOrder): who made it, the highest status
    // it would accept, and when.  One per pair of factions.  @NOTE: Not saved in the savegame.
    int offeredby = -1;
    int offered   = NO_CONTACT;
    int offeryear = 0;

    void setOffer(int faction, int newoffer, int year)
    {
        offeredby = faction;
        offered = newoffer;
        offeryear = year;
    }

    void clearOffer()
    {
        offeredby = -1;
        offered = NO_CONTACT;
    }

    // Is there an offer made by this faction?  It can be answered until the end of the next year, so
    // the other side always has a turn to do it.
    bool hasOfferFrom(int faction, int year) const
    {
        return offeredby == faction && year - offeryear <= 1;
    }

    void makePeace()
    {
        status = PEACE;
        statusFlags(status, landSeizure, openBorders);
    }

    void makeWar()
    {
        status = FOE;
        statusFlags(status, landSeizure, openBorders);
    }

    // The general form of the two above: move to any DiplomaticStatus and re-derive the
    // landSeizure/openBorders flags from the DefCon table, so they can never drift from the
    // status. What the diplomacy orders use -- the caller names a status rather than
    // picking from a fixed pair of verbs.
    void setStatus(int newstatus)
    {
        status = newstatus;
        statusFlags(status, landSeizure, openBorders);
        clearOffer();
    }
};

// A (faction,faction) relation table where diplomacy[f1][f2] and diplomacy[f2][f1] are
// always the SAME entry: the relation is undirected (one status per unordered pair), so
// callers never need to write both sides by hand to keep them in sync.  Storage is a
// triangular array indexed by the canonical (min,max) pair; operator[] returns a proxy
// that resolves diplomacy[f1][f2] to that shared entry.
class DiplomacyTable
{
public:
    void resize(int n)
    {
        numberoffactions = n;
        entries.assign(n * (n + 1) / 2, Diplomacy());
    }

    // Room for n factions, keeping every relation already in the table.
    void grow(int n)
    {
        if (n <= numberoffactions)
            return;
        DiplomacyTable old = *this;
        resize(n);
        for (int i = 0; i < old.numberoffactions; i++)
            for (int j = i; j < old.numberoffactions; j++)
                at(i, j) = old.at(i, j);
    }

    int size() const { return numberoffactions; }

    Diplomacy& at(int f1, int f2)
    {
        int i = std::min(f1, f2);
        int j = std::max(f1, f2);
        return entries[i * numberoffactions - (i * (i - 1)) / 2 + (j - i)];
    }

    struct Row
    {
        DiplomacyTable *table;
        int f1;
        Diplomacy& operator[](int f2) { return table->at(f1, f2); }
    };

    Row operator[](int f1) { return Row{this, f1}; }

private:
    int numberoffactions = 0;
    std::vector<Diplomacy> entries;
};

// Fills diplomacy for numberoffactions factions, one entry per UNORDERED (faction,faction)
// pair, all starting at NO_CONTACT (landSeizure=true, openBorders=true per the DefCon table).
void initDiplomacy(DiplomacyTable &diplomacy, int numberoffactions);

// A new faction arose (ids are continuous, so it is the table's last row): grows the table to
// numberoffactions, keeping every existing relation, and the new pairs start at NO_CONTACT.
void growDiplomacy(DiplomacyTable &diplomacy, int numberoffactions);

#endif // DIPLOMACY_H
