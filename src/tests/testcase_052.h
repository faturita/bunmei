#ifndef TESTCASE_052_H
#define TESTCASE_052_H

#include "testcase.h"

// The personalities of Mira's AI: Zulus (warmonger), Indians (pacifist) and the basic one.
class TestCase_052 : public TestCase
{
public:
    TestCase_052();
    virtual ~TestCase_052();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_052_H
