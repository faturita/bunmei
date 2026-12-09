#ifndef TESTCASE_013_H
#define TESTCASE_013_H

#include "testcase.h"

// Cities (bunmei's game mechanism): 'b' founds a city, 'J' joins it, endOfYear() produces,
// builds, grows, converts trade at the /fundamental rates, researches, spreads culture and
// abandons a starving city; a faction with nothing left is removed.
class TestCase_013 : public TestCase
{
public:
    TestCase_013();
    virtual ~TestCase_013();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_013_H
