#ifndef TESTCASE_004_H
#define TESTCASE_004_H

#include "testcase.h"

// Fog of war (revealAround/updateFogOfWar), land ownership of the start tiles, and the map
// offset that now lives in each faction (Faction::mapoffset), applied by the game every frame.
class TestCase_004 : public TestCase
{
public:
    TestCase_004();
    virtual ~TestCase_004();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_004_H
