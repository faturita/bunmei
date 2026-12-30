#ifndef TESTCASE_048_H
#define TESTCASE_048_H

#include "testcase.h"

// State religion: the 'W' dialog offers the religions founded in the world, SetStateReligionOrder changes
// Faction::religion, and an order for a religion nobody founded is refused.
class TestCase_048 : public TestCase
{
public:
    TestCase_048();
    virtual ~TestCase_048();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_048_H
