#ifndef TESTCASE_029_H
#define TESTCASE_029_H

#include "testcase.h"

// An enemy that stands as a guest on our own land (it entered under open borders, then war came)
// is fought by the units that own the land: hostility comes from its faction, not from the tile.
class TestCase_029 : public TestCase
{
public:
    TestCase_029();
    virtual ~TestCase_029();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_029_H
