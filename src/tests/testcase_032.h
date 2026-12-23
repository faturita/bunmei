#ifndef TESTCASE_032_H
#define TESTCASE_032_H

#include "testcase.h"

// Buildings with either-of inputs (Building::getAlternativeInputs): a Factory makes tools
// from iron OR copper; an Armory still needs tools AND gunpowder.
class TestCase_032 : public TestCase
{
public:
    TestCase_032();
    virtual ~TestCase_032();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_032_H
