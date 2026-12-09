#ifndef TESTCASE_018_H
#define TESTCASE_018_H

#include "testcase.h"

// The AI (bunmei's autoPlayerMoveUnits/autoPlayerCities) and the /newciv and /autoplayer commands.
class TestCase_018 : public TestCase
{
public:
    TestCase_018();
    virtual ~TestCase_018();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_018_H
