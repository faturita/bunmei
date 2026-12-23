#ifndef TESTCASE_035_H
#define TESTCASE_035_H

#include "testcase.h"

// Every civilization starts with its own *_CIVILIZATION perk (engine.cpp
// registerCivilization), and with no other one.
class TestCase_035 : public TestCase
{
public:
    TestCase_035();
    virtual ~TestCase_035();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_035_H
