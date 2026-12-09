#ifndef TESTCASE_020_H
#define TESTCASE_020_H

#include "testcase.h"

// Savegames and maps (bunmei's savegame.cpp/mapio.cpp): /save and /savemap through the teletype,
// the integrity check, and a full load back into an emptied world.
class TestCase_020 : public TestCase
{
public:
    TestCase_020();
    virtual ~TestCase_020();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_020_H
