#ifndef TESTCASE_033_H
#define TESTCASE_033_H

#include "testcase.h"

// The manufacturing buildings agree with README (Cities + Manufactured goods tables),
// and a Factory needs a Forge (SHIELD_SURPLUS_CODE) in the city.
class TestCase_033 : public TestCase
{
public:
    TestCase_033();
    virtual ~TestCase_033();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_033_H
