#ifndef TESTCASE_005_H
#define TESTCASE_005_H

#include "testcase.h"

// User controls and the turn: keys and clicks (usercontrols.cpp) move, cycle, fortify and select
// the active unit; a faction's turn ends when its units have no moves left or on the space bar;
// the year ends when every faction is done (endOfYear refreshes moves, completes pending moves).
class TestCase_005 : public TestCase
{
public:
    TestCase_005();
    virtual ~TestCase_005();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_005_H
