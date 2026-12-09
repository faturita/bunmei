#ifndef TESTCASE_016_H
#define TESTCASE_016_H

#include "testcase.h"

// Commerce (bunmei): commodities gathered from special resources (gated by improvements), spent
// building units, carried by a Wagon between cities, bought and sold in a foreign city at peace
// (the commerce screen), units carried by a Trireme (board, sail, land, dock), the market totals.
class TestCase_016 : public TestCase
{
public:
    TestCase_016();
    virtual ~TestCase_016();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_016_H
