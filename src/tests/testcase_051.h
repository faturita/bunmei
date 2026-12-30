#ifndef TESTCASE_051_H
#define TESTCASE_051_H

#include "testcase.h"

// A city that completes a Palace becomes the capital, and the previous one loses its Palace.
class TestCase_051 : public TestCase
{
public:
    TestCase_051();
    virtual ~TestCase_051();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_051_H
