#ifndef TESTCASE_001_H
#define TESTCASE_001_H

#include "testcase.h"

// The infrastructure itself: the world is generated, and the engine ticks through worldStep() ->
// update() -> check() inside the running game.
class TestCase_001 : public TestCase
{
public:
    TestCase_001();
    virtual ~TestCase_001();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_001_H
