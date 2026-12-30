#ifndef TESTCASE_049_H
#define TESTCASE_049_H

#include "testcase.h"

// The production queue of a city: CTRL + "Change" adds to its end, FIFO, and what cannot be built
// when its turn comes is skipped.
class TestCase_049 : public TestCase
{
public:
    TestCase_049();
    virtual ~TestCase_049();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_049_H
