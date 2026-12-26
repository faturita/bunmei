#ifndef TESTCASE_039_H
#define TESTCASE_039_H

#include "testcase.h"

// The market's resource screen: a click on a market row lists the cities holding it
// (view 8, marketResourceAt(), getCitiesWithResource()).
class TestCase_039 : public TestCase
{
public:
    TestCase_039();
    virtual ~TestCase_039();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_039_H
