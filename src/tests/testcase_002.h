#ifndef TESTCASE_002_H
#define TESTCASE_002_H

#include "testcase.h"

// Factions: the civilization table, the starting set (-civs / -faction), the Factions container
// and the city names of every civilization.
class TestCase_002 : public TestCase
{
public:
    TestCase_002();
    virtual ~TestCase_002();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_002_H
