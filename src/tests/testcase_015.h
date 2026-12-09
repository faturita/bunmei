#ifndef TESTCASE_015_H
#define TESTCASE_015_H

#include "testcase.h"

// Combat (bunmei's attack/captureCity/cleanUnits): win and take the tile, lose, no attack power,
// capture an undefended city with the units inside, beat a city's defender and step back, peace.
class TestCase_015 : public TestCase
{
public:
    TestCase_015();
    virtual ~TestCase_015();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_015_H
