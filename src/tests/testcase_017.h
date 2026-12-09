#ifndef TESTCASE_017_H
#define TESTCASE_017_H

#include "testcase.h"

// GoTo and the path search (bunmei's automation.cpp, Boost Dijkstra): the next step around water,
// 'G' + a click sends a unit, processGoTo() walks it turn after turn, an unreachable target is
// dropped, a ship's path to a coast, the size of a landmass.
class TestCase_017 : public TestCase
{
public:
    TestCase_017();
    virtual ~TestCase_017();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_017_H
