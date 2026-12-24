#ifndef TESTCASE_037_H
#define TESTCASE_037_H

#include "testcase.h"

// /discover <tech code>: the calling faction discovers that technology at once
// (DiscoverTechOrder, TechTree::discover).
class TestCase_037 : public TestCase
{
public:
    TestCase_037();
    virtual ~TestCase_037();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_037_H
