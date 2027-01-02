#ifndef TESTCASE_058_H
#define TESTCASE_058_H

#include "testcase.h"

// Despotism (SPEC.md): one purse in the capital, free units by population, waste on the good tiles.
class TestCase_058 : public TestCase
{
public:
    TestCase_058();
    virtual ~TestCase_058();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_058_H
