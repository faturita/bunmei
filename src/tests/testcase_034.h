#ifndef TESTCASE_034_H
#define TESTCASE_034_H

#include "testcase.h"

// /ruthless: a teletype toggle; while on, a unit taking an enemy city destroys it
// regardless of its population (engine.cpp captureCity, destroyCity).
class TestCase_034 : public TestCase
{
public:
    TestCase_034();
    virtual ~TestCase_034();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_034_H
