#ifndef TESTCASE_012_H
#define TESTCASE_012_H

#include "testcase.h"

// Research in the game (bunmei's TC059 without cities): initTechnologies, chooseResearch for the AI
// and the human selector (answered by a click), SetResearchTargetOrder, discoveries into the DEE.
class TestCase_012 : public TestCase
{
public:
    TestCase_012();
    virtual ~TestCase_012();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_012_H
