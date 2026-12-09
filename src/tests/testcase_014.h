#ifndef TESTCASE_014_H
#define TESTCASE_014_H

#include "testcase.h"

// The city screen through real clicks: a click on your city opens it (not its units), the Units
// box activates a unit, Change lists and picks what to build, a tile click works or frees a tile.
class TestCase_014 : public TestCase
{
public:
    TestCase_014();
    virtual ~TestCase_014();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_014_H
