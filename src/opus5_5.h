#ifndef OPUS5_5_H
#define OPUS5_5_H

// Mira's automatic player (opus5_5.cpp), for the faction whose turn it is.
void miraPlayerTurn();          // Once, when its turn starts: diplomacy, research, cities, economy.
void miraPlayerMoveUnits();     // On every tick: the active unit.

#endif // OPUS5_5_H
