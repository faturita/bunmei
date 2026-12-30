#ifndef TESTCASE_050_H
#define TESTCASE_050_H

#include "testcase.h"

// The city tax: /citytax moves part of the coins each city gathers to the capital, before the city
// pays its buildings; then the capital pays the units.
class TestCase_050 : public TestCase
{
public:
    TestCase_050();
    virtual ~TestCase_050();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_050_H
