#ifndef TESTCASE_053_H
#define TESTCASE_053_H

#include "testcase.h"

// Landing from a ship follows the DefCon table: war, peace, open borders, enemy units.
class TestCase_053 : public TestCase
{
public:
    TestCase_053();
    virtual ~TestCase_053();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_053_H
