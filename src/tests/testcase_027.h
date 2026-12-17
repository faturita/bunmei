#ifndef TESTCASE_027_H
#define TESTCASE_027_H

#include "testcase.h"

// Turn control as a remote player has it: EndTurnOrder (the space bar sends it) and
// ActivateUnitOrder on any unit of its own.
class TestCase_027 : public TestCase
{
public:
    TestCase_027();
    virtual ~TestCase_027();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_027_H
