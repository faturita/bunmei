#ifndef TESTCASE_036_H
#define TESTCASE_036_H

#include "testcase.h"

// The units agree with README.md (Units table): tech, perk, (aw,dw,moves), cost,
// sprite and land or sea; civilization units only for their civilization.
class TestCase_036 : public TestCase
{
public:
    TestCase_036();
    virtual ~TestCase_036();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_036_H
