#ifndef TESTCASE_022_H
#define TESTCASE_022_H

#include "testcase.h"

// Governments: the 'V' dialog offers what the faction's technologies allow, SetGovernmentOrder changes
// Faction::gvt and its GOVT_* perk, and an order the faction is not entitled to is refused.
class TestCase_022 : public TestCase
{
public:
    TestCase_022();
    virtual ~TestCase_022();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_022_H
