#ifndef TESTCASE_003_H
#define TESTCASE_003_H

#include "testcase.h"

// Units: the starting units of every faction (initUnits), unit ids, the unit classes and their
// factories, the sprites they name, and the move animation the renderer drives.
class TestCase_003 : public TestCase
{
public:
    TestCase_003();
    virtual ~TestCase_003();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_003_H
