#ifndef TESTCASE_044_H
#define TESTCASE_044_H

#include "testcase.h"

// City::useresource: a click on a "City Production" arrow stops the buildings from using a resource.
class TestCase_044 : public TestCase
{
public:
    TestCase_044();
    virtual ~TestCase_044();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_044_H
