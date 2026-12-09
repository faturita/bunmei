#ifndef GAMEKERNEL_H
#define GAMEKERNEL_H

// The engine hooks, as in bunmei.  The game (bunmei2.cpp) and the simulator (simulate.cpp) link
// gamekernel.cpp; the testcase build links tests/tester.cpp instead, which defines the same
// four functions to set up and drive a testcase.  No graphics here, ever.

void initMap();                 // Build the world (the map).
void initWorldModelling();      // Everything that lives on the map (factions, their starting units).
void loadWorldModelling();      // Restore a saved game instead (no savegames yet).
void worldStep(int value);      // One engine tick: calls update(), defined by whoever owns main.

#endif // GAMEKERNEL_H
