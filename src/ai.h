#ifndef AI_H
#define AI_H

void autoPlayerMoveUnits();
void autoPlayerCities();
void autoPlayerDiplomacy();

// What an AI faction decides once, when its turn starts (units are moved during the turn).
void autoPlayerTurn();

#endif // AI_H