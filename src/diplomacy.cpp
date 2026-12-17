#include "diplomacy.h"

const char* statusName(int status)
{
    switch (status)
    {
        case NO_CONTACT:                return "No contact";
        case FOE:                       return "Foe";
        case CEASEFIRE:                 return "Ceasefire";
        case ARMISTICE:                 return "Armistice";
        case PEACE:                     return "Peace";
        case NON_AGGRESSION_AGREEMENT:  return "Non Aggression Agreement";
        case TRADE_AGREEMENT:           return "Trade Agreement";
        case COALITION:                 return "Coalition";
        case VASSALAGE:                 return "Vassalage";
        default:                        return "?";
    }
}

void initDiplomacy(DiplomacyTable &diplomacy, int numberoffactions)
{
    diplomacy.resize(numberoffactions);

    for (int i = 0; i < numberoffactions; i++)
        for (int j = i; j < numberoffactions; j++)
        {
            Diplomacy d;
            d.status = NO_CONTACT;
            statusFlags(d.status, d.landSeizure, d.openBorders);
            diplomacy[i][j] = d;
        }
}

void growDiplomacy(DiplomacyTable &diplomacy, int numberoffactions)
{
    int old = diplomacy.size();
    diplomacy.grow(numberoffactions);

    for (int i = 0; i < numberoffactions; i++)
        for (int j = std::max(i, old); j < numberoffactions; j++)
        {
            Diplomacy d;
            d.status = NO_CONTACT;
            statusFlags(d.status, d.landSeizure, d.openBorders);
            diplomacy[i][j] = d;
        }
}
