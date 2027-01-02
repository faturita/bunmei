#ifndef TESTCASE_057_H
#define TESTCASE_057_H

#include "testcase.h"

// The governments of SPEC.md with their own rules for the year, Tribalism and Monarchy: who pays the
// buildings and the units, what is lost when nobody can, and how the people feel about it.
class TestCase_057 : public TestCase
{
public:
    TestCase_057();
    virtual ~TestCase_057();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_057_H
