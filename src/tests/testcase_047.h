#ifndef TESTCASE_047_H
#define TESTCASE_047_H

#include "testcase.h"

// Religions (religion.h): founded by the first civilization with the technology, shares in each city.
class TestCase_047 : public TestCase
{
public:
    TestCase_047();
    virtual ~TestCase_047();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_047_H
