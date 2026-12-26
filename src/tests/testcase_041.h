#ifndef TESTCASE_041_H
#define TESTCASE_041_H

#include "testcase.h"

// Supermarket and Hospital: like the Granary, each halves again the food a city needs to grow
// (HALF_POPULATION_CODE_1..3, foodKeptAfterGrowth(), the Food Storage box).
class TestCase_041 : public TestCase
{
public:
    TestCase_041();
    virtual ~TestCase_041();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_041_H
