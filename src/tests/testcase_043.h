#ifndef TESTCASE_043_H
#define TESTCASE_043_H

#include "testcase.h"

// The information screen shows each city's population and its production with the trade conversion.
class TestCase_043 : public TestCase
{
public:
    TestCase_043();
    virtual ~TestCase_043();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_043_H
