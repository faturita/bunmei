#ifndef TESTCASE_028_H
#define TESTCASE_028_H

#include "testcase.h"

// A refused order is ignored and the rest of the command queue is still processed.
class TestCase_028 : public TestCase
{
public:
    TestCase_028();
    virtual ~TestCase_028();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_028_H
