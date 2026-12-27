#ifndef TESTCASE_042_H
#define TESTCASE_042_H

#include "testcase.h"

// CITY_TILE_IRRIGATION: a city with the perk is a water source for its tile and the 4 around it.
class TestCase_042 : public TestCase
{
public:
    TestCase_042();
    virtual ~TestCase_042();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_042_H
