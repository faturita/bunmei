#ifndef TESTCASE_009_H
#define TESTCASE_009_H

#include "testcase.h"

// The teletype ('t'): typed keys go to the line, not to the game; Backspace edits it; Enter
// posts it as a message and closes it.  bunmei's commands are there but commented out.
class TestCase_009 : public TestCase
{
public:
    TestCase_009();
    virtual ~TestCase_009();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_009_H
