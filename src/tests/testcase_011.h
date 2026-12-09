#ifndef TESTCASE_011_H
#define TESTCASE_011_H

#include "testcase.h"

// The tech graph scaffold (technologies.h), bunmei's TC058: pinned 4-node graph mechanics, and
// the game's 46-technology graph driven through TechTree::advance() for two factions.
class TestCase_011 : public TestCase
{
public:
    TestCase_011();
    virtual ~TestCase_011();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_011_H
