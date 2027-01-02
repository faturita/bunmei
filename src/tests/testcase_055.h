#ifndef TESTCASE_055_H
#define TESTCASE_055_H

#include "testcase.h"

// What each AI researches: the Zulus for their army, the Indians for science.
class TestCase_055 : public TestCase
{
public:
    TestCase_055();
    virtual ~TestCase_055();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_055_H
