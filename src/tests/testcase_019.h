#ifndef TESTCASE_019_H
#define TESTCASE_019_H

#include "testcase.h"

// The information screen ('#', view 3, bunmei's infoui.cpp and its TC043): the faction's cities
// only, the key toggles it, ESC closes it, the game draws it.
class TestCase_019 : public TestCase
{
public:
    TestCase_019();
    virtual ~TestCase_019();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_019_H
