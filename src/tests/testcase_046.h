#ifndef TESTCASE_046_H
#define TESTCASE_046_H

#include "testcase.h"

// The LUXURY a city makes from its resources (SPEC.md "Luxury"), stopped with City::useresource.
class TestCase_046 : public TestCase
{
public:
    TestCase_046();
    virtual ~TestCase_046();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_046_H
